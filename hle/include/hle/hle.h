#ifndef DOWNHILL_HLE_HLE_H
#define DOWNHILL_HLE_HLE_H

#include <stdint.h>

#include "runtime/cpu_context.h"
#include "runtime/memory.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct HleSystem HleSystem;

typedef struct HleConfig {
  int enable_audio;
  int enable_movies;
  int enable_memory_card;
  int log_mmio;
} HleConfig;

HleSystem *hle_create(CpuContext *cpu, const HleConfig *config);
void hle_destroy(HleSystem *system);

/* Installs MMIO callbacks into the runtime memory map. */
void hle_attach_memory(HleSystem *system, RcMemory *memory);

/* Advances device time by a number of EE cycles. */
void hle_advance_cycles(HleSystem *system, uint64_t cycles);

/* Subsystem entry points. Each returns 0 until its stage is implemented. */
int hle_dma_init(HleSystem *system);
int hle_vif_init(HleSystem *system);
int hle_gif_init(HleSystem *system);
int hle_gs_init(HleSystem *system);
int hle_cdvd_init(HleSystem *system);
int hle_iop_init(HleSystem *system);
int hle_pad_init(HleSystem *system);
int hle_spu2_init(HleSystem *system);
int hle_ipu_init(HleSystem *system);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* DOWNHILL_HLE_HLE_H */