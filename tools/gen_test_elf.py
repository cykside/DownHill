#!/usr/bin/env python3
"""Generate a synthetic MIPS ELF32 fixture for stage-1 tests.

The fixture contains only hand-written test instructions. It is not derived
from any game, BIOS, or console dump. It exercises:
  * ADDIU/SW/LW and a data store to guest RAM,
  * a direct JAL to a second function and JR $ra return,
  * a synthetic syscall (0x12345) that exits with a0 = 66.
"""

import argparse
import struct
from pathlib import Path

ENTRY = 0x00100000
CALLEE = 0x00100040


def u32(value):
    return struct.pack("<I", value & 0xFFFFFFFF)


def build_fixture():
    code_words = [
        0x2408002A,  # addiu t0, zero, 42
        0xAC080100,  # sw t0, 0x100(zero)
        0x0C000000 | ((CALLEE >> 2) & 0x03FFFFFF),  # jal callee
        0x00000000,  # nop (delay slot)
        0x8C090100,  # lw t1, 0x100(zero)
        0x24040042,  # addiu a0, zero, 66
        0x0000000C | (0x12345 << 6),  # syscall 0x12345
        0x0000000D,  # break (must not execute)
    ]
    assert len(code_words) * 4 <= CALLEE - ENTRY
    while len(code_words) * 4 < CALLEE - ENTRY:
        code_words.append(0x00000000)
    code_words.extend(
        [
            0x24820001,  # addiu v0, a0, 1
            0x03E00008,  # jr ra
            0x00000000,  # nop (delay slot)
        ]
    )
    code = b"".join(u32(word) for word in code_words)
    data = bytes((i * 3 + 1) & 0xFF for i in range(64))

    ehsize = 52
    phentsize = 32
    phnum = 1
    shentsize = 40
    text_offset = 0x100
    data_offset = text_offset + len(code)
    shstr_offset = data_offset + len(data)

    shstr = b"\x00.text\x00.data\x00.shstrtab\x00"
    text_name = 1
    data_name = 7
    shstrtab_name = 13

    # ELF32 header. The section table is placed after the string table.
    shoff = (shstr_offset + len(shstr) + 3) & ~3
    shnum = 4
    shstrndx = 3

    header = b""
    header += b"\x7FELF"
    header += bytes([1, 1, 1, 0])  # ELFCLASS32, ELFDATA2LSB, EV_CURRENT
    header += bytes([0] * 8)       # padding
    header += struct.pack(
        "<HHIIIIIHHHHHH",
        2,          # ET_EXEC
        8,          # EM_MIPS
        1,          # EV_CURRENT
        ENTRY,
        ehsize,     # e_phoff
        shoff,
        0,          # e_flags
        ehsize,
        phentsize,
        phnum,
        shentsize,
        shnum,
        shstrndx,
    )
    assert len(header) == ehsize

    filesz = len(code) + len(data)
    memsz = filesz + 0x40  # a small .bss tail
    pheader = struct.pack(
        "<IIIIIIII",
        1,              # PT_LOAD
        text_offset,
        ENTRY,
        ENTRY,
        filesz,
        memsz,
        5,              # PF_R | PF_X
        0x1000,
    )
    assert len(pheader) == phentsize

    def shdr(name, sh_type, flags, addr, offset, size, link=0, info=0,
             addralign=1, entsize=0):
        return struct.pack(
            "<IIIIIIIIII",
            name, sh_type, flags, addr, offset, size, link, info,
            addralign, entsize,
        )

    sections = [
        shdr(0, 0, 0, 0, 0, 0),
        shdr(text_name, 1, 0x6, ENTRY, text_offset, len(code), addralign=16),
        shdr(data_name, 1, 0x3, ENTRY + len(code), data_offset, len(data),
             addralign=16),
        shdr(shstrtab_name, 3, 0, 0, shstr_offset, len(shstr)),
    ]

    blob = bytearray()
    blob += header
    blob += pheader
    blob += bytes(text_offset - len(blob))
    blob += code
    blob += data
    blob += shstr
    blob += bytes(shoff - len(blob))
    for section in sections:
        blob += section
    return bytes(blob)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", required=True, help="output ELF path")
    args = parser.parse_args()

    output = Path(args.output)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(build_fixture())
    print("wrote synthetic fixture to %s (%d bytes)" % (output, output.stat().st_size))


if __name__ == "__main__":
    main()