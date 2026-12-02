#include "runtime/runtime.h"

#include <stdio.h>

namespace {

void LogAddress(const char *prefix, uint32_t addr) {
  char line[128];
  snprintf(line, sizeof(line), "%s 0x%08X", prefix, addr);
  rc_log_line(line);
}

}  // namespace

int rc_run(CpuContext *ctx) {
  if (ctx == nullptr)
    return 0xBAD2;
  if (rc_generated_image.functions == nullptr ||
      rc_generated_image.function_count == 0) {
    rc_log_line("no generated image linked; nothing to run");
    return 0xBAD1;
  }
  ctx->pc = rc_generated_image.entry;
  rc_dispatch(ctx, ctx->pc);
  return static_cast<int>(ctx->exit_code);
}

void rc_dispatch(CpuContext *ctx, uint32_t addr) {
  if (ctx == nullptr || ctx->halted)
    return;

  const RcGeneratedImage *image = &rc_generated_image;
  uint32_t lo = 0;
  uint32_t hi = image->function_count;
  while (lo < hi) {
    const uint32_t mid = lo + (hi - lo) / 2u;
    if (image->functions[mid].start <= addr) {
      lo = mid + 1u;
    } else {
      hi = mid;
    }
  }
  if (lo > 0) {
    const RcGeneratedFunction *fn = &image->functions[lo - 1u];
    if (addr >= fn->start && addr < fn->end && fn->entry != nullptr) {
      ctx->pc = addr;
      fn->entry(ctx);
      return;
    }
  }
  rc_bad_indirect(ctx, addr);
}

void rc_unknown_instruction(CpuContext *ctx, uint32_t pc, uint32_t raw) {
  (void)raw;  // Never log instruction bytes: they are derived from the game.
  if (ctx == nullptr)
    return;
  LogAddress("unknown instruction at", pc);
  ctx->exit_code = 0xBAD00000u | (pc & 0xFFFFu);
  ctx->halted = 1;
}

void rc_bad_indirect(CpuContext *ctx, uint32_t addr) {
  if (ctx == nullptr || ctx->halted)
    return;
  LogAddress("indirect target outside generated image:", addr);
  rc_interpret(ctx, addr, 4096);
  if (!ctx->halted) {
    LogAddress("interpreter budget exhausted at", ctx->pc);
    ctx->exit_code = 0xBAD30000u | (ctx->pc & 0xFFFFu);
    ctx->halted = 1;
  }
}