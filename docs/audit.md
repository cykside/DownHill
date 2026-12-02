# Audit tahap 0 — lingkungan, repositori, dan batasan

Tanggal: 2026-12-02
Branch kerja: `arena/bdab0fac-downhill`

## 1. Keadaan repositori

- `main` hanya berisi `README.md` (satu commit awal `675e2af`).
- Belum ada kode, workflow, atau artifact. Semua komponen ditulis dari nol di repo ini.
- Remote `origin` menunjuk ke `https://github.com/cykside/DownHill.git`.
- Branch kerja dibuat dari `675e2af35343713dfd82f603603b7951ab2bd336`.

## 2. Lingkungan agent (bukan lingkungan build rilis)

| Komponen | Ketersediaan | Catatan |
| --- | --- |
| gcc/g++ 12 | ada | dipakai untuk uji kompilasi lokal |
| clang | tidak ada | CI memakai clang; kode dijaga kompatibel |
| CMake 4.5 (venv) | ada via pip | hanya untuk pengujian lokal |
| Ninja 1.13 (venv) | ada via pip | hanya untuk pengujian lokal |
| Python 3.11 | ada | generator fixture ELF sintetis |
| JDK / Gradle | tidak ada | build Android hanya di CI |
| Android SDK / NDK | tidak ada | build Android hanya di CI |

Konsekuensi: **APK tidak dibangun di lingkungan agent**. Semua klaim build Android
harus berasal dari run GitHub Actions pada commit eksak. Harness host dan unit test
boleh dijalankan lokal karena tidak menyentuh data game.

## 3. Lingkungan build yang diasumsikan

### Runner hosted (`ubuntu-latest`)

- Membangun recompiler, runtime, HLE, dan shell Android.
- Memasang JDK 17, Android SDK, NDK, dan CMake melalui action resmi.
- Menjalankan unit test, integrasi fixture sintetis, dan pemeriksaan format.
- Tidak pernah menerima ISO, ELF game, atau path runner self-hosted.

### Runner self-hosted (milik pemilik repo)

- Label yang diasumsikan: `self-hosted` + `android`.
- Harus memiliki Android SDK/NDK, CMake, Ninja, JDK 17, dan Gradle (atau akses
  jaringan untuk mengunduhnya).
- ELF game berada di path lokal di luar `GITHUB_WORKSPACE` dan tidak pernah
  disalin ke workspace, artifact, cache, atau log.
- Status: **belum tersedia untuk agent**. Workflow `build-apk.yml` belum dapat
  dibuktikan hijau sampai dijalankan di runner tersebut.

## 4. Ponsel uji

Belum ada data perangkat dari pemilik. Yang dibutuhkan pada tahap 0:

- model/SoC, versi Android, dukungan Vulkan, dan refresh rate layar;
- ABI (`arm64-v8a` wajib), ukuran RAM, dan dukungan gamepad/Bluetooth;
- cara mengambil log (`adb logcat`) dan tangkapan layar.

Sampai data ini ada, target performa tahap 6 belum bisa diverifikasi.

## 5. Risiko utama

1. **Cakupan instruksi R5900.** Tahap 1 hanya subset integer, branch/delay slot,
   COP0 dasar, dan COP1 dasar. MMI/VU/COP2 belum lengkap. Instruksi tak dikenal
   menghentikan eksekusi dengan diagnostik, bukan perilaku undefined.
2. **Batas fungsi tanpa simbol.** Strategi aman: label pada setiap instruksi dan
   dispatch untuk semua lompatan tak langsung. Konsekuensinya ukuran kode hasil
   generate besar dan call/return bergantung pada konvensi `$ra`.
3. **Data segmen di kode hasil generate.** Saat ini segmen PT_LOAD disalin sebagai
   array C di output recompiler. Ini hanya boleh berada di direktori build yang
   di-gitignore atau di runner. Optimasi blob biner direncanakan.
4. **Kode game di log CI.** Compiler dapat mencetak potongan source saat warning
   atau error. Workflow self-hosted mengompilasi kode generate dengan warning
   dimatikan dan mengarahkan log compiler ke penyimpanan lokal runner.
5. **Belum ada emulator pembanding.** Sesuai instruksi, tidak ada emulator atau
   proyek port yang dipakai sebagai referensi perilaku.

## 6. Keputusan yang membutuhkan persetujuan pemilik

- Nama secret release signing belum ditentukan pemilik. Sementara dipakai nama
  sementara `DOWNHILL_RELEASE_KEYSTORE_BASE64`, `DOWNHILL_RELEASE_KEYSTORE_PASSWORD`,
  `DOWNHILL_RELEASE_KEY_ALIAS`, dan `DOWNHILL_RELEASE_KEY_PASSWORD`.
- Label runner self-hosted diasumsikan `[self-hosted, android]`.
- Path ELF diisi lewat input `workflow_dispatch`, bukan disimpan di repo.
- Tidak ada pustaka pihak ketiga yang ditambahkan. Jika nanti diperlukan
  (misalnya untuk audio atau kompresi), akan diajukan lebih dulu.