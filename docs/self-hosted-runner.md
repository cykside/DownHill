# Runner self-hosted untuk `build-apk.yml`

Workflow `build-apk.yml` hanya berjalan melalui `workflow_dispatch` pada runner
berlabel `self-hosted` dan `android`. Agent tidak memiliki akses ke runner ini,
sehingga workflow belum dapat dibuktikan hijau sampai pemilik menjalankannya.

## Persiapan runner

- OS Linux x86-64 (Ubuntu 22.04/24.04 direkomendasikan).
- Label runner: `self-hosted`, `android`.
- JDK 17.
- Android SDK dengan:
  - `platforms;android-34`
  - `build-tools;34.0.0`
  - `ndk;26.3.11579264` di `$ANDROID_HOME/ndk/26.3.11579264`
  - `cmake;3.22.1`
- `ANDROID_HOME` diekspor untuk user runner.
- CMake, Ninja, `realpath`, `sha256sum`, `base64`, dan `awk` tersedia di PATH.
- Akses jaringan untuk mengunduh Gradle 8.7 (atau Gradle sudah tersedia).
- ELF game berada di path lokal di luar `GITHUB_WORKSPACE`.

Tidak ada cache yang dipakai pada workflow ini. Direktori build dan source
hasil generate dihapus pada langkah cleanup, termasuk saat job gagal.

## Menjalankan

1. Buka tab Actions → `build-apk` → Run workflow.
2. Isi `elf_path` dengan path absolut ELF di runner.
3. Pilih `debug` untuk pengujian. Pilihan `release` membutuhkan secret
   penandatanganan.
4. Setelah selesai, artifact berisi:
   - `DownHill-<commit>-<type>.apk`
   - `SHA256SUMS`
   - `downhill_manifest.json`
   - `recompiler.log`
   - `build-metadata.json`

Artifact tidak memuat ELF, source C hasil generate, atau log compiler. Log
compiler lengkap tetap berada di `$RUNNER_TEMP/gradle-build.log` pada runner.

## Secret release (nama sementara)

| Secret | Isi |
| --- | --- |
| `DOWNHILL_RELEASE_KEYSTORE_BASE64` | keystore release, base64 |
| `DOWNHILL_RELEASE_KEYSTORE_PASSWORD` | password keystore |
| `DOWNHILL_RELEASE_KEY_ALIAS` | alias kunci |
| `DOWNHILL_RELEASE_KEY_PASSWORD` | password kunci |

Nama ini dapat diganti sesuai keinginan pemilik. Keystore tidak pernah ditulis
ke repo atau artifact.

## Verifikasi artifact

- `build-metadata.json` harus memuat `commit` yang sama dengan run.
- `SHA256SUMS` harus cocok dengan APK yang diunduh.
- APK hanya dianggap sah jika berasal dari run pada commit eksak. Workflow
  memeriksa `git rev-parse HEAD == GITHUB_SHA` sebelum build.

## Catatan keamanan

- `elf_path` tidak dicetak ke log.
- Source hasil generate berada di `$RUNNER_TEMP`, di luar workspace.
- Compiler dipanggil dengan warning dimatikan untuk source hasil generate dan
  output build dialihkan ke log runner-local agar potongan kode game tidak
  masuk log CI.
- Satu-satunya artifact yang memuat kode game terkompilasi adalah APK, sesuai
  deliverable yang diminta. Source C hasil generate tidak diunggah.