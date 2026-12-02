#include "runtime/memory.h"

#include <stdio.h>
#include <string.h>

#include <vector>

struct RcMemoryImpl {
  std::vector<uint8_t> ram;
  std::vector<uint8_t> scratchpad;
  RcMmioReadFn mmio_read = nullptr;
  RcMmioWriteFn mmio_write = nullptr;
  void *mmio_user = nullptr;
};

namespace {

constexpr uint32_t kRamSize = 32u * 1024u * 1024u;
constexpr uint32_t kScratchpadBase = 0x70000000u;
constexpr uint32_t kScratchpadSize = 16u * 1024u;

void (*g_log_sink)(const char *line, void *user) = nullptr;
void *g_log_user = nullptr;
uint32_t g_invalid_log_budget = 64;

uint32_t Normalize(uint32_t addr) {
  return addr & 0x1FFFFFFFu;
}

bool InRange(uint32_t value, uint32_t base, uint32_t size) {
  return value >= base && value - base < size;
}

bool RamRange(uint32_t phys, uint32_t size) {
  return phys < kRamSize && size <= kRamSize - phys;
}

bool ScratchpadRange(uint32_t phys, uint32_t size) {
  return phys >= kScratchpadBase && phys - kScratchpadBase < kScratchpadSize &&
         size <= kScratchpadSize - (phys - kScratchpadBase);
}

bool MmioRange(uint32_t phys) {
  return InRange(phys, 0x10000000u, 0x10000u) ||
         InRange(phys, 0x12000000u, 0x10000u);
}

uint32_t LoadLittleEndian(const uint8_t *p, uint32_t size) {
  uint32_t value = 0;
  for (uint32_t i = 0; i < size; ++i) {
    value |= static_cast<uint32_t>(p[i]) << (i * 8u);
  }
  return value;
}

void StoreLittleEndian(uint8_t *p, uint32_t size, uint32_t value) {
  for (uint32_t i = 0; i < size; ++i) {
    p[i] = static_cast<uint8_t>(value >> (i * 8u));
  }
}

uint32_t ReadMmio(RcMemory *memory, uint32_t phys, uint32_t size) {
  if (memory->mmio_read != nullptr) {
    return memory->mmio_read(memory->mmio_user, phys, size);
  }
  return 0;
}

void WriteMmio(RcMemory *memory, uint32_t phys, uint32_t size, uint32_t value) {
  if (memory->mmio_write != nullptr) {
    memory->mmio_write(memory->mmio_user, phys, size, value);
  }
}

uint32_t ReadPhys(RcMemory *memory, uint32_t phys, uint32_t size) {
  if (RamRange(phys, size)) {
    return LoadLittleEndian(memory->ram.data() + phys, size);
  }
  if (ScratchpadRange(phys, size)) {
    return LoadLittleEndian(
        memory->scratchpad.data() + (phys - kScratchpadBase), size);
  }
  if (MmioRange(phys)) {
    return ReadMmio(memory, phys, size);
  }
  if (g_invalid_log_budget > 0) {
    --g_invalid_log_budget;
    char line[96];
    snprintf(line, sizeof(line), "invalid read%u at physical 0x%08X", size * 8u,
             phys);
    rc_log_line(line);
  }
  return 0;
}

void WritePhys(RcMemory *memory, uint32_t phys, uint32_t size, uint32_t value) {
  if (RamRange(phys, size)) {
    StoreLittleEndian(memory->ram.data() + phys, size, value);
    return;
  }
  if (ScratchpadRange(phys, size)) {
    StoreLittleEndian(memory->scratchpad.data() + (phys - kScratchpadBase),
                      size, value);
    return;
  }
  if (MmioRange(phys)) {
    WriteMmio(memory, phys, size, value);
    return;
  }
  if (g_invalid_log_budget > 0) {
    --g_invalid_log_budget;
    char line[96];
    snprintf(line, sizeof(line),
             "invalid write%u at physical 0x%08X (value suppressed)", size * 8u,
             phys);
    rc_log_line(line);
  }
}

RcMemoryImpl *MemoryOf(CpuContext *ctx) {
  return ctx != nullptr ? static_cast<RcMemoryImpl *>(ctx->memory) : nullptr;
}

}  // namespace

void rc_log_set_sink(void (*sink)(const char *line, void *user), void *user) {
  g_log_sink = sink;
  g_log_user = user;
}

void rc_log_line(const char *line) {
  if (line == nullptr)
    return;
  if (g_log_sink != nullptr) {
    g_log_sink(line, g_log_user);
    return;
  }
  fprintf(stderr, "[downhill] %s\n", line);
}

RcMemory *rc_memory_create(void) {
  RcMemoryImpl *memory = new RcMemoryImpl();
  memory->ram.assign(kRamSize, 0);
  memory->scratchpad.assign(kScratchpadSize, 0);
  return memory;
}

void rc_memory_destroy(RcMemory *memory) {
  delete memory;
}

void rc_memory_attach(CpuContext *ctx, RcMemory *memory) {
  if (ctx != nullptr)
    ctx->memory = memory;
}

void rc_memory_set_mmio_callbacks(RcMemory *memory, RcMmioReadFn read_fn,
                                  RcMmioWriteFn write_fn, void *user) {
  if (memory == nullptr)
    return;
  memory->mmio_read = read_fn;
  memory->mmio_write = write_fn;
  memory->mmio_user = user;
}

int rc_memory_load(RcMemory *memory, uint32_t guest_addr, const uint8_t *data,
                   uint32_t size) {
  if (memory == nullptr || (data == nullptr && size != 0))
    return -1;
  const uint32_t phys = Normalize(guest_addr);
  if (!RamRange(phys, size))
    return -1;
  if (size != 0) {
    memcpy(memory->ram.data() + phys, data, size);
  }
  return 0;
}

int rc_memory_read_block(RcMemory *memory, uint32_t guest_addr, uint8_t *out,
                         uint32_t size) {
  if (memory == nullptr || out == nullptr)
    return 0;
  const uint32_t phys = Normalize(guest_addr);
  if (!RamRange(phys, size))
    return 0;
  if (size != 0)
    memcpy(out, memory->ram.data() + phys, size);
  return 1;
}

uint8_t rc_read8(CpuContext *ctx, uint32_t addr) {
  RcMemoryImpl *memory = MemoryOf(ctx);
  if (memory == nullptr)
    return 0;
  return static_cast<uint8_t>(ReadPhys(memory, Normalize(addr), 1));
}

uint16_t rc_read16(CpuContext *ctx, uint32_t addr) {
  RcMemoryImpl *memory = MemoryOf(ctx);
  if (memory == nullptr)
    return 0;
  const uint32_t phys = Normalize(addr);
  if ((phys & 1u) == 0) {
    return static_cast<uint16_t>(ReadPhys(memory, phys, 2));
  }
  uint16_t value = 0;
  for (uint32_t i = 0; i < 2; ++i) {
    value |= static_cast<uint16_t>(ReadPhys(memory, phys + i, 1)) << (i * 8u);
  }
  return value;
}

uint32_t rc_read32(CpuContext *ctx, uint32_t addr) {
  RcMemoryImpl *memory = MemoryOf(ctx);
  if (memory == nullptr)
    return 0;
  const uint32_t phys = Normalize(addr);
  if ((phys & 3u) == 0) {
    return ReadPhys(memory, phys, 4);
  }
  uint32_t value = 0;
  for (uint32_t i = 0; i < 4; ++i) {
    value |= ReadPhys(memory, phys + i, 1) << (i * 8u);
  }
  return value;
}

uint64_t rc_read64(CpuContext *ctx, uint32_t addr) {
  RcMemoryImpl *memory = MemoryOf(ctx);
  if (memory == nullptr)
    return 0;
  const uint32_t phys = Normalize(addr);
  if ((phys & 7u) == 0) {
    const uint32_t lo = ReadPhys(memory, phys, 4);
    const uint32_t hi = ReadPhys(memory, phys + 4, 4);
    return static_cast<uint64_t>(lo) | (static_cast<uint64_t>(hi) << 32);
  }
  uint64_t value = 0;
  for (uint32_t i = 0; i < 8; ++i) {
    value |= static_cast<uint64_t>(ReadPhys(memory, phys + i, 1)) << (i * 8u);
  }
  return value;
}

RcU128 rc_read128(CpuContext *ctx, uint32_t addr) {
  RcU128 value;
  value.lo = rc_read64(ctx, addr);
  value.hi = rc_read64(ctx, addr + 8u);
  return value;
}

void rc_write8(CpuContext *ctx, uint32_t addr, uint8_t value) {
  RcMemoryImpl *memory = MemoryOf(ctx);
  if (memory == nullptr)
    return;
  WritePhys(memory, Normalize(addr), 1, value);
}

void rc_write16(CpuContext *ctx, uint32_t addr, uint16_t value) {
  RcMemoryImpl *memory = MemoryOf(ctx);
  if (memory == nullptr)
    return;
  const uint32_t phys = Normalize(addr);
  if ((phys & 1u) == 0) {
    WritePhys(memory, phys, 2, value);
    return;
  }
  for (uint32_t i = 0; i < 2; ++i) {
    WritePhys(memory, phys + i, 1, static_cast<uint8_t>(value >> (i * 8u)));
  }
}

void rc_write32(CpuContext *ctx, uint32_t addr, uint32_t value) {
  RcMemoryImpl *memory = MemoryOf(ctx);
  if (memory == nullptr)
    return;
  const uint32_t phys = Normalize(addr);
  if ((phys & 3u) == 0) {
    WritePhys(memory, phys, 4, value);
    return;
  }
  for (uint32_t i = 0; i < 4; ++i) {
    WritePhys(memory, phys + i, 1, value >> (i * 8u));
  }
}

void rc_write64(CpuContext *ctx, uint32_t addr, uint64_t value) {
  RcMemoryImpl *memory = MemoryOf(ctx);
  if (memory == nullptr)
    return;
  const uint32_t phys = Normalize(addr);
  if ((phys & 7u) == 0) {
    WritePhys(memory, phys, 4, static_cast<uint32_t>(value));
    WritePhys(memory, phys + 4, 4, static_cast<uint32_t>(value >> 32));
    return;
  }
  for (uint32_t i = 0; i < 8; ++i) {
    WritePhys(memory, phys + i, 1, static_cast<uint8_t>(value >> (i * 8u)));
  }
}

void rc_write128(CpuContext *ctx, uint32_t addr, RcU128 value) {
  rc_write64(ctx, addr, value.lo);
  rc_write64(ctx, addr + 8u, value.hi);
}

void rc_gpr_set32(CpuContext *ctx, uint32_t reg, uint32_t value) {
  if (ctx == nullptr || reg == 0 || reg >= 32)
    return;
  ctx->gpr[reg].lo =
      static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(value)));
  ctx->gpr[reg].hi = (value & 0x80000000u) ? ~0ull : 0ull;
}

void rc_gpr_set64(CpuContext *ctx, uint32_t reg, uint64_t value) {
  if (ctx == nullptr || reg == 0 || reg >= 32)
    return;
  ctx->gpr[reg].lo = value;
  ctx->gpr[reg].hi = (value & (1ull << 63)) ? ~0ull : 0ull;
}
namespace {

uint32_t LoadAligned32(CpuContext *ctx, uint32_t aligned) {
  return rc_read32(ctx, aligned);
}

uint64_t LoadAligned64(CpuContext *ctx, uint32_t aligned) {
  return rc_read64(ctx, aligned);
}

uint32_t LowMask32(uint32_t bytes) {
  return bytes >= 4 ? 0u : (0xFFFFFFFFu >> ((4u - bytes) * 8u));
}

uint64_t LowMask64(uint32_t bytes) {
  return bytes >= 8 ? ~0ull : (~0ull >> ((8u - bytes) * 8u));
}

}  // namespace

uint32_t rc_load_lwl(CpuContext *ctx, uint32_t addr, uint32_t value) {
  const uint32_t aligned = addr & ~3u;
  const uint32_t offset = addr & 3u;
  const uint32_t bytes = offset + 1u;
  const uint32_t word = LoadAligned32(ctx, aligned);
  const uint32_t shift = (3u - offset) * 8u;
  return (value & LowMask32(4u - bytes)) | (word << shift);
}

uint32_t rc_load_lwr(CpuContext *ctx, uint32_t addr, uint32_t value) {
  const uint32_t aligned = addr & ~3u;
  const uint32_t offset = addr & 3u;
  const uint32_t bytes = 4u - offset;
  const uint32_t word = LoadAligned32(ctx, aligned);
  if (bytes == 4)
    return word;
  const uint32_t mask = 0xFFFFFFFFu << (bytes * 8u);
  return (value & mask) | (word >> (offset * 8u));
}

uint64_t rc_load_ldl(CpuContext *ctx, uint32_t addr, uint64_t value) {
  const uint32_t aligned = addr & ~7u;
  const uint32_t offset = addr & 7u;
  const uint32_t bytes = offset + 1u;
  const uint64_t word = LoadAligned64(ctx, aligned);
  const uint32_t shift = (7u - offset) * 8u;
  return (value & LowMask64(8u - bytes)) | (word << shift);
}

uint64_t rc_load_ldr(CpuContext *ctx, uint32_t addr, uint64_t value) {
  const uint32_t aligned = addr & ~7u;
  const uint32_t offset = addr & 7u;
  const uint32_t bytes = 8u - offset;
  const uint64_t word = LoadAligned64(ctx, aligned);
  if (bytes == 8)
    return word;
  const uint64_t mask = ~0ull << (bytes * 8u);
  return (value & mask) | (word >> (offset * 8u));
}

void rc_store_swl(CpuContext *ctx, uint32_t addr, uint32_t value) {
  const uint32_t aligned = addr & ~3u;
  const uint32_t offset = addr & 3u;
  const uint32_t bytes = offset + 1u;
  const uint32_t shift = (3u - offset) * 8u;
  const uint32_t data = value >> shift;
  for (uint32_t i = 0; i < bytes; ++i) {
    rc_write8(ctx, aligned + i, static_cast<uint8_t>(data >> (i * 8u)));
  }
}

void rc_store_swr(CpuContext *ctx, uint32_t addr, uint32_t value) {
  const uint32_t offset = addr & 3u;
  const uint32_t bytes = 4u - offset;
  for (uint32_t i = 0; i < bytes; ++i) {
    rc_write8(ctx, addr + i, static_cast<uint8_t>(value >> (i * 8u)));
  }
}

void rc_store_sdl(CpuContext *ctx, uint32_t addr, uint64_t value) {
  const uint32_t aligned = addr & ~7u;
  const uint32_t offset = addr & 7u;
  const uint32_t bytes = offset + 1u;
  const uint32_t shift = (7u - offset) * 8u;
  const uint64_t data = value >> shift;
  for (uint32_t i = 0; i < bytes; ++i) {
    rc_write8(ctx, aligned + i, static_cast<uint8_t>(data >> (i * 8u)));
  }
}

void rc_store_sdr(CpuContext *ctx, uint32_t addr, uint64_t value) {
  const uint32_t offset = addr & 7u;
  const uint32_t bytes = 8u - offset;
  for (uint32_t i = 0; i < bytes; ++i) {
    rc_write8(ctx, addr + i, static_cast<uint8_t>(value >> (i * 8u)));
  }
}
