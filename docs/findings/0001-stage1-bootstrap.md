# Finding 0001 — bootstrap tahap 1

Tanggal: 2026-12-02
Status: implementasi awal selesai; bukti CI hosted menunggu run

## Apa yang dibuat

- `recomp/`: pemuat ELF32 MIPS, decoder R5900 subset, analisis fungsi,
  emitter C, dan CLI `downhill-recomp`.
- `runtime/`: konteks CPU 128-bit, RDRAM 32 MiB, scratchpad, helper memori
  dengan pemeriksaan batas, dispatch biner, interpreter cadangan, syscall.
- `hle/`: kontrak dan stub DMA/VIF/GIF/GS/CD/DVD/IOP/pad/SPU2/IPU.
- `host/`: harness yang memuat image hasil generate dan menjalankan entry.
- `platform/android/`: shell NativeActivity + Gradle/CMake/NDK, arm64-v8a,
  lifecycle, input queue, dan presentasi sementara via `ANativeWindow`.
- `tools/`: generator ELF sintetis dan test end-to-end tahap 1.
- `.github/workflows/ci.yml` dan `build-apk.yml`.

## Bukti lokal (bukan APK)

Dijalankan di lingkungan agent dengan GCC 12 dan CMake/Ninja dari venv:

```
ctest --test-dir build --output-on-failure
100% tests passed out of 3
```

Test yang dijalankan:

1. `generate_synthetic_fixture` — membuat ELF MIPS sintetis.
2. `recomp_unit_tests` — 48 pemeriksaan decoder/loader/analyzer.
3. `stage1_synthetic_fixture` — recompiler → C → compile C11 → link runtime →
   entry point berjalan di harness.

Output harness:

```
dump[0x00000100]=0x0000002A
guest exit code: 66 (0x00000042)
guest pc: 0x00100010
```

Artinya: fungsi entry menulis 42 ke RAM, memanggil fungsi kedua lewat `JAL`,
kembali lewat `JR $ra`, lalu keluar lewat syscall sintetis dengan `a0 = 66`.

## Yang belum dibuktikan

- Build Android di runner hosted (menunggu run CI).
- Workflow self-hosted dengan ELF asli (runner dan ELF belum tersedia untuk
  agent). Ini mencakup kompilasi arm64 dan pembuatan APK.
- Perilaku game apa pun. Tidak ada ELF/ISO game yang dipakai.
- Kebenaran semua instruksi pada decoder; hanya subset yang diuji.

## Catatan untuk sesi berikutnya

- Jika `ci.yml` merah pada job Android, periksa versi NDK/CMake/AGP dan path
  `ANDROID_NDK` di CMake.
- Jika self-hosted gagal, log compiler sengaja tidak diunggah. Log lengkap ada
  di `$RUNNER_TEMP/gradle-build.log` pada runner.
- Jangan menambahkan source hasil generate atau ELF ke repo. `.gitignore`
  sudah menutup pola umum, tetapi tetap periksa `git status`.