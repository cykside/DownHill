#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "runtime/runtime.h"

namespace {

void Usage(const char *argv0) {
  fprintf(stderr,
          "usage: %s [--expect <code>] [--dump <hex-addr>] [--max-steps <n>]\n"
          "  Runs the linked generated image from its entry point.\n",
          argv0);
}

}  // namespace

int main(int argc, char **argv) {
  uint32_t expected = 0;
  bool have_expected = false;
  uint32_t dump_addr = 0;
  bool have_dump = false;

  for (int i = 1; i < argc; ++i) {
    if (strcmp(argv[i], "--expect") == 0 && i + 1 < argc) {
      expected = static_cast<uint32_t>(strtoul(argv[++i], nullptr, 0));
      have_expected = true;
    } else if (strcmp(argv[i], "--dump") == 0 && i + 1 < argc) {
      dump_addr = static_cast<uint32_t>(strtoul(argv[++i], nullptr, 0));
      have_dump = true;
    } else if (strcmp(argv[i], "--help") == 0) {
      Usage(argv[0]);
      return 0;
    } else {
      Usage(argv[0]);
      return 2;
    }
  }

  RcMemory *memory = rc_memory_create();
  if (memory == nullptr) {
    fprintf(stderr, "failed to allocate guest memory\n");
    return 2;
  }

  CpuContext ctx;
  memset(&ctx, 0, sizeof(ctx));
  rc_memory_attach(&ctx, memory);

  if (rc_generated_load_image(memory) != 0) {
    fprintf(stderr, "failed to load generated image segments\n");
    rc_memory_destroy(memory);
    return 2;
  }

  const int exit_code = rc_run(&ctx);

  if (have_dump) {
    const uint32_t value = rc_read32(&ctx, dump_addr);
    printf("dump[0x%08X]=0x%08X\n", dump_addr, value);
  }
  printf("guest exit code: %d (0x%08X)\n", exit_code,
         static_cast<uint32_t>(exit_code));
  printf("guest instructions: %llu\n",
         static_cast<unsigned long long>(ctx.instruction_count));
  printf("guest pc: 0x%08X\n", ctx.pc);

  rc_memory_destroy(memory);
  if (have_expected && static_cast<uint32_t>(exit_code) != expected) {
    fprintf(stderr, "expected exit code %u, got %d\n", expected, exit_code);
    return 1;
  }
  return 0;
}