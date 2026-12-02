#ifndef DOWNHILL_RECOMP_C_EMITTER_H
#define DOWNHILL_RECOMP_C_EMITTER_H

#include <stdint.h>

#include <set>
#include <string>

#include "recomp/elf_loader.h"
#include "recomp/function_analyzer.h"

namespace recomp {

class CEmitter {
 public:
  CEmitter(const ElfImage &image, const AnalysisResult &analysis,
           uint32_t entry);

  bool Emit(const std::string &path, std::string *error);

 private:
  void EmitLine(int indent, const std::string &text);
  void EmitLabel(uint32_t addr, int indent);
  void EmitInstruction(const Instruction &ins, int indent);
  void EmitBranch(const Function &function, size_t index, int indent);
  void EmitJump(const Function &function, size_t index, int indent);
  std::string BranchCondition(const Instruction &ins) const;
  bool HasLabel(const Function &function, uint32_t addr) const;
  bool HasFunction(uint32_t addr) const;
  std::string FunctionName(uint32_t addr) const;

  const ElfImage &image_;
  const AnalysisResult &analysis_;
  uint32_t entry_;
  std::string out_;
};

}  // namespace recomp

#endif  // DOWNHILL_RECOMP_C_EMITTER_H