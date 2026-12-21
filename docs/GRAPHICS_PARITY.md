# Grafik GTA EI — v1.1.0 (57)

Pada sesi terakhir 5033D v56, log mencatat gamma aktif 384/384, LUT berhasil, High, refleksi aktif dan
timecycle EI. Warna taksi di dua gambar tidak cukup untuk mengisolasi penyebab, terutama karena arah
kamera dan sumber cahaya berbeda. Model taxi.dff referensi memiliki material dengan vehiclespecdot64.

Build 57 menambahkan pengali 0–100% untuk kontribusi ambient 0,75 dan diffuse 0,25 pada lampu specular
kendaraan. Slot lampu terpisah dan pengecualian untuk kendaraan hangus tetap berlaku. Mesh tanpa specular
dan mode tanpa Reflections tidak mendapat tambahan ini. Shader serta gamma layar tidak berubah.
Baris [display] mencatat permintaan dan nilai setelah sakelar refleksi, bukan konfirmasi material per mesh.

Lebar tampilan mengubah rasio proyeksi menjadi rasio dasar dibagi faktor lebar. Perhitungan Hor+ memakai
rasio yang sama. Pengaturan INI khusus seperti DontTouchFOV dapat mengubah hasil. Belum diuji di HP.

## Riwayat v1.1.0 (56) P11B

Keluhan tester: grafik Android lebih gelap dibanding GTA Extreme Indonesia v7.1 di PC. Dokumen ini berisi:

- audit forensik dari source yang benar-benar masuk APK (dicek lewat `port/android/game/CMakeLists.txt`);
- perbaikan yang terbukti;
- kontrol KECERAHAN di launcher;
- diagnostik `[graphics-parity]`;
- yang masih harus dibuktikan di HP.

Folder referensi PC dibaca read-only. ZIP `Downloads\New Folder 2 (1).zip` hanya berisi `bass.dll`, `eax.dll` dan
`ogg.dll` (audio; hash sama dengan folder referensi PC). Isinya bukan solusi kecerahan, tidak dipakai, tidak
dimasukkan ke repo/APK, dan tidak dijalankan.

## 1. Rantai kecerahan (PC dan Android)

`menu Display Setup › Brightness` (atau KECERAHAN di launcher) → `CMenuManager::m_field3c` (0..384, default PC 256,
tersimpan di `user/gta_sa.set` instalasi) → `CGamma::setGamma(m_field3c / 512)` → `SetGammaRamp`.

- **PC D3D9:** ramp dipasang di adapter (scan-out).
- **Android:** `render_null.cpp` (device GLES) → `PortRendererSetGammaRamp` (tabel 8-bit, `rwmbr_os.cpp`) →
  `UpdateRampTable` (tekstur LUT, di-upload hanya saat versi berubah) → `BlitThroughRamp`. Ini satu-satunya pass
  present: back buffer → jendela lewat LUT, atau lewat FXAA + LUT dalam pass yang sama.

Rumus PC (osw.cpp, disalin tanpa perubahan ke osw_linux.cpp):

```
fGamma = brightness / 512 × 0.7
exponent = 1 − fGamma + 0.2   (= 1.2 − 0.7 × brightness / 512)
entry[i] = (WORD)(pow((i + 1) / 256, exponent) × 65535)
```

Nilai yang sama dipakai untuk merah, hijau dan biru.

| Brightness | Exponent | Input 0 | 31 | 63 | 127 | 191 | 255 |
|---|---|---|---|---|---|---|---|
| 0 | 1.200 | 0 | 21 | 48 | 111 | 181 | 255 |
| 128 | 1.025 | 1 | 30 | 62 | 125 | 190 | 255 |
| **256 (default PC)** | **0.850** | 2 | 44 | 78 | **141** | 200 | 255 |
| 384 (maks) | 0.675 | 6 | 63 | 100 | 160 | 210 | 255 |

Ramp PC tidak pernah berupa identitas. Pada default, abu-abu tengah 127 naik menjadi 141 (sekitar +11%), jadi gambar
**tanpa** ramp memang lebih gelap dari PC.

## 2. Hasil audit

