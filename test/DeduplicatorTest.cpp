#include "lpo/Deduplicator.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/IRReader/IRReader.h"
#include "llvm/Support/SourceMgr.h"
#include "gtest/gtest.h"

using namespace llvm;
using namespace lpo;

// Declare the function from the anonymous namespace so we can test it
namespace lpo {
namespace internal {
// This is a wrapper to access the anonymous function
bool testAreFunctionsEquivalent(Function *func1, Function *func2) {
  // This function will call the actual areFunctionsEquivalent in the anonymous
  // namespace
  // extern bool areFunctionsEquivalent(Module & module1, Module & module2);
  return areFunctionsEquivalent(func1, func2);
}
} // namespace internal
} // namespace lpo

class FunctionEquivalenceTest : public ::testing::Test {
protected:
  LLVMContext context;

  // Helper to create a module from IR string
  std::unique_ptr<Module> parse(const char *IR) {
    SMDiagnostic err;
    MemoryBufferRef buffer(IR, "ir-buffer");
    std::unique_ptr<Module> module = parseIR(buffer, err, context);
    if (!module) {
      std::string errMsg;
      raw_string_ostream stream(errMsg);
      err.print("DeduplicatorTest", stream);
      errs() << errMsg;
      report_fatal_error("Failed to parse IR");
    }
    return module;
  }
};

TEST_F(FunctionEquivalenceTest, IdenticalFunctionsHaveSamePattern) {
  const char *IR = R"IR(
%struct.ht_value_st = type { ptr, ptr, %struct.ht_key_header_st }
%struct.ht_key_header_st = type { i64, ptr }
define ptr @src() {
  %1 = alloca %struct.ht_value_st, align 8
  %2 = getelementptr inbounds nuw i8, ptr %1, i64 8
  ret ptr %2
}
)IR";

  auto Module1 = parse(IR);
  auto Module2 = parse(IR);

  outs() << lpo::internal::hashFunction(Module1->getFunction("src")) << "\n";

  EXPECT_TRUE(lpo::internal::testAreFunctionsEquivalent(
      Module1->getFunction("src"), Module2->getFunction("src")));
}
