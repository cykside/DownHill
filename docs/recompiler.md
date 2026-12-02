# Recompiler — desain dan cakupan tahap 1

## 1. Pipeline

```
ELF32 ──► ElfImage ──► FunctionAnalyzer ──► AnalysisResult ──► CEmitter ──► .c
          (segmen)     (fungsi/label)       (fungsi+label)     (C + tabel)
```

## 2. Pemuat ELF

Yang diimplementasikan:

- ELF32 little-endian, `ET_EXEC`, `EM_MIPS`, header dan program header.
- `PT_LOAD`: data file disalin, `memsz > filesz` diperlakukan sebagai BSS nol.
- Section header, nama section, `SHT_SYMTAB`, `SHT_DYNSYM`, `SHT_REL`, `SHT_RELA`.
- Pemeriksaan batas untuk setiap tabel dan string.

Yang belum:

- Penerapan relokasi. Relokasi hanya dibaca dan dihitung. ELF retail PS2
  umumnya statis sehingga ini tidak menghalangi tahap 1. Jika ditemukan ELF
  yang benar-benar membutuhkan relokasi, loader harus gagal dengan pesan jelas
  pada tahap berikutnya, bukan menebak.
- ELF64, big-endian, dan `ET_REL` ditolak.

## 3. Decoder R5900

Cakupan tahap 1:

- Integer: `ADD/ADDU/SUB/SUBU/DADD/DADDU/DSUB/DSUBU`, `AND/OR/XOR/NOR`,
  `SLT/SLTU`, `LUI`, immediate variants, `MOVZ/MOVN`.
- Shift: `SLL/SRL/SRA`, variable variants, `DSLL/DSRL/DSRA`,
  `DSLL32/DSRL32/DSRA32`, dan variable 64-bit.
- Multiply/divide: `MULT/MULTU/DIV/DIVU`, `DMULT/DMULTU/DDIV/DDIVU`,
  `MADD/MADDU`, akses HI/LO.
- Branch/jump: semua branch integer, branch-likely, branch-and-link,
  `J/JAL/JR/JALR`, delay slot.
- Load/store: `LB/LH/LW/LBU/LHU/LWU/LD`, `SB/SH/SW/SD`, `LQ/SQ`,
  `LWL/LWR/SWL/SWR`, `LDL/LDR/SDL/SDR`, `LWC1/SWC1`, `LQC2/SQC2`, `PREF`.
- COP0: `MFC0/MTC0`, `ERET`, `DI/EI`, operasi TLB sebagai no-op.
- COP1: move/control, single-precision arithmetic, compare, `BC1T/BC1F`,
  `CVT.S.W`, `CVT.W.S`, `TRUNC.W.S`, `ROUND/CEIL/FLOOR.W.S`.
- COP2: `QMFC2/QMTC2/CFC2/CTC2` dan load/store quad.
- MMI: `MADD/MADDU`, `MADD1/MADDU1`, `MFHI1/MTHI1/MFLO1/MTLO1`,
  `MULT1/MULTU1/DIV1/DIVU1` dikenali. Operasi pipeline MMI yang belum
  diimplementasikan jatuh ke trap aman, bukan diterjemahkan salah.

Yang sengaja belum:

- VU0 macro/COP2 compute, VU1, MMI paralel (PADD/PSUB/PMUL dan sebagainya).
- COP1 double precision dan mode pembulatan penuh.
- Trap instruction menghasilkan trap runtime; overflow `ADD/ADDI/DADD` tidak
  menimbulkan exception (wrapping), karena game umumnya memakai varian `U`.
- `MOVCI` dikenali tetapi belum diterjemahkan.

## 4. Analisis fungsi

- Entry point berasal dari `e_entry` (atau `--entry`).
- Target `JAL` dan `J` menjadi entry fungsi baru.
- Target branch menjadi label di fungsi yang sama.
- Simbol `STT_FUNC` dipakai bila tersedia; retail tanpa simbol tetap jalan.
- Delay slot selalu didekode bersama instruksi penunda.
- Setiap instruksi mendapat label. Fungsi menyimpan rentang `[start, end)`.
- Instruksi tak dikenal menghentikan basic block dan dihitung di manifest.

Keterbatasan:

- Fungsi yang saling tumpang tindih (tail call ke tengah fungsi lain) mungkin
  terjadi. Dispatch memilih fungsi dengan `start` terbesar yang memuat alamat.
- `JR $ra` diterjemahkan sebagai `return` C. Manipulasi `$ra` yang tidak biasa
  (longjmp, context switch) belum ditangani.
- Kedalaman call memakai stack host. Game dengan rekursi sangat dalam perlu
  evaluasi ulang.

## 5. Emitter C

- Satu fungsi C per fungsi guest, dengan `switch (ctx->pc)` untuk masuk di
  tengah fungsi.
- Cabang langsung menjadi `goto`; lompatan tak langsung menjadi dispatch.
- Delay slot dieksekusi setelah kondisi/target disimpan. Branch-likely
  meniadakan delay slot saat tidak diambil.
- Semua akses memori lewat helper runtime. Tidak ada dereference pointer guest.
- Operasi unsigned dipakai untuk arithmetic wrapping. Shift selalu di-mask.
- Pembagian memeriksa divisor nol dan `INT_MIN / -1`.
- Konversi float ke int memeriksa NaN dan batas.
- Data segmen `PT_LOAD` disalin sebagai array C dan dimuat oleh
  `rc_generated_load_image`. Ini sederhana tetapi besar; tahap berikutnya
  dapat memakai blob biner di dalam APK.

## 6. Output

- `downhill_generated.c` — game-derived, tidak pernah di-commit/diunggah.
- `downhill_manifest.json` — hanya metadata: entry, jumlah segmen, fungsi,
  instruksi, instruksi tak dikenal, dan diagnostik.

## 7. Cara menjalankan (tanpa data game)

```sh
python3 tools/gen_test_elf.py --output /tmp/synthetic.elf
./build/recomp/downhill-recomp --elf /tmp/synthetic.elf --out /tmp/gen
python3 tools/run_stage1_test.py \
  --recompiler ./build/recomp/downhill-recomp \
  --work-dir /tmp/stage1 --cc cc --cxx c++
```