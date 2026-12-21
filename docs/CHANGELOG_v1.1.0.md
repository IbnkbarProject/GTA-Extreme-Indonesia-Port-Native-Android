# GTA Extreme Indonesia v1.1.0 (57)

- **Graphics → Lebar tampilan 3D** mengatur lebar objek dari 80% sampai 135% saat Widescreen fix aktif. Nilai awal 100% mengikuti pengaturan layar dan INI.
- **Graphics → Cahaya cat kendaraan** mengatur tambahan cahaya pada material kendaraan yang mendukung pantulan. Nilai awal 100% mengikuti koefisien PC. Pilih 0% untuk pencahayaan v56.
- Atur kedua slider, tekan Apply & Save lalu buka game kembali. Nomor build untuk tag rilis adalah `v1.1.0+57`.

# GTA Extreme Indonesia v1.1.0 (56)

Pembaruan lokal untuk v55. Nama versi tetap sama. Jika kelak dipublikasikan, gunakan tag
`v1.1.0+56` agar pemeriksa versi baru juga bisa membedakan nomor build. Pemeriksa lama
yang hanya membandingkan nama versi tidak akan menawarkan pembaruan dengan nama yang sama.

- Keyboard QWERTY dan NUM/FN menyediakan klik kiri (LMB) dan kanan (RMB). Keduanya bisa disematkan lewat +PIN.
- Pemindaian kontrol CLEO, pembacaan tombol, lampu sein, kendali cuaca dan waktu, serta diagnostik input diperluas.
- Ada kontrol kontekstual, editor HUD per situasi, pilihan bentuk radar dan perubahan streaming saat terbang.
- Cacmods memakai adaptasi fitur native terbatas. Berkas ASI Windows tidak dijalankan langsung.
- Slider kecerahan memakai nilai game. Lihat [uji gambar](GRAPHICS_PARITY.md).
- Penganggaran Lua memakai waktu CPU skrip. Performance Monitor mencatat biaya pembaruan animasi untuk diagnosis jurus dengan banyak karakter.

Uji perangkat masih diperlukan, terutama untuk Neon dengan skrip asli, animasi Saitama, tampilan PC vs HP,
gedung saat terbang dan kontrol sentuh. Lihat [daftar uji](DEVICE_TEST_CHECKLIST.md).

# Changelog — GTA Extreme Indonesia v1.1.0 (55) "Next Generation"

Dipasang di atas v1.0.4 (54); data, save, HUD, shortcut, dan mod lama tetap. HOME tidak berubah.

## Perbaikan
- **DYOM layar hitam (model rusak):** aktor DYOM yang memakai model ped kosong (mis. BMYAP/16 di GTA EI) diganti
  civilian sejenis (male01) hanya bila model itu benar-benar rusak; HAS_MODEL_LOADED tidak pernah "palsu"; CREATE_CHAR
  menolak model yang belum termuat.
- **Crash 00FE / LOCATE_CHAR_*:** handle aktor kosong tidak lagi membuat crash.
- **Bunny hop sepeda:** tombol lompat HUD Mobile = L1.
- **Streaming:** catch-up dibatasi per frame (lebih sedikit stutter); spam log save dikurangi.
- **Diagnostik:** fingerprint versi/build tiap sesi, catatan cutscene, `cleo_text` tanpa skrip (lampu sein), jejak cheat
  (NEONON), mod yang dinonaktifkan modloader.ini.
- **port.log per instalasi:** log ditulis di folder instalasi yang dimainkan; KIRIM PORT.LOG mengirim log instalasi aktif.

## Fitur baru
- **Game Library:** banyak instalasi, cover, status kompatibilitas, waktu main, tanpa fallback diam-diam.
- **Plugin Manager & Compatibility Scanner:** izin per plugin/skrip (SHA-256), status sesi terakhir, laporan.
- **Perintah CLEO+ / NewOpcodes (kompatibel, sebagian)** + **CLEO Dependency Scanner** (analisis statis).
- **Installer ZIP/RAR/7Z** (libarchive) dengan pemindaian keamanan, transaksi, dan COPOT yang aman.
- **Profil mod & konflik** (modloader.ini), impor/ekspor, cache modloader.img per profil.
- **Save Manager** (backup manual/otomatis, restore transaksional, ZIP) dan **Crash Recovery** + **Safe Mode** sekali jalan.
- **Performance Monitor** (OFF/FPS/RINGKAS/DETAIL) dan preset grafis **AUTO** / **CUSTOM**; adaptive quality
  eksperimental (OFF).
- **Kontrol:** keyboard 2 mode (QWERTY, NUM/FN), floating shortcut tanpa batas dengan satu kolom input dan penempatan
  pintar. Kartu MUSIC & LOG dihapus.
- **MoonLoader:** render teks/kotak/texture, tombol sentuh `gtaind.*`, widget `gtaind.ui`, subset ImGui eksperimental
  (OFF), `require` terbatas, inicfg atomik, scanner Lua di launcher.
- **ASI eksperimental:** API plugin native ber-versi (opsional, kompatibel dengan `InitializeASI`), plugin PoC (OFF),
  ASI Compatibility Inspector. `.asi` Windows tetap tidak didukung.

## Catatan
- Semua fitur diuji otomatis di PC (host); perilaku di HP: lihat `docs/DEVICE_TEST_CHECKLIST.md`.
- Panduan: `docs/PANDUAN_LAUNCHER.md`.
