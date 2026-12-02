#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "recomp/c_emitter.h"
#include "recomp/elf_loader.h"
#include "recomp/function_analyzer.h"
#include "recomp/mips_decoder.h"

namespace {

int g_failures = 0;
int g_checks = 0;

#define CHECK(condition)                                                   \
  do {                                                                     \
    ++g_checks;                                                            \
    if (!(condition)) {                                                    \
      ++g_failures;                                                        \
      fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
    }                                                                      \
  } while (0)

void TestDecoder() {
  recomp::Instruction ins;

  CHECK(recomp::Decode(0x00100000, 0x00000000, &ins));
  CHECK(ins.op == recomp::Op::kNop);
  CHECK(!ins.has_delay_slot);

  // addiu $t0, $zero, 42
  CHECK(recomp::Decode(0x00100000, 0x2408002A, &ins));
  CHECK(ins.op == recomp::Op::kAddiu);
  CHECK(ins.rt == 8);
  CHECK(ins.simm == 42);

  // jal 0x00100040 from 0x00100000
  CHECK(recomp::Decode(0x00100000, 0x0C040010, &ins));
  CHECK(ins.op == recomp::Op::kJal);
  CHECK(ins.target == 0x00100040);
  CHECK(ins.has_delay_slot);

  // beq $t0, $t1, +4 (target 0x00100010)
  CHECK(recomp::Decode(0x00100008, 0x11090002, &ins));
  CHECK(ins.op == recomp::Op::kBeq);
  CHECK(ins.has_delay_slot);
}

void TestDecoderMore() {
  recomp::Instruction ins;

  // sq $t0, 0x10($sp): opcode 0x1E
  CHECK(recomp::Decode(0x00100000, 0x7BA80010, &ins));
  CHECK(ins.op == recomp::Op::kSq);

  // lw $t0, 0x10($sp)
  CHECK(recomp::Decode(0x00100000, 0x8FA80010, &ins));
  CHECK(ins.op == recomp::Op::kLw);

  // jr $ra
  CHECK(recomp::Decode(0x00100000, 0x03E00008, &ins));
  CHECK(ins.op == recomp::Op::kJr);
  CHECK(ins.rs == 31);
  CHECK(ins.has_delay_slot);

  // syscall 0x12345
  const uint32_t syscall = 0x0000000Cu | (0x12345u << 6);
  CHECK(recomp::Decode(0x00100000, syscall, &ins));
  CHECK(ins.op == recomp::Op::kSyscall);

  // madd $t0, $t1: opcode 0x1C, funct 0
  const uint32_t madd = (0x1Cu << 26) | (8u << 21) | (9u << 16);
  CHECK(recomp::Decode(0x00100000, madd, &ins));
  CHECK(ins.op == recomp::Op::kMadd);

  // add.s $f0, $f1, $f2: opcode 0x11, fmt S, ft=2, fs=1, fd=0, funct 0
  const uint32_t adds = (0x11u << 26) | (0x10u << 21) | (2u << 16) |
                        (1u << 11) | (0u << 6) | 0x00u;
  CHECK(recomp::Decode(0x00100000, adds, &ins));
  CHECK(ins.op == recomp::Op::kFAdd);
  CHECK(ins.fmt == 0);

  // c.lt.s $f1, $f2
  const uint32_t clt =
      (0x11u << 26) | (0x10u << 21) | (2u << 16) | (1u << 11) | 0x3Cu;
  CHECK(recomp::Decode(0x00100000, clt, &ins));
  CHECK(ins.op == recomp::Op::kFClt);

  // bc1t +4
  const uint32_t bc1t = (0x11u << 26) | (0x08u << 21) | (1u << 16) | 2u;
  CHECK(recomp::Decode(0x00100000, bc1t, &ins));
  CHECK(ins.op == recomp::Op::kBc1t);
  CHECK(ins.has_delay_slot);

  // An unassigned opcode must be rejected, not guessed.
  CHECK(!recomp::Decode(0x00100000, 0xEC000000, &ins));
  CHECK(ins.op == recomp::Op::kUnknown);
}

void TestElfAndAnalysis(const char *fixture_path) {
  recomp::ElfImage image;
  std::string error;
  CHECK(recomp::LoadElf(fixture_path, &image, &error));
  if (!error.empty())
    fprintf(stderr, "loader: %s\n", error.c_str());
  CHECK(image.entry == 0x00100000);
  CHECK(image.segments.size() == 1);
  CHECK(image.sections.size() >= 3);

  uint32_t word = 0;
  CHECK(image.Read32(0x00100000, &word));
  CHECK(word == 0x2408002A);

  recomp::FunctionAnalyzer analyzer(image, image.entry);
  recomp::AnalysisResult analysis = analyzer.Analyze();
  CHECK(analysis.ok);
  CHECK(analysis.functions.size() == 2);
  CHECK(analysis.unknown_count == 0);
  CHECK(analysis.instruction_count >= 10);

  bool saw_entry = false;
  bool saw_callee = false;
  for (const recomp::Function &function : analysis.functions) {
    if (function.start == 0x00100000)
      saw_entry = true;
    if (function.start == 0x00100040)
      saw_callee = true;
  }
  CHECK(saw_entry);
  CHECK(saw_callee);
}

}  // namespace

int main(int argc, char **argv) {
  TestDecoder();
  TestDecoderMore();
  if (argc > 1) {
    TestElfAndAnalysis(argv[1]);
  } else {
    fprintf(stderr, "no fixture path passed; skipping ELF tests\n");
  }
  if (g_failures != 0) {
    fprintf(stderr, "%d/%d checks failed\n", g_failures, g_checks);
    return 1;
  }
  printf("all %d checks passed\n", g_checks);
  return 0;
}