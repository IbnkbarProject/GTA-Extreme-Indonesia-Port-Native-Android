# Checklist tes HP nyata — EOL (End of Life) · build 67

## Build 67 - perlu uji ARM64 dan ARMv7

- [ ] Uji launcher pada layar pendek dan lebar. Periksa ukuran tombol, halaman pertama/tengah/terakhir diagnosis dan tombol nonaktif. Pastikan halaman tetap dapat digulir.
- [ ] Periksa tahap pindai, terminal tanpa model, tahap muat model dan analisis dengan Lite/Pro. Ulangi dengan model yang sudah di RAM. Coba Batal, Back, minimalkan aplikasi, buka lagi, timeout, dan PLAY.
- [ ] Dengan data uji dan RZL Trainer 5.0.1, cek log sesi baru untuk resolusi fungsi versi, pemilihan bahasa, F2, Ctrl+R, tutup lalu buka kembali. Pastikan Ctrl+C tetap memanggil Cheat Indonesia. Ulangi dengan dan tanpa file CLEO+.cleo opsional. Periksa kegagalan opcode berikutnya dan perilaku save terpisah.

## Build 66 - perlu uji ARM64 dan ARMv7

- [ ] Buka Mods & Engine > Diagnosis & Perbaikan Mod. Coba filter, navigasi halaman, ganti instalasi dan pindai ulang. Pastikan hasil lama tidak tertukar.
- [ ] RZL Trainer 5.0.1 di CLEO dengan izin aktif. Setelah PLAY dan kembali ke launcher, cek penyebab pertama 0AA2, CLEO.asi. Ctrl+C tetap untuk Cheat Indonesia. Menonaktifkan skrip harus memberi informasi kebijakan, bukan menampilkan error lama sebagai penyebab saat ini.
- [ ] Coba Lua dengan modul hilang dan versi yang sudah dipulihkan. Pastikan hasil sesi lama diberi label dan rekomendasi berubah setelah PLAY. Uji DYOM dengan salinan slot kosong di instalasi uji dan konflik pack di profil terpisah.
- [ ] Tanpa model, pada ARMv7 atau RAM kurang, langkah dasar tetap tersedia. Pada ARM64 dengan model aktif, cek rekomendasi tanpa koneksi, pindah halaman saat inferensi dan PLAY ketika sibuk. Tidak ada penulisan mod atau save oleh diagnosis.

- [ ] Upgrade dari 65 dengan sakelar salju sebelumnya aktif. Tidak ada menu, jejak atau permukaan salju. File pengguna tetap ada, adaptor HUD dan AI tetap tersedia.
- [ ] Bandingkan ketebalan empat sisi bar darah, zirah dan napas pada isi penuh, separuh dan hampir habis. Uji resolusi 540p, 720p, 1080p dan HUD native. Periksa juga mode V HUD di bawah radar.
- [ ] Cek pot veg_palmkb1 dan veg_palmkb7 siang/malam, jauh-dekat dan setelah keluar area lalu kembali. Daun bertekstur dan celah transparan, warna pot tidak berubah. Cek log [txd] dan pastikan tidak ada kegagalan streaming. Uji GTA Clean serta paket mod dengan TXDP eksplisit.

## Build 64 · perlu uji ARM64 dan ARMv7

- [ ] Plugin PE tanpa adaptor hanya terdeteksi. Periksa bahwa status tidak mengklaim aktif atau dimuat meskipun diizinkan.
- [ ] Android 8+ dengan GTA PC terpisah. Batalkan pratinjau, lalu salin plugin tepercaya, bandingkan file, ulangi dengan tujuan sama dan dengan konflik. Tolak folder game aktif, EXE salah dan plugin x64.
- [ ] Uji saat Winlator belum terpasang dan sudah terpasang. Buka container terpisah, verifikasi plugin lewat log game PC dan efeknya. Uji PLAY native tetap independen.

## Build 63 · perlu uji ARM64 dan ARMv7

- [ ] Perbarui dari EOL 62. Ulangi rute lalu lintas padat, penumpang NPC dan polisi dengan set mod yang sama.
- [ ] Pasang `moonloader/ejecucion.lua` dan `moonloader/resource/`. Dekati NPC hidup di darat tanpa kendaraan,
  tangan kosong sekitar 1 m. Ketuk Q sekali. Periksa animasi, kontrol setelah aksi, cooldown, Q jauh dari NPC,
  senjata api dengan dan tanpa peluru, log kesalahan, serta tidak ada aksi sewaktu DYOM menerima teks.
- [ ] Uji HUD V dengan dan tanpa radar, saat berenang dan dalam Safe Mode. Cek warna, posisi dan bar ganda.
- [ ] Cek kamera bahu, Z/X, sniper, masuk kendaraan dan tabrakan kamera dekat tembok.
- [ ] Uji kedua profil contoh, pergantian instalasi, perubahan hash, lepas profil dan Safe Mode.

## Build 62 · uji di ARM64 dan ARMv7

- [ ] Update dari build 61. Periksa label EOL di HOME, About, laporan log dan info aplikasi Android.
- [ ] Ulangi pemuatan HUD GTA 5 dengan paket yang memicu crash. Mulai permainan baru dan muat ulang save beberapa kali. Periksa log reset Lua dan keberadaan pesan FORTIFY. Periksa juga apakah HUD benar-benar tampil.
- [ ] Jalankan skrip Lua dengan tabel lemah, callback gambar dan `wait(-1)`. Periksa log per skrip setelah reset.
- [ ] Pasang plugin ELF sesuai ABI di paket modloader. Pastikan tidak aktif sebelum diizinkan, hanya dimuat sekali setelah izin, dan tidak berjalan saat paket nonaktif atau Safe Mode.
- [ ] Pastikan ASI PE Windows ditandai tidak didukung. Uji Bullet Time bawaan saat OFF dan ON setelah restart. Cek tahan/lepas F8, pause, kembali bermain, serta prioritas perubahan waktu misi.

## Build 61 · uji perangkat masih diperlukan

- [ ] Buka menu utama, Pause, Opsi, Peta, CHEAT, CLEO dan Pengaturan dengan jari saja. Jangan tampilkan panah. Gerakkan mouse dari bilah status ke menu lalu ketuk layar. Pastikan satu panah muncul saat mouse dipakai dan hilang saat layar disentuh.
- [ ] Coba mouse USB dan Bluetooth di Android 10–16, termasuk HyperOS. Uji hover, klik satu kali, drag slider dan roda pada peta serta daftar CLEO. Ulangi pada layar penuh dan 4:3. Cek tepi layar dan posisi sasaran.
- [ ] Putar kamera 360°, tahan LMB/RMB lalu buka Pause, lepas, lanjutkan, pindah aplikasi dan kembali. Cek tidak ada tembakan atau gerakan tersisa. Uji Pause/Break sesudah memakai mouse serta tombol KURSOR di keyboard layar. Klik HUD, shortcut, toolbar dan dialog. Pastikan kamera tidak bergerak dalam mode bebas. Uji kembali dengan jari dan gamepad.
- [ ] Periksa tombol saat jetpack, berenang dekat/jauh kendaraan, jatuh bebas, kanopi, bidikan sniper, kamera, tendangan dan masuk mobil. Cocokkan dengan editor, pindah dan ubah ukuran, simpan dan buka ulang. Cek juga posisi tombol tambahan dan kontrol klasik.
- [ ] Saat kanopi terbuka, bandingkan meluncur netral dan analog ke atas di 30/60 FPS, belok sambil mengerem, lalu mendarat. Pastikan tidak ada dorongan saat di tanah, air, menu atau cutscene.
- [ ] CLEO → Utama → Dunia game pada data ori dan EI. Cari skin dengan nama/ID, pulihkan CJ, ubah cuaca dan waktu, coba batal dan buka keyboard. Roda gigi saat main harus tembus pandang. Pengaturan melalui Pause tetap seperti sebelumnya.
- [ ] AUTO → Saitama. Coba STM, STD, angka 0–9, Z+1, Shift+W, Space+C dan shortcut. Cek paket lain, konflik tombol dan paket nonaktif. Deteksi tombol belum membuktikan semua opcode jurus bekerja.
- [ ] Bandingkan HUD asli, FSR 540p dan 1080p pada sudut kamera yang sama, fokus pada pagar, pohon, garis terang dan aspal. Catat FPS dan panas. Periksa bingkai radar kotak dan bulat di 70–185%, lalu pilih Otomatis dan ganti instalasi dengan hud.txd berbeda.

## Build 57 — menunggu tes HP

- [ ] Pada 5033D pilih High dan Reflections aktif. Parkir taksi, kunci cuaca dan waktu pukul 06.46.
      Gunakan save, posisi kamera dan arah matahari yang sama. Bandingkan 0%, 50% dan 100% dengan restart game.
      Periksa bodi, kaca, lampu, mobil hangus, kondisi malam dan interior. Catat baris [display] di port.log.
- [ ] Ulangi dengan Reflections mati. Pastikan effective=0% dan tampilan v56 tetap bisa dipilih.
- [ ] Coba lebar 80%, 100%, 110% dan 135% pada 16:9 dan 20:9. Cek radar, scope, bidikan, cutscene,
      posisi tombol dan editor HUD. Matikan Widescreen fix, aktifkan lagi, cek Cancel serta Restore Defaults.

## Tambahan build 56 — menunggu tes HP

- [ ] QWERTY dan NUM/FN. Cek LMB/RMB, ketukan singkat, tahan, TAHAN, lepas, aim dan tembak menurut binding.
- [ ] +PIN. Simpan LMB, RMB, RMB+X, RMB+C, CTRL+LMB dan RMB+LMB. Periksa lagi setelah restart.
- [ ] Tahan RMB di keyboard dan tekan RMB+X melayang sambil berjalan. Lepas bergantian termasuk dua shortcut yang berbagi tombol.
- [ ] Pakai mouse fisik bersamaan, coba sniper toggle, ganti senjata, pause/resume dan sembunyikan HUD. Tidak boleh ada input lengket.
- [ ] Cek skrip CLEO 0AB0 dan pembacaan tombol MoonLoader, termasuk saat tombol lain ditahan.
- [ ] Saitama di CPH2015. Pakai data, cuaca, kamera dan batas FPS sama untuk v54 dan v56. Hindari perekam layar.
      Aktifkan Performance Monitor, ambil 10 detik diam lalu ulangi jurus klon tiga kali. Kirim port.log
      beserta waktu mulai dan akhir jurus. Cocokkan [anim-perf] dengan waktu frame dan jumlah ped.
      Cek ulang jumlah klon, damage dan durasi, lalu bandingkan dengan monitor mati.

Semua butir di sini **PENDING DEVICE TEST**: belum ada perangkat di sesi pengembangan. Tandai hasil per perangkat (model, Android, ABI) dan lampirkan `port.log` sesi itu.

## P01a — DYOM broken model recovery (REG-095…101)

**Paket uji:**
- [ ] DYOM5 asli (`MISTERI TEROWONGAN CASABLACA`, MPACK5) di GTA EI v7.1, yang memakai bmyap kosong. Aktor #2 dan #12 muncul sebagai male01; objective berlanjut; tidak ada layar hitam permanen.
  - log: `[dyom-model] original=16 state=terminal_broken`, `fallback=7 state=requested`, `effective=7 state=loaded`, `effective=7 state=created`.
- [ ] Ulangi di MPACK9 (`DESIGN YOUR OWN MISSION REd`).
- [ ] DYOM7 lama (bila ada) untuk aktor #7/#24. DYOM7 baru sebagai kontrol: tidak ada baris `[dyom-model]`.

**Varian instalasi:**
- [ ] Replacement BMYAP valid lewat ModLoader: aktor tampil sebagai BMYAP asli dan tidak ada `[dyom-model]`.
- [ ] GTA SA clean: tidak ada `[dyom-model]`.

**Ketahanan:**
- [ ] Restart misi berulang (3×) dan New Game → DYOM lagi. Tidak ada crash, dan aktor tetap muncul.
- [ ] Keluar DYOM → story: tidak ada model yang tertukar di story.
- [ ] Background/resume saat menunggu aktor.
- [ ] Player skin DYOM = model rusak (pilih 16): player memakai male01, tidak crash.

**Perbandingan:**
- [ ] A/B RAM, frame time, dan streaming dibandingkan v54 di misi yang sama.

## P01 — Bug tester v54

**FIX 5 — Bunny hop sepeda (REG-104).** HUD GTA Mobile.
- [ ] Model kendaraan: BMX 481, Bike 509, Mountain Bike 510, dan kendaraan mod bertipe BMX.
- [ ] Tap cepat: lompat kecil.
- [ ] Tahan lalu lepas: lompatan lebih tinggi. Lompatan terjadi saat dilepas.
- [ ] Kombinasi multi-touch: pedal + jump, lalu steering + pedal + jump.
- [ ] Spam jump: tidak ada lompat beruntun yang tidak wajar.
- [ ] Saat di udara: tidak bisa lompat lagi sampai roda menyentuh tanah (aturan engine).
- [ ] Turun sepeda sambil menahan tombol: tidak ada L1 macet, dan phone/stats tidak muncul sendiri.
- [ ] Pause/resume dan focus loss saat menahan tombol: tidak ada lompatan tak disengaja.
- [ ] Custom HUD lama (posisi tombol sepatu yang dipindah di v54): posisinya tetap.
- [ ] Layout PlayStation: perilaku sama seperti v54.
- [ ] Mobil dan motor: R1 tetap handbrake.
- [ ] Toggle Scope Sniper dan L1 phone/stats saat berjalan kaki tetap berfungsi.

**00FE (REG-102).** Mod `bukit` (bila ada) / New Game dengan CLEO yang memanggil LOCATE_CHAR sebelum player ada: tidak crash.

**Fingerprint (REG-103).** Baris kedua tiap sesi port.log berbentuk `[session] gtaind EOL (62), build …, abi …`.

**Sein (REG-105).** Pasang `Lampu sen.rar` apa adanya:
- [ ] port.log menulis `text without script: …turn_indicators2.1.txt` bila `.cs` tidak ada.
- [ ] Setelah `.cs` dipasang, script ada di daftar `found` dan lampu sein menyala.
- [ ] Bila ada mod yang di-disable, port.log menulis `modloader: disabled: <nama>`.

**Neon (REG-106).** Ketik NEONON di kendaraan, lalu cek port.log untuk:
- `neon_by_DK22 tests cheat …`
- `cheat … matched`
- apakah neon menyala.

**Cutscene bandara (REG-071/072).** New Game:
- [ ] Kirim port.log yang memuat blok `[cutscene-model] …` (start dan 2 s).
- [ ] Apakah CJ dan NPC terlihat? Uji pada perangkat Houdini (5033D) dan HP ARM native.

**rqDeleteTexture (REG-084).** Bermain dengan v55 di V2507 (skin_o + masjid): tidak crash. Baris `[session]` harus menunjukkan 55.

## P02 — Performa entry-level

**AUTO (REG-110).**
- [ ] Instalasi baru: GRAPHICS menunjukkan chip AUTO dengan alasan (RAM/GPU).
- [ ] Setelah sesi pertama, pilihan AUTO memakai GPU dari port.log.
- [ ] Upgrade dari v54 dengan preset tersimpan: preset tidak berubah.
- [ ] Mengubah satu knob mengubah chip menjadi CUSTOM atau preset terkait.

**A/B v54 vs v55 di HP entry-level (REG-107).**
- [ ] Bandingkan baris `[stream] catch-up … overshoot` (harus jauh lebih kecil) dan `[perf] fps`.
- [ ] Bandingkan stutter saat berkendara cepat.
- [ ] Pop-in tidak lebih buruk.

**Adaptive quality (REG-108).**
- [ ] Default OFF: port.log menulis `[perf] adaptive quality (experimental): off`.
- [ ] Bila dinyalakan, catat baris level, stutter, dan pop-in. Saat cutscene/menu/DYOM tidak boleh ada perubahan.

**Log save (REG-109).** Buka dan tutup menu Load beberapa kali: baris `slot N` hanya muncul sekali per perubahan.

## P03 — Keyboard 2 mode dan shortcut tanpa batas

**Keyboard (REG-111).**
- [ ] Upgrade dari v54 dengan mode RINGKAS: panel terbuka sebagai QWERTY.
- [ ] Posisi panel, HUD, dan shortcut tidak berubah.
- [ ] Header hanya berisi QWERTY | NUM/FN tanpa ruang kosong (1920×1080, 2400×1080, 1600×720, 1280×720, notch).
- [ ] DYOM: Y/N menjawab menu, dan saat mengetik judul hanya mengetik huruf.
- [ ] Badge KETIK DYOM terlihat.

**Dialog + PIN (REG-112).** Satu kolom input. Coba STM, NEONON, Z, SHIFT+F, NUM5, Y+N, CTRL+P.

**Jumlah dan simpan (REG-113).**
- [ ] Tambah 17, 32, dan 100 shortcut.
- [ ] Restart game, lalu backup/restore HUD: semua kembali.
- [ ] Hapus tombol pertama, tengah, dan terakhir, lalu tambah lagi.
- [ ] Tidak ada tombol macet setelah notifikasi/telepon (ACTION_CANCEL) atau pause.

**Penempatan (REG-114).** Tombol baru tidak menumpuk selama masih ada ruang. Tombol lama tidak bergeser.

**MUSIC & LOG (REG-115).**
- [ ] Kartu MUSIC & LOG tidak ada lagi.
- [ ] Lapor Bug di ABOUT tetap mengirim log.
- [ ] Musik di User Tracks tetap terputar di radio User Track Player.

## P04 — Game Library & multi-instalasi (REG-116…)

- [ ] Upgrade dari v1.0.4: folder lama menjadi instalasi pertama, PLAY langsung jalan.
- [ ] Tambah instalasi kedua (GTA SA clean), lalu A → B → A: save, HUD dan mod tidak tercampur.
- [ ] Cover, ukuran folder (async), waktu main dan terakhir dimainkan.
- [ ] Folder aktif dihapus / SD dilepas: PLAY membuka Game Library, tidak ada fallback diam-diam.

## P05 / P05b — Plugin Manager, CLEO+ / NewOpcodes

- [ ] Plugin/CLEO/Lua baru: dialog izin saat PLAY; yang ditolak atau dinonaktifkan benar-benar tidak jalan.
- [ ] `.gtaind/runtime_status.json` tertulis di folder game; laporan kompatibilitas bisa disalin.
- [ ] 0D52 lampu, 0D5C/0D5D damage lampu, cuaca 0E05/0E07, list di skrip nyata; `[cleo-ext]` untuk perintah unsupported.
- [ ] MPACK5/9 READ_FILE tetap jalan; `CLEO+.cleo` Windows tidak dijalankan.

## P06 — Installer ZIP/RAR/7Z

- [ ] INSTALL MOD `Lampu sen.rar` lewat SAF; sein muncul setelah diizinkan di PLAY.
- [ ] 7z/ZIP besar di HP entry-level (waktu, BATAL); COPOT mengembalikan file asli.

## P07 — Profil mod & konflik

- [ ] Ganti profil A → B → A: `modloader.img` tidak dipak ulang pada kunjungan kedua (`[modloader]` di port.log).
- [ ] Impor/ekspor profil via SAF; konflik `CLEO/` vs `cleo/` di penyimpanan case-sensitive.

## P08 — Save Manager & Crash Recovery

- [ ] Crash nyata menulis `.gtaind/crash.marker`; dialog pemulihan muncul setelah 2 kegagalan berturut.
- [ ] Dibunuh Android saat background tercatat "dimatikan Android", bukan crash.
- [ ] Restore save lalu save terbaca di game; ekspor/impor ZIP via SAF; waktu backup otomatis.

## P09 — Performance Monitor

- [ ] Angka overlay vs FPS counter lama; RSS dan streaming di HP entry-level.
- [ ] Overhead ON vs OFF (A/B frame time); posisi overlay vs notch dan sniper scope; SALIN LAPORAN.

## P10 — MoonLoader

- [ ] Skrip yang menggambar teks/kotak/garis/texture: posisi, skala, font di GLES.
- [ ] Tombol sentuh `gtaind.*`: posisi, multi-touch, dilepas saat pause / DYOM mengetik / scope / telepon.
- [ ] Widget `gtaind.ui` dan Lua ImGui (sakelar ON) di layar kecil.
- [ ] Overhead render dengan banyak skrip; skrip error berhenti sendiri tanpa mengganggu skrip lain.

## P11 — ASI eksperimental

- [ ] Default: Plugin PoC OFF, `libgtaind_poc.so` tidak muncul di status sesi.
- [ ] PoC ON: baris "GTA IND PoC  FPS n" di posisi `plugins/gtaind_poc.ini`, FPS bergerak, hilang saat pause/menu.
- [ ] PoC ON + Safe Mode: PoC tidak dimuat (`skipped safe_mode`).
- [ ] Plugin ELF pihak ketiga dengan `InitializeASI` saja tetap berjalan seperti v1.0.4.
- [ ] `.asi` Windows di folder game: tercantum "Windows PE", tidak dimuat, padanan bawaan tampil di ASI (EKSPERIMENTAL).

## P12 — Log per instalasi dan penerimaan end-to-end build 55

- [ ] REG-200: main instalasi A lalu B; `port.log` B ada di folder B, folder A tidak bertambah sesi B.
- [ ] REG-200: ABOUT › KIRIM PORT.LOG saat B aktif mengirim log B (bukan log yang lebih panjang).
- [ ] Folder instalasi tidak bisa ditulis: log jatuh ke folder default seperti v1.0.4.

### Penerimaan end-to-end (Bagian 12.1)

1. [ ] User v54 upgrade ke v55 (pasang di atas, tanpa uninstall).
2. [ ] HOME original tetap tampil.
3. [ ] Tiga kartu bergambar tetap tersedia.
4. [ ] Pergantian artwork masih berfungsi (8 s, crossfade 1,2 s).
5. [ ] Instalasi gtaind lama tetap tersedia (instalasi pertama di Game Library).
6. [ ] Save lama tetap tersedia.
7. [ ] HUD lama tetap tersedia.
8. [ ] Shortcut lama tetap tersedia.
9. [ ] Tambah shortcut otomatis (STM, NEONON, Z, SHIFT+F).
10. [ ] Jalankan New Game.
11. [ ] Verifikasi airport cutscene (kirim port.log: baris `[cutscene-model]`).
12. [ ] Verifikasi gameplay setelah intro.
13. [ ] Verifikasi scope sniper.
14. [ ] Verifikasi toggle scope.
15. [ ] Verifikasi Saitama.
16. [ ] Verifikasi DBALL Z.
17. [ ] Verifikasi turn indicators.
18. [ ] Verifikasi Neon.
19. [ ] Verifikasi DYOM (DYOM5: aktor BMYAP muncul, tanpa layar hitam).
20. [ ] Buka SETTINGS.
21. [ ] Tambahkan GTA SA Clean Indo.
22. [ ] Pilih instalasi kedua.
23. [ ] Kembali ke HOME original.
24. [ ] PLAY menjalankan instalasi kedua (port.log ada di folder instalasi kedua).
25. [ ] Pasang archive.
26. [ ] Compatibility scanner memeriksa mod.
27. [ ] Buat dua profile.
28. [ ] Ganti profile.
29. [ ] Conflict resolver mendeteksi collision.
30. [ ] Install Lua script.
31. [ ] MoonLoader mendeteksi dependency.
32. [ ] Aktifkan Lua script.
33. [ ] Simulasikan Lua error.
34. [ ] Pastikan script lain tetap berjalan.
35. [ ] Buat save backup.
36. [ ] Restore backup.
37. [ ] Simulasikan startup failure.
38. [ ] Jalankan Safe Mode.
39. [ ] Aktifkan Performance Monitor.
40. [ ] Uji entry-level preset.
41. [ ] Pastikan ASI experimental OFF.
42. [ ] Kembali ke instalasi gtaind lama.
43. [ ] Pastikan data antarinstalasi terisolasi.
44. [ ] Pastikan ABOUT Kirim Log masih tersedia (dan mengirim log instalasi aktif).
45. [ ] Pastikan MUSIC & LOG tidak muncul.
46. [ ] Pastikan HOME tidak mengalami redesign.
47. [ ] Pastikan tidak ada regression baru yang diketahui.

## build 56 — Bentuk Minimap (REG-254…263)

Semua butir: PENDING DEVICE TEST. Cek `port.log` baris `[radar]` (satu baris per sesi) dan `<game>/user/radar_shape.txt`.

- [ ] R1. GTA Extreme Indonesia, OTOMATIS: minimap kotak dengan bingkai kotak asli EI. Tidak ada cincin bulat dan tidak ada sudut bocor (`resolved square (radardisc hud.txd kotak)`).
- [ ] R2. GTA SA original/clean dari Game Library, OTOMATIS: minimap bulat sempurna, cincin tipis, tanpa sudut peta di luar cincin, tanpa oval.
- [ ] R3. GTA SA clean dengan HUD custom (hud.txd lewat modloader): bentuk mengikuti radardisc mod itu.
- [ ] R4. Ganti instalasi EI ↔ clean di Game Library: pilihan dan bentuk ikut instalasi aktif.
- [ ] R5. Ganti bentuk (OTOMATIS → BULAT → KOTAK) dan buka ulang game: bentuk berubah; status launcher menampilkan "Berlaku saat game dibuka lagi".
- [ ] R6. BULAT di GTA EI: cincin native bulat, tidak ada bingkai kotak EI. KOTAK di game clean: bingkai kotak native, tidak ada cincin bulat.
- [ ] R7. Jalan kaki, kendaraan, jetpack, heli, parasut, kamera berputar: blip di tepi tetap di dalam bentuknya; tidak ada double ring, gap, atau bocor.
- [ ] R8. Tap radar membuka peta penuh. Pada radar bulat, tap di sudut kosong tidak membuka peta. Peta penuh tidak terpotong.
- [ ] R9. Ukuran peta 70/100/135/185%, posisi PC dan Android: bentuk tetap bulat/persegi; GPS, blip dan altimeter normal.
- [ ] R10. HUD Editor: pratinjau lingkaran/kotak sama dengan in-game; tombol, dock, keyboard, shortcut, Lua dan analog tidak menutup minimap.
- [ ] R11. Update dari v55 dengan Rectangular radar OFF: semua instalasi lama menjadi BULAT; layout HUD/shortcut/backup tidak berubah.

## build 56 — HUD Editor tombol konteks dan hud_layout.ini (REG-264…267)

- [ ] H1. ATUR POSISI TOMBOL › JETPACK: tombol jetpack tampil di atas layout Jalan Kaki; geser satu tombol ke tempat kosong → SIMPAN → di game posisi sama saat memakai jetpack.
- [ ] H2. Geser tombol konteks ke separuh kiri atau ke atas tombol lain/minimap: ditolak dengan pesan dan kembali ke tempat semula.
- [ ] H3. Setelah menyimpan tempat jetpack, pindahkan tombol utama Jalan Kaki ke tempat itu: di game tombol jetpack pindah ke tempat otomatis tanpa menimpa.
- [ ] H4. RESET di sub-context hanya mengembalikan tombol momen itu; layout utama tetap.
- [ ] H5. Update dari v55: `user/hud_layout.v1.bak` muncul satu kali; `hud_layout.ini` berisi `schema=2`; posisi tombol, ukuran, shortcut dan ukuran peta sama seperti sebelum update.
- [ ] H6. Uninstall/instal ulang APK: layout dan tempat tombol konteks pulih dari `hud_layout.ini`.

## build 56 — ASI & adapter cacmods (REG-268…276)

- [ ] C1. Taruh `cacmods.asi` (asli, 654.336 B) di folder game: MODS › ASI menampilkan Status "Terdeteksi saja", kolom Kompatibel "sebagian", tombol PENGATURAN CACMODS.
- [ ] C2. Ganti nama file (mis. `cm.asi`) atau pindahkan ke `scripts/`: tetap dikenali (SHA-256).
- [ ] C3. PENGATURAN CACMODS › aktifkan, cuaca RAINY_SF, jam 22:00, kunci jam → buka game: hujan SF, jam 22:00 dan tidak berjalan; log berisi `[adapter] cacmods: on`.
- [ ] C4. CHEAT MENU › tab Cacmods: Cuaca berikutnya / Cuaca normal / Jam +1 / Kunci jam bekerja; menu tidak tertutup; tab tidak ada bila adapter OFF.
- [ ] C5. Damage Informer ON: tembak/pukul NPC → "DMG x  Health: y" di kiri layar, hilang setelah ±3 detik; "(mati)" saat target mati; tidak muncul saat NPC lain saling serang.
- [ ] C6. Live FPS ON: "Live FPS: (x)" bergerak sesuai FPS; hilang saat pause/menu.
- [ ] C7. Thermal Vision (EKSPERIMENTAL): tampilan infrared muncul tanpa crash; OFF lewat tab Cacmods mengembalikan normal; kacamata infrared dari skrip tidak dimatikan adapter.
- [ ] C8. Safe Mode: Status "Diblokir Safe Mode", tidak ada baris `[adapter] cacmods: on`, tab Cacmods tidak ada.
- [ ] C9. Instalasi lain (tanpa cacmods): adapter tidak aktif walau instalasi pertama ON (`cacmods=0` di `launcher.conf`).
- [ ] C10. `.asi` Windows lain (mis. dari GTA EI): Status "PE Windows tidak didukung", DETAIL menampilkan DLL/fungsi/ciri; tidak pernah dimuat; FPS game tidak turun dengan adapter OFF.

## build 56 — Graphics parity GTA EI PC ↔ Android & KECERAHAN (REG-282…289)

Semua butir PENDING DEVICE TEST. Untuk setiap butir, samakan kondisi di PC dan Android:
- lokasi, arah kamera, jam, cuaca, data/mod yang sama, dan brightness 256 (KECERAHAN = ORIGINAL PC; di PC menu Brightness default);
- tahap output setara: PC fullscreen eksklusif, difoto atau di-capture dengan gamma ramp (screenshot backbuffer PC tidak memuat ramp); Android pakai screenshot sistem.

Sertakan baris `[graphics-parity]` dari port.log.

- [ ] G1. port.log berisi satu `[graphics-parity] start` (preset, brightness, timecycle "GTA EI v7.1" untuk instalasi EI) dan `[graphics-parity] present: gamma ramp pass` (atau `FXAA + gamma ramp pass`), `ramp on`, `shader ok`. Bila `fallback` atau `window (no back buffer)`, catat GPU/driver.
- [ ] G2. Grove Street pukul 06:00, 12:00, 18:00, 00:00 (cuaca cerah): bandingkan PC vs Android (foto layar).
- [ ] G3. Interior rumah CJ: bandingkan kecerahan dinding dan karakter.
- [ ] G4. Kendaraan dan karakter di bayangan (siang): catat apakah cat kendaraan lebih gelap (kandidat SilentPatch specular, GRAPHICS_PARITY §2 #11).
- [ ] G5. Cuaca cerah, berawan, hujan, kabut (CHEAT / cacmods weather) di lokasi yang sama.
- [ ] G6. Jetpack dan helikopter di udara pada siang hari: langit, kabut dan kota.
- [ ] G7. DYOM dan cutscene: tidak ada perubahan kecerahan tiba-tiba di awal/akhir.
- [ ] G8. GTA EI vs GTA SA clean (dua instalasi): KECERAHAN tiap instalasi tersimpan sendiri; ganti instalasi menampilkan nilainya masing-masing; timecycle log sesuai instalasi.
- [ ] G9. Ubah Brightness di menu game, keluar, buka launcher: KECERAHAN menunjukkan nilai yang sama. Ubah KECERAHAN di launcher, APPLY & SAVE, buka game: menu Brightness menunjukkan nilai itu dan gambar berubah sesuai (baris `[graphics-parity] brightness N`).
- [ ] G10. RESET KE DEFAULT GAME: 256, gambar sama dengan default PC.
- [ ] G11. Pause/resume (home lalu kembali, matikan/nyalakan layar): kecerahan tetap; tidak ada baris `present` baru kecuali konteks berganti; tidak ada `error`.
- [ ] G12. Preset KENTANG vs TINGGI: KENTANG lebih gelap karena tanpa grade timecycle (sesuai log "off (KENTANG: no timecycle grade)"); SEIMBANG/TINGGI memakai grade. FPS dicatat dari Performance Monitor (tanpa klaim).
- [ ] G13. FXAA ON/OFF (TINGGI): kecerahan sama, gamma tidak dobel (baris `present` berganti antara ramp dan FXAA+ramp).
- [ ] G14. cacmods Brightness Fix: tidak ada efek tambahan selain kecerahan game; tidak ada crash.

### v58 · Bayangan (REG-290, REG-291) — menunggu uji perangkat

- [ ] Pada pukul 11.50–11.57 di game, berdiri di batas aspal dan trotoar bersama NPC. Simpan gambar dari kamera tetap untuk HIGH → OFF → LOW → HIGH dan cek urutan `[shadows] frame mode=` di port.log.
- [ ] OFF sejak mulai dan sesudah HIGH. Gerakkan karakter dan mobil. Pastikan bayangan dinamis hilang, tanpa sisa di posisi lama. Periksa juga panah misi dan lampu malam.
- [ ] LOW saat diam, lari, jongkok, naik trotoar, di tanjakan dan saat mobil berhenti. Bayangan kontak mengikuti kaki, tidak berkedip tiap dua frame. Cek juga matahari rendah dan adegan dalam air.
- [ ] Ulangi 20 kali pergantian mode, pause/resume, masuk interior, ganti instalasi, keluar dan buka ulang. Pastikan pilihan manual bertahan, HIGH pulih, tanpa crash. Catat FPS dan memori kedua ABI.

### v58 · Bingkai darah (REG-292) — menunggu uji perangkat

- [ ] Periksa bar HP penuh, separuh dan kritis pada 480p, 720p, 1080p, layar lebar dan layar berponi. Keempat sisi harus sama tebal, tanpa celah di sudut. Cek kedipan HP kritis, peningkatan HP maksimum, armor dan napas.

## Android build 59 — pengujian perangkat tertunda

Catat ABI, perangkat, skala, mode HUD, preset, FPS median, waktu frame p95 dan memori. Bandingkan rute, cuaca dan kamera yang sama dengan v58. Sertakan port.log dari instalasi aktif dan tangkapan layar sebelum/sesudah.

- [ ] Matikan SPBU + Sholat, terapkan dan restart. Periksa lokasi Mushala di SPBU, termasuk collision dan LOD. Important Files lainnya harus tetap aktif. Nyalakan lagi, restart dan periksa bangunan serta skrip kembali.
- [ ] Pada peta dengan legenda terbuka, ketuk peta sekali. Legenda harus tertutup tanpa mengubah waypoint. Uji baris L-Legenda kanan bawah, ketukan waypoint berikutnya, geser, zoom dan Kembali.
- [ ] Masuk biliar dengan mod jurus aktif. Naikkan dari Rp50 dengan Shift atau kotak. Turunkan dengan NUM0 atau lingkaran. Pastikan tidak memicu jurus. Spasi atau silang lanjut, Enter atau segitiga batal. Uji kontrol fisik dan virtual.
- [ ] Saat memukul, atur ujung stik dengan kontrol gerak kiri. Di area kosong kanan tarik ke bawah lalu dorong ke atas tanpa melepas. Cek arah, kekuatan, batal, pause, pindah giliran dan keluar. Pastikan kamera dan jurus normal kembali.
- [ ] Aktifkan Speedometer Indo, bandingkan jarum saat mesin mati, idle, akselerasi dan deselerasi. Ganti kendaraan dan uji juga tanpa mod.
- [ ] Permainan Baru dengan DYOM biasa dan RED, ketuk Kembali di kanan bawah. Ulangi beberapa kali, uji daftar penuh dan masuk ke tiap pack.
- [ ] Uji OFF, Bilinear, Sharp dan FSR 1.0 pada 60–75% lalu 100%. Periksa HUD asli aktif/nonaktif, garis radar persegi dan bulat, teks, scope, hujan, jeda dan resume. Uji resolusi dinamis target 30/45/60/90 dengan limiter sesuai. Cek penurunan dan pemulihan skala.
- [ ] Luncurkan dengan movies/Logo.mpg dan GTAtitles.mpg di folder movies. Periksa audio, sinkronisasi, skip, volume nol, resume, Safe Mode dan file hilang.
- [ ] Periksa submenu AUTO dengan jurus, combo dan kode kata. Pastikan cek lepas saja tidak menghasilkan tombol palsu. Uji Jutsu manual dan mod tanpa input.
- [ ] Coba seluruh skin DYOM Skin/gta3.img ketika berdiri, lari, pukul dan saat hujan. Jika masih melar catat nama DFF, animasi, model dan waktu kejadian.
- [ ] Lakukan dua kali keluar normal dan dua kali penghentian tanpa bukti crash. Bandingkan dengan dua kegagalan terkonfirmasi pada instalasi uji. Periksa opsi pemulihan dan ekspor log.

## build 60 — uji penerimaan di HP sebelum rilis

Catat model HP, ABI, preset, skala 3D dan port.log tiap instalasi. Bandingkan dengan v59 pada data game dan save yang sama.

- [ ] Berjalan kaki, pakai jetpack, naik dan turun sambil mengarahkan analog, lalu lepas jetpack. Pastikan ikon jetpack mengganti sepatu dan tombol biasa kembali. Di Custom HUD GTA Mobile pilih JETPACK. Uji drag, ukuran, reset dan simpan ulang tanpa memindahkan kontrol jalan kaki.
- [ ] Uji NUM0 dan angka 0 secara terpisah di SkinSelector. Tes Shift, Spasi, Enter, panah, NUM1, F1–F12, keyboard fisik, shortcut jurus, DYOM, input teks, ketuk cepat, tahan dan pause. Periksa tombol yang tertinggal setelah menutup keyboard.
- [ ] Biliar dengan CLEO aktif. Naikkan lalu turunkan taruhan, arahkan titik pukul pakai analog kiri, tarik ke bawah dan dorong ke atas di area kanan. Setelah keluar, coba langsung jurus NUM0.
- [ ] Pengaturan Launcher dalam game. Uji Lebar tampilan 3D pada 80/100/135 persen dengan layar lebar aktif dan pantulan cat 0/100. Uji bentuk kapsul, bulat, kotak dan skala melayang 60/100/160 persen, label panjang, sentuh pinggir, seret dan buang.
- [ ] Periksa frame game dan hitbox peta, tombol dan keyboard pada layar penuh, 4:3, 5:4, 16:9, 16:10 dan 21:9 setelah PLAY ulang, dengan dan tanpa notch. Periksa ketebalan radar bulat dan kotak, cakupan sudut, mod HUD dan ikon.
- [ ] Coba data clean tanpa CLEO. Dari Pengaturan Launcher pilih ped berdasar ID, kembali ke CJ, jalan, sprint dan ganti kendaraan. Periksa penolakan saat berkendara. Coba ganti cuaca, otomatis, jam 00.00 dan 23.59. Periksa mod yang mengambil alih waktu/cuaca di GTA EI.
- [ ] Uji A/B 1080p native, Bilinear, Sharp, FSR 1.0 dan skala dinamis pada rute yang sama sesudah pemanasan. Bandingkan FPS median, p95 waktu frame, RAM dan panas. Cek warna, shader, fade, HUD, FXAA, pause/resume dan rotasi. Periksa juga jalur GLES lama tanpa VAO.

## EOL (65) — AI Native ASI Porter (PENDING DEVICE TEST)

- [ ] Instalasi baru tanpa download AI: tombol PLAY langsung berjalan normal, tidak ada dialog download paksa, tidak ada `libgtaind_asi_ai.so` termuat saat startup atau saat gameplay.
- [ ] ARMv7 (32-bit): buka `Settings > Mods & Engine > AI Native ASI Porter`, pastikan status "ARMv7 — tanpa AI" tampil tanpa crash `UnsatisfiedLinkError`; analisis statis dan game tetap berjalan penuh.
- [ ] ARM64 downloader: uji download AI Lite (Wi-Fi only, konfirmasi data seluler, pause, resume, tutup launcher lalu buka ulang, cancel). Pastikan file `.part` tersimpan di `files/asi_ai/downloads/` dan tidak muncul di `modloader/`, `CLEO/`, atau `moonloader/`.
- [ ] Offline import: impor file GGUF valid (cocok SHA-256) dan file palsu/salah arsitektur (harus ditolak `CORRUPTED` tanpa menghapus model lama).
- [ ] Inference lokal `:asi_ai`: uji tombol `ANALISIS DENGAN AI` pada paket ASI + INI, cek logcat `gtaind-asi-ai` (`loadMs`, `inferMs`, `rssKb`), lalu tekan PLAY saat analisis berlangsung — pastikan muncul dialog hentikan analisis dan `:asi_ai` dilepas sebelum `:game` mulai.
- [ ] Profil generik end-to-end: pasang `.asi` sintetik + INI warna bar HUD / FPS overlay / `aimingSets.dat` / `slowmo_vk`. Jalankan `ANALISIS ASI`, setujui `TERAPKAN PROFIL`, mulai game, cek perubahan nyata di layar dan `runtime_status.json` (`asi_profile`).
- [ ] Crash recovery & Safe Mode: aktifkan Safe Mode atau `MAIN TANPA PROFIL ASI/AI` — pastikan profil ASI tidak dijalankan dan `port.log` bersih dari `[asi-compat] activated`.
- [ ] Hapus model AI: pastikan file ASI pengguna, save game, modloader, dan profil deterministik yang sudah disetujui tetap utuh.
- [ ] Ukur RAM idle launcher, puncak RSS `:asi_ai` saat inferensi Lite vs Pro, waktu load/infer/unload, serta FPS median & 1% low saat gameplay dengan Mode Tanpa AI vs AI terpasang (nonaktif) vs profil aktif.
