#include "recomp/function_analyzer.h"

#include <stdio.h>

#include <algorithm>
#include <deque>
#include <map>

namespace recomp {
namespace {

bool ReadGuest32(const ElfImage &image, uint32_t addr, uint32_t *out) {
  if (image.Read32(addr, out))
    return true;
  const uint32_t phys = addr & 0x1FFFFFFFu;
  if (phys != addr)
    return image.Read32(phys, out);
  return false;
}

std::string HexAddress(uint32_t addr) {
  char buffer[16];
  snprintf(buffer, sizeof(buffer), "0x%08X", addr);
  return std::string(buffer);
}

}  // namespace

FunctionAnalyzer::FunctionAnalyzer(const ElfImage &image, uint32_t entry)
    : image_(image), entry_(entry) {}

AnalysisResult FunctionAnalyzer::Analyze() {
  AnalysisResult result;
  std::map<uint32_t, Function> functions;
  std::deque<uint32_t> pending_entries;
  pending_entries.push_back(entry_);

  // If a development ELF carries symbols, use function symbols as additional
  // entry points. Retail images normally have no symbol table.
  for (const ElfSymbol &symbol : image_.symbols) {
    if ((symbol.info & 0x0Fu) == 2 && symbol.value != 0) {
      pending_entries.push_back(symbol.value);
    }
  }

  while (!pending_entries.empty()) {
    const uint32_t start = pending_entries.front();
    pending_entries.pop_front();
    if (functions.find(start) != functions.end())
      continue;

    Function function;
    function.start = start;
    std::map<uint32_t, Instruction> instructions;
    std::set<uint32_t> block_starts;
    std::deque<uint32_t> blocks;
    blocks.push_back(start);

    while (!blocks.empty()) {
      const uint32_t block_pc = blocks.front();
      blocks.pop_front();
      if (block_starts.find(block_pc) != block_starts.end())
        continue;
      block_starts.insert(block_pc);

      uint32_t cursor = block_pc;
      while (true) {
        if (instructions.find(cursor) != instructions.end())
          break;

        uint32_t raw = 0;
        if (!ReadGuest32(image_, cursor, &raw)) {
          result.diagnostics.push_back("unreadable instruction at " +
                                       HexAddress(cursor));
          break;
        }
        Instruction ins;
        const bool valid = Decode(cursor, raw, &ins);
        instructions[cursor] = ins;
        ++result.instruction_count;

        if (!valid) {
          ++result.unknown_count;
          result.diagnostics.push_back("unsupported instruction at " +
                                       HexAddress(cursor) + " (opcode " +
                                       HexAddress(ins.opcode) + ")");
          break;
        }

        if (ins.has_delay_slot) {
          uint32_t delay_raw = 0;
          Instruction delay;
          if (!ReadGuest32(image_, cursor + 4, &delay_raw) ||
              !Decode(cursor + 4, delay_raw, &delay)) {
            ++result.unknown_count;
            result.diagnostics.push_back("unreadable delay slot at " +
                                         HexAddress(cursor + 4));
            break;
          }
          instructions[cursor + 4] = delay;
          ++result.instruction_count;
        }

        if (IsBranchOp(ins.op)) {
          const uint32_t target =
              cursor + 4u + (static_cast<uint32_t>(ins.simm) << 2);
          blocks.push_back(target);
          blocks.push_back(cursor + 8u);
          break;
        }
        if (ins.op == Op::kJ) {
          pending_entries.push_back(ins.target);
          break;
        }
        if (ins.op == Op::kJal) {
          pending_entries.push_back(ins.target);
          blocks.push_back(cursor + 8u);
          break;
        }
        if (ins.op == Op::kJr) {
          break;
        }
        if (ins.op == Op::kJalr) {
          if (ins.rd == 31)
            blocks.push_back(cursor + 8u);
          break;
        }
        if (ins.op == Op::kSyscall) {
          blocks.push_back(cursor + 4u);
          break;
        }
        if (ins.op == Op::kBreak || ins.op == Op::kEret) {
          break;
        }

        cursor += 4u;
      }
    }

    function.end = function.start;
    for (uint32_t block_start : block_starts) {
      if (instructions.find(block_start) != instructions.end()) {
        function.entry_labels.insert(block_start);
      }
    }
    for (const auto &entry : instructions) {
      function.instructions.push_back(entry.second);
      function.labels.insert(entry.first);
      function.end = std::max(function.end, entry.first + 4u);
    }
    functions[start] = std::move(function);
  }

  for (auto &entry : functions) {
    result.functions.push_back(std::move(entry.second));
  }
  std::sort(
      result.functions.begin(), result.functions.end(),
      [](const Function &a, const Function &b) { return a.start < b.start; });
  result.ok = !result.functions.empty();
  return result;
}

}  // namespace recomp