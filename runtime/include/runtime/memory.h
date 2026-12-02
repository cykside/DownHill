#ifndef DOWNHILL_RUNTIME_MEMORY_H
#define DOWNHILL_RUNTIME_MEMORY_H

#include <stddef.h>
#include <stdint.h>

#include "runtime/cpu_context.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct RcMemoryImpl RcMemory;

typedef uint32_t (*RcMmioReadFn)(void *user, uint32_t phys_addr, uint32_t size);
typedef void (*RcMmioWriteFn)(void *user, uint32_t phys_addr, uint32_t size,
                              uint32_t value);

RcMemory *rc_memory_create(void);
void rc_memory_destroy(RcMemory *memory);
void rc_memory_attach(CpuContext *ctx, RcMemory *memory);

void rc_memory_set_mmio_callbacks(RcMemory *memory, RcMmioReadFn read_fn,
                                  RcMmioWriteFn write_fn, void *user);

/* Copies a loaded ELF segment into guest RAM. Returns 0 on success. */
int rc_memory_load(RcMemory *memory, uint32_t guest_addr, const uint8_t *data,
                   uint32_t size);

/* Bulk read used by the fallback interpreter. Returns 1 on success. */
int rc_memory_read_block(RcMemory *memory, uint32_t guest_addr, uint8_t *out,
                         uint32_t size);

uint8_t rc_read8(CpuContext *ctx, uint32_t addr);
uint16_t rc_read16(CpuContext *ctx, uint32_t addr);
uint32_t rc_read32(CpuContext *ctx, uint32_t addr);
uint64_t rc_read64(CpuContext *ctx, uint32_t addr);
RcU128 rc_read128(CpuContext *ctx, uint32_t addr);

uint32_t rc_load_lwl(CpuContext *ctx, uint32_t addr, uint32_t value);
uint32_t rc_load_lwr(CpuContext *ctx, uint32_t addr, uint32_t value);
uint64_t rc_load_ldl(CpuContext *ctx, uint32_t addr, uint64_t value);
uint64_t rc_load_ldr(CpuContext *ctx, uint32_t addr, uint64_t value);
void rc_store_swl(CpuContext *ctx, uint32_t addr, uint32_t value);
void rc_store_swr(CpuContext *ctx, uint32_t addr, uint32_t value);
void rc_store_sdl(CpuContext *ctx, uint32_t addr, uint64_t value);
void rc_store_sdr(CpuContext *ctx, uint32_t addr, uint64_t value);

void rc_write8(CpuContext *ctx, uint32_t addr, uint8_t value);
void rc_write16(CpuContext *ctx, uint32_t addr, uint16_t value);
void rc_write32(CpuContext *ctx, uint32_t addr, uint32_t value);
void rc_write64(CpuContext *ctx, uint32_t addr, uint64_t value);
void rc_write128(CpuContext *ctx, uint32_t addr, RcU128 value);

/* Register write helpers. Writes to $zero are discarded. */
void rc_gpr_set32(CpuContext *ctx, uint32_t reg, uint32_t value);
void rc_gpr_set64(CpuContext *ctx, uint32_t reg, uint64_t value);

/* Logging is intentionally line-oriented and never dumps instruction or data
 * bytes. Platforms may override the sink. */
void rc_log_set_sink(void (*sink)(const char *line, void *user), void *user);
void rc_log_line(const char *line);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* DOWNHILL_RUNTIME_MEMORY_H */