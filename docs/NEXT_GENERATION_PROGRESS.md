# NEXT GENERATION PROGRESS — v1.1.0 (55)

Baseline v1.0.4 (54), commit `616e5cb83`, branch `gtaind-android`. Tidak ada push. Satu version bump (54 → 55) hanya di P12.

**Urutan fase:**
1. P00 regresi
2. **P01a DYOM recovery**
3. P01 bug tester
4. P02 performa
5. P03 shortcut, MUSIC & LOG, keyboard
6. P04 Game Library
7. P05 Plugin Manager
8. **P05b CLEO+/NewOpcodes**
9. P06 installer
10. P07 profiles
11. P08 save/crash
12. P09 monitor
13. P10 MoonLoader
14. P11 ASI
15. P12 final

## Status per fase

| Fase | Status | Commit | Test | Blocker | Langkah berikutnya |
|---|---|---|---|---|---|
| P00 Regresi historis | SELESAI | `v1.1.0 WIP P00` | C++ 11 suite × 2 compiler = 22 run PASS; Java 4 suite PASS; mutasi 26/26 tertangkap; guard self-test PASS; guard audit 0 baris; secret scan repo 0 hit, APK v54 0 hit | — | P01a |
| P01a DYOM broken model recovery | SELESAI | `v1.1.0 WIP P01a` | suite dyom_model_recovery 220 check × 2 compiler PASS (termasuk byte MPACK5/9 + DYOM5 nyata); mutasi 9/9; native build arm64+armv7 OK; guard 4 file `src/`, 0 baris | Device test | P01 (00FE, fingerprint, cutscene, sein, neon, rqDeleteTexture, FIX 5 bunny hop) |
| P01 Bug tester v54 (+ FIX 5 bunny hop sepeda) | SELESAI | `v1.1.0 WIP P01` | 4 suite C++ baru (locate_guards, session_fingerprint, cleo_text_orphans, cleo_cheat_trace) + BikeJumpTest PASS; mutasi 15/15; compile Java + native arm64/armv7 OK; guard 6 file `src/`, 0 baris | Device test (cutscene: root cause belum terbukti) | P02 performa |
| P02 Optimasi entry-level | SELESAI | `v1.1.0 WIP P02` | stream_pacing, adaptive_quality, save_log_rate, AutoPresetTest PASS; mutasi 11/11; compile Java + native arm64/armv7 OK; guard 0 | FPS/stutter HP = PENDING DEVICE TEST | P03 shortcut + keyboard |
| P03 Shortcut terpadu + MUSIC & LOG + hapus RINGKAS + shortcut tanpa batas | SELESAI | `v1.1.0 WIP P03` | ShortcutsKeyboardTest (±2560 check) + semua suite PASS; mutasi 11/11; compile Java OK; HomeLayoutGuard PASS | Tampilan HP = PENDING DEVICE TEST | P04 Game Library |
| P04 Game Library & multi-instalasi | SELESAI | `v1.1.0 WIP P04` | GameLibraryTest + semua suite PASS; mutasi 19/19; compile Java OK; HomeLayoutGuard PASS | Tampilan, cover, ukuran folder, A→B→A di HP = PENDING DEVICE TEST | P05 Plugin Manager |
| P05 Plugin Manager & Compatibility Scanner | SELESAI | `v1.1.0 WIP P05` | test_plugin_policy + test_plugin_wiring (clang++/g++) + PluginManagerTest PASS; mutasi 25/25; compile Java + native arm64/armv7 OK | Dialog izin, status runtime, CLEO/ASI/Lua nyata di HP = PENDING DEVICE TEST | P05b CLEO+/NewOpcodes |
| P05b CLEO+/NewOpcodes + Dependency Scanner | SELESAI | `v1.1.0 WIP P05b` | test_cleo_script_walker + test_cleo_ext + test_cleo_ext_wiring (clang++/g++) + CleoDependencyScanTest PASS; mutasi 22/22; compile Java + native arm64/armv7 OK | Perintah CLEO+/NewOpcodes nyata (lampu, damage lampu, cuaca, list) di HP = PENDING DEVICE TEST | P06 Installer |
| P06 Installer | SELESAI | `v1.1.0 WIP P06` | test_mod_archive (clang++/g++) + ModInstallerTest PASS; mutasi M06 31/31; compile Java + native arm64/armv7 OK | Install/copot dari HP (SAF, penyimpanan bersama) = PENDING DEVICE TEST | P07 Profiles |
| P07 Profiles & Konflik | SELESAI | `v1.1.0 WIP P07` | test_mod_profiles (clang++/g++) + ModProfilesTest PASS; mutasi M07 33/33; compile Java + native arm64/armv7 OK | Ganti profil + rebuild modloader.img di HP = PENDING DEVICE TEST | P08 Save/Crash |
| P08 Save Manager & Crash Recovery | SELESAI | `v1.1.0 WIP P08` | test_session_stage (clang++/g++) + SaveRecoveryTest PASS; mutasi M08 47/47; compile Java + native arm64/armv7 OK | Crash/kill nyata, pulihkan save, ekspor/impor SAF di HP = PENDING DEVICE TEST | P09 Monitor |
| P09 Performance Monitor | SELESAI | `v1.1.0 WIP P09` | test_perf_monitor (clang++/g++) + PerfMonitorTest PASS; mutasi M09 21/21; compile Java + native arm64/armv7 OK | Overlay, angka, dan overhead di HP = PENDING DEVICE TEST | P10 MoonLoader |
| P10 MoonLoader | SELESAI | `v1.1.0 WIP P10` | tests/lua 26 fixture (clang++/g++) + test_moon_render + test_moon_touch + LuaScannerTest + LuaTouchButtonsTest PASS; mutasi M10 31/31; compile Java + native arm64/armv7 OK | Render, texture, tombol sentuh, widget dan ImGui di HP = PENDING DEVICE TEST | P11 ASI |
| P11 ASI | SELESAI | `v1.1.0 WIP P11` | test_asi_plugin_api (clang++/g++) + AsiInspectorTest PASS; run_all 80 PASS; mutasi M11 29/29 + 47 mutasi lama pada file yang disentuh; compile Java + native arm64/armv7 OK | PoC dan plugin ELF di HP = PENDING DEVICE TEST | P12 Final |
| P12 Final | SELESAI | `v1.1.0 FINAL` | run_all 82 PASS; mutasi penuh 335/335 tertangkap; VersionBumpTest + InstallationLogTest (REG-198..200); `clean assembleRelease` OK; verifikasi APK 21/21 + butir 22–32 | Semua perilaku runtime di HP = PENDING DEVICE TEST | Uji HP (`docs/DEVICE_TEST_CHECKLIST.md`) |

## Bukti di luar repo (read-only, tidak di-commit)

- `C:\Users\Administrator\Documents\REA GTA IND\v55_evidence\refs_snapshot_P00_full.json`: 1194 file folder referensi + whitelist Downloads (SHA-256), direkam di P00.
- `C:\Users\Administrator\Documents\REA GTA IND\third_party_refs\sannybuilder-sa-1.70.json`: SHA-256 `8a408056…47168`. Repo upstream tidak berlisensi, jadi file ini tidak di-commit.

## Catatan P00

- `-Wno-long-long` dipakai untuk suite C++98 karena header produksi memakai `uint64_t`/`1ull`. Header produksi tidak diubah demi test.
- `port/android/keystore/debug.keystore` adalah kunci sideload publik upstream (commit `367bee9ec`), sudah ter-track sebelum port. Bukan keystore rilis privat. Secret scan melaporkannya sebagai NOTE, bukan hit.
- Tidak ada perangkat atau emulator, jadi semua status perangkat = PENDING DEVICE TEST.

## Tambahan user (18 Des, setelah P00): FIX 5 — Bunny hop sepeda (masuk P01)

**Keluhan:** tombol lompat (ikon sepatu) di HUD GTA Mobile saat naik sepeda/BMX tidak berfungsi.

**Klaim forensik dari user (wajib diverifikasi ulang):**
- `HudLayoutManager` ~305: BIKE = `{CROSS, SQUARE, R1, L3, TRIANGLE}`, ikon `{pedal, brake, jump, bell, enter}` → jump = R1.
- `TouchControlsView` ~1154: R1 → `PAD_RIGHT_SHOULDER`.
- `Bmx.cpp` `CBmx::ProcessBunnyHop` (~681–763) membaca `LeftShoulder1`.
- `ControllerConfig`: JOYBUTTON_SEVEN → LeftShoulder1, JOYBUTTON_EIGHT → RightShoulder1.

**Fix:**
- Hanya HUD Mobile + konteks BIKE: jump mengirim L1 (`PAD_LEFT_SHOULDER`).
- Ikon, posisi, ukuran, dan slot ID tetap, sehingga layout custom lama tidak hilang.
- R1 global tidak diubah. Layout PS dan controller fisik tidak diubah.
- Physics dan `Bmx.cpp` tidak diubah tanpa bukti tambahan.

**Wajib dijaga:** pedal, rem, bel, enter, steering, handbrake mobil/motor, aim/sniper toggle, L1 phone/stats saat jalan kaki, CLEO pad, DYOM, floating shortcut.

**Transisi tombol:** quick tap DOWN/UP harus terbaca dalam frame game. Release aman pada ACTION_CANCEL, pause, focus loss, turun sepeda, dan ganti konteks.

**Test:**
- BMX 481, Bike 509, MTB 510, mod `VEHICLE_TYPE_BMX`;
- tap, tahan, pedal + jump, steering, spam, airborne, turun sambil tahan, pause;
- HUD lama, Mobile vs PS;
- mobil/motor tetap handbrake;
- sniper toggle.

**Mutasi:** mapping jump sepeda dikembalikan ke R1 → test harus gagal.

**Matriks dan checklist:** REG baru + checklist HP. Tidak ada klaim HP tanpa bukti.

## Catatan P04 — Game Library

- Masuk lewat SETTINGS → GENERAL → kartu **GAME** → GAME LIBRARY (sub-halaman di pane settings, tombol KEMBALI). Tidak ada tab sidebar baru; HOME tidak diubah (hanya `startGame()`).
- Kartu GAME FOLDER lama tetap ada. Folder yang dipilih/diketik di sana menjadi instalasi aktif saat PLAY.
- Kartu instalasi: cover (`<game>/.gtaind/cover.jpg|png` atau path cover; decode `inSampleSize`, `LruCache` 4 MiB), favorit, terakhir main, waktu main, ukuran folder (async, maks. 200 000 file), status, PLAY / SET AKTIF / FAVORIT / UBAH NAMA / LOCATE MISSING / HAPUS DARI LIBRARY.
- ADD GAME memakai folder picker yang ada (path filesystem asli; SAF tidak diteruskan ke native). AUTO DETECT mengumpulkan semua folder game di root, Download, Documents, Games (2 tingkat, budget 600 entri), di thread latar.
- Waktu main dihitung dari PLAY sampai launcher kembali dan proses `:game` sudah tidak hidup.
- Profile per instalasi baru berupa field (`profile`); pengelolaannya di P07. Safe Mode di `launch.json` selalu false sampai P08.
- Ditunda ke fase lain sesuai rencana: `runtime_status.json` yang memakai `sessionId` (P05).

## Catatan P12 — Integrasi & rilis

- **Versi:** `versionCode 55`, `versionName '1.1.0'` (satu-satunya bump). `UpdateChecker.Version` produksi diuji di host (REG-199): 1.0.4 < 1.1.0. Metadata update remote tidak disentuh.
- **Temuan integrasi XF-06/XF-40 (diperbaiki, REG-200):** sejak v1.0.x `port.log` dibuka di folder default gtaind sebelum folder launcher dibaca, jadi sesi instalasi lain tercatat di folder default dan KIRIM PORT.LOG memilih file yang lebih panjang. Sekarang log dibuka di folder instalasi aktif (default hanya bila tidak bisa ditulis), dan launcher mengirim log instalasi aktif.
- **Matriks XF-01..48** ditulis lengkap di `REGRESSION_MATRIX.md`: 27 HOST, 13 HOST (sebagian), 8 PENDING DEVICE TEST.
- **Audit:** tidak ada path hardcoded baru di kode produksi; release non-debuggable; semua fitur eksperimental default OFF (adaptive quality, Lua ImGui, PoC ASI, Performance Monitor); `third-party.md` ditambah Lua 5.1.5, atribusi tabel faktual Sanny Builder, catatan clean-room CLEO+, PoC.
- **Dokumen:** `CHANGELOG_v1.1.0.md`, `PANDUAN_LAUNCHER.md` (status folder, entry-level, format shortcut, troubleshooting), checklist HP P04–P11.
- **Folder referensi:** perbandingan hash penuh terhadap snapshot P00 menemukan 5 file berubah (`cleo.log`, `modloader/modloader.log`, `CLEO/skin_o.sav`, `gta_sa.set`, `DSL/_intro.dat` baru), semuanya ditulis oleh satu sesi game PC pada 18 Des 22:47:33–22:48:53 (log CLEO.asi dan Mod Loader 0.2.4 "GTA SA 1.0 US"). Pekerjaan ini tidak menjalankan game PC dan tidak menulis ke folder referensi; file data mod/game tidak berubah.

## Catatan P11 — ASI eksperimental

- **Loader tetap kompatibel mundur:** sesudah `dlopen`, `PlanAsiLoad` (`plugin_api_state.h`, C++98 murni) memilih yang dipanggil. Plugin yang hanya punya `InitializeASI` jalan persis seperti v1.0.x. Plugin yang punya `GtaIndPluginGetApiVersion` + `GtaIndPluginInit` mendapat tabel API. Versi mayor lain atau ekspor API yang tidak lengkap hanya menolak jalur API. Header dan kebijakan P05 tetap diperiksa sebelum `dlopen`.
- **API `pc_plugin_api.h` 1.0** (tanpa pointer memori): log, 4 baris teks HUD (digambar lewat antrean render MoonLoader, owner 40–47), FPS, waktu game, `<plugin>.ini`, callback frame/pause. Maksimal 8 tabel. Tanpa plugin API, biayanya satu cek per frame.
- **PoC `libgtaind_poc.so`** (kode orisinal, hanya dua ekspor, `RTLD_LOCAL`): default OFF (`launcher.conf asi_poc`), tidak pernah di Safe Mode. Menampilkan baris HUD + FPS.
- **ASI Compatibility Inspector** (`AsiInspector.java`): PE (mesin, DLL impor, entry) dan ELF (ABI, `DT_NEEDED`, library yang tidak ada, entry), plus database padanan bawaan untuk ASI GTA EI yang fiturnya sudah native. `wshps.asi` tidak diberi klaim. Diuji pada 9 `.asi` referensi (read-only) dan pada `libgtaind_poc.so` hasil build (arm64/armv7 → "API GTA IND + entry"; armv7 untuk game arm64 → ABI lain). Halaman MODS › KELOLA MOD › ASI (EKSPERIMENTAL).
- **Bug yang ditemukan test:** `strtol` jenuh (bukan gagal) pada `long` 32-bit (armv7) → nilai >int32 sekarang memakai fallback; PoC me-reset default saat init.
- **Keterbatasan test:** sumber PoC tidak bisa dimutasi oleh `mutate.py` (pohon yang didukung: platform, Java, src/); perilakunya dikunci REG-194.
- **Windows PE tetap Unsupported** (alasan di `docs/ASI_COMPATIBILITY.md` §7).

## Catatan P10 — MoonLoader

- **Satu sumber API:** `port/linux/platform/moon_api.def` (X-macro) memuat setiap nama yang diketahui build ini: grup, implementasi (ENGINE/RENDER/TOUCH/CORE/NONE), status (SUPPORTED/PARTIAL/UNSUPPORTED) dan alasannya. Runtime mendaftarkan setiap baris; `gen_moon_ui.py` membuat `assets/moon_api.tsv` (scanner launcher) dan tabel `docs/MOONLOADER_COMPATIBILITY.md`; test memastikan ketiganya sama. UNSUPPORTED tidak pernah mengembalikan hasil palsu: fungsi menghentikan skrip dengan alasan, modul gagal `require` dengan alasan.
- **Runtime:** error di thread mana pun mengakhiri seluruh skrip dan melepas semua resource-nya (dicatat ke runtime_status); `require` terbatas `moonloader/lib` + cache + deteksi siklik; inicfg atomik dengan `.bak` dan pemulihan; budget 2 ms Lua per frame (waktu I/O tidak dihitung); API engine baru (uang, wanted, heading, armour, model, kendaraan, waktu, cuaca, interior, ground Z, koordinat 3D→layar) dengan validasi handle pool.
- **Render:** antrean dua buffer di `moon_render.h` (C++98 murni), diisi di tick Lua, digambar sekali oleh `CHud::Draw` lewat `PortMoonLoaderDraw()` (src/ ter-guard, sesudah teks script) dalam piksel layar (`PortHudSuspend`). Font = empat gaya font game; texture PNG dimuat di tick Lua (tidak pernah saat menggambar) dengan budget.
- **Sentuh:** `moon_touch.h` (registry tombol/area, kepemilikan, suspend) + `LuaTouchButtons.java` di `TouchControlsView` (sesudah floating shortcut, sebelum toolbar). Native memegang state; Android menggambar dari snapshot yang dipoll 150 ms (hanya bila hitungan berubah). Pause, DYOM mengetik, HUD tersembunyi, cutscene, menu, sniper scope, ACTION_CANCEL dan hilang fokus melepas tombol yang ditahan tepat sekali.
- **Widget & ImGui:** `moon_ui.lua` (disematkan sebagai `moon_ui_lua.inc`): `gtaind.ui` (window/label/button/checkbox/slider/menu dari satu area sentuh) dan subset ImGui EKSPERIMENTAL di atasnya, OFF kecuali sakelar launcher. Bukan mimgui; FFI tetap tidak didukung (Lua 5.1).
- **Konteks GL hilang:** texture adalah `RwTexture` engine, jadi pemulihan konteks mengikuti jalur engine yang sama (render_lifecycle); tidak ada objek GL milik Lua yang perlu dibuat ulang. Pada reset sesi semua texture Lua dilepas dan dimuat ulang oleh skrip.
- **Launcher:** MODS › KELOLA MOD › MOONLOADER (LUA): daftar skrip + izin/aktif (plugins.conf), status sesi terakhir, putusan `LuaScanner` (paling tinggi Potentially Compatible) + DETAIL, SALIN LAPORAN LUA, sakelar Lua ImGui (`launcher.conf lua_imgui`).
- **Test host:** `tests/lua` membangun `moonloader.cpp` (MOON_HOST) + Lua 5.1.5 dengan clang++ dan g++, 26 fixture (`run_all.py` kind `lua`; mutasi kind `lua` memakai salinan platform). Satu mutasi awal (`..` di path texture) ternyata ekuivalen (aturan prefix `resource/` sudah menolak semua jalan keluar) dan diganti mutasi cek ekstensi.
- **Belum terbukti (HP):** tampilan teks/kotak/texture di GLES, posisi tombol dan multi-touch, ImGui di layar kecil, overhead render banyak skrip → PENDING DEVICE TEST.

## Catatan P09 — Performance Monitor

- **Pengukuran native** (`perf_monitor.h`, C++98 murni): ring 600 frame ukuran tetap, tanpa alokasi per frame. Snapshot tiap interval: FPS, frame ms, P95, P99, terburuk, RSS, streaming terpakai/batas, antrean streaming, CLEO ms dan Lua ms per frame (selisih total berjalan dari `cleo.cpp`), ped/mobil/objek terhadap ukuran pool, trim memori, sequence. Snapshot dibaca UI lewat seqlock, tanpa mutex di game thread.
- **OFF = tanpa kerja:** default OFF. Game thread hanya menjalankan satu cek per frame; tidak ada baca `/proc`, sampel, atau poll UI. Diuji di host (penghitung kerja 0).
- **Keputusan overlay:** teks digambar di lapisan Android (satu `TextView` di atas game) dari snapshot native, tidak di GL. Alasan: tidak ada kerja GL tambahan di frame game, tidak bersaing dengan HUD/RQ, ukuran dan opasitas mudah, dan saat scope sniper aktif (bit state 0x8001) teks menyusut menjadi satu baris FPS sehingga tidak menutupi bidikan. Pojok kiri atas menaruh monitor di bawah badge FPS lama.
- **Metrik yang tidak ada:** GPU %, VRAM, dan suhu tidak bisa dibaca dengan andal dari NDK tanpa izin khusus. Ditulis N/A, tidak ada angka palsu.
- **Pengaturan:** GRAPHICS › PERFORMANCE MONITOR (mode MATI / FPS SAJA / RINGKAS / DETAIL, posisi 4 pojok, ukuran, opasitas, interval 0,5/1/2 s, SALIN LAPORAN TERAKHIR). PENGATURAN in-game › Monitor Performa mengubah mode langsung (native dikonfigurasi ulang di game thread). Saat pause, laporan sesi ditulis ke `.gtaind/perf_report.txt` (thread terpisah).
- **Belum terbukti (HP):** angka FPS/RSS di perangkat, overhead mode DETAIL, dan posisi teks pada layar notch → PENDING DEVICE TEST.

## Catatan P08 — Save Manager & Crash Recovery

- **Save Manager (SETTINGS › GAME › SAVE MANAGER):** kategori tetap (REG-151): save, DYOM, HUD, profil mod, konfigurasi MoonLoader, `gta_sa.set`. Slot save ditampilkan dengan nama misi + waktu + status validasi persis aturan `CheckDataNotCorrupt` (diuji pada `GTASAsf2.b` referensi, read-only). BACKUP SEMUA / BACKUP KATEGORI / IMPOR ZIP; tiap cadangan: PULIHKAN (pilih file), PERIKSA INTEGRITAS, EKSPOR ZIP, HAPUS. Backup otomatis MATI / SETIAP MAIN (default) / HARIAN, simpan 3/5/10.
- **Isolasi:** `<game>/.gtaind/backups/<installationId>/<kategori>/`. Cadangan dari instalasi lain (impor) mengingat asalnya; memulihkannya meminta persetujuan eksplisit.
- **Transaksi:** verifikasi → pre-restore → tulis `.gtaind-new` → cek hash → rename; gagal = semua kembali. Ditolak saat proses `:game` hidup. Tidak ada penghapusan di luar `.gtaind/backups`.
- **Crash Recovery:** native menulis `.gtaind/session.json` (native-init, menu, in-game, background, exit) lewat worker thread, EXIT sinkron; crash handler menulis `.gtaind/crash.marker` (async-signal-safe) sebelum backtrace. Launcher mencatat putusan tiap sesi di `.gtaind/sessions.log`; "diduga crash" dibedakan dari crash yang tercatat. Gagal 2× berturut (per instalasi) → dialog pemulihan sebelum PLAY. Safe Mode = flag `LaunchConfiguration` satu sesi (`safe_mode=1`, P05 sudah menolak plugin/CLEO/Lua). Profil terakhir yang baik = `modloader.ini` dari sesi normal terakhir (bukan Safe Mode). Laporan crash dan log diagnostik (info perangkat + riwayat sesi + blok crash + akhir port.log) bisa disalin/diekspor via SAF.
- **Belum terbukti (HP):** crash nyata menulis marker (SIGSEGV di perangkat), kill oleh Android saat background, waktu backup otomatis di penyimpanan lambat → PENDING DEVICE TEST.

## Catatan P07 — Mod Profiles & Conflict Resolver

- **Satu sumber:** profil = `modloader/modloader.ini` (`[Folder.Config] Profile`, `[Profiles.<nama>.Config/Priority/IgnoreMods/IncludeMods/IgnoreFiles]`), format ModLoader PC yang sudah dibaca engine. Tidak ada salinan profil di tempat lain; `installations.json` hanya mencerminkan nama profil aktif (disinkronkan saat PLAY dan saat halaman dibuka), dan LaunchConfiguration membawanya.
- **Operasi:** aktifkan, buat (kosong = semua pack aktif prioritas 50), duplikat, ganti nama, hapus (bukan yang aktif), prioritas per pack 1–100, ekspor/impor (SAF), PULIHKAN dari 10 cadangan terakhir. File dibaca/ditulis ISO-8859-1 seperti `GameFolder.setModEnabled`, baris yang tidak dipahami tetap.
- **Konflik:** `ModConflicts` mencerminkan aturan `modloader.cpp` (GamePathOf, Packable/IPL biner, MergeableFile, BankSoundPath, folder `.img`, catatan root, IgnoreFiles, urutan ModFileBefore) + `cleo.cpp` Scan + MoonLoader. PASTI vs MUNGKIN dibedakan; ID IDE selalu MUNGKIN (IDE mana yang dimuat gta.dat tidak diikuti).
- **Cache:** signature `modloader.img.stamp` = isi yang dipak (bukan nama profil): A→B→A memakai ulang image A, profil berbeda dengan file sama tidak memak ulang. Keputusan ini lebih hemat daripada mencampur nama profil, dan tetap benar karena set mod aktif + prioritas menentukan file yang dipak. Rumus dipindah ke `PackSignature` (identik v54, diuji).
- **Belum terbukti (HP):** waktu rebuild modloader.img saat ganti profil di HP entry-level, SAF ekspor/impor → PENDING DEVICE TEST.

## Catatan P06 — Installer ZIP/RAR/7Z

- **Sumber pihak ketiga** (`port/android/tools/fetch_libarchive.py`, hash di-pin, ekstraksi aman ke `port/android/third_party/` yang di-ignore): libarchive 3.8.11 (BSD-2-Clause) `900fe9fc…d12b`, XZ Utils 5.8.5 liblzma (0BSD) `7393bd41…c789`, zlib 1.3.2 (zlib, **hanya test host**; APK memakai `libz` sistem NDK) `bb329a0a…d16`. Daftar sumber tunggal `port/android/tools/libarchive_sources.txt` dipakai CMake dan `run_all.py`. Teks lisensi ikut di APK (`assets/libarchive-license.txt`, `assets/xz-license.txt`) dan disebut di ABOUT › LICENSE; rincian di `docs/third-party.md`.
- **Library:** `libgtaind_archive.so` terpisah, dimuat hanya oleh launcher (`ModArchiveNative`), ekspor hanya `JNI_OnLoad`, tanpa tabel simbol. Ukuran: arm64 516520 B (~504 KiB), armeabi-v7a 393520 B (~384 KiB). Format: ZIP (stored/deflate), RAR4, RAR5, 7z (LZMA/LZMA2/PPMd/BCJ/delta). Tidak didukung, dilaporkan jelas: BZip2, Deflate64, ZIP AES, arsip berpassword, multivolume (deteksi header RAR4/RAR5 sendiri, karena libarchive hanya melapor "Too small block").
- **Alur (MODS › KELOLA MOD):** INSTALL MOD → pemilih file SAF → salin ke `cacheDir/install/` (≤4 GiB) → `recover()` → daftar entri → rencana → laporan dependensi CLEO P05b tiap `.cs/.csa/.csi` (dibaca ≤4 MiB dari arsip) → pratinjau → konfirmasi kedua bila menimpa → ekstraksi dengan progres dan BATAL → hasil. Semua I/O di `libraryWork`, bukan UI thread. MOD TERPASANG: daftar manifest, LIHAT FILE, COPOT, CATATAN (masalah manifest/pemulihan), RIWAYAT.
- **Keputusan tujuan:** file data game (model/tekstur/`data/…`) masuk pack ModLoader `modloader/<nama mod>/…`, bukan menimpa file asli; `modloader/<pack>/` dalam arsip dipertahankan. Skrip/plugin baru menunggu izin (PENDING) lewat dialog PLAY P05; bila `plugins.conf` belum ada, file yang sudah ada disetujui dulu seperti PLAY pertama.
- **Bukti host:** `test_mod_archive` (clang++/g++, libarchive yang sama dengan APK) termasuk `Lampu sen.rar` asli (read-only) → `turn_indicators2.1.cs` 2998 B identik dengan referensi; `ModInstallerTest` 180+ cek (jalur, tujuan, transaksi, pemulihan jurnal, manifest jahat, copot, update, izin, protokol JNI ↔ tabel `RegisterNatives`). Fixture arsip dibuat `tests/tools/make_archive_fixtures.py` (7z dari 7-Zip 26.00 lokal).
- **Belum terbukti (HP):** SAF di Android 7–15, kecepatan ekstraksi di HP entry-level, folder game di penyimpanan bersama (case-insensitive) → PENDING DEVICE TEST.

## Catatan P05b — CLEO+ / NewOpcodes & Dependency Scanner

- **Data faktual:** `port/android/tools/gen_cleo_opcode_table.py <sa.json>` (snapshot 1.70 di `third_party_refs/`, SHA-256 `8a408056…47168` diverifikasi, ditolak bila berbeda; mode cek menulis diff, `--write` baru menimpa). Menghasilkan `cleo_opcode_table.inc` (3738 definisi semua ekstensi), `cleo_ext_table.inc` (433), asset `cleo_opcode_table.tsv`, asset `cleo_ext_registry.tsv` (dari `cleo.cpp` + `.def`) dan `docs/CLEO_EXTENSIONS_COMPATIBILITY.md`. File JSON-nya tidak di-commit.
- **Status build ini (ID unik 397):** NATIVE 32, TRANSLATED 12, EMULATED 14, UNSUPPORTED 310, AMBIGUOUS 29 → didukung 58/397 (14,6%). CLEO+ 55/318, NewOpcodes 7/115. Semua yang didukung teruji host; uji HP = PENDING (58).
- **Alasan unsupported** (per entri): `not_implemented` 152 (semantik belum diverifikasi, tidak ditebak), `pc_memory` 75, `render_not_ported` 53, `shared_id_differs` 58, `engine_events_not_ported` 19, `needs_entity_lifetime_hook` 9, `pc_input` 5.
- **Fakta enum** (Sanny `enums.json`, nilai saja): LightTypesCar 0..3 = indeks `CDamageManager` PC (nama enum di decomp tidak dipakai); MoveState 0..7 = `eMoveState`; ListType int 0, float 1, string 2; WeatherType 0..22. 0D5D diketik `CarLights` oleh database; diperlakukan sebagai indeks lampu 0..3 sesuai nama perintah (TRANSLATED, dicatat).
- **Tidak diimplementasikan dengan sengaja:** LIST_REMOVE_VALUE/LIST_REMOVE_STRING_VALUE (hapus pertama vs semua tidak terdokumentasi), LIST_REMOVE_INDEX_RANGE (batas inklusif?), GET_ANGLE_FROM_TWO_COORDS (tanpa deskripsi), SET_*_COORDINATES_SIMPLE (perlu audit relink sektor), extended vars (butuh hook umur entitas), matriks/quat/struct/memori (alamat PC).
- **Walker:** 0AA7/0AA8 membaca variabel hasil di dalam daftar ber-terminator (bukti: `turn_indicators2.1.cs` +0x1E7 dan `CallCommand`); 0AC6 GET_LABEL_POINTER menunjuk data (x86 di akhir `turn_indicators2.1.cs`), tidak didekode.
- **Hasil referensi (read-only):** 36 skrip `.cs` GTA EI v7.1 `CLEO/`: 36 POTENTIALLY COMPATIBLE, 0 incomplete. Tidak ada yang memakai CLEO+/NewOpcodes. `turn_indicators2.1.cs` lengkap; sein tidak dikaitkan ke NewOpcodes, diagnosis P01 tetap.
- **File:** `cleo_ext_logic.h`, `cleo_ext_handlers.cpp`, `cleo_ext_status.def`, `cleo_plus.cpp` (binding engine; tidak ada file `cleo_newopcodes.cpp`/`cleo_ext_diagnostics.cpp` terpisah: handler NewOpcodes di `cleo_ext_handlers.cpp`, diagnostik di `NoteExtensionUnsupported` `cleo.cpp`), `cleo_script_walker.h`, `CleoDependencyScanner.java`.
- **Uji:** walker 23 kasus fixture bersama C++/Java + 7 situs 0A9D nyata + loop DYOM MPACK5/9 + skrip referensi; dispatcher 247 cek (setiap handler positif/negatif/batas, konsumsi operand, konteks, list, registri ↔ asset ↔ dokumen); wiring 7 kontrak sumber; Java 6 kelompok. Mutasi P05b 22/22 (16 spesifikasi + 6 aturan 0A9D/SCM eksternal).
- **Lisensi:** clean-room "kompatibel CLEO+"; tidak ada kode CLEO+/NewOpcodes. User yang menghubungi JuniorDjjr sebelum rilis publik.

## Catatan P05 — Plugin Manager

- Kebijakan diperiksa native **sebelum** `dlopen` (ASI, setelah cek header yang hanya membaca byte), sebelum skrip CLEO didaftarkan, dan sebelum file Lua dibaca.
- Upgrade dari v1.0.4: PLAY pertama menulis `.gtaind/plugins.conf` yang mengizinkan semua file yang bisa jalan saat itu, jadi mod lama tetap jalan. File yang ditambahkan sesudahnya ditanyakan saat PLAY.
- Instalasi tanpa `plugins.conf` (belum pernah PLAY dari launcher v55) berjalan seperti v1.0.4.
- Runtime status hanya ditulis saat startup (asi, cleo-scanned, cleo-started, lua) dan saat skrip CLEO berhenti karena opcode tidak didukung; semuanya lewat thread pekerja.
- Safe Mode sudah dihormati native (`safe_mode=1`), tetapi launcher baru mengaktifkannya di P08.
- Pemindaian nyata folder referensi GTA EI v7.1 (read-only): 38 skrip CLEO di pack aktif + CLEO/, 9 `.asi` Windows PE i386 dan 3 `.cleo` PE i386 (CLEO.asi, modloader.asi, imfx.asi, …; FileSystemOperations/IniFiles/IntOperations.cleo) — semuanya terdeteksi sebagai Windows PE dan tidak pernah dijalankan.
- `tests/tools/run_all.py` kini juga mengisi `GTAIND_PLATFORM_SRC` (sumber platform yang dipakai suite) untuk test kontrak wiring.
