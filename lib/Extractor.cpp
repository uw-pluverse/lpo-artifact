#include "lpo/Extractor.h"
#include "lpo/Deduplicator.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/PassManager.h"
#include "llvm/IR/Value.h"
#include "llvm/IRReader/IRReader.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Support/Debug.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/Signals.h"
#include "llvm/Support/raw_ostream.h"
#include <iomanip>
#include <unordered_set>

using namespace llvm;
using namespace lpo;

namespace
{

  struct ExtractCandidatePass : PassInfoMixin<ExtractCandidatePass>
  {
    std::string sourceName;
    StringRef globalInfo;
    int &index;
    CandidateList &uniqueCandidates;

  public:
    ExtractCandidatePass(std::string sourceName, StringRef globalInfo, int &index,
                         CandidateList &uniqueCandidates)
        : sourceName(sourceName), globalInfo(globalInfo), index(index),
          uniqueCandidates(uniqueCandidates) {}

    PreservedAnalyses run(Function &func,
                          FunctionAnalysisManager &funcAnalysisManager)
    {
      Candidate::buildFromFunction(func, sourceName, globalInfo, index,
                                   uniqueCandidates);
      return PreservedAnalyses::all();
    }
  };

  void extractAllCandidatesFromFunction(Function &func, std::string sourceName,
                                        StringRef globalInfo, int &startIndex,
                                        CandidateList &uniqueCandidates)
  {
    PassBuilder passBuilder;
    FunctionAnalysisManager funcAnalysisManager;
    passBuilder.registerFunctionAnalyses(funcAnalysisManager);
    FunctionPassManager funcPassManager;
    funcPassManager.addPass(ExtractCandidatePass(sourceName, globalInfo,
                                                 startIndex, uniqueCandidates));
    funcPassManager.run(func, funcAnalysisManager);
    return;
  }

  bool mayPtrReadByInst(const Instruction *inst, const Value *ptr)
  {
    if (!inst->mayReadFromMemory())
    {
      return false;
    }
    // Instructions may read from memory: VAArg, Load, Fence(FIXME),
    // AtomicCmpXchg, AtomicRMW, CatchPad, CatchRet, Call, Invoke, CallBr, and
    // Unordered Store(N/A in this scenario I think)
    switch (inst->getOpcode())
    {
    case Instruction::Fence:
      return true;
    case Instruction::Load:
      return cast<LoadInst>(inst)->getPointerOperand() == ptr;
    case Instruction::AtomicRMW:
      return cast<AtomicRMWInst>(inst)->getPointerOperand() == ptr;
    case Instruction::AtomicCmpXchg:
      return cast<AtomicCmpXchgInst>(inst)->getPointerOperand() == ptr;
    case Instruction::VAArg:
      return cast<VAArgInst>(inst)->getPointerOperand() == ptr;
    case Instruction::Call:
    case Instruction::Invoke:
    case Instruction::CallBr:
    {
      auto *callBaseInst = dyn_cast<CallBase>(inst);
      for (unsigned i = 0; i < callBaseInst->arg_size(); ++i)
      {
        if (callBaseInst->getArgOperand(i) == ptr)
        {
          return true;
        }
      }
      return false;
    }
    default:
      return false;
    }
  }

  bool mayAnyPtrReadByInst(const Instruction *inst,
                           std::vector<const Value *> ptrList)
  {
    for (auto *ptr : ptrList)
    {
      if (mayPtrReadByInst(inst, ptr))
      {
        return true;
      }
    }
    return false;
  }

  // FIXME: this function may not consider all the situations
  std::vector<const Value *> getWrittenPtrList(Instruction const *inst)
  {
    if (!inst->mayWriteToMemory())
    {
      return {};
    }
    switch (inst->getOpcode())
    {
    case Instruction::Store:
      return {cast<StoreInst>(inst)->getPointerOperand()};
    case Instruction::VAArg:
      return {cast<VAArgInst>(inst)->getPointerOperand()};
    case Instruction::AtomicCmpXchg:
      return {cast<AtomicCmpXchgInst>(inst)->getPointerOperand()};
    case Instruction::AtomicRMW:
      return {cast<AtomicRMWInst>(inst)->getPointerOperand()};
    case Instruction::CatchPad:
    case Instruction::CatchRet:
      // not sure about this, be aggressive for now
      return {};
    case Instruction::Invoke:
    case Instruction::Call:
    case Instruction::CallBr:
    {
      if (auto *intrinsic = llvm::dyn_cast<IntrinsicInst>(inst))
      {
        switch (intrinsic->getIntrinsicID())
        {
        case llvm::Intrinsic::memset:
        case llvm::Intrinsic::memcpy:
        case llvm::Intrinsic::memmove:
        case llvm::Intrinsic::memset_inline:
        case llvm::Intrinsic::memcpy_inline:
          return {intrinsic->getArgOperand(0)};
        }
        return {};
      }
      std::vector<const Value *> ptrList = {};
      for (auto &arg : cast<CallBase>(inst)->args())
      {
        if (arg.get()->getType()->isPointerTy())
        {
          ptrList.push_back(arg.get());
        }
      }
      return ptrList;
    }
    default:
      return {};
    }
  }
} // namespace

namespace lpo
{

  std::atomic<int> numOfSnippetsFailedToParse{0};
  std::atomic<int> numOfDuplicateSnippetsEliminated{0};
  std::atomic<int> numOfSnippetsSuccessfullyGenerated{0};

  void Candidate::printToStdout() const { outs() << *module.get() << "\n"; }

  std::string Candidate::print() const
  {
    std::string result;
    raw_string_ostream stream(result);
    stream << *module.get() << "\n";
    stream.flush();
    return result;
  }

  // Searching for all the operands that are not defined in the candidate.
  // These operands need to be the arguments of the wrapping function.
  std::unordered_set<Value *>
  Candidate::getArguments(std::vector<Instruction *> &instSeq)
  {
    std::unordered_set<Value *> results;
    for (auto *inst : instSeq)
    {
      for (auto &operand : inst->operands())
      {
        bool defined = true;
        // If it is an instruction, meaning it is defined
        // by an existing instruction, then check whether the
        // instruction is in the candidate.
        if (isa<Instruction>(operand))
        {
          defined = std::find(instSeq.begin(), instSeq.end(),
                              dyn_cast<Instruction>(operand)) != instSeq.end();
        }
        // If it is an argument of the function from which
        // the candidate is extracted, then it is definitely
        // not defined in the candidate.
        if (isa<Argument>(operand))
        {
          defined = false;
        }
        if (!defined)
        {
          results.insert(operand);
        }
      }
    }
    return results;
  }

  std::string
  Candidate::getWrappedFunctionAsString(StringRef globalInfo,
                                        std::vector<Instruction *> &instSeq)
  {
    std::vector<std::string> args; // (name, full_arg) pairs
    auto arguments = getArguments(instSeq);

    // Need rename arguments to avoid a name issue
    // (first instruction should be named 2 greater than the last argument)
    std::vector<std::pair<Value *, std::string>> originalNames;
    // Save original names and rename arguments
    int argIndex = 0;
    for (auto it = arguments.begin(); it != arguments.end(); ++it)
    {
      originalNames.push_back({*it, (*it)->getName().str()});
      // Rename to avoid conflicts
      (*it)->setName("lpo_arg" + std::to_string(argIndex++));
    }
    int instIndex = 0;
    for (auto *inst : instSeq)
    {
      originalNames.push_back({inst, inst->getName().str()});
      // Rename to avoid conflicts
      if (!inst->getType()->isVoidTy())
      {
        inst->setName("v" + std::to_string(instIndex++));
      }
    }

    for (auto it = arguments.begin(); it != arguments.end(); ++it)
    {
      std::string arg;
      raw_string_ostream argStream(arg);
      (*it)->printAsOperand(argStream);
      args.push_back(arg);
    }

    // Sort by argument type
    std::sort(args.begin(), args.end(),
              [](const auto &a, const auto &b)
              { return a < b; });

    std::string argString;
    raw_string_ostream argStream(argString);
    llvm::interleaveComma(args, argStream);
    argStream.flush();

    std::string retType = "";
    std::string retInst = "";
    raw_string_ostream retTyStream(retType);
    raw_string_ostream retInstStream(retInst);
    auto *lastInst = instSeq.back();
    lastInst->getType()->print(retTyStream);
    if (lastInst->getType()->isVoidTy())
    {
      retInstStream << "  ret void";
    }
    else
    {
      retInstStream << "  ret ";
      lastInst->printAsOperand(retInstStream);
    }
    std::string result;
    raw_string_ostream stream(result);

    stream << globalInfo << "\n"
           << "define " << retType << " @src(" << argString << ") {\n";
    for (auto *inst : instSeq)
    {
      stream << *inst << "\n";
    }
    stream << retInst << "\n}\n";
    stream.flush();

    // Restore original names
    for (auto &[value, name] : originalNames)
    {
      value->setName(name);
    }

    return result;
  }

  std::unique_ptr<Module>
  Candidate::getModule(StringRef globalInfo,
                       std::vector<Instruction *> &instSeq)
  {
    std::string srcFunc =
        Candidate::getWrappedFunctionAsString(globalInfo, instSeq);
    SMDiagnostic err;
    auto func = MemoryBuffer::getMemBuffer(srcFunc);
    auto module = parseIR(func->getMemBufferRef(), err, *context.get());
    if (!module.get())
    {
      std::string errMsg;
      raw_string_ostream errStream(errMsg);
      // errStream << "\nOriginal IR:\n" << srcFunc;
      err.print("IR Parser", errStream);
      throw ModuleParseError(errMsg);
    }
    return module;
  }

  void Candidate::saveToGivenPath(std::string path) const
  {
    // Static mutex to synchronize file creation
    static std::mutex saveToPathMutex;

    // Build the file path
    std::ostringstream filePathBuilder;
    filePathBuilder << path << "/" << sourceFile
                    << "$" << index << ".ll";
    std::string filePath = filePathBuilder.str();

    // Lock the mutex only for file creation to prevent race conditions
    {
      std::lock_guard<std::mutex> lock(saveToPathMutex);
      // Check if file already exists to avoid duplicate work
      if (sys::fs::exists(filePath))
      {
        return; // File already exists, skip
      }

      auto error_code = std::error_code();
      raw_fd_ostream fileStream(filePath, error_code, sys::fs::OF_None);
      if (error_code)
      {
        std::string msg = "Error opening file: " + error_code.message() + "\n";
        errs() << msg;
        return;
      }

      // Write content to the file (this is done inside the lock to prevent
      // interleaved writes)
      fileStream << "; Extracted from " << sourceFunctionName << " function in "
                 << sourceFile << "\n";
      getFunction()->print(fileStream);
      fileStream.flush();
    } // lock released here
  }

  void Candidate::buildFromBasicBlock(BasicBlock &bb, std::string sourceName,
                                      std::string funcName, StringRef globalInfo,
                                      int &startIndex,
                                      CandidateList &uniqueCandidates)
  {
    std::vector<std::vector<Instruction *>> instSeqList;
    for (auto it = std::next(bb.rbegin()); it != bb.rend(); ++it)
    {
      auto &inst = *it;
      SmallVector<std::pair<unsigned, MDNode *>> metadatas;
      inst.getAllMetadata(metadatas);
      for (auto &md : metadatas)
      {
        auto metaId = md.first;
        inst.eraseMetadataIf([metaId](auto id, auto *node)
                             { return true; });
      }
      if (inst.isTerminator())
      {
        report_fatal_error("Terminator should be skipped.");
      }
      if (isa<PHINode>(inst) || isa<AllocaInst>(inst))
      {
        continue;
      }
      bool used = false;
      std::unordered_set<Instruction *> userSet;
      // Get users of this instruction
      for (auto const &user : inst.users())
      {
        userSet.insert(dyn_cast<Instruction>(user));
      }
      // Add to the front of each sequence that
      // currently contains a user of the instruction.
      for (int i = 0; i < instSeqList.size(); ++i)
      {
        auto &instSeq = instSeqList[i];
        for (auto *followingInst : instSeq)
        {
          if (userSet.count(followingInst))
          {
            instSeq.insert(instSeq.begin(), &inst);
            used = true;
            break;
          }
        }
        if (used)
        {
          continue;
        }
        // If the instruction write a memory address, it should be added to the
        // front of a sequence that contains instruction reading the same
        // memory address.
        if (inst.mayWriteToMemory())
        {
          auto writtenPtrList = getWrittenPtrList(&inst);

          for (auto *followingInst : instSeq)
          {
            if (writtenPtrList.empty())
            {
              break;
            }
            if (mayAnyPtrReadByInst(followingInst, writtenPtrList))
            {
              instSeq.insert(instSeq.begin(), &inst);
              used = true;
              break;
            }
          }
        }
        if (used)
        {
          continue;
        }
        if (auto *callBaseInst = dyn_cast<CallBase>(&inst))
        {
          if (!callBaseInst->getFunctionType()->getReturnType()->isVoidTy())
          {
            continue;
          }
          used = true;
        }
      }
      // If this instruction is not used by any instruction
      // in any instruction sequence, and its type is not void,
      // e.g., store inst (alive2 does not check
      // whether memory contents remain the same),
      // create a new sequence that only contains the current instruction.
      if (!used && !inst.getType()->isVoidTy())
      {
        std::vector<Instruction *> newInstSeq = {&inst};
        instSeqList.push_back(newInstSeq);
      }
    }
    for (auto &instSeq : instSeqList)
    {
      if (instSeq.size() > 1)
      {
        try
        {
          Candidate candidate =
              Candidate(instSeq, sourceName, funcName, globalInfo, startIndex);
          auto *module = candidate.module.get();
          auto *func = module->getFunction("src");
          if (!canonicalize(func, SimplifyQuery(module->getDataLayout())))
          {
            dbgs() << "Functions cannot be canonicalized\n";
            dbgs() << "Function: " << "\n"
                   << *func << "\n";
          }
          if (isCandidateUnique(func))
          {
            ++startIndex;
            uniqueCandidates.push_back(
                std::make_unique<Candidate>(std::move(candidate)));
            ++numOfSnippetsSuccessfullyGenerated;
          }
          else
          {
            ++numOfDuplicateSnippetsEliminated;
          }
        }
        catch (const ModuleParseError &e)
        {
          dbgs() << "Failed to parse module: " << e.what() << "\n";
          ++numOfSnippetsFailedToParse;
          continue;
        }
        catch (const std::exception &e)
        {
          dbgs() << "Unexpected error: " << e.what() << "\n";
          ++numOfSnippetsFailedToParse;
          continue;
        }
      }
    }
  }

  void Candidate::buildFromFunction(Function &func, std::string sourceName,
                                    StringRef globalInfo, int &startIndex,
                                    CandidateList &uniqueCandidates)
  {
    std::string funcName = func.getName().str();
    for (auto &bb : func)
    {
      int beforeSize = uniqueCandidates.size();
      buildFromBasicBlock(bb, sourceName, funcName, globalInfo, startIndex,
                          uniqueCandidates);
      int afterSize = uniqueCandidates.size();
    }
  }

  int extractAllCandidatesFromModule(Module &module,
                                     CandidateList &uniqueCandidates,
                                     std::string &originalIRContent)
  {
    CandidateList allCandidates;
    int index = 0;
    std::string sourceName = module.getSourceFileName();
    for (auto &func : module)
    {
      if (func.isDeclaration())
      {
        continue;
      }
      extractAllCandidatesFromFunction(func, sourceName, originalIRContent, index,
                                       uniqueCandidates);
    }
    return index;
  }
} // namespace lpo