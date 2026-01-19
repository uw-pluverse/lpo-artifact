#ifndef LPO_DEDUPLICATOR_H
#define LPO_DEDUPLICATOR_H

#include "lpo/Extractor.h"
#include "llvm/Analysis/InstructionSimplify.h"
#include "llvm/IR/Function.h"
#include <string>
#include <unordered_map>

namespace lpo {
namespace internal {
// For testing purposes
bool areFunctionsEquivalent(Function *func1, Function *func2);

// Hash a function to a string representation
std::string hashFunction(llvm::Function *func);
} // namespace internal

// Check if a candidate is unique based on function hash
bool isCandidateUnique(Function *func);

// Canonicalize a function to ensure consistent representation
bool canonicalize(Function *func, const SimplifyQuery &query);

} // namespace lpo

#endif // LPO_DEDUPLICATOR_H
