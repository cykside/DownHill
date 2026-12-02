#include "recomp/elf_loader.h"

#include <stdio.h>
#include <string.h>

#include <fstream>
#include <iterator>

namespace recomp {
namespace {

uint16_t ReadLE16(const uint8_t *p) {
  return static_cast<uint16_t>(p[0]) |
         static_cast<uint16_t>(static_cast<uint16_t>(p[1]) << 8);
}

uint32_t ReadLE32(const uint8_t *p) {
  return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
         (static_cast<uint32_t>(p[2]) << 16) |
         (static_cast<uint32_t>(p[3]) << 24);
}

bool RangeInFile(size_t offset, size_t size, size_t file_size) {
  return offset <= file_size && size <= file_size - offset;
}

bool ReadString(const std::vector<uint8_t> &bytes, uint32_t offset,
                std::string *out) {
  if (offset >= bytes.size())
    return false;
  size_t end = offset;
  while (end < bytes.size() && bytes[end] != 0)
    ++end;
  if (end == bytes.size())
    return false;
  out->assign(reinterpret_cast<const char *>(bytes.data() + offset),
              end - offset);
  return true;
}

}  // namespace

const ElfSegment *ElfImage::FindSegment(uint32_t vaddr) const {
  for (const ElfSegment &segment : segments) {
    if (vaddr >= segment.vaddr && vaddr - segment.vaddr < segment.memsz) {
      return &segment;
    }
  }
  return nullptr;
}

bool ElfImage::Read8(uint32_t vaddr, uint8_t *out) const {
  const ElfSegment *segment = FindSegment(vaddr);
  if (segment == nullptr)
    return false;
  const uint32_t offset = vaddr - segment->vaddr;
  if (offset < segment->filesz) {
    if (out != nullptr)
      *out = segment->data[offset];
  } else {
    if (out != nullptr)
      *out = 0;  // .bss
  }
  return true;
}

bool ElfImage::Read32(uint32_t vaddr, uint32_t *out) const {
  const ElfSegment *segment = FindSegment(vaddr);
  if (segment == nullptr)
    return false;
  const uint32_t offset = vaddr - segment->vaddr;
  if (offset > segment->memsz || segment->memsz - offset < 4)
    return false;
  uint8_t bytes[4];
  for (uint32_t i = 0; i < 4; ++i) {
    if (offset + i < segment->filesz) {
      bytes[i] = segment->data[offset + i];
    } else {
      bytes[i] = 0;
    }
  }
  if (out != nullptr)
    *out = ReadLE32(bytes);
  return true;
}

bool ElfImage::ReadBlock(uint32_t vaddr, uint8_t *out, uint32_t size) const {
  const ElfSegment *segment = FindSegment(vaddr);
  if (segment == nullptr)
    return false;
  const uint32_t offset = vaddr - segment->vaddr;
  if (offset > segment->memsz || segment->memsz - offset < size)
    return false;
  for (uint32_t i = 0; i < size; ++i) {
    out[i] = (offset + i < segment->filesz) ? segment->data[offset + i] : 0;
  }
  return true;
}

bool LoadElf(const std::string &path, ElfImage *image, std::string *error) {
  if (image == nullptr || error == nullptr)
    return false;
  std::ifstream stream(path, std::ios::binary);
  if (!stream) {
    *error = "cannot open input file";
    return false;
  }
  std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(stream)),
                             std::istreambuf_iterator<char>());
  if (bytes.size() < 52) {
    *error = "file is too small to be an ELF32 image";
    return false;
  }
  if (bytes[0] != 0x7F || bytes[1] != 'E' || bytes[2] != 'L' ||
      bytes[3] != 'F') {
    *error = "bad ELF magic";
    return false;
  }
  if (bytes[4] != 1) {
    *error = "only ELF32 is supported";
    return false;
  }
  if (bytes[5] != 1) {
    *error = "only little-endian ELF is supported";
    return false;
  }
  if (bytes[6] != 1) {
    *error = "unsupported ELF identification version";
    return false;
  }

  const uint8_t *eh = bytes.data();
  const uint16_t type = ReadLE16(eh + 16);
  const uint16_t machine = ReadLE16(eh + 18);
  const uint32_t version = ReadLE32(eh + 20);
  if (version != 1) {
    *error = "unsupported ELF header version";
    return false;
  }
  if (machine != 8) {  // EM_MIPS
    *error = "ELF machine is not EM_MIPS";
    return false;
  }
  if (type != 2) {  // ET_EXEC
    *error = "only ET_EXEC images are supported";
    return false;
  }

  const uint32_t entry = ReadLE32(eh + 24);
  const uint32_t phoff = ReadLE32(eh + 28);
  const uint32_t shoff = ReadLE32(eh + 32);
  const uint16_t ehsize = ReadLE16(eh + 40);
  const uint16_t phentsize = ReadLE16(eh + 42);
  const uint16_t phnum = ReadLE16(eh + 44);
  const uint16_t shentsize = ReadLE16(eh + 46);
  const uint16_t shnum = ReadLE16(eh + 48);
  const uint16_t shstrndx = ReadLE16(eh + 50);

  if (ehsize < 52) {
    *error = "ELF header size is invalid";
    return false;
  }
  if (phnum != 0 && (phentsize < 32 ||
                     !RangeInFile(phoff, static_cast<size_t>(phentsize) * phnum,
                                  bytes.size()))) {
    *error = "program header table is out of bounds";
    return false;
  }
  if (shnum != 0 && (shentsize < 40 ||
                     !RangeInFile(shoff, static_cast<size_t>(shentsize) * shnum,
                                  bytes.size()))) {
    *error = "section header table is out of bounds";
    return false;
  }

  image->type = type;
  image->machine = machine;
  image->entry = entry;

  for (uint16_t i = 0; i < phnum; ++i) {
    const uint8_t *ph =
        bytes.data() + phoff + static_cast<size_t>(i) * phentsize;
    const uint32_t p_type = ReadLE32(ph + 0);
    if (p_type != 1)
      continue;  // PT_LOAD
    ElfSegment segment;
    segment.offset = ReadLE32(ph + 4);
    segment.vaddr = ReadLE32(ph + 8);
    segment.filesz = ReadLE32(ph + 16);
    segment.memsz = ReadLE32(ph + 20);
    segment.flags = ReadLE32(ph + 24);
    if (segment.memsz < segment.filesz) {
      *error = "PT_LOAD has filesz larger than memsz";
      return false;
    }
    if (!RangeInFile(segment.offset, segment.filesz, bytes.size())) {
      *error = "PT_LOAD data is out of bounds";
      return false;
    }
    segment.data.assign(bytes.begin() + segment.offset,
                        bytes.begin() + segment.offset + segment.filesz);
    image->segments.push_back(std::move(segment));
  }

  // Section headers and names.
  std::vector<uint8_t> shstr;
  if (shnum != 0 && shstrndx < shnum) {
    const uint8_t *sh =
        bytes.data() + shoff + static_cast<size_t>(shstrndx) * shentsize;
    const uint32_t offset = ReadLE32(sh + 16);
    const uint32_t size = ReadLE32(sh + 20);
    if (RangeInFile(offset, size, bytes.size())) {
      shstr.assign(bytes.begin() + offset, bytes.begin() + offset + size);
    }
  }

  for (uint16_t i = 0; i < shnum; ++i) {
    const uint8_t *sh =
        bytes.data() + shoff + static_cast<size_t>(i) * shentsize;
    ElfSection section;
    const uint32_t name_offset = ReadLE32(sh + 0);
    section.type = ReadLE32(sh + 4);
    section.flags = ReadLE32(sh + 8);
    section.addr = ReadLE32(sh + 12);
    section.offset = ReadLE32(sh + 16);
    section.size = ReadLE32(sh + 20);
    section.link = ReadLE32(sh + 24);
    section.info = ReadLE32(sh + 28);
    section.entsize = ReadLE32(sh + 36);
    if (!shstr.empty()) {
      ReadString(shstr, name_offset, &section.name);
    }
    image->sections.push_back(std::move(section));
  }

  // Symbol tables. Retail images usually have none, but parsing them makes
  // the loader usable with development ELFs and test fixtures.
  for (const ElfSection &section : image->sections) {
    if (section.type != 2 && section.type != 11)
      continue;  // SYMTAB/DYNSYM
    if (section.entsize < 16 || section.link >= image->sections.size())
      continue;
    if (!RangeInFile(section.offset, section.size, bytes.size())) {
      *error = "symbol table is out of bounds";
      return false;
    }
    const ElfSection &strings = image->sections[section.link];
    if (!RangeInFile(strings.offset, strings.size, bytes.size())) {
      *error = "symbol string table is out of bounds";
      return false;
    }
    std::vector<uint8_t> strtab(bytes.begin() + strings.offset,
                                bytes.begin() + strings.offset + strings.size);
    const uint32_t count =
        section.entsize == 0 ? 0 : section.size / section.entsize;
    for (uint32_t i = 0; i < count; ++i) {
      const uint8_t *sym = bytes.data() + section.offset +
                           static_cast<size_t>(i) * section.entsize;
      ElfSymbol symbol;
      const uint32_t name_offset = ReadLE32(sym + 0);
      symbol.value = ReadLE32(sym + 4);
      symbol.size = ReadLE32(sym + 8);
      symbol.info = sym[12];
      symbol.other = sym[13];
      symbol.shndx = ReadLE16(sym + 14);
      ReadString(strtab, name_offset, &symbol.name);
      image->symbols.push_back(std::move(symbol));
    }
  }

  // Relocations are parsed and surfaced. Retail PS2 executables are static
  // ET_EXEC images, so applying relocations is intentionally left to a later
  // stage and unsupported relocation types are diagnosed, not guessed.
  for (const ElfSection &section : image->sections) {
    if (section.type != 9 && section.type != 4)
      continue;  // REL/RELA
    const bool is_rela = section.type == 4;
    const uint32_t entry_size = is_rela ? 12 : 8;
    if (section.entsize != 0 && section.entsize < entry_size)
      continue;
    if (!RangeInFile(section.offset, section.size, bytes.size())) {
      *error = "relocation table is out of bounds";
      return false;
    }
    const uint32_t stride = section.entsize == 0 ? entry_size : section.entsize;
    const uint32_t count = section.size / stride;
    for (uint32_t i = 0; i < count; ++i) {
      const uint8_t *rel =
          bytes.data() + section.offset + static_cast<size_t>(i) * stride;
      ElfRelocation relocation;
      relocation.offset = ReadLE32(rel + 0);
      const uint32_t info = ReadLE32(rel + 4);
      relocation.symbol_index = info >> 8;
      relocation.type = info & 0xFFu;
      relocation.has_addend = is_rela;
      if (is_rela)
        relocation.addend = static_cast<int32_t>(ReadLE32(rel + 8));
      image->relocations.push_back(relocation);
    }
  }

  return true;
}
}  // namespace recomp
