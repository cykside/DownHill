# Finding 0002 — Android SDK pada runner hosted

Tanggal: 2026-12-02
Status: selesai untuk CI hosted

## Gejala

`android-actions/setup-android@v3` gagal pada job `Android shell (no game data)`
sebelum langkah build. Tidak ada log Gradle karena job berhenti di langkah
setup. Run awal: `46796645764` dan `46796832902`.

## Penyebab dan solusi

Image `ubuntu-latest` sudah menyediakan Android SDK di `ANDROID_HOME`. Action
setup tidak diperlukan. Workflow sekarang:

1. Memakai `sdkmanager` dari image (lewat `command -v` atau pencarian di
   `$ANDROID_HOME`).
2. Memasang `platforms;android-34`, `build-tools;34.0.0`,
   `ndk;26.3.11579264`, dan `cmake;3.22.1`.
3. Memakai `gradle/actions/setup-gradle@v4` dengan Gradle 8.7.

Hasil: job Android hijau pada run `46797047229` dan seterusnya.

## Catatan

- Runner self-hosted tetap harus menyediakan Android SDK/NDK sendiri; workflow
  self-hosted tidak memakai `setup-android`.
- Jika suatu saat `sdkmanager` tidak ada di image hosted, cari ulang path-nya
  sebelum menambah action pihak ketiga.
- Node.js 20 deprecation warning dari action tidak memengaruhi hasil build.