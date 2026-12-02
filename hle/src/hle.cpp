#include "hle/hle.h"

#include <stdio.h>
#include <string.h>

struct HleSystem {
  CpuContext *cpu;
  HleConfig config;
  RcMemory *memory;
  uint64_t cycles;
};

namespace {

uint32_t HleMmioRead(void *user, uint32_t phys_addr, uint32_t size) {
  HleSystem *system = static_cast<HleSystem *>(user);
  if (system != nullptr && system->config.log_mmio) {
    char line[96];
    snprintf(line, sizeof(line), "mmio read%u 0x%08X", size * 8u, phys_addr);
    rc_log_line(line);
  }
  return 0;
}

void HleMmioWrite(void *user, uint32_t phys_addr, uint32_t size,
                  uint32_t value) {
  (void)value;
  HleSystem *system = static_cast<HleSystem *>(user);
  if (system != nullptr && system->config.log_mmio) {
    char line[96];
    snprintf(line, sizeof(line), "mmio write%u 0x%08X (value suppressed)",
             size * 8u, phys_addr);
    rc_log_line(line);
  }
}

}  // namespace

HleSystem *hle_create(CpuContext *cpu, const HleConfig *config) {
  HleSystem *system = new HleSystem();
  memset(system, 0, sizeof(*system));
  system->cpu = cpu;
  if (config != nullptr)
    system->config = *config;
  return system;
}

void hle_destroy(HleSystem *system) {
  delete system;
}

void hle_attach_memory(HleSystem *system, RcMemory *memory) {
  if (system == nullptr)
    return;
  system->memory = memory;
  rc_memory_set_mmio_callbacks(memory, HleMmioRead, HleMmioWrite, system);
}

void hle_advance_cycles(HleSystem *system, uint64_t cycles) {
  if (system == nullptr)
    return;
  system->cycles += cycles;
}

int hle_dma_init(HleSystem *) {
  return 0;
}
int hle_vif_init(HleSystem *) {
  return 0;
}
int hle_gif_init(HleSystem *) {
  return 0;
}
int hle_gs_init(HleSystem *) {
  return 0;
}
int hle_cdvd_init(HleSystem *) {
  return 0;
}
int hle_iop_init(HleSystem *) {
  return 0;
}
int hle_pad_init(HleSystem *) {
  return 0;
}
int hle_spu2_init(HleSystem *) {
  return 0;
}
int hle_ipu_init(HleSystem *) {
  return 0;
}