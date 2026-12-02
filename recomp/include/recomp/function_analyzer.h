#ifndef DOWNHILL_RECOMP_FUNCTION_ANALYZER_H
#define DOWNHILL_RECOMP_FUNCTION_ANALYZER_H

#include <stdint.h>

#include <set>
#include <string>
#include <vector>

#include "recomp/elf_loader.h"
#include "recomp/mips_decoder.h"

namespace recomp {

struct Function {
  uint32_t start = 0;
  uint32_t end = 0;
  std::vector<Instruction> instructions;  // sorted by address
  std::set<uint32_t> labels;              // every instruction address
  std::set<uint32_t> entry_labels;        // valid dispatch entry addresses
};

struct AnalysisResult {
  bool ok = false;
  std::vector<Function> functions;  // sorted by start address
  std::vector<std::string> diagnostics;
  uint32_t unknown_count = 0;
  uint64_t instruction_count = 0;
};

class FunctionAnalyzer {
 public:
  FunctionAnalyzer(const ElfImage &image, uint32_t entry);
  AnalysisResult Analyze();

 private:
  const ElfImage &image_;
  uint32_t entry_;
};

}  // namespace recomp

#endif  // DOWNHILL_RECOMP_FUNCTION_ANALYZER_H