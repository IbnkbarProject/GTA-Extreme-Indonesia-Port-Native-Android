# Panduan Launcher — GTA Extreme Indonesia EOL (End of Life) · build 62

### Plugin dan skrip

Di **Mods & Engine**, pindai ulang setelah memasang mod. Periksa format dan ABI sebelum mengizinkan
plugin dari sumber tepercaya. Berkas ASI Windows tetap bisa muncul di daftar meskipun tidak bisa
dijalankan. Untuk mencoba **Bullet Time** bawaan, aktifkan di halaman ASI, mulai ulang game lalu
tahan F8 saat bermain bebas. Lepaskan F8 untuk kembali ke kecepatan biasa.

Simpan skrip Lua dalam bentuk source di folder `moonloader` instalasi aktif. Jika skrip berhenti,
periksa `moonloader/moonloader.log` untuk nama skrip dan alasan. Cek [tabel MoonLoader](MOONLOADER_COMPATIBILITY.md)
dan [panduan plugin native](ASI_COMPATIBILITY.md) untuk batas kompatibilitas setiap fitur.

### Lebar gambar dan warna mobil

Di Settings → Graphics, aktifkan Widescreen fix. Setel **Lebar tampilan 3D** ke 110% untuk
membuat objek sedikit lebih lebar, atau ke 100% untuk proporsi semula. Geser ke kiri untuk merampingkan.
Semakin lebar objek, semakin sedikit area samping yang tampak. Ukuran tombol sentuh tetap.

Aktifkan Reflections untuk memakai **Cahaya cat kendaraan**. Nilai 100% memakai tambahan cahaya PC
untuk material mengilap dan 0% mengembalikan pencahayaan v56. Pengaturan ini berlaku untuk semua instalasi
di launcher. Warna dasar tetap berasal dari data game atau mod. Tekan Apply & Save lalu buka game kembali.

### Klik mouse dan shortcut

Di QWERTY, LMB dan RMB mengapit baris huruf Q sampai P. Di NUM/FN keduanya ada di kanan F12.
LMB mengirim klik kiri dan RMB klik kanan. Aksi mengikuti pengaturan kontrol di game.
Tekan lama untuk menahan tombol, atau gunakan TAHAN dan ketuk tombol itu lagi untuk melepas.
Untuk tombol melayang, ketuk **+PIN**, isi `LMB`, `RMB`, `RMB+X`, `RMB+C`, `CTRL+LMB` atau
`RMB+LMB`, lalu ketuk **Tambah**. Label boleh dikosongkan. Tanda + menekan tombol bersamaan.
Gerakkan kamera seperti biasa dengan sentuhan. Tombol ini tidak memindahkan kursor.

Panduan singkat fitur launcher baru. HOME tidak berubah: tiga kartu bergambar (gambar utama, MODS, SETTINGS), tombol
Telegram / YouTube / Donate Me / PLAY. Semua fitur baru ada di dalam MODS dan SETTINGS.

> Status: fitur di bawah sudah diuji otomatis di PC (test host). Perilaku di HP belum diverifikasi — lihat
> `docs/DEVICE_TEST_CHECKLIST.md`.

## 1. Game Library (SETTINGS › GENERAL › GAME › GAME LIBRARY)

- Menyimpan beberapa instalasi game (misalnya GTA EI v7.1 dan GTA SA clean). Folder v1.0.4 otomatis menjadi instalasi
  pertama.
- **ADD GAME** (pilih folder) atau **AUTO DETECT** (mencari folder game di penyimpanan). Tiap kartu menampilkan cover,
  status kompatibilitas, ukuran folder, waktu main, dan terakhir dimainkan.
- PLAY selalu memakai instalasi aktif. Bila foldernya hilang (dihapus, SD dilepas), PLAY membuka Game Library;
  **LOCATE MISSING** menunjuk folder barunya. **HAPUS DARI LIBRARY** hanya menghapus dari daftar, file tidak disentuh.
- Save, HUD, mod, CLEO dan MoonLoader tetap di folder masing-masing instalasi, jadi tidak tercampur.

### Status kompatibilitas folder

| Status | Arti | Yang dilakukan |
|---|---|---|
| Compatible | `models/gta3.img`, `data/gta.dat` dan file data utama ada | Siap dimainkan |
| Warning | File wajib ada, tetapi sebagian file lain tidak (`data/default.dat`, `anim/ped.ifp`, `anim/cuts.img`, `text/american.gxt`, `models/fonts.txd`, `audio/config/bankslot.dat`) | Bisa dicoba; lengkapi file yang disebut bila ada masalah |
| Missing Required Files | `models/gta3.img` atau `data/gta.dat` tidak ada | Pilih folder yang benar atau salin ulang data PC |
| Unsupported Data Layout | Data versi mobile (`texdb/`) | Port ini membaca data GTA SA **PC**, bukan data GTA SA Android |
| Permission Required | Folder ada, isinya tidak bisa dibaca | Berikan izin penyimpanan (GRANT STORAGE ACCESS) |
| Folder Not Found | Folder hilang / SD dilepas | LOCATE MISSING atau HAPUS DARI LIBRARY |

`gta_sa.exe` tidak diperlukan. Nama file tidak peka huruf besar/kecil, seperti di PC.

`port.log` sekarang ditulis di folder instalasi yang dimainkan, dan ABOUT › KIRIM PORT.LOG mengirim log instalasi aktif.

## 2. Kelola Mod (MODS › KELOLA MOD)

### Install Mod (ZIP / RAR / 7Z)
1. **INSTALL MOD (ZIP/RAR/7Z)** → pilih file arsip.
2. Launcher memindai isi arsip (tanpa menjalankan apa pun): jenis mod, tujuan file, konflik, dan kebutuhan CLEO+ /
   NewOpcodes untuk setiap skrip `.cs`.
3. Konfirmasi. File diekstrak ke area sementara, diperiksa, lalu dipindahkan sekaligus.
- Arsip dengan path berbahaya (`..`, path absolut, symlink), terenkripsi, atau rusak ditolak dengan pesan jelas.
- Folder save (`user/`), data launcher (`.gtaind/`) dan `modloader.ini` tidak pernah ditimpa. File asli game hanya
  ditimpa setelah konfirmasi dan dicadangkan dulu.
- Skrip dan plugin baru (`.cs`, `.lua`, `.so`/`.asi`) menunggu **IZINKAN** sebelum dijalankan.

### Mod Terpasang
Daftar mod yang dipasang lewat installer: **LIHAT FILE**, **COPOT** (hanya file milik mod itu yang belum berubah;
file asli yang ditimpa dikembalikan), riwayat.

### Profil & Konflik
- Profil memakai mekanisme `profile` di `modloader.ini`. **BUAT PROFIL**, **IMPOR**, **PULIHKAN**; per profil:
  Aktifkan, Lihat urutan & konflik, Duplikat, Ganti nama, Ekspor ke file, Hapus.
- Daftar konflik antar pack (file yang sama, model DFF/TXD, ID model IDE, skrip CLEO/Lua duplikat), dibedakan pasti dan
  kemungkinan. **SALIN DAFTAR KONFLIK** untuk laporan.

### Plugin & Kompatibilitas
- **BUILT-IN SYSTEMS:** CLEO, CLEO+ (kompatibel, sebagian), NewOpcodes (sebagian), IniFiles, FileSystemOperations,
  IntOperations, MoonLoader, ModLoader — beserta jumlah perintah yang didukung.
- **INSTALLED PLUGINS / SCRIPT SYSTEMS:** setiap ASI, CLEO dan Lua dengan statusnya. Status "Loaded/Running/Error"
  hanya dari sesi game terakhir; selebihnya hasil analisis statis.
- **IZINKAN / NONAKTIFKAN:** pilihan disimpan di `.gtaind/plugins.conf`. File tidak diganti nama atau dihapus.
  File yang berubah sejak diizinkan harus diizinkan lagi.
- **SALIN LAPORAN KOMPATIBILITAS** untuk dikirim ke developer.

### MoonLoader (Lua)
- Skrip `moonloader/*.lua` dengan putusan scanner (paling tinggi "Potentially Compatible"), status sesi terakhir, DETAIL.
- Sakelar **Lua ImGui (EKSPERIMENTAL)**: subset kecil ImGui untuk skrip yang memakainya. Default OFF.
- Daftar API lengkap: `docs/MOONLOADER_COMPATIBILITY.md`.

### ASI (Eksperimental)
- Inspector header plugin `.so`/`.asi`: ELF native (dimuat setelah IZINKAN) atau Windows PE (tidak pernah dimuat;
  padanan bawaan ditampilkan bila ada, misalnya IMFX, RadarRect, Widescreen Fix).
- Sakelar **Plugin PoC GTA IND (EKSPERIMENTAL)**: contoh plugin teks HUD + FPS. Default OFF.
- (v56) Tiap baris ASI menampilkan **Status** (Native Android, Adapter native, Sebagian, Terdeteksi saja, PE Windows
  tidak didukung, Diblokir Safe Mode, …) dan kolom Terdeteksi / Kompatibel / Aktif / Dimuat / Diverifikasi runtime.
  DETAIL menampilkan DLL, fungsi yang diimpor, "Dibuat untuk" (DirectX 9, ImGui, SA-MP, …) dan SHA-256.
- (v56) **cacmods.asi** yang dikenali: tombol **PENGATURAN CACMODS** (per instalasi, OFF bawaan): cuaca, jam + kunci
  jam, Thermal Vision (eksperimental), Damage Informer, Live FPS. File `.asi` tidak dijalankan; fiturnya dibuat native
  oleh game. Di game: CHEAT MENU › tab **Cacmods**. Tidak berjalan di Safe Mode. Fake FPS, Y-Axis Fix dan Auto Bike
  Spam tidak tersedia.
- Detail: `docs/ASI_COMPATIBILITY.md`.

## 3. Save Manager (SETTINGS › GENERAL › GAME › SAVE MANAGER)

- Kategori: save game, DYOM, HUD, profil mod, konfigurasi MoonLoader, pengaturan game.
- **BACKUP SEMUA**, **BACKUP KATEGORI**, **IMPOR ZIP**; tiap cadangan: **PULIHKAN**, periksa integritas, ekspor ZIP,
  hapus.
- Backup otomatis: MATI / SETIAP MAIN (default) / HARIAN, menyimpan 3/5/10 cadangan terakhir.
- Pemulihan selalu membuat cadangan file yang akan ditimpa lebih dulu, dan ditolak saat game sedang berjalan.

## 4. Crash Recovery (SETTINGS › GENERAL › GAME › CRASH RECOVERY)

- Setiap sesi dicatat: normal, crash, gagal mulai, diduga crash, dimatikan Android.
- Setelah 2 kegagalan berturut, PLAY menawarkan: jalankan lagi, **MAIN DENGAN SAFE MODE** (satu sesi tanpa plugin,
  CLEO dan Lua tambahan), **PULIHKAN PROFIL BAIK**, **LAPORAN CRASH**, **EKSPOR LOG DIAGNOSTIK**.
- Safe Mode hanya berlaku untuk satu sesi; tidak ada file yang dihapus.

## 5. Grafis & Performa (SETTINGS › GRAPHICS)

- **PERFORMANCE PRESET:** AUTO (dipilih dari RAM, layar dan GPU; default untuk instalasi baru), KENTANG (FPS),
  SEIMBANG, TINGGI, CUSTOM. Pengaturan lama dari v1.0.4 tidak diubah.
- **Adaptive quality (EKSPERIMENTAL):** default OFF.
- **PERFORMANCE MONITOR:** MATI / FPS SAJA / RINGKAS / DETAIL, posisi, ukuran, opasitas, interval, **SALIN LAPORAN
  TERAKHIR**. Metrik yang tidak bisa diukur ditulis N/A.
- **KECERAHAN (build 56):** nilai yang sama dengan menu game *Display Setup › Brightness* (gamma ramp PC), per
  instalasi, tersimpan di `user/gta_sa.set` instalasi itu.
  - **ORIGINAL PC** = default game 256.
  - **CUSTOM** = geser 0–384.
  - **RESET KE DEFAULT GAME** = kembali ke 256.
  - Ditulis hanya saat APPLY & SAVE setelah digeser; pengaturan lama tidak disentuh.
  - Bila game belum pernah membuat `gta_sa.set`, nilai dipakai saat game dibuka lalu disimpan game sendiri.
  - Ini bukan kecerahan layar Android dan tidak butuh izin.
  - Detail teknis dan cara membandingkan dengan PC: `docs/GRAPHICS_PARITY.md`.

## 6. Kontrol

- Keyboard in-game: **QWERTY** dan **NUM/FN** (mode RINGKAS lama otomatis menjadi QWERTY). Y/N DYOM tetap di QWERTY.
- Floating shortcut tanpa batas jumlah. Satu kolom input: `STM` / `NEONON` (urutan huruf), `Z` (satu tombol),
  `SHIFT+F` (kombinasi). Tombol baru ditempatkan di ruang kosong; tombol lama tidak bergeser.
- HUD Mobile + sepeda: tombol lompat (bunny hop) = L1.
- build 56 **ATUR POSISI TOMBOL › TOMBOL KONTEKS**: baris kedua editor (TEMPUR, JETPACK, PARASUT, SNIPER, KAMERA,
  RENANG, PERCAKAPAN, MOBIL, MOTOR, SEPEDA, KHUSUS, TANK, HELI, PESAWAT) menampilkan tombol kontekstual momen itu di
  atas layout konteksnya. Tombol konteks (bingkai oranye) bisa digeser dan diubah ukurannya. Tombol layout utama
  diredupkan dan tidak bergeser.
  - Tempat yang tidak valid ditolak. Tempat valid berada di separuh kanan, tidak menutupi tombol lain, HUD, minimap,
    atau notch.
  - Bila nanti tempat itu tertutup (misalnya tombol utama dipindah), tombol konteks kembali ke tempat otomatis.
  - RESET pada tombol konteks hanya mengembalikan tombol momen itu.
  - SIMPAN menyimpan semuanya, termasuk ke `hud_layout.ini`.
- build 56 **BENTUK MINIMAP** (SETTINGS › MODS › NATIVE ENGINE MODS): OTOMATIS / BULAT / KOTAK per instalasi
  (lihat `docs/RADAR_SHAPE.md`).
- `hud_layout.ini` naik ke schema 2 secara otomatis satu kali. Salinan lama disimpan sebagai `hud_layout.v1.bak` di
  folder `user/`. Semua posisi, ukuran, shortcut dan ukuran peta tetap sama.

### Format floating shortcut

| Ketik | Jenis | Contoh perilaku |
|---|---|---|
| Satu nama tombol | Tombol tunggal | `Z`, `F`, `ENTER`, `NUM5` |
| Nama tombol dipisah `+` | Kombinasi (ditekan bersamaan) | `SHIFT+F`, `CTRL+P`, `S+T+M`, `Y+N` |
| Huruf/angka tanpa `+` | Urutan (diketik satu per satu, untuk cheat) | `STM`, `NEONON`, `HESOYAM` |
| Nama tombol dipisah spasi | Urutan tombol | `UP DOWN LEFT` |

Label opsional ditampilkan di tombol. Tombol bisa di-PIN, ditahan (TAHAN), digeser, dan dihapus. Shortcut yang dibuat di
versi lama tetap memakai jenis yang tersimpan.
- Kartu MUSIC & LOG dihapus; kirim log lewat ABOUT › KIRIM PORT.LOG.

## 7. Rekomendasi HP entry-level (RAM ≤ 3 GB, GPU kelas Mali-G52/Adreno 610 ke bawah)

- Biarkan preset **AUTO**, atau pilih **KENTANG (FPS)** bila masih patah-patah.
- RESOLUTION SCALE 60–75 %, TRAFFIC LOW, bayangan OFF, texture cap 256 untuk RAM 2 GB.
- SHADOWS di Graphics atau Bayangan di dalam game. OFF mematikan proyeksi bayangan mesin game. LOW memakai bayangan kontak ringan di kaki karakter dan di bawah kendaraan. HIGH memakai kamera bayangan dan detail penuh. Warna gelap yang sudah ada pada tekstur tetap terlihat. Memilih mode lain secara manual di dalam game menonaktifkan preset AUTO.
- Adaptive quality tetap OFF (eksperimental).
- Performance Monitor hanya saat perlu (mode FPS SAJA paling ringan); OFF berarti tanpa kerja tambahan.
- Batasi skrip CLEO/Lua berat; nonaktifkan yang tidak dipakai lewat Plugin & Kompatibilitas.
- Hasil di perangkat nyata belum diukur (PENDING DEVICE TEST): kirim port.log bila performa memburuk.

## 8. Troubleshooting

| Masalah | Coba |
|---|---|
| PLAY membuka Game Library | Folder instalasi aktif hilang: LOCATE MISSING atau pilih instalasi lain |
| Game keluar sendiri berulang | Ikuti dialog pemulihan: MAIN DENGAN SAFE MODE, lalu nonaktifkan mod/plugin terbaru atau PULIHKAN PROFIL BAIK |
| Skrip/plugin baru tidak jalan | Belum diizinkan: buka Plugin & Kompatibilitas › IZINKAN. Di Safe Mode memang tidak dijalankan |
| Skrip CLEO berhenti sendiri | Cari `[cleo-ext] … status=unsupported` di port.log; cek perintahnya di `docs/CLEO_EXTENSIONS_COMPATIBILITY.md` |
| Lampu sein tidak muncul | Pastikan `turn_indicators2.1.cs` ikut terpasang (bukan hanya `cleo_text/*.txt`); port.log menulis `text without script` bila `.cs` tidak ada |
| Layar hitam di DYOM | Kirim port.log: cari `[dyom-model]` dan `faded to black` |
| Arsip mod ditolak | Pesan menyebut alasannya: terenkripsi, rusak, terlalu besar, path berbahaya, atau ruang kosong kurang |
| Skrip Lua tidak jalan | Lihat DETAIL di MoonLoader (Lua): modul/FFI yang tidak didukung, atau error di sesi terakhir |
| Tombol layar macet | Pause lalu lanjut; kirim port.log bila terulang |
| Lapor bug | ABOUT › KIRIM PORT.LOG (log instalasi aktif) atau CRASH RECOVERY › EKSPOR LOG DIAGNOSTIK |

## 9. Batasan yang perlu diketahui

- `.asi`, `.dll` dan `.cleo` Windows tidak bisa dijalankan di Android.
- CLEO+ dan NewOpcodes hanya sebagian (daftar per perintah: `docs/CLEO_EXTENSIONS_COMPATIBILITY.md`). Perintah yang tidak
  didukung menghentikan skrip dengan catatan di port.log, tanpa hasil palsu.
- MoonLoader memakai Lua 5.1 (bukan LuaJIT): skrip dengan FFI, SA-MP atau mimgui penuh tidak didukung.


## Kontrol dan tampilan build 61

- Gerakkan mouse di menu untuk menampilkan panah sistem. Dalam permainan, mouse mengendalikan kamera. Setelah mouse terdeteksi, tekan **Pause/Break** untuk berganti antara kamera dan kursor bebas. Keyboard layar juga punya tombol **KURSOR** di dekat **+ PIN**. Sentuh layar untuk kembali ke kontrol jari. Mode kamera 360° memerlukan dukungan pointer capture Android.
- Di **CLEO → Utama → Dunia game**, pilih skin dengan mengetik nama atau ID. Pilih **Kembali ke CJ** untuk memulihkan karakter. Gunakan di luar misi saat berjalan kaki. Pilih cuaca **Otomatis** untuk kembali mengikuti game. Pilihan waktu baru diterapkan saat mengetuk **Terapkan waktu**.
- Di **CLEO → Auto**, tombol bersyarat muncul terpisah. Nama jurus Saitama mengikuti panduan paket yang dikenali. Satu tombol bisa terbaca oleh beberapa mod aktif sekaligus. Gunakan shortcut melayang untuk aksi yang perlu ditahan.
- Di **Custom HUD**, atur **Parasut** untuk terjun bebas dan **Kanopi** untuk pengereman. Analog kiri ke atas membantu meluncur. Di pengaturan bentuk minimap, pilihan **Otomatis** mengikuti data instalasi saat game dibuka.
