# ASI & Plugin Native — EOL (End of Life) · build 67 · eksperimental

## Diagnosis lintas mod

Buka **Mods & Engine → Diagnosis & Perbaikan Mod**. Pilih CLEO, Lua, DYOM, ASI atau Pack. Setelah mencoba mod dan keluar dari game, pilih **Pindai ulang**. **Langkah** menampilkan saran lokal. **Model AI** memakai pengelola model ASI Porter yang sama. Pada ARM64 dengan model aktif dan RAM cukup, **Analisis AI** memilih dua langkah dari opsi yang tersedia berdasarkan jenis mod dan kode temuan. Nama file, log mentah dan skrip tidak masuk prompt. Fitur ini tidak menjalankan, menambal atau menghapus file mod.

Pemindaian menggabungkan izin saat ini, status runtime, pemeriksaan statis dan sesi terakhir yang awalnya masih terlihat di 1 MiB terakhir port.log. Log berbasis nama bisa mendahului penggantian file. Nama CLEO ganda tidak dicocokkan secara paksa. Untuk DYOM, pemeriksaan terbatas pada keberadaan dan keterbacaan skrip MPACK5/9 yang terpasang, slot misi serta laporan kegagalan model. Konflik pack menggunakan profil aktif dan menampilkan hingga 40 temuan. Pemindaian tidak menjamin misi bisa diselesaikan.

Panel terminal menampilkan waktu berjalan dan tahap yang dilaporkan layanan lokal. Model yang sudah ada di RAM tidak dimuat ulang. Batas tunggu total 60 detik untuk Lite atau 90 detik untuk Pro. Tekan Batal untuk kembali ke saran dasar.

**RZL Trainer 5.0.1** berhenti di 0AA2 pada log 5033D build 65. Build 67 memberi jawaban native untuk kueri versi CLEO 4.4, GetTickCount dan pemeriksaan pustaka yang aktif. Salin RZL-Trainer.cs ke CLEO di instalasi aktif, izinkan skrip yang dipercaya dan coba F2 atau Ctrl+R. Ctrl+C membuka Cheat Indonesia. Jika ada pemilihan bahasa, selesaikan dahulu. Tidak perlu memasang CLEO.asi Windows. Dukungan fungsi ini terbatas dan menu lengkap masih perlu diuji di perangkat.

## Memilih cara main

**PLAY Android.** Buka Mods & Engine → ASI (Eksperimental). Status terdeteksi berarti pemindai menemukan file. Status diizinkan berarti pengguna mengizinkannya. Keduanya belum membuktikan kode berjalan. Hanya fitur yang tersedia lewat adaptor atau plugin native yang dapat dipakai di sini. Jangan mengubah ekstensi .asi menjadi .so.

Build 66 menghapus adaptor SnowTrails beserta menu dan efek saljunya. File lama di penyimpanan pengguna tetap utuh dan dapat muncul di pemindai sebagai plugin Windows tanpa adaptor Android. Pengaturan lama tidak dibaca lagi.

**GTA PC · WINLATOR** (Android 8+). Untuk mencoba plugin Windows x86 lainnya, siapkan instalasi PC terpisah yang bisa diakses kedua aplikasi, dengan gta_sa.exe 32-bit serta ASI Loader yang sesuai. Tutup game PC dahulu. Isi jalur Android folder tersebut, misalnya `/storage/emulated/0/Download/GTA-PC`. Pilih **SALIN KE PC** pada plugin tepercaya dan cek daftar sebelum menyetujui. File senama .ini, .cfg, .dat, .json dan .xml ikut disalin jika tersedia. Maksimum 16 MiB per file. File berbeda tidak ditimpa. Jika proses terputus, periksa hasil lalu ulangi. Dependensi lain dan struktur khusus mod perlu dipasang manual.

**BUKA WINLATOR** membuka [aplikasi eksternal](https://github.com/brunodev85/winlator) bila tersedia. Jalankan container dan gta_sa.exe dari sana. Pemeriksaan kandidat DLL belum membuktikan loader terpasang. Kompatibilitas tergantung versi executable, loader, dependensi, serta lingkungan Windows. Game 32-bit tidak bisa memuat DLL x64. Aplikasi ini tidak menyertakan game PC, ASI Loader Windows atau Winlator.

Dokumen ini menjelaskan apa yang dimuat loader plugin native GTA Extreme Indonesia di Android, API plugin baru
(`pc_plugin_api.h`), plugin PoC bawaan APK, dan ASI Compatibility Inspector di launcher. Semua status di sini berasal
dari kode dan test host. **Tidak ada plugin yang terbukti berjalan di HP**: seluruh perilaku runtime berstatus
PENDING DEVICE TEST.

## 1. Ringkasan

| Jenis file | Dimuat? | Alasan |
|---|---|---|
| `.so` / `.asi` ELF arm64 (game arm64-v8a) atau ELF armv7 (game armeabi-v7a), shared library | Ya, setelah IZINKAN | `dlopen` + entry point (bagian 3) |
| ELF ABI lain (x86, x86_64, arm64 di game armv7, dll.) | Tidak | Ditolak dari header sebelum `dlopen` (`PortPluginError`) |
| Plugin Windows PE biasa | DLL tidak dimuat | Win32, Direct3D dan alamat fungsi GTA PC tidak tersedia di port ARM |
| `.asi` PE32 / PE32+ dengan ekspor khusus `GtaIndProfile` | Hanya profil visual yang disetujui | Interpreter terbatas |
| Plugin PoC bawaan APK (`libgtaind_poc.so`) | Hanya bila sakelar launcher ON | Default OFF, tidak pernah di Safe Mode |
| `cacmods.asi` yang dikenali dari SHA-256 (v56) | **File tidak pernah dijalankan** | Adapter native bawaan game menggantikan fiturnya (bagian 12); OFF bawaan, tidak di Safe Mode |

Eksekusi umum Windows PE tetap **Unsupported**. Sejak
v56 sebuah PE yang SHA-256-nya ada di registry adapter (bagian 10, Layer C) mendapat status sendiri dan fiturnya
diberikan oleh kode native game; file `.asi` itu sendiri tetap tidak dimuat dan tidak diubah.

### Pengaturan visual build 63

Di **Mods & Engine → ASI (Eksperimental)**, atur pilihan per instalasi, lalu mulai ulang game.
Pilihan awal mati. Safe Mode dan `LoadPlugins=0` menonaktifkannya.

- **HUD V** mengenali `V_HUD_.asi` 354816 byte lewat SHA-256. Taruh di folder game, pertahankan
  `GTAVHudmode/hudcolor.dat` dan `GTAVHudmode/V_HUDmode.ini`. Bar darah, armor dan napas memakai warna
  dan alpha latar dari data. Menu, radio dan shader PC belum tersedia.
- **Kamera bahu** untuk senjata api saat berjalan kaki. Z kiri, X kanan. Bila ada `imCamAim.SA.asi`
  atau `imCamAim.asi`, `aimingSets.dat` di sebelahnya bisa memberi nilai perkiraan dari baris empat kolom
  (nama/ID senjata, X, Y, Z). Baris lain dilewati.
- **Profil visual x86 / x64** muncul untuk ekspor khusus. Profil valid menggantikan dua sakelar di atas.
  Persetujuan terikat instalasi, lokasi dan hash. [Contoh dan batasan](examples/asi-profile/README.md).

Jalankan `python -I port/android/tools/fetch_iced.py` sebelum Gradle atau tes Java di checkout baru.
[Box86](https://github.com/ptitSeb/box86), [Box64](https://github.com/ptitSeb/box64),
[FEX](https://github.com/FEX-Emu/FEX) dan [Unicorn](https://github.com/unicorn-engine/unicorn) hanya ditinjau.
Penerjemahan instruksi saja belum menyediakan API Windows dan layout objek GTA PC yang diharapkan plugin.

## 2. Urutan pemeriksaan sebelum plugin dijalankan

1. Header dibaca (tanpa eksekusi). PE atau ABI salah → dicatat `unsupported` di `runtime_status.json`, selesai.
2. Kebijakan launcher (`plugins.conf`, P05): nonaktif, belum disetujui, berubah sejak disetujui (SHA-256), atau Safe
   Mode → tidak pernah di-`dlopen`.
3. `dlopen(RTLD_NOW | RTLD_GLOBAL)`. Gagal → `failed` dengan pesan `dlerror()`.
4. Entry point dipilih oleh `PlanAsiLoad` (`plugin_api_state.h`, diuji di host).

Folder dan aturan `global.ini` (`LoadPlugins`, `LoadFromScriptsOnly`, `LoadRecursively`, `LoadExtraPlugins`,
`DebugLog`) tetap mengikuti Ultimate ASI Loader seperti v1.0.x.

## 3. Entry point (backward compatible)

| Export plugin | Yang dipanggil |
|---|---|
| `InitializeASI` saja (plugin v1.0.x) | `InitializeASI()` — persis seperti sebelumnya |
| `GtaIndPluginGetApiVersion` + `GtaIndPluginInit` | `GtaIndPluginInit(&table)` bila versi mayor = 1 |
| Ketiganya | API dulu, lalu `InitializeASI()` |
| API dengan versi mayor lain | Jalur API ditolak; `InitializeASI` tetap dipanggil bila ada, kalau tidak → `failed` |
| Hanya salah satu simbol API | Dianggap tidak lengkap: sama seperti mayor lain |
| Tidak ada entry | `failed: no InitializeASI export` (seperti v1.0.x) |
| `GtaIndPluginInit` mengembalikan ≠ 0 | Tabel dilepas, tidak ada callback; `InitializeASI` tetap dipanggil bila ada |

## 4. API plugin `pc_plugin_api.h` (versi 1.0)

Header C89/C++98, tanpa pointer memori game. Satu tabel per plugin (maksimal 8 plugin memakai API sekaligus):

| Fungsi | Perilaku |
|---|---|
| `log(text)` | Satu baris ke port.log, diawali nama file plugin |
| `hud_text(slot, x, y, argb, sizePx, text)` | Teks HUD sampai dihapus. Slot 0–3, x/y 0..1 layar, ukuran 8–96 px, maks. 63 byte; karakter kontrol menjadi spasi. Nilai di luar batas atau NaN ditolak (0). Digambar lewat antrean render MoonLoader (owner 40–47, terpisah dari skrip 1–32) |
| `hud_clear(slot)` | Menghapus satu baris |
| `fps()` | Frame per detik yang diukur game |
| `game_time_ms()` | Waktu game (berhenti saat pause) |
| `config_int(key, fallback)` / `config_text(key, out, cap)` | Membaca `<nama plugin>.ini` di samping file plugin (`key=value`, `;`/`#` komentar, `[bagian]` diabaikan, baris terakhir menang; maks. 64 kunci, 16 KiB). Angka di luar int32 → fallback |
| `on_frame(cb, user)` | Dipanggil tiap frame saat bermain (bukan menu/loading/pause) |
| `on_pause(cb, user)` | Dipanggil sekali saat pause dan sekali saat lanjut |

Semua panggilan dari game thread. Bila tidak ada plugin yang memakai API, biaya per frame = satu cek.

## 5. Plugin PoC bawaan (EKSPERIMENTAL, default OFF)

- File: `libgtaind_poc.so` di APK (sumber `port/android/app/src/main/cpp/poc/gtaind_poc.c`, kode orisinal).
- Aktif hanya bila MODS › KELOLA MOD › ASI (EKSPERIMENTAL) › "Plugin PoC GTA IND" ON (`launcher.conf asi_poc=1`).
  Tidak dimuat di Safe Mode. Dimuat `RTLD_LOCAL`, hanya mengekspor dua simbol API.
- Menampilkan satu baris HUD "GTA IND PoC  FPS n" (10× per detik) dengan denyut warna hijau.
- Pengaturan di `<game>/plugins/gtaind_poc.ini`: `text=`, `x=` / `y=` (persen layar, 0–95), `size=` (8–96),
  `pulse=0|1`.
- Status sesi tercatat sebagai `plugins/gtaind_poc.so` di `runtime_status.json`.

## 6. ASI Compatibility Inspector (launcher)

MODS › KELOLA MOD › ASI (EKSPERIMENTAL) membaca header setiap `.so`/`.asi` (dan `.dll`/`.cleo` Windows di subfolder)
di executor latar belakang. Tidak ada yang dimuat atau dijalankan.

- **PE:** PE32/PE32+, mesin (i386, x64, arm64, …), daftar DLL yang diimpor, entry point yang diekspor.
- **ELF:** kelas, mesin, tipe (shared library?), `DT_NEEDED`, library yang tidak ada di Android/APK, simbol
  `InitializeASI` / `GtaIndPluginGetApiVersion` / `GtaIndPluginInit` yang terdefinisi dan global/weak.
- **Putusan:** ELF native: API GTA IND + entry / ELF native: InitializeASI / ELF native tanpa entry point / ELF ABI lain
  / Windows PE / bukan plugin / tidak bisa dibaca. Semua putusan adalah analisis statis.
- Tombol DETAIL, SALIN LAPORAN ASI, PINDAI ULANG; IZINKAN/NONAKTIFKAN memakai `plugins.conf` yang sama dengan P05.

### Database padanan bawaan (`AsiInspector.KNOWN`)

Hanya plugin yang fiturnya terverifikasi ada di game. Nama lain tidak diberi klaim apa pun.

| File Windows | Padanan di game |
|---|---|
| `CLEO.asi` | CLEO bawaan (skrip .cs, CLEO 4 + sebagian CLEO+/NewOpcodes) |
| `modloader.asi` | ModLoader bawaan (folder `modloader/`, PROFIL & KONFLIK) |
| `imfx.asi` | IMFX bawaan (switch "IMFX effects" di GRAPHICS) |
| `radarrect.asi` | RadarRect bawaan (switch "Rectangular radar" di MODS) |
| `driverview.asi` | Driver view bawaan (switch "Driver view" di MODS) |
| `GTASA_widescreen_fix.asi` | Widescreen Fix + Hor+ bawaan |
| `gta3vcsa_resolution_override.asi` | RESOLUTION SCALE di GRAPHICS |
| `flickr.asi` | Flickr Fix bawaan |
| `SilentPatchSA.asi` | SilentPatch bawaan (perbaikan yang berlaku di port) |
| `III.VC.SA.LimitAdjuster.asi` | Limit Adjuster bawaan |

Dari folder referensi GTA EI v7.1 (9 file `.asi`, semuanya PE32 i386), hanya `wshps.asi` yang tidak punya padanan
terverifikasi: fungsinya tidak bisa dipastikan dari file (tanpa string identitas selain nama proyek), jadi tidak
diklaim.

## 7. Laporan kelayakan (feasibility)

| Pendekatan | Putusan | Alasan |
|---|---|---|
| Menjalankan ASI Windows langsung | Tidak layak | Instruksi x86 32-bit, format PE, import Win32 (KERNEL32, USER32, MSVCR, d3d9). Android ARM tidak punya loader PE maupun API ini |
| Emulasi x86 + lapisan Win32 | Tidak layak / tidak aman | ASI menulis langsung ke alamat `gta_sa.exe` 1.0 US (hook, patch byte). Biner Android ini hasil kompilasi ulang dengan tata letak memori berbeda, sehingga setiap patch akan merusak memori. Juga akan membuka akses memori native tanpa batas |
| Fitur ASI populer dibangun native | **Dipakai** | IMFX, RadarRect, DriverView, Widescreen Fix, SilentPatch, Limit Adjuster, CLEO, ModLoader sudah native (P00–P05b) |
| Plugin ELF native dengan `InitializeASI` | **Didukung** | Sejak v1.0.x, tetap sama |
| API plugin ber-versi tanpa pointer | **Didukung (EKSPERIMENTAL)** | Bagian 4; diperluas hanya lewat fungsi yang divalidasi |

## 8. Test & regresi

| ID | Isi | Test |
|---|---|---|
| REG-189 | Kompatibilitas mundur: hanya `InitializeASI`, hanya API, keduanya | test_asi_plugin_api |
| REG-190 | Mayor lain / API tidak lengkap: jalur API ditolak, `InitializeASI` tetap | test_asi_plugin_api |
| REG-191 | HUD text & konfigurasi tervalidasi dan terbatas (8 tabel, 4 slot, 64 kunci, int32 di long 32-bit) | test_asi_plugin_api |
| REG-192 | Callback: pause hanya saat berubah, frame hanya saat bermain, tabel yang dilepas tidak dipanggil | test_asi_plugin_api |
| REG-193 | Wiring loader: header + kebijakan sebelum `dlopen`, rencana entry, gerbang PoC (OFF, Safe Mode), frame | test_asi_plugin_api |
| REG-194 | Plugin PoC dengan tabel palsu: versi, konfigurasi, baris HUD + FPS, pause | test_asi_plugin_api |
| REG-195 | Inspector PE + database padanan (termasuk 9 `.asi` referensi, read-only) | AsiInspectorTest |
| REG-196 | Inspector ELF: ABI, `DT_NEEDED`, library hilang, entry point; 4000 file rusak tanpa exception | AsiInspectorTest |
| REG-197 | Launcher: inspeksi di executor latar, tidak pernah memuat; sakelar PoC default OFF | AsiInspectorTest |

Mutasi: `tests/mutations/p11_asi.json` (29 mutasi). Sumber PoC sendiri tidak dimutasi oleh `mutate.py` (pohon yang
didukung hanya `port/linux/platform`, Java dan `src/`); perilakunya dikunci oleh REG-194.

## 9. PENDING DEVICE TEST

- PoC ON: baris HUD muncul di posisi `gtaind_poc.ini`, FPS bergerak, hilang saat pause/menu, tidak muncul di Safe Mode.
- PoC OFF (default): tidak ada `libgtaind_poc.so` di daftar status, tidak ada overhead.
- Plugin ELF pihak ketiga dengan `InitializeASI` tetap berjalan seperti v1.0.4.
- `.asi` Windows di folder game: tercantum "Windows PE", tidak pernah dimuat, padanan tampil.
- (v56) Bagian 10–14: lapisan A–F, adapter cacmods, dan checklist di `DEVICE_TEST_CHECKLIST.md` (C1–C10).

## 10. Lapisan kompatibilitas build 56

| Lapisan | Isi | Status |
|---|---|---|
| A — Loader ELF | Bagian 2–4 (v55), tidak berubah | Didukung |
| B — Inspector PE diperluas | `AsiInspector`: PE32/PE32+, mesin, DLL **dan fungsi** yang diimpor (nama & ordinal, maks 2048 per file, ditandai "terpotong" bila lebih), ciri ("Dibuat untuk"): DirectX 9, D3DX9, input Win32, ImGui, SA-MP, plugin-sdk, thread sendiri, patch memori, akses file; SHA-256 seluruh file. Parser terbatas; 4000 file rusak tanpa exception | Didukung (hanya membaca) |
| C — Registry adapter | `asi_adapters.h` (game) = `AsiAdapterRegistry.java` (launcher), dicek sinkron oleh test: SHA-256 → adapter native + tabel fitur jujur (NATIVE / MAPPED / EKSPERIMENTAL / TIDAK ADA) | Didukung, 1 adapter (cacmods) |
| D — Layanan bersama | `adapter_services.h/.cpp`: cuaca (paksa/lepas, 0–22), jam, filter infrared, FPS terukur, waktu game, Safe Mode, log, gambar 2D. Adapter memakai layanan ini, bukan alamat memori | Didukung (dipakai cacmods) |
| E — Subset 2D | `d2d_subset.h`: rect, line (dipotong Liang-Barsky), text 6–96 px, alpha, scissor, push/pop (8), maks 64 perintah/frame; blend selain alpha straight **ditolak dan dihitung**, tidak digambar mirip-mirip. Diteruskan ke antrean `moon_render` (owner 48). Bukan "DirectX 9 kompatibel" | Didukung (subset) |
| F — Eksekusi PE | Laporan kelayakan saja (bagian 11). Tidak ada kode yang menjalankan PE di APK | Tidak dibuat (keputusan proyek) |

### Status Plugin Manager

`Native Android`, `Adapter native`, `Sebagian`, `Eksperimental`, `Terdeteksi saja`, `Dependensi hilang`, `ABI salah`,
`PE Windows tidak didukung`, `Nonaktif`, `Diblokir Safe Mode`, `Error runtime`. Tiap baris ASI juga menampilkan kolom
Terdeteksi / Kompatibel / Aktif / Dimuat / Diverifikasi runtime. "Diverifikasi runtime" selalu **belum (PENDING DEVICE
TEST)**: launcher tidak pernah mengklaim hasil di HP. Urutan keputusan (`Decide`, sama di C++ dan Java):

- PE tanpa adapter → PE Windows tidak didukung (tidak ada sakelar yang membuatnya jalan).
- PE dengan adapter: Safe Mode → Diblokir; adapter OFF → Terdeteksi saja; error sesi → Error runtime; selain itu status
  adapter (Sebagian bila ada fitur yang tidak diberikan).
- ELF: ABI salah → ABI salah; library hilang → Dependensi hilang; Safe Mode → Diblokir; dinonaktifkan → Nonaktif; tanpa
  entry point / gagal → Error runtime; selain itu Native Android.

## 11. Laporan kelayakan Layer F (menjalankan PE Windows di HP)

Putusan: **tidak layak untuk APK ini**. Rinciannya:

| Aspek | Temuan |
|---|---|
| ISA | ASI GTA SA adalah kode x86 32-bit. HP arm64/armv7 tidak bisa menjalankannya tanpa penerjemah biner (interpreter atau dynarec/JIT). |
| Loader PE | Perlu memetakan section, relokasi, TLS, import, `DllMain` dengan aturan Windows. Android tidak punya loader ini; harus ditulis atau diambil dari proyek lain. |
| Calling convention | `__cdecl`/`__stdcall`/`__thiscall` x86 ↔ AAPCS ARM: setiap panggilan lintas (game ↔ ASI) perlu thunk per tanda tangan fungsi. |
| Win32 | cacmods saja mengimpor 101 fungsi KERNEL32, 21 USER32, 3 IMM32, 3 d3dx9_43 (dibaca dari tabel import, Layer B). Tiap fungsi perlu implementasi setara. |
| Direct3D 9 | ASI ber-overlay (ImGui) mengaitkan `IDirect3DDevice9` (EndScene/Reset). Game Android merender lewat GLES, tidak ada device D3D9 untuk dikaitkan; perlu penerjemah D3D9→GLES penuh. |
| plugin-sdk | plugin-sdk memanggil fungsi `gta_sa.exe` 1.0 US lewat alamat absolut. Game ini hasil kompilasi ulang: alamat itu tidak berisi fungsi yang sama. |
| Struktur GTA PC | ASI membaca/menulis struct game dengan offset PC 32-bit. Tata letak struct di build ARM berbeda (pointer 64-bit di arm64, padding berbeda). |
| Translasi pointer | `pc_compat_bridge` hanya memetakan beberapa wilayah yang diverifikasi untuk CLEO (baca terbatas). Menerjemahkan setiap pointer ASI secara umum tidak mungkin dibuktikan aman. |
| Threading | ASI sering membuat thread sendiri yang memanggil fungsi game tanpa sinkronisasi; di game ini hanya thread game yang boleh menyentuh state. |
| Isolasi | Kode x86 di proses yang sama bisa menulis ke memori mana pun (termasuk Native Vault). Isolasi proses terpisah butuh IPC per frame dan tetap tidak memberi akses ke state game. |
| Performa HP entry-level | Penerjemahan x86 + D3D9→GLES menambah beban CPU/GPU di atas game; pada HP RAM ≤ 3 GB dan GPU kelas Mali-G52 tidak ada ruang (tidak diukur: tidak ada perangkat di sesi ini, tidak ada kode yang dibuat). |
| Library kandidat & lisensi | box86/box64 (MIT), FEX-Emu (MIT), QEMU user-mode (GPL-2.0), Unicorn (GPL-2.0), Wine (LGPL-2.1+), DXVK (zlib; menargetkan Vulkan, bukan GLES). Lisensi menurut halaman proyek publik, perlu dicek ulang sebelum dipakai. GPL tidak cocok dengan Native Vault yang tertutup. Ukuran tidak diukur: biner pihak ketiga tidak diunduh (aturan proyek). |

Kesimpulan: jalur yang dipakai adalah **adapter native per mod** (Layer C) di atas layanan bersama (Layer D) dan
subset 2D (Layer E). APK tidak berisi kode eksekusi PE; tidak ada PE dari folder referensi yang ikut ke APK (dicek di
verifikasi build).

## 12. Adapter cacmods (P10)

Dikenali dari **SHA-256** `cd4bed33f67a8cbc8bb12b8743aa224cf7d39d14493f6b06edd714e2f790023a` (654.336 byte), nama
file apa pun, di folder game / `scripts` / `plugins` / `update`. Fitur dibaca dari string dan tabel import file itu
(read-only, salinan analisis di scratch, tidak di-commit). Bagian SA-MP pada file itu tidak relevan untuk single player.

| Fitur cacmods | Status | Di game Android |
|---|---|---|
| Weather Changer | NATIVE | `CWeather::ForceWeatherNow` / `ReleaseWeather`; dipasang lagi bila skrip/muat melepasnya |
| Time Changer | NATIVE | `CClock::SetGameClock`; kunci jam: dikembalikan maks 1×/detik bila berubah |
| Live FPS | NATIVE | FPS terukur game (`PortFrameRate`), teks "Live FPS: (x)" |
| Damage Informer | NATIVE | dari `ComputeDamageResponse` (guarded): damage yang kamu berikan + sisa health target, 4 baris, 0,5–10 detik |
| Thermal Vision | EKSPERIMENTAL | `CPostEffects::m_bInfraredVision`; hanya dimatikan bila adapter yang menyalakan |
| FPS Unlock/Max/Min | MAPPED | Frame Limiter menu game |
| FPS Boost | MAPPED | preset GRAPHICS KENTANG |
| Aspect Ratio | MAPPED | Widescreen |
| Brightness Fix | MAPPED | Kecerahan game (Display Setup › Brightness = KECERAHAN di GRAPHICS): gamma ramp rumus PC sekali di present pass, teruji host (REG-282..289). Cara kerja persis fitur cacmods tidak terdokumentasi (readme hanya nama); tampilan HP PENDING DEVICE TEST |
| Fake FPS | TIDAK ADA | hanya memalsukan angka; tidak dibuat |
| Y-Axis Fix | TIDAK ADA | khusus mouse PC |
| Auto Bike Spam | TIDAK ADA | fitur SA-MP |

Status gabungan saat ON: **Sebagian**. Alur: MODS › ASI → baris cacmods → PENGATURAN CACMODS (per instalasi, OFF
bawaan) → `launcher.conf` `cacmods=1` + `cacmods_*` hanya bila file cocok dan bukan Safe Mode → `main.c`
`GTASA_PORT_CACMODS*` → `cacmods_native.cpp`. Di game: CHEAT MENU › tab **Cacmods** (muncul hanya bila adapter
berjalan) mengirim perintah 1–7 ke antrean atomik 8 slot yang dikerjakan di thread game. Biaya saat OFF: satu cek
per frame. `V_HUD_.asi`: hanya dideteksi Inspector, tanpa klaim.

## 13. Test & regresi v56

| ID | Isi | Test |
|---|---|---|
| REG-268 | Registry: SHA-256 saja (panjang/hex/huruf), tabel fitur jujur | test_asi_adapters |
| REG-269 | Status Plugin Manager (`Decide`, `AdapterStatus`, nama status) | test_asi_adapters |
| REG-270 | Kebijakan cacmods: parse, cuaca, jam & kunci, thermal milik siapa, perintah, damage informer, FPS | test_asi_adapters |
| REG-271 | Subset 2D: clip, tolak blend, push/pop, batas perintah/teks | test_asi_adapters |
| REG-272 | Wiring: hook damage guarded, frame hook, layanan, env, JNI, CMake | test_asi_adapters |
| REG-273 | Inspector Layer B: import per fungsi PE32/PE32+, ciri, SHA-256, batas, 4000 file rusak, `.asi` GTA EI dan cacmods (bila ada) | AsiAdapterTest |
| REG-274 | Tabel launcher = `asi_adapters.h` | AsiAdapterTest |
| REG-275 | Status dan kolom, tidak pernah mengklaim runtime | AsiAdapterTest |
| REG-276 | Pengaturan per instalasi, launcher.conf, pencocokan file, menu in-game, wiring | AsiAdapterTest |

Mutasi: `tests/mutations/v56_p09_asi.json` (21) dan `v56_p10_cacmods.json` (28).

## 14. PENDING DEVICE TEST (v56)

Lihat `DEVICE_TEST_CHECKLIST.md` bagian "build 56 — ASI & adapter cacmods" (C1–C10).

## 15. EOL (62) — plugin Android dan paket modloader

Plugin Manager mengenali .asi/.so di akar paket aktif dan satu tingkat di bawahnya. File dalam folder
.img dan paket nonaktif dilewati. Plugin ELF yang sesuai ABI perlu izin per file, termasuk pada instalasi baru.
Safe Mode, LoadPlugins=0 dan LoadFromScriptsOnly=1 menonaktifkan penemuan plugin paket saat bermain.
File PE Windows hanya diperiksa. Laporan pemuatan aktual tetap menentukan apakah plugin berhasil dijalankan.

API 1.1 menambahkan `key_down(vk)` dan `slow_motion(scale)` di ujung tabel 1.0 untuk callback per frame.
Plugin bawaan Bullet Time memakai API ini. Nyalakan lewat halaman ASI lalu jalankan ulang game.
Tahan F8 untuk 35% kecepatan, lepas untuk kembali. File opsional `plugins/gtaind_bullet_time.ini`
menerima `vk=119` dan `percent=35` pada baris terpisah. Skala yang diubah misi diprioritaskan.
Implementasi ini tidak memuat kode Bullet Time Windows.

## 16. EOL (65) — AI Native ASI Porter, Capability Database & Generic Compatibility Engine

### Tiga Mode Opsional (default: Tanpa AI)
1. **Tanpa AI (0 MB tambahan):** bawaan untuk semua pengguna & instalasi baru. Memuat seluruh fitur game, adapter resmi (`cacmods`, `vhud`), database kemampuan fungsi, analisis statis, dan 4 keluarga profil konfigurasi generik secara penuh tanpa memuat `libgtaind_asi_ai.so`.
2. **AI Lite (`Qwen2.5-Coder-1.5B-Instruct-GGUF Q4_K_M`, `1,117,320,768` bytes):** opsional, khusus `arm64-v8a`, diunduh dari Hugging Face pinned revision `f86cb2c1fa58255f8052cc32aeede1b7482d4361` atau impor offline SAF.
3. **AI Pro (`Qwen3-4B-GGUF Q4_K_M`, `2,497,280,256` bytes):** opsional, khusus `arm64-v8a`, diunduh dari Hugging Face pinned revision `bc640142c66e1fdd12af0bd68f40445458f3869b` atau impor offline SAF.

### Arsitektur & Batas Jujur
- **Database tunggal (single source of truth):** `port/android/tools/asi_capabilities_db.json` → `gen_asi_capabilities.py` menghasilkan `port/linux/platform/asi_capabilities_gen.inc`, `AsiCapabilitiesGen.java`, dan `assets/asi_capabilities.json` (24 entri, 21 handler terdaftar; teruji kesetaraan Java == C++).
- **Proses terisolasi:** `libgtaind_asi_ai.so` (ARM64-only, `llama.cpp b13540`, CPU NEON `-march=armv8-a`) hanya dimuat di `AsiAiService` (`android:process=":asi_ai"`, `exported="false"`). Sebelum `:game` dimulai, `AsiAiClient.releaseBeforePlay()` membatalkan inferensi dan melepas model/konteks.
- **4 keluarga profil generik (tanpa whitelist nama/hash):**
  1. Generic HUD Color & Alpha (`hudcolor.dat` / `RADAR_BAR_P1` / INI RGB+alpha)
  2. Generic Camera Configuration (`aimingSets.dat`)
  3. Generic HUD Text / FPS Overlay (`hud_text` dengan `{fps}` aktual, `show_fps`)
  4. Generic Input-Triggered Effects (`slowmo_vk`, `weather_vk`, `toggle_hud_vk`, plus `weather_id`, `game_hour`, `thermal_vision`)
- **Validator deterministik:** saran JSON AI (dibatasi grammar GBNF) wajib lulus validasi skema, field, evidence nyata, dan capability terdaftar. Seluruh nilai runtime dihitung ulang secara deterministik dari file konfigurasi asli. DLL Windows asli tetap tidak dieksekusi.
- **Belum didukung (dilaporkan eksplisit):** shader DirectX 9/D3DX9 kustom, patch memori mentah `gta_sa.exe`, hook SA-MP (`samp.dll`), dan hook audio `bass.dll`.
