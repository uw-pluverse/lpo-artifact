#ifndef LPO_UTILS_H
#define LPO_UTILS_H

#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Value.h"

using namespace llvm;

namespace lpo {

std::unique_ptr<Module> loadModuleFromBitCodeFile(std::string inputFilename,
                                                  LLVMContext &context);

} // namespace lpo

#endif