#ifndef DOWNHILL_RUNTIME_RUNTIME_H
#define DOWNHILL_RUNTIME_RUNTIME_H

#include <stdint.h>
#include <string.h>

#include "runtime/cpu_context.h"
#include "runtime/memory.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct RcGeneratedFunction {
  uint32_t start;
  uint32_t end;
  void (*entry)(CpuContext *ctx);
} RcGeneratedFunction;

typedef struct RcGeneratedImage {
  uint32_t entry;
  const RcGeneratedFunction *functions;
  uint32_t function_count;
} RcGeneratedImage;

/* Defined by recompiler output, or by the empty stub image. */
extern const RcGeneratedImage rc_generated_image;
int rc_generated_load_image(RcMemory *memory);

/* Runs from rc_generated_image.entry until the guest halts. Returns the guest
 * exit code. */
int rc_run(CpuContext *ctx);

/* Direct dispatch to a guest address. Unknown addresses fall back to the
 * small interpreter. */
void rc_dispatch(CpuContext *ctx, uint32_t addr);

/* Called by generated code. */
void rc_syscall(CpuContext *ctx, uint32_t code);
void rc_unknown_instruction(CpuContext *ctx, uint32_t pc, uint32_t raw);
void rc_bad_indirect(CpuContext *ctx, uint32_t addr);

/* Fallback interpreter: executes at most max_instructions starting at addr. */
void rc_interpret(CpuContext *ctx, uint32_t addr, uint32_t max_instructions);

/* Bit conversions and checked float-to-int conversions used by generated
 * code. They are static inline so the generated C file stays self-contained
 * apart from the runtime library. */
static inline float rc_float_from_bits(uint32_t bits) {
  float value;
  memcpy(&value, &bits, sizeof(value));
  return value;
}

static inline uint32_t rc_float_to_bits(float value) {
  uint32_t bits;
  memcpy(&bits, &value, sizeof(bits));
  return bits;
}

static inline int32_t rc_float_to_int32(float value) {
  if (value != value)
    return 0; /* NaN */
  if (value >= 2147483648.0f)
    return INT32_MAX;
  if (value <= -2147483648.0f)
    return INT32_MIN;
  return (int32_t)value;
}

static inline int32_t rc_double_to_int32(double value) {
  if (value != value)
    return 0;
  if (value >= 2147483648.0)
    return INT32_MAX;
  if (value <= -2147483648.0)
    return INT32_MIN;
  return (int32_t)value;
}

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* DOWNHILL_RUNTIME_RUNTIME_H */