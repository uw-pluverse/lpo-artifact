#include "lpo/Extractor.h"
#include "lpo/Utils.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/IRReader/IRReader.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/Error.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/SourceMgr.h"
#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <queue>
#include <sstream>
#include <thread>
#include <vector>

using namespace llvm;
using namespace lpo;

static cl::OptionCategory extCategory("LPO Extractor Options");

static cl::list<std::string> inputFilenames(cl::Positional,
                                            cl::desc("[Input IR file ...]"),
                                            cl::cat(extCategory));

static cl::opt<std::string>
    outputDir("o",
              cl::desc("Path to save the extracted IR sequences. If not "
                       "provided, print to stdout."),
              cl::cat(extCategory));

static cl::opt<unsigned>
    numThreads("j",
               cl::desc("Number of threads to use for parallel extraction. "
                        "Default is the number of hardware threads."),
               cl::init(std::thread::hardware_concurrency()),
               cl::cat(extCategory));

static ExitOnError exitOnErr;

// Thread-safe output stream
class ThreadSafeStream {
private:
  std::mutex mutex;
  raw_fd_ostream &outs;

  // Message builder for accumulating complete messages before printing
  class MessageBuilder {
  private:
    ThreadSafeStream &parent;
    std::string str;
    raw_string_ostream buffer;

  public:
    MessageBuilder(ThreadSafeStream &parent)
        : parent(parent), str(), buffer(str) {}

    ~MessageBuilder() {
      // Flush the buffer to ensure all content is in the string
      buffer.flush();
      // Print the entire accumulated message atomically
      parent.print_message(str);
    }

    template <typename T> MessageBuilder &operator<<(const T &value) {
      buffer << value;
      return *this;
    }

    // Handle LLVM raw_ostream manipulators
    MessageBuilder &
    operator<<(llvm::raw_ostream &(*manipulator)(llvm::raw_ostream &)) {
      manipulator(buffer);
      return *this;
    }

    // Handle std::endl and other manipulators
    MessageBuilder &operator<<(std::ostream &(*manipulator)(std::ostream &)) {
      if (manipulator ==
          static_cast<std::ostream &(*)(std::ostream &)>(std::endl)) {
        buffer << "\n";
      }
      return *this;
    }
  };

public:
  ThreadSafeStream(raw_fd_ostream &outs) : outs(outs) {}

  // Start building a new message
  MessageBuilder message() { return MessageBuilder(*this); }

  // Print a complete message atomically
  void print_message(const std::string &message) {
    std::lock_guard<std::mutex> lock(mutex);
    outs << message;
    outs.flush();
  }
};

static ThreadSafeStream tsOut(outs());
static ThreadSafeStream tsErr(errs());

// Simple thread pool implementation
class ThreadPool {
private:
  std::vector<std::thread> workers;
  std::queue<std::function<void()>> tasks;
  std::mutex queue_mutex;
  std::condition_variable condition;
  bool stop;
  std::atomic<int> active_tasks{0};
  std::mutex completion_mutex;
  std::condition_variable completion_condition;

public:
  ThreadPool(size_t threads) : stop(false) {
    for (size_t i = 0; i < threads; ++i) {
      workers.emplace_back([this] {
        while (true) {
          std::function<void()> task;
          {
            std::unique_lock<std::mutex> lock(queue_mutex);
            condition.wait(lock, [this] { return stop || !tasks.empty(); });
            if (stop && tasks.empty()) {
              return;
            }
            task = std::move(tasks.front());
            tasks.pop();
          }
          active_tasks++;
          task();
          active_tasks--;
          {
            std::lock_guard<std::mutex> lock(completion_mutex);
            completion_condition.notify_all();
          }
        }
      });
    }
  }

  template <class F> void enqueue(F &&f) {
    {
      std::unique_lock<std::mutex> lock(queue_mutex);
      tasks.emplace(std::forward<F>(f));
    }
    condition.notify_one();
  }

  void wait_for_completion() {
    std::unique_lock<std::mutex> lock(completion_mutex);
    completion_condition.wait(
        lock, [this] { return (active_tasks == 0) && tasks.empty(); });
  }

  ~ThreadPool() {
    {
      std::unique_lock<std::mutex> lock(queue_mutex);
      stop = true;
    }
    condition.notify_all();
    for (std::thread &worker : workers) {
      worker.join();
    }
  }
};

int main(int argc, char **argv) {
  InitLLVM X(argc, argv);
  exitOnErr.setBanner(std::string(argv[0]) + ": error: ");

  cl::HideUnrelatedOptions(extCategory);
  cl::ParseCommandLineOptions(argc, argv,
                              "Extract code sequences from IR files\n");

  // Check if output directory exists
  if (!outputDir.empty() && !llvm::sys::fs::exists(outputDir)) {
    errs() << "Error: Output directory '" << outputDir << "' does not exist\n";
    return 1;
  }

  // Verify it's actually a directory
  if (!outputDir.empty() && !llvm::sys::fs::is_directory(outputDir)) {
    errs() << "Error: '" << outputDir << "' exists but is not a directory\n";
    return 1;
  }

  unsigned actualNumThreads =
      numThreads > 0 ? numThreads : std::thread::hardware_concurrency();
  // Ensure we have at least one thread
  actualNumThreads = std::max(1u, actualNumThreads);

  tsOut.message() << "Number of IR files to extract: " << inputFilenames.size()
                  << "\n";
  tsOut.message() << "Using " << actualNumThreads
                  << " threads for parallel extraction\n";

  // Atomic counter for tracking file progress
  std::atomic<int> fileCount{0};

  // Create thread pool with specified number of threads
  ThreadPool pool(actualNumThreads);

  // Synchronize access to the output directory
  std::mutex outputDirMutex;

  // Process each file in parallel
  for (auto &inputFilename : inputFilenames) {
    pool.enqueue([&, inputFilename]() {
      int currentFileIndex = ++fileCount;
      tsOut.message() << "Extracting file: " << inputFilename << " #"
                      << currentFileIndex << "\n";

      LLVMContext context;
      SMDiagnostic Err;
      CandidateList uniqueCandidates;

      // Read file content
      ErrorOr<std::unique_ptr<MemoryBuffer>> bufferOrErr =
          MemoryBuffer::getFileOrSTDIN(inputFilename);
      if (std::error_code EC = bufferOrErr.getError()) {
        tsErr.message() << "Error reading file '" << inputFilename
                        << "': " << EC.message() << "\n";
        return;
      }
      std::string fileContent = bufferOrErr.get()->getBuffer().str();

      std::unique_ptr<Module> pModule =
          parseIRFile(inputFilename, Err, context);
      if (!pModule) {
        // Use a synchronized mutex for error output with SMDiagnostic
        static std::mutex errMutex;
        {
          std::lock_guard<std::mutex> lock(errMutex);
          tsErr.message() << "Error parsing IR file '" << inputFilename
                          << "':\n";
          Err.print(argv[0], errs());
        }
        return;
      }

      int localSuccessfullyGenerated = extractAllCandidatesFromModule(
          *pModule.get(), uniqueCandidates, fileContent);

      if (!outputDir.empty()) {
        StringRef filename = llvm::sys::path::filename(inputFilename);
        SmallString<128> destPath(outputDir);
        llvm::sys::path::append(destPath, "original$" + filename);

        // Synchronize file copies
        {
          std::lock_guard<std::mutex> lock(outputDirMutex);
          if (auto EC = llvm::sys::fs::copy_file(inputFilename, destPath)) {
            tsErr.message()
                << "Error copying file '" << inputFilename << "' to '"
                << destPath << "': " << EC.message() << "\n";
          }
        }
      }

      if (outputDir.empty()) {
        // Thread-safe output
        std::lock_guard<std::mutex> lock(outputDirMutex);
        for (auto &candidate : uniqueCandidates) {
          auto msg = tsOut.message();
          msg << "Extracted from " << candidate->sourceFunctionName
              << "function in " << candidate->sourceFile << "\n";
          msg << *candidate->module.get() << "\n";
        }
      } else {
        for (auto &candidate : uniqueCandidates) {
          // Save operations are synchronized internally in saveToGivenPath
          candidate->saveToGivenPath(outputDir);
        }
      }

      tsOut.message() << "File #" << currentFileIndex << " complete:" << "\n"
                      << " # successfully generated: "
                      << localSuccessfullyGenerated << "\n"
                      << "Total snippets successfully generated: "
                      << numOfSnippetsSuccessfullyGenerated << "\n"
                      << "Total duplicate snippets eliminated: "
                      << numOfDuplicateSnippetsEliminated << "\n"
                      << "Total snippets failed to parse: "
                      << numOfSnippetsFailedToParse << "\n";
    });
  }

  // Wait for all tasks to complete
  pool.wait_for_completion();

  // Print final statistics
  tsOut.message() << "\nExtraction completed for all files.\n"
                  << "Total snippets successfully generated: "
                  << numOfSnippetsSuccessfullyGenerated << "\n"
                  << "Total duplicate snippets eliminated: "
                  << numOfDuplicateSnippetsEliminated << "\n"
                  << "Total snippets failed to parse: "
                  << numOfSnippetsFailedToParse << "\n";

  return 0;
}