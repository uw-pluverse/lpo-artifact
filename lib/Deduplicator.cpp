#include "lpo/Deduplicator.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/PatternMatch.h"
#include "llvm/Support/raw_ostream.h"
#include <algorithm>
#include <atomic>
#include <map>
#include <mutex>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using namespace llvm;
using namespace PatternMatch;
using namespace lpo;

namespace {

// Referred to code in
// https://github.com/dtcxzyw/llvm-tools/blob/main/daggrep.cpp

bool areInstEquivalent(Instruction *inst1, Instruction *inst2,
                       DenseMap<Value *, Value *> &map);

bool areValuesEquivalent(Value *val1, Value *val2,
                         DenseMap<Value *, Value *> &map) {
  if (val1 == val2) {
    return true;
  }
  const APInt *c1, *c2;
  if (match(val1, m_APInt(c1)) && match(val2, m_APInt(c2))) {
    if (c1->getBitWidth() < c2->getBitWidth()) {
      std::swap(c1, c2);
    }
    if (c2->sext(c1->getBitWidth()) == *c1)
      return true;
    if (c2->zext(c1->getBitWidth()) == *c1)
      return true;
    return false;
  }

  const APFloat *f1, *f2;
  if (match(val1, m_APFloat(f1)) && match(val2, m_APFloat(f2))) {
    if (val1->getType()->getScalarSizeInBits() <
        val2->getType()->getScalarSizeInBits())
      std::swap(f1, f2);
    auto f2v = *f2;
    bool LosesInfo = false;
    if (f2v.convert(val2->getType()->getFltSemantics(),
                    APFloat::rmNearestTiesToEven, &LosesInfo))
      return f2v == *f1;
  }

  auto &ref = map[val2];
  if (ref) {
    return ref == val1;
  }
  ref = val1;
  if (isa<Argument>(val2)) {
    return true;
  }
  if (auto *inst1 = dyn_cast<Instruction>(val1)) {
    if (auto *inst2 = dyn_cast<Instruction>(val2)) {
      return areInstEquivalent(inst1, inst2, map);
    }
  }
  return false;
}

bool areInstEquivalent(Instruction *inst1, Instruction *inst2,
                       DenseMap<Value *, Value *> &map) {
  if (inst1->getOpcode() != inst2->getOpcode()) {
    return false;
  }
  if (inst1->getNumOperands() != inst2->getNumOperands()) {
    return false;
  }
  unsigned skip = 0;
  if (auto *intrinsic1 = dyn_cast<IntrinsicInst>(inst1)) {
    if (auto *intrinsic2 = dyn_cast<IntrinsicInst>(inst2)) {

      if (intrinsic1->getIntrinsicID() != intrinsic2->getIntrinsicID()) {
        return false;
      }
      if (intrinsic1->hasRetAttr(Attribute::NoUndef) !=
          intrinsic2->hasRetAttr(Attribute::NoUndef)) {
        return false;
      }
      switch (intrinsic1->getIntrinsicID()) {
      case Intrinsic::ctlz:
      case Intrinsic::cttz:
      case Intrinsic::abs:
        if (match(intrinsic2->getArgOperand(1), m_AllOnes()) !=
            match(intrinsic2->getArgOperand(1), m_AllOnes())) {
          return false;
        }
        skip = 1;
        break;
      default:
        break;
      }
    }
    return false;
  }

  if (auto *nnInst1 = dyn_cast<PossiblyNonNegInst>(inst1)) {
    auto *nnInst2 = cast<PossiblyNonNegInst>(inst2);
    if (nnInst1->hasNonNeg() != nnInst2->hasNonNeg()) {
      return false;
    }
  } else if (auto *obo1 = dyn_cast<OverflowingBinaryOperator>(inst1)) {
    auto *obo2 = cast<OverflowingBinaryOperator>(inst2);
    if (obo1->hasNoSignedWrap() != obo2->hasNoSignedWrap()) {
      return false;
    }
    if (obo1->hasNoUnsignedWrap() != obo2->hasNoUnsignedWrap()) {
      return false;
    }
  } else if (auto *exact1 = dyn_cast<PossiblyExactOperator>(inst1)) {
    auto *exact2 = cast<PossiblyExactOperator>(inst2);
    if (exact2->isExact() != exact1->isExact())
      return false;
  } else if (auto *disjoint1 = dyn_cast<PossiblyDisjointInst>(inst1)) {
    auto *disjoint2 = cast<PossiblyDisjointInst>(inst2);
    if (disjoint2->isDisjoint() != disjoint1->isDisjoint())
      return false;
  } else if (auto *fpmo1 = dyn_cast<FPMathOperator>(inst1)) {
    auto *fpmo2 = cast<FPMathOperator>(inst2);
    if ((fpmo1->getFastMathFlags()) != fpmo2->getFastMathFlags())
      return false;
  } else if (auto *GEP1 = dyn_cast<GetElementPtrInst>(inst1)) {
    auto *GEP2 = cast<GetElementPtrInst>(inst2);
    if ((GEP1->getNoWrapFlags()) != GEP2->getNoWrapFlags())
      return false;
  }
  if (inst1->isCommutative()) {
    Value *LHS1, *RHS1, *LHS2, *RHS2;
    if (auto *intrinsic1 = dyn_cast<IntrinsicInst>(inst1)) {
      auto *intrinsic2 = cast<IntrinsicInst>(inst2);
      LHS1 = intrinsic1->getArgOperand(0);
      RHS1 = intrinsic1->getArgOperand(1);
      LHS2 = intrinsic2->getArgOperand(0);
      RHS2 = intrinsic2->getArgOperand(1);
    } else {
      LHS1 = inst1->getOperand(0);
      RHS1 = inst1->getOperand(1);
      LHS2 = inst2->getOperand(0);
      RHS2 = inst2->getOperand(1);
    }
    if (LHS2 == RHS2)
      return LHS1 == RHS1 && areValuesEquivalent(LHS1, LHS2, map);
    if (!match(RHS2, m_ImmConstant())) {
      auto mapCopy = map;
      if (areValuesEquivalent(LHS1, LHS2, map) &&
          areValuesEquivalent(RHS1, RHS2, map))
        return true;
      map = std::move(mapCopy);
      if (areValuesEquivalent(LHS1, RHS2, map) &&
          areValuesEquivalent(RHS1, LHS2, map))
        return true;
      return false;
    } else
      return areValuesEquivalent(LHS1, LHS2, map) &&
             areValuesEquivalent(RHS1, RHS2, map);
  } else {
    if (auto *intrinsic1 = dyn_cast<IntrinsicInst>(inst1)) {
      auto *intrinsic2 = cast<IntrinsicInst>(inst2);
      for (uint32_t i = 0; i < intrinsic1->arg_size() - skip; ++i) {
        if (!areValuesEquivalent(intrinsic1->getArgOperand(i),
                                 intrinsic1->getArgOperand(i), map))
          return false;
      }
    } else {
      for (uint32_t i = 0; i < inst1->getNumOperands(); ++i) {
        if (!areValuesEquivalent(inst1->getOperand(i), inst2->getOperand(i),
                                 map))
          return false;
      }
    }
    return true;
  }
  return true;
}

bool preCheck(Function *func1, Function *func2) {
  if (!func1 || !func2) {
    dbgs() << "Functions not found\n";
    return false;
  }
  if (func1->getName() != "src" || func2->getName() != "src") {
    dbgs() << "Function names should be src\n";
    return false;
  }
  if (func1->size() != 1 || func2->size() != 1) {
    dbgs() << "Functions should have only one basic block\n";
    return false;
  }
  if (func1->empty() || func2->empty()) {
    dbgs() << "Functions should not be empty\n";
    return false;
  }
  auto *terminator1 = func1->begin()->getTerminator();
  auto *terminator2 = func2->begin()->getTerminator();
  if (!isa<ReturnInst>(terminator1) || !isa<ReturnInst>(terminator2)) {
    dbgs() << "Functions should have return instructions\n";
    return false;
  }
  if (!isa<Instruction>(cast<ReturnInst>(terminator1)->getReturnValue()) ||
      !isa<Instruction>(cast<ReturnInst>(terminator2)->getReturnValue())) {
    dbgs() << "Return value should be an instruction\n";
    return false;
  }
  return true;
}

bool areFunctionsEquivalent(Function *func1, Function *func2) {
  if (!preCheck(func1, func2)) {
    report_fatal_error("Pre check failed for equivalence check");
  }
  if (func1->getReturnType()->getTypeID() !=
      func2->getReturnType()->getTypeID()) {
    return false;
  }
  if (func1->arg_size() != func2->arg_size()) {
    return false;
  }
  auto *root1 = cast<Instruction>(func1->front().back().getOperand(0));
  auto *root2 = cast<Instruction>(func2->front().back().getOperand(0));
  DenseMap<Value *, Value *> map;
  map[root2] = root1;
  return areInstEquivalent(root1, root2, map);
}

} // namespace

namespace lpo {
namespace internal {
// This is a wrapper to access the anonymous function
bool areFunctionsEquivalent(Function *func1, Function *func2) {
  // Call the function in anonymous namespace
  return ::areFunctionsEquivalent(func1, func2);
}

// Implementation of the hash function for a function with precise structural
// details
std::string hashFunction(Function *func) {
  if (!func)
    return "";

  std::string hashStr;
  raw_string_ostream hash(hashStr);

  // Add argument types
  for (const Argument &arg : func->args()) {
    hash << "ARG_TYPE:" << arg.getType()->getTypeID() << "|";
  }

  // Process the instructions in their exact order
  if (!func->empty()) {
    const BasicBlock &bb = func->front();

    // Track instruction values for operand references
    DenseMap<Value *, unsigned> valueNumbering;
    unsigned nextValueNumber = 0;

    // Create a unique number for each value
    auto getOrCreateValueNumber = [&](Value *V) -> unsigned {
      if (auto *C = dyn_cast<Constant>(V)) {
        if (!isa<Function>(C)) {
          // For constants, use their string representation
          std::string constStr;
          raw_string_ostream constStream(constStr);
          C->printAsOperand(constStream, false);
          constStream.flush();

          // Include the hash of constant string directly
          return std::hash<std::string>{}(constStr);
        }
      }

      auto &num = valueNumbering[V];
      if (num == 0) {
        num = ++nextValueNumber;
      }
      return num;
    };

    // Process each instruction
    for (const Instruction &I : bb) {

      // Add return instruction details
      if (auto *retInst = dyn_cast<ReturnInst>(&I)) {
        hash << "RET_INST:|";
        if (Value *retVal = retInst->getReturnValue()) {
          // Reference the return value by its number
          unsigned retValNum = getOrCreateValueNumber(retVal);
          hash << "RET_VAL:" << retValNum << "|";
        }
        break;
      }

      // Hash opcode
      hash << "OP:" << I.getOpcode() << "|";

      // Hash instruction type
      hash << "TYPE:" << I.getType()->getTypeID() << "|";

      // Assign a number to this instruction for referencing
      unsigned instNum = getOrCreateValueNumber(const_cast<Instruction *>(&I));
      hash << "INST_NUM:" << instNum << "|";

      // Add special instruction attributes based on instruction type
      if (auto *intrinsic = dyn_cast<IntrinsicInst>(&I)) {
        hash << "INTRINSIC_ID:" << intrinsic->getIntrinsicID() << "|";
        hash << "NOUNDEF:" << intrinsic->hasRetAttr(Attribute::NoUndef) << "|";
      }

      if (auto *nnInst = dyn_cast<PossiblyNonNegInst>(&I)) {
        hash << "NON_NEG:" << nnInst->hasNonNeg() << "|";
      }

      if (auto *obo = dyn_cast<OverflowingBinaryOperator>(&I)) {
        hash << "NSW:" << obo->hasNoSignedWrap() << "|";
        hash << "NUW:" << obo->hasNoUnsignedWrap() << "|";
      }

      if (auto *exact = dyn_cast<PossiblyExactOperator>(&I)) {
        hash << "EXACT:" << exact->isExact() << "|";
      }

      if (auto *disjoint = dyn_cast<PossiblyDisjointInst>(&I)) {
        hash << "DISJOINT:" << disjoint->isDisjoint() << "|";
      }

      if (auto *fpmo = dyn_cast<FPMathOperator>(&I)) {
        hash << "FAST_MATH:" << fpmo->getFastMathFlags().all() << "|";
      }

      if (auto *GEP = dyn_cast<GetElementPtrInst>(&I)) {
        hash << "GEP_NOWRAP:" << GEP->getNoWrapFlags().getRaw() << "|";
      }

      // Add commutativity as this affects equivalence checking
      hash << "COMMUTATIVE:" << I.isCommutative() << "|";

      // Add operands with their value numbers to capture the data flow graph
      hash << "OPERANDS:";
      for (const Use &U : I.operands()) {
        Value *operand = U.get();
        unsigned opNum = getOrCreateValueNumber(operand);
        hash << opNum << ",";
      }
      hash << "|";
    }
  }
  hash.flush();
  return hashStr;
}
} // namespace internal

bool canonicalize(Function *func, const SimplifyQuery &query) {
  auto &bb = func->front();
  for (auto &inst : make_early_inc_range(bb)) {
    if (auto *simplified = simplifyInstruction(&inst, query)) {
      inst.replaceAllUsesWith(simplified);
      inst.eraseFromParent();
      continue;
    }
    if (inst.isCommutative()) {
      if (auto *intrinsic = dyn_cast<IntrinsicInst>(&inst)) {
        auto *LHS = intrinsic->getArgOperand(0);
        auto *RHS = intrinsic->getArgOperand(1);
        if (match(LHS, m_ImmConstant())) {
          std::swap(LHS, RHS);
          intrinsic->setArgOperand(0, LHS);
          intrinsic->setArgOperand(1, RHS);
        }
      } else {
        auto *LHS = inst.getOperand(0);
        auto *RHS = inst.getOperand(1);
        if (match(LHS, m_ImmConstant())) {
          std::swap(LHS, RHS);
          inst.setOperand(0, LHS);
          inst.setOperand(1, RHS);
        }
      }
    }
  }
  return true;
}

bool isCandidateUnique(Function *func) {
  // Compute hash for the current function
  std::string functionHash = internal::hashFunction(func);

  // Use a set to store unique function hashes with mutex protection
  static std::mutex uniqueFunctionHashesMutex;
  static std::unordered_set<std::string> uniqueFunctionHashes;

  // Thread-safe access to the hash set
  std::lock_guard<std::mutex> lock(uniqueFunctionHashesMutex);

  // Check if we've seen this hash before
  auto result = uniqueFunctionHashes.insert(functionHash);
  // If insert returned true, the hash was not in the set before
  return result.second;
}

} // namespace lpo