| # | Temuan | Status |
|---|---|---|
| 1 | `CGamma::setGamma`/`init` Android identik dengan PC: rumus, 3 kanal, lewati bila nilai tidak berubah. Device GLES non-NULL, jadi gamma aktif. 256 entri × semua nilai 0..384 teruji (REG-282/283). | PROVEN |
| 2 | Ramp dipasang di jalur normal Android: saat menu dibuka (Frontend.cpp, setelah `LoadAllTextures`), saat menu ditutup, dan di setiap langkah slider. Tidak ada jalur start yang melewati menu, kecuali tes `GTASA_PORT_PLAY` yang juga memasangnya. | PROVEN (kode) |
| 3 | Gamma diterapkan tepat sekali: satu pass present (ramp ATAU FXAA+ramp, eksklusif), tanpa framebuffer sRGB, tanpa pembaca tabel kedua. Tidak ada preset yang melewatinya. | PROVEN (REG-283) |
| 4 | **Bug:** bila program shader ramp gagal dibuat, dulu dikompilasi ulang dan dilog *setiap frame* (biaya CPU/GPU, log membanjir) dan kecerahan hilang diam-diam. **Diperbaiki:** latch per konteks GL, satu baris `[graphics-parity] error`, fallback blit langsung dengan alasan di log. | PROVEN → FIXED (REG-284) |
| 5 | Konteks GL dibuat sekali per sesi dan dihapus hanya saat keluar (window_sdl2.cpp), jadi objek ramp tidak basi saat pause/resume. Pengaman tambahan: nomor generasi konteks; bila konteks baru, objek dilupakan dan LUT di-upload ulang. | PROVEN (kode); pengaman ditambahkan |
| 6 | GL ES 2.0 tanpa `glBlitFramebuffer`: tidak ada back buffer, jadi ramp tidak dipasang (batas kapabilitas). Log menyebut alasannya. **Log HP tester yang ada (read-only) semuanya OpenGL ES 3.2 dengan back buffer**, jadi ini bukan jalur tester. | PROVEN (kode); bukan penyebab di log yang ada |
| 7 | `TimeCycle.cpp` identik dengan PC (tanpa guard port). Parser 52 kolom. `timecyc.dat` EI (SHA-256 `73012CA6…5ED8`) = 184 baris × 52 nilai, jadi perbaikan baris-pendek `GTA_FIXES` tidak terpakai. Pengali ambient brightness = 1,0 pada 256. | PROVEN (REG-286) |
| 8 | File timecyc yang dipakai: modloader lebih dulu (`PortModLoaderFile`), lalu `data/timecyc.dat` instalasi aktif, tanpa membedakan huruf besar/kecil. Hanya dibaca. Tidak ada file yang disalin/ditimpa ke instalasi lain. | PROVEN (kode) |
| 9 | Color filter tanpa salinan (SEIMBANG; TINGGI di Android bila tidak ada efek lain yang membaca salinan) = PC secara matematis: (1+q1)(1+q2) = 1 + c1·a1 + c2·a2. Kuantisasi 8-bit warna vertex. | PROVEN (REG-287) |
| 10 | **KENTANG:** tidak ada grade timecycle. PostFx1/2 bersifat aditif (≥ 1), jadi lebih gelap dari PC — disengaja demi performa entry-level. Tidak dipaksa ON; log start menulis "off (KENTANG: no timecycle grade)". | PROVEN (by design) |
| 11 | Cat kendaraan: build Android memakai `GTA_FIXES` (SilentPatch). Lampu specular tidak menambah 0,25 diffuse + 0,75 ambient seperti PC 1.0 (EI PC tidak memakai SilentPatch). Efek persis di layar PC tidak bisa dibuktikan tanpa tangkapan PC (catatan SilentPatch soal light 8), jadi tidak diubah. Dicatat di log start. | STRONG CANDIDATE (hanya kendaraan) |
| 12 | `SetGammaRamp` D3D9 hanya berlaku di fullscreen eksklusif. Bila PC pembanding berjalan windowed/borderless, PC tidak memakai ramp. Screenshot backbuffer PC (Print Screen/F12) juga tidak memuat ramp. Perbandingan harus memakai tahap output yang setara (lihat §6). | UNVERIFIED (mode layar PC tester tidak diketahui) |
| 13 | Shading RWMBR GLES vs D3D9 (prelight, material, ambient/directional per pipeline) dan panel/tone HP. | UNVERIFIED → PENDING DEVICE TEST |
| 14 | Nilai brightness di HP tester (gta_sa.set bisa berasal dari salinan lain atau < 256). Kini terlihat di launcher dan di log. | PENDING DEVICE TEST |
| 15 | cacmods "Brightness Fix": readme hanya memuat nama fitur. Dipetakan ke kecerahan game (gamma ramp PC, teruji host). Tidak diklaim "beres karena GLES". `cacmods.asi` tidak dijalankan. | MAPPED (jujur) |

## 3. Perubahan P11B

**Native**
- `port/linux/platform/graphics_parity.h` (C++98, diuji host) berisi:
  - LUT PC dan pembulatan 8-bit;
  - keputusan jalur present dan alasan fallback;
  - cache ramp per generasi konteks;
  - catatan log "hanya saat berubah";
  - layout `gta_sa.set`, `brightness=` sekali, timecyc dan pengali ambient.
- `rwmbr_gl.cpp`:
  - latch shader gagal;
  - invalidasi per generasi konteks;
  - upload LUT hanya bila versi berubah (seperti sebelumnya);
  - baris `[graphics-parity] present` hanya saat jalur/identitas/FXAA/konteks berubah.
  - Tidak menambah pass, salinan framebuffer, `glReadPixels`, alokasi heap, maupun kerja piksel CPU per frame.
- `window_sdl2.cpp`/`window_null.cpp`/`window_win32.cpp`: `PortWindowGLContextGeneration()`.
- `osw_linux.cpp`:
  - baris `[graphics-parity] start` (sekali);
  - baris `[graphics-parity] brightness` saat nilai berubah (maks. 64 baris);
  - `GTASA_PORT_BRIGHTNESS` dari launcher hanya bila `gta_sa.set` belum ada atau tidak valid. Nilai menggantikan `m_field3c` (tanpa pengali) lalu disimpan game sendiri.
- `main.c`: `brightness=` → `GTASA_PORT_BRIGHTNESS` (dibersihkan setiap sesi).

**Launcher** (SETTINGS › GRAPHICS › KECERAHAN, gaya kartu yang sama):
- chip ORIGINAL PC / CUSTOM;
- slider 0..384 dengan langkah 8 (256 termasuk);
- tombol RESET KE DEFAULT GAME;
- status asal nilai.

Aturan penyimpanan:
- Sumber kebenaran satu: `user/gta_sa.set` instalasi aktif. Itu nilai yang sama dengan menu game Display Setup.
- Ditulis hanya saat APPLY & SAVE **dan** slider/chip digeser. File lama tidak pernah ditulis ulang tanpa perubahan, jadi pengaturan lama tetap.
- Yang diubah hanya 4 byte, setelah semua pemeriksaan yang dilakukan game. Penulisan lewat file sementara, lalu dibaca ulang.
- Tanpa kecerahan layar Android, tanpa izin baru, HOME tidak berubah.

## 4. Diagnostik `port.log`

Contoh bentuk baris. Nilai di HP tidak dikarang; tunggu log asli.

```
[graphics-parity] start: preset <preset>, post-fx on|off, colour filter full|copy-free|off (KENTANG: no timecycle grade),
    reflections on|off, FXAA on|off, renderer <backend>, video mode WxH, gamma ramp on|off (no device),
    brightness N (exponent E, ambient xA), timecycle [modloader ]<path> (GTA EI v7.1|bukan milik GTA EI v7.1|tidak terbaca, <sha12>),
    car specular <...>, context G
[graphics-parity] brightness N: gamma ramp exponent E, entry 128 -> V of 255[ (PC's default)]
[graphics-parity] present: gamma ramp pass|FXAA + gamma ramp pass|direct blit|direct blit (fallback)|window (no back buffer),
    ramp on|identity (LUT vN), shader ok|failed|not needed, FXAA on|off, back buffer WxH, context G[: alasan]
[graphics-parity] error: the gamma ramp's program doesn't build (context G): ...
```

Baris ditulis hanya saat start, perubahan konfigurasi/brightness, perubahan jalur present, konteks baru, atau error.
Tidak pernah per frame.

## 5. Kinerja

- Pass present tetap yang sudah ada.
- LUT 256×1 di-upload hanya saat versi ramp berubah atau konteks baru.
- Shader gagal tidak dicoba ulang per frame (sebelumnya dicoba).
- Satu baca tabel 768 byte di bawah mutex per frame (sudah ada sejak sebelum P11B; bukan kerja piksel).
- Thread RQ/ownership tidak berubah.
- Tidak ada klaim FPS tanpa benchmark HP.

## 6. Cara membandingkan PC dan Android (checklist HP: DEVICE_TEST_CHECKLIST.md §v56 Graphics parity)

Samakan semua kondisi: lokasi, kamera, jam, cuaca, data/mod, dan brightness (256 di kedua sisi; lihat KECERAHAN
dan `[graphics-parity] start`).

Bandingkan tahap output yang setara:
- **PC:** foto layar dengan kamera/HP, atau capture yang menyertakan gamma ramp (bukan screenshot backbuffer), PC fullscreen eksklusif.
- **Android:** screenshot sistem setelah present pass (sudah memuat ramp).

Catat dari port.log: baris `present` (harus "gamma ramp pass" atau "FXAA + gamma ramp pass", ramp on) dan preset.

## 7. Uji

- `tests/cpp/test_graphics_parity.cpp`: REG-282..287 (clang++ & g++, C++98). Membaca read-only `gta_sa.set` PC dan `timecyc.dat` EI bila ada.
- `tests/java/.../GameBrightnessTest.java`: REG-288..289.
- Mutasi `tests/mutations/v56_p11b_graphics.json`: 40 entri, termasuk kind baru `renderer` (glue `rwmbr_gl.cpp`/`rwmbr_os.cpp`).
