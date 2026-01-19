#include "lpo/Deduplicator.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/IRReader/IRReader.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Support/raw_ostream.h"
#include <map>
#include <string>
#include <system_error>
#include <vector>

using namespace llvm;
using namespace lpo;

static cl::opt<std::string> InputPath(cl::Positional, cl::desc("<input path>"),
                                      cl::Required);
static cl::opt<std::string>
    FunctionName(cl::Positional, cl::desc("<function name>"), cl::Required);

int main(int argc, char **argv) {
  cl::ParseCommandLineOptions(argc, argv, "LPO Deduplicator\n");

  // Create a map to store unique functions
  std::vector<std::string> uniqueFunctions;
  int numOfDuplicateSnippetsEliminated = 0;
  int numOfSnippetsSuccessfullyGenerated = 0;

  // Create unique directory
  SmallString<128> uniqueDir(InputPath);
  sys::path::append(uniqueDir, "unique");
  if (std::error_code EC = sys::fs::create_directory(uniqueDir)) {
    errs() << "Error creating unique directory: " << EC.message() << "\n";
    return 1;
  }

  // Iterate through all .ll files in the input path
  std::error_code EC;
  for (sys::fs::directory_iterator I(InputPath, EC), E; I != E;
       I.increment(EC)) {
    if (EC) {
      errs() << "Error accessing path: " << EC.message() << "\n";
      continue;
    }

    if (!I->path().ends_with("lhs.ll")) {
      continue;
    }

    LLVMContext context;
    SMDiagnostic err;
    std::unique_ptr<Module> module = parseIRFile(I->path(), err, context);
    if (!module) {
      errs() << "Error parsing IR file '" << I->path() << "':\n";
      err.print(argv[0], errs());
      continue;
    }

    // Get the target function
    Function *targetFunc = module->getFunction(FunctionName);
    if (!targetFunc) {
      continue; // Skip if function not found
    }

    // Canonicalize the function
    if (!canonicalize(targetFunc, SimplifyQuery(module->getDataLayout()))) {
      dbgs() << "Function cannot be canonicalized in file: " << I->path()
             << "\n";
      dbgs() << "Function: " << *targetFunc << "\n";
      continue;
    }

    // Check if this function is unique
    if (isCandidateUnique(targetFunc)) {
      uniqueFunctions.push_back(I->path());
      ++numOfSnippetsSuccessfullyGenerated;

      // Copy unique file to unique directory
      SmallString<128> destPath(uniqueDir);
      sys::path::append(destPath, sys::path::filename(I->path()));
      if (std::error_code EC = sys::fs::copy_file(I->path(), destPath)) {
        errs() << "Error copying file '" << I->path() << "' to '" << destPath
               << "': " << EC.message() << "\n";
      }

      // Copy corresponding rhs.ll file
      SmallString<128> rhsPath(I->path().substr(0, I->path().size() - 6) +
                               "rhs.ll");
      SmallString<128> rhsDestPath(uniqueDir);
      sys::path::append(rhsDestPath, sys::path::filename(rhsPath));
      if (std::error_code EC = sys::fs::copy_file(rhsPath, rhsDestPath)) {
        errs() << "Error copying rhs file '" << rhsPath << "' to '"
               << rhsDestPath << "': " << EC.message() << "\n";
      }
    } else {
      ++numOfDuplicateSnippetsEliminated;
    }
  }

  // Print results
  outs() << "Unique files:\n";
  for (const auto &path : uniqueFunctions) {
    outs() << path << "\n";
  }

  outs() << "\nStatistics:\n"
         << "Total unique functions: " << numOfSnippetsSuccessfullyGenerated
         << "\n"
         << "Total duplicate functions: " << numOfDuplicateSnippetsEliminated
         << "\n"
         << "Unique files have been saved to: " << uniqueDir << "\n";

  return 0;
}
