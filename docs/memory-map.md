# Peta memori Emotion Engine (tahap 1)

## 1. Peta fisik yang dipakai runtime

| Rentang guest (setelah normalisasi) | Ukuran | Perlakuan runtime |
| --- | ---: | --- |
| `0x00000000`–`0x01FFFFFF` | 32 MiB | RDRAM utama, backing store langsung |
| `0x10000000`–`0x1000FFFF` | 64 KiB | MMIO EE; tahap 1 membaca 0 dan menulis diabaikan |
| `0x12000000`–`0x1200FFFF` | 64 KiB | MMIO GS; tahap 1 membaca 0 dan menulis diabaikan |
| `0x70000000`–`0x70003FFF` | 16 KiB | scratchpad |
| lainnya | — | akses tidak valid: log dibatasi lalu baca 0/tulis diabaikan |

Normalisasi alamat CPU:

- `kseg0` (`0x80000000`–`0x9FFFFFFF`) dan `kseg1`
  (`0xA0000000`–`0xBFFFFFFF`) dipetakan ke fisik dengan `addr & 0x1FFFFFFF`.
- `kuseg` (`0x00000000`–`0x7FFFFFFF`) dipakai apa adanya untuk rentang di atas.
- Alamat di luar RAM tidak pernah di-dereference sebagai pointer host.

## 2. Alamat yang dipakai ELF

- ELF retail umumnya menautkan teks dan data di `0x00100000` ke atas.
- Recompiler mempertahankan `p_vaddr` sebagai alamat guest. Runtime menormalisasi
  saat akses memori.
- Entry point berasal dari `e_entry` dan dapat dioverride lewat CLI untuk
  diagnostik.

## 3. Akses dan alignment

- Helper `rc_read8/16/32/64` dan `rc_write8/16/32/64` memakai `memcpy` sehingga
  tidak ada unaligned UB atau masalah strict aliasing.
- `rc_read128`/`rc_write128` dipakai untuk `LQ/SQ` dan transfer quadword.
- Semua akses little-endian. Host yang didukung (x86-64 dan arm64) sama-sama
  little-endian, tetapi konversi tetap dilakukan eksplisit per byte.
- Akses yang melewati batas RAM ditolak utuh; tidak ada pembacaan parsial.

## 4. MMIO dan interrupt (rencana)

- Tahap 2 menambahkan register timer, INTC, dan DMAC yang dipakai game.
- Tahap 3 menambahkan GIF/GS. Register yang belum dikenal mengembalikan 0 dan
  mencatat alamatnya dengan rate limit.
- VBlank ditargetkan 59,94 Hz dengan clock guest deterministik, bukan tidur host.

## 5. Batas yang diketahui

- Belum ada TLB, cache instruction/data, atau write-back. Game retail umumnya
  berjalan dengan pemetaan kseg0 langsung sehingga ini cukup untuk tahap awal.
- Belum ada mirror RAM atau perilaku bus error yang persis.
- Scratchpad dan RAM diinisialisasi nol. Image ELF dimuat sebelum entry point.