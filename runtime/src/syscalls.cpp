#include <stdio.h>

#include "runtime/runtime.h"

void rc_syscall(CpuContext *ctx, uint32_t code) {
  if (ctx == nullptr)
    return;

  /* Synthetic fixture syscall. It is not a PS2 syscall and is only used by
   * tools/gen_test_elf.py to prove that the entry point executed. */
  if (code == 0x12345u) {
    ctx->exit_code = static_cast<uint32_t>(ctx->gpr[4].lo);
    ctx->halted = 1;
    return;
  }

  char line[160];
  snprintf(line, sizeof(line),
           "unimplemented syscall code=0x%05X v1=0x%08X a0=0x%08X a1=0x%08X",
           code, static_cast<uint32_t>(ctx->gpr[3].lo),
           static_cast<uint32_t>(ctx->gpr[4].lo),
           static_cast<uint32_t>(ctx->gpr[5].lo));
  rc_log_line(line);
  ctx->exit_code = 0xBAD50000u | (code & 0xFFFFu);
  ctx->halted = 1;
}