#include "lpo/Utils.h"
#include "llvm/IRReader/IRReader.h"
#include "llvm/Support/Error.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/SourceMgr.h"

using namespace llvm;

namespace {
static ExitOnError exitOnErr;
}

namespace lpo {

std::unique_ptr<Module> loadModuleFromBitCodeFile(std::string inputFilename,
                                                  LLVMContext &context) {
  ErrorOr<std::unique_ptr<MemoryBuffer>> BufferOrErr =
      MemoryBuffer::getFileOrSTDIN(inputFilename);
  if (std::error_code EC = BufferOrErr.getError()) {
    std::string msg = inputFilename + ": " + EC.message();
    report_fatal_error(StringRef(msg));
  }
  std::unique_ptr<MemoryBuffer> MB = std::move(BufferOrErr.get());
  SMDiagnostic Diag;
  auto pModule = parseIR(*MB, Diag, context);
  if (!pModule || pModule.get() == nullptr) {
    std::string msg = "IR did not read correctly from: " + inputFilename;
    report_fatal_error(StringRef(msg));
  }
  exitOnErr(pModule->materializeAll());
  return pModule;
}

} // namespace lpo