#ifndef DOWNHILL_RECOMP_ELF_LOADER_H
#define DOWNHILL_RECOMP_ELF_LOADER_H

#include <stdint.h>

#include <string>
#include <vector>

namespace recomp {

struct ElfSegment {
  uint32_t vaddr = 0;
  uint32_t memsz = 0;
  uint32_t filesz = 0;
  uint32_t offset = 0;
  uint32_t flags = 0;
  std::vector<uint8_t> data;  // exactly filesz bytes
};

struct ElfSection {
  std::string name;
  uint32_t type = 0;
  uint32_t flags = 0;
  uint32_t addr = 0;
  uint32_t offset = 0;
  uint32_t size = 0;
  uint32_t link = 0;
  uint32_t info = 0;
  uint32_t entsize = 0;
};

struct ElfSymbol {
  std::string name;
  uint32_t value = 0;
  uint32_t size = 0;
  uint8_t info = 0;
  uint8_t other = 0;
  uint16_t shndx = 0;
};

struct ElfRelocation {
  uint32_t offset = 0;
  uint32_t type = 0;
  uint32_t symbol_index = 0;
  int32_t addend = 0;
  bool has_addend = false;
};

struct ElfImage {
  uint16_t type = 0;
  uint16_t machine = 0;
  uint32_t entry = 0;
  std::vector<ElfSegment> segments;
  std::vector<ElfSection> sections;
  std::vector<ElfSymbol> symbols;
  std::vector<ElfRelocation> relocations;

  const ElfSegment *FindSegment(uint32_t vaddr) const;
  bool Read8(uint32_t vaddr, uint8_t *out) const;
  bool Read32(uint32_t vaddr, uint32_t *out) const;
  bool ReadBlock(uint32_t vaddr, uint8_t *out, uint32_t size) const;
};

// Loads an ELF32 little-endian MIPS executable. Returns false and fills
// `error` on any malformed or unsupported input.
bool LoadElf(const std::string &path, ElfImage *image, std::string *error);

}  // namespace recomp

#endif  // DOWNHILL_RECOMP_ELF_LOADER_H