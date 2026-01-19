#ifndef LPO_EXTRACTOR_H
#define LPO_EXTRACTOR_H

#include "llvm/IR/Instruction.h"
#include "llvm/IR/Module.h"
#include "llvm/Support/raw_ostream.h"
#include <atomic>
#include <unordered_set>

using namespace llvm;

namespace lpo {

extern std::atomic<int> numOfSnippetsFailedToParse;
extern std::atomic<int> numOfDuplicateSnippetsEliminated;
extern std::atomic<int> numOfSnippetsSuccessfullyGenerated;

class Candidate;

typedef std::vector<std::unique_ptr<Candidate>> CandidateList;

class ModuleParseError : public std::runtime_error {
public:
  ModuleParseError(const std::string &message) : std::runtime_error(message) {}
};

class Candidate {

private:
  std::unique_ptr<LLVMContext> context;

  static std::unordered_set<Value *>
  getArguments(std::vector<Instruction *> &instSeq);

  std::unique_ptr<Module> getModule(StringRef globalInfo,
                                    std::vector<Instruction *> &instSeq);

  static std::string
  getWrappedFunctionAsString(StringRef globalInfo,
                             std::vector<Instruction *> &instSeq);

public:
  Candidate(std::vector<Instruction *> &instSeq, StringRef sourceFile,
            StringRef sourceFunctionName, StringRef globalInfo, int index)
      : sourceFile(sourceFile.rsplit('.').first.rsplit('/').second),
        sourceFunctionName(sourceFunctionName), index(index),
        context(std::make_unique<LLVMContext>()) {
    module = getModule(globalInfo, instSeq);
  };
  std::string sourceFile;

  std::string sourceFunctionName;

  const int index;

  std::unique_ptr<Module> module;

  Function *getFunction() const { return module.get()->getFunction("src"); }

  void printToStdout() const;

  std::string print() const;

  void saveToGivenPath(std::string path) const;

  void static buildFromFunction(Function &func, std::string sourceName,
                                StringRef globalInfo, int &startIndex,
                                CandidateList &uniqueCandidates);

  void static buildFromBasicBlock(BasicBlock &bb, std::string sourceName,
                                  std::string funcName, StringRef globalInfo,
                                  int &startIndex,
                                  CandidateList &uniqueCandidates);
};

int extractAllCandidatesFromModule(Module &module,
                                   CandidateList &uniqueCandidate,
                                   std::string &originalIRContent);

} // namespace lpo

#endif
