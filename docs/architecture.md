# Arsitektur DownHill

Dokumen ini adalah rencana arsitektur tahap 0 dan kontrak antar-komponen untuk
tahap 1. Semua komponen ditulis dari nol di repo ini. Tidak ada kode emulator,
recompiler, decomp, atau port PS2 yang disalin atau ditautkan.

## 1. Alur build dan data

```
                         (hanya runner self-hosted)
ELF game lokal ──► recompiler ──► downhill_generated.c ──► NDK clang ──► libdownhill_native.so ──► APK
   (di luar repo)     (host)          (runner-local)         (arm64)          (artifact)             (artifact)
```

- ELF, ISO, IRX, BIOS, save, dan aset tidak pernah masuk repo, artifact, cache,
  atau log.
- Source hasil generate juga tidak pernah masuk repo, artifact, cache, atau log.
  Satu-satunya artifact yang memuat kode hasil kompilasi adalah APK yang memang
  diminta sebagai deliverable. Source C hasil generate tetap berada di direktori
  runner-local dan dihapus bersama workspace job.
- Runner hosted hanya memakai fixture ELF sintetis yang dibuat saat test. Fixture
  ini bukan data game dan tidak di-commit.

## 2. Komponen

### `recomp/` — recompiler statis (host)

- `elf_loader`: ELF32 little-endian, header, program header, section, simbol,
  dan entri relokasi. Memetakan `PT_LOAD` ke alamat guest.
- `mips_decoder`: decoder R5900 table-driven. Instruksi yang belum didukung
  ditandai `unknown` dan tidak ditebak.
- `function_analyzer`: mulai dari entry point, target `JAL`, dan target `J`.
  Cabang internal memperluas fungsi yang sama. Setiap instruksi mendapat label.
- `c_emitter`: satu fungsi C per fungsi guest, `switch` pada `ctx->pc` untuk
  entry di tengah fungsi, dan `goto` untuk cabang langsung.
- `main`: CLI `downhill-recomp --elf <path> --out <dir>`.

Output:

- `downhill_generated.c`: fungsi native, tabel dispatch, dan inisialisasi segmen.
- `downhill_manifest.json`: metadata tanpa kode (entry, jumlah fungsi/instruksi,
  jumlah instruksi unknown, hash input opsional).

### `runtime/` — runtime EE (host dan Android)

- `CpuContext`: 32 GPR 128-bit, HI/LO, PC, COP0, FPR, FCR, dan status halt.
- `RcMemory`: 32 MiB RDRAM, 16 KiB scratchpad, dan hook MMIO. Semua akses lewat
  helper little-endian dengan pemeriksaan batas.
- `dispatch`: pencarian biner fungsi berdasarkan rentang alamat. Alamat tak
  dikenal jatuh ke interpreter kecil.
- `interpreter`: cadangan minimal untuk NOP, integer dasar, load/store dasar,
  branch, jump, dan syscall. Instruksi lain menghentikan eksekusi dengan aman.
- `syscall`: HLE syscall. Tahap 1 hanya memiliki syscall test dan pencatatan
  syscall game yang belum diimplementasikan.

### `hle/` — HLE perangkat keras

Tahap 1 hanya kerangka dan kontrak API: DMA, VIF, GIF, GS, CD/DVD, IOP, pad,
memory card, SPU2, dan IPU. Implementasi menyusul sesuai gerbang.

### `host/` — harness pengujian

- Memuat image hasil generate, menjalankan entry point, dan mengembalikan exit
  code guest. Dipakai oleh integrasi fixture sintetis di CI hosted.

### `platform/android/` — shell Android

- Gradle + CMake + NDK, `arm64-v8a`, `NativeActivity`.
- `android_native_app_glue`, event loop, siklus hidup, input queue, dan presentasi
  sementara lewat `ANativeWindow` (clear frame). Renderer Vulkan menggantikan ini
  pada tahap gambar pertama/performa.
- Audio AAudio, SAF, dan kontrol sentuh menyusul pada tahap 4 dan 7.
- Source hasil generate disuntikkan lewat properti Gradle `generatedDir` dan tidak
  pernah disimpan di dalam repo.

### `tools/`

- `gen_test_elf.py`: pembangun ELF MIPS sintetis untuk test.
- `run_stage1_test.py`: menjalankan recompiler, mengompilasi output, dan
  menjalankan harness. Ini adalah bukti gerbang tahap 1 di CI hosted.

## 3. Kontrak ABI generated code

```c
typedef struct RcGeneratedFunction {
  uint32_t start;                 // alamat guest awal (inklusif)
  uint32_t end;                   // alamat guest akhir (eksklusif)
  void (*entry)(CpuContext* ctx); // fungsi C, entry via switch(ctx->pc)
} RcGeneratedFunction;

typedef struct RcGeneratedImage {
  uint32_t entry;
  const RcGeneratedFunction* functions;
  uint32_t function_count;
} RcGeneratedImage;

extern const RcGeneratedImage rc_generated_image;
int rc_generated_load_image(RcMemory* memory);
```

Aturan emitter:

- Setiap instruksi diawali label `L_<alamat>`.
- `JAL` langsung menjadi pemanggilan fungsi C; `J` langsung menjadi tail call.
- `JR $ra` menjadi `return`. `JR` register lain dan `JALR` non-link menjadi
  dispatch tak langsung lalu `return`.
- `JALR` dengan `rd == 31` menjadi dispatch tak langsung lalu lanjut ke `pc + 8`.
- Delay slot dieksekusi setelah kondisi/target disimpan. Untuk branch-likely,
  delay slot hanya dieksekusi saat cabang diambil.
- Semua operasi 32-bit menulis low 64-bit dengan sign extension; operasi 64-bit
  menulis low 64-bit dan sign extension ke high 64-bit. `LQ/SQ` memakai 128-bit.
- Tidak ada signed overflow, shift melebihi lebar tipe, unaligned access, atau
  pointer guest yang langsung di-dereference.

## 4. Peta memori ringkas

Lihat `docs/memory-map.md`.

## 5. Gerbang dan bukti

| Gerbang | Bukti yang diterima |
| --- | --- |
| 1 | Run hosted hijau: loader, decoder, emitter, kompilasi output, entry point di harness. Run self-hosted hijau: ELF lokal terbaca dan output terkompilasi arm64. |
| 2 | Log perangkat mencapai SIF atau paket GS pertama. |
| 3 | Tangkapan layar satu frame yang dikenali. |
| 4 | Video/log masuk menu dan memilih menu. |
| 5 | Tangkapan layar geometri race yang benar. |
| 6 | Angka benchmark 60 fps pada ponsel uji. |
| 7 | Log/rekaman audio, memory card, dan film. |

Setiap temuan penting dicatat sebagai `docs/findings/NNNN-judul.md`.