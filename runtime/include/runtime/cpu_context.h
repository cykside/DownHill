#ifndef DOWNHILL_RUNTIME_CPU_CONTEXT_H
#define DOWNHILL_RUNTIME_CPU_CONTEXT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 128-bit guest register. The R5900 has 128-bit GPRs; integer operations use
 * the low 64 bits and extend according to the instruction semantics. */
typedef struct RcU128 {
  uint64_t lo;
  uint64_t hi;
} RcU128;

typedef struct CpuContext {
  RcU128 gpr[32];
  RcU128 hi;
  RcU128 lo;
  uint32_t pc;
  uint32_t cop0[32];
  uint32_t fpr[32];
  RcU128 cop2[32];
  uint32_t cop2_ctrl[32];
  uint32_t fcr0;
  uint32_t fcr31;
  uint32_t sa;
  uint32_t halted;
  uint32_t exit_code;
  uint64_t instruction_count;
  void *memory; /* RcMemory*, owned by the caller */
  void *user;   /* optional platform state */
} CpuContext;

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* DOWNHILL_RUNTIME_CPU_CONTEXT_H */