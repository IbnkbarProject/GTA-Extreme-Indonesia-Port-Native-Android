# REGRESSION MATRIX — GTA Extreme Indonesia Android · v1.1.0 (55) Next Generation + v1.1.0 (56)

Tambahan v56. REG-047 mencakup nama dan kombinasi LMB/RMB, REG-215 mencakup tap satu polling,
dua pemilik, mouse fisik dan reset, REG-277 mencakup waktu animasi dan reset sampel.
REG-199 membandingkan tag dengan nomor build eksplisit. Interaksi di HP masih perlu diuji.

Baseline: v1.0.4 (54), commit `616e5cb83`. Created in P00. Updated at every phase checkpoint. ID tidak pernah didaur ulang.

## Status

| Status | Arti |
|---|---|
| **PASS** | Suite host di `tests/` lulus dengan source produksi (clang++ dan g++, atau Java 17), dan mutasi terkait tertangkap. |
| **FAIL** | Test gagal, atau tester melaporkan gejala pada build terakhir. |
| **PENDING DEVICE TEST** | Butuh HP/emulator. Sesi ini tidak punya perangkat (`adb devices` kosong). |
| **NOT APPLICABLE** | Tidak berlaku untuk lingkup ini (alasan dicantumkan). |
| **BLOCKED** | Tidak bisa diuji karena bahan uji tidak tersedia (alasan dicantumkan). |
| **UNVERIFIED** | Belum ada test host. Status historis menurut HANDOFF, belum dibuktikan ulang di sesi ini. |

Tidak ada status VERIFIED tanpa bukti. Status perangkat **tidak pernah** diisi PASS dari test host.

## Kolom umum

Kolom berikut berlaku untuk setiap baris:
- **Test procedure:** `python -I tests/tools/run_all.py --scratch <dir> --filter <suite>`, lalu mutasi di `tests/mutations/*.json` dijalankan lewat `tests/tools/mutate.py`.
- **Expected:** semua CHECK pada case yang menyebut ID itu lulus, dan setiap mutasi yang `covers` ID itu tertangkap.

Kolom "Found → Fixed" diambil dari bagian HANDOFF tempat kasus itu pertama kali dan terakhir dicatat (vNN = versionCode, P7x = Phase 7x).

## Ringkasan P00 (diperbarui per checkpoint)

| Kelompok | Total | Host PASS | Host UNVERIFIED | Host BLOCKED / N/A | Device FAIL (laporan tester) | Device PENDING |
|---|---|---|---|---|---|---|
| CLEO & SCM (001–020) | 20 | 13 | 7 | 0 | 0 | 20 |
| ModLoader & model (021–033) | 13 | 9 | 4 | 0 | 0 | 13 |
| Streaming & render (034–044) | 11 | 7 | 4 | 0 | 0 | 11 |
| Input & HUD (045–055) | 11 | 9 | 2 | 0 | 0 | 11 |
| Plugin & launcher (056–070) | 15 | 5 | 10 | 0 | 2 | 12 (+1 N/A: REG-068) |
| Tambahan v54 (071–086) | 16 | 4 | 7 | 5 | 5 | 11 |
| HOME original (087–094) | 8 | 7 | 1 | 0 | 0 | 8 |
| **Total** | **94** | **54** | **35** | **5** | **7** | **86** |

Kasus dengan PASS host parsial tetap ditandai PENDING DEVICE TEST.

## CLEO dan SCM

| ID | Bug | Found → Fixed | Gejala / bukti | Root cause → mekanisme perbaikan | File / fungsi | Pemicu regresi | Suite | Host | Device | Last verified |
|---|---|---|---|---|---|---|---|---|---|---|
| REG-001 | CLEO 0AB2 multi-return | v53 → v53 | Caller menerima (vN, sampah, sampah) | `CollectParameters(1)` N× menimpa `ScriptParams[0]` → setiap nilai disimpan di slot sendiri; output list berhenti di 0 | `scm_return.h`, `cleo.cpp` case 0AB2 | Kembali ke slot tunggal | scm_return | PASS | PENDING DEVICE TEST | P00 host |
| REG-002 | CLEO FYP XOR-16 decryption | P7D → v51 | SAITAMA 531 KB butuh 55–136 s | Stub SCM 16 opcode/byte → dekripsi native setelah 203 byte stub + 3 konstanta cocok persis | `cleo_cryptor.h`, `cleo.cpp` | Pencocokan stub dilonggarkan | cleo_cryptor | PASS | PENDING DEVICE TEST | P00 host |
| REG-003 | Atomic preemption | v53 → v53 | NULL handle di 09CC/0400/0441 (crash v52) | Potongan budget di tengah AND/OR → yield hanya di batas blok, dengan batas keras 64 langkah | `cleo_budget.h`, `cleo.cpp` RunThreads | Yield di tengah blok | cleo_budget | PASS | PENDING DEVICE TEST | P00 host |
| REG-004 | CLEO execution budget | v51 → v53 | Script berat memakan frame | Batas langkah/waktu + grace + burst dekripsi | `cleo_budget.h` | Budget tanpa batas | cleo_budget | PASS | PENDING DEVICE TEST | P00 host |
| REG-005 | Stale handle guards | P5 → v53 | Crash pool handle basi | Guard per command di `src/` (guarded) | `script*.cpp` (PLATFORM_LINUX) | Guard dilepas | — | UNVERIFIED | PENDING DEVICE TEST | v53 (HANDOFF) |
| REG-006 | Invalid ped/vehicle/object handle | P5 → v53 | Dereference NULL | Cek `GetAt()` NULL. Celah `LocateCharCommand` (00FE) ditemukan di P0 audit → REG-095+ | `script5.cpp` dll. | Handle invalid | — | UNVERIFIED | PENDING DEVICE TEST | v53 (HANDOFF) |
| REG-007 | SCM parameter synchronization | v53 → v53 | PC/parameter bergeser | Konsumsi operand sesuai daftar + `SkipParametersToEnd` | `scm_return.h`, `cleo.cpp` | Operand dilewati/terbaca ganda | scm_return | PASS | PENDING DEVICE TEST | P00 host |
| REG-008 | DBALL Z Goku Kamehameha | v53 → v53 | Ledakan di koordinat acak | = REG-001 (raycast `ret 3`) | `scm_return.h` | = REG-001 | scm_return | PASS (logika) | PENDING DEVICE TEST | P00 host |
| REG-009 | Saitama transformation | v50 → v54 | Crash dan skin putih | Model store, TXD namespace, guard handle | `model_store_policy.h`, `modloader_policy.h` | Lihat REG-025/031 | model_policies | UNVERIFIED (gameplay) | PENDING DEVICE TEST | v54 (HANDOFF) |
| REG-010 | CLEO PC compatibility bridge | P4 → v52 | Mod PC butuh alamat PC | Alamat virtual 32-bit + proxy pool | `pc_compat_bridge.*` | Akses pointer mentah | — | UNVERIFIED | PENDING DEVICE TEST | v52 (HANDOFF) |
| REG-011 | Keyboard typing (DYOM) | v41 → v53 | Huruf bocor ke mod lain | Detektor loop ketik DYOM (latch 20 frame) | `dyom_typing.h` | Latch dilepas | text_input | PASS | PENDING DEVICE TEST | P00 host |
| REG-012 | NUM0–NUM9 dan NUM decimal | v53 → v53 | Numpad tidak terkirim | Pemetaan VK numpad di toolbar | `ModToolbar.java`, `FloatingShortcut.java` | Nama/VK numpad hilang | FloatingShortcutTest (NUM5) | PASS (parsing) | PENDING DEVICE TEST | P00 host |
| REG-013 | Sticky SHIFT | v53 → v53 | SHIFT tidak bertahan | STICKY sampai tap berikutnya | `ModToolbar.java` | Sticky dilepas | — | UNVERIFIED | PENDING DEVICE TEST | v53 (HANDOFF) |
| REG-014 | DYOM mission loading | P6 → P6 fix 1 | NO_PAK | Jalur MPACK | `mpack_port.h` | — | — | UNVERIFIED | PENDING DEVICE TEST | P6 (HANDOFF) |
| REG-015 | DYOM editor | v41 → v46 | Editor salah terdeteksi | Hanya help permanen yang dihitung | `play_policy.h` `PortDyomHelpActive` | Help sementara dihitung | play_policy | PASS | PENDING DEVICE TEST | P00 host |
| REG-016 | Animation selection | v52 → v52 | Emote DYOM | Keyboard emote | Java toolbar | — | — | UNVERIFIED | PENDING DEVICE TEST | v52 (HANDOFF) |
| REG-017 | CREATE_CAR dan MatFX | v54 → v54 | `RpMatFXMaterialGetEffects` crash | Validasi stream RW + guard `CREATE_CAR` loaded/RwObject | `rw_stream_validate.h`, `script.cpp` | NOMATERIAL diindeks | rw_stream_validate | PASS (validator) | PENDING DEVICE TEST | P00 host |
| REG-018 | Black screen dan render recovery | v53 → v54 | Layar hitam permanen | Lifecycle RUNNING/PAUSED/REBINDING/FAILED, `RQ_FAILED` eksplisit | `render_lifecycle.h` | Frame diproses tanpa surface | render_lifecycle | PASS | PENDING DEVICE TEST | P00 host |
| REG-019 | DYOM cutscene | P5 → v54 | Cutscene DYOM dianggap editor | `PortDyomHelpActive`, deteksi cutscene | `play_policy.h` | = REG-015 | play_policy | PASS (helper) | PENDING DEVICE TEST | P00 host |
| REG-020 | Input isolation CLEO dan Lua | v41 → v53 | Jutsu menyala saat mengetik | `.cs` tidak melihat key/cheat saat DYOM mengetik | `dyom_typing.h` | Isolasi dilepas | text_input | PASS (CLEO; Lua UNVERIFIED) | PENDING DEVICE TEST | P00 host |

## ModLoader dan model

| ID | Bug | Found → Fixed | Gejala / bukti | Root cause → mekanisme perbaikan | File / fungsi | Pemicu regresi | Suite | Host | Device | Last verified |
|---|---|---|---|---|---|---|---|---|---|---|
| REG-021 | Loose IDE dan IPL | v50 → v54 | Baris IDE GTA EI ditolak | Token ketat dengan field trailing opsional | `model_store_policy.h`, `loose_data.h` | Validasi terlalu ketat | model_policies (strict int) | PASS (parsial) | PENDING DEVICE TEST | P00 host |
| REG-022 | lines.txt | v50 → v50 | — | Merge data | `data_merge.h` | — | — | UNVERIFIED | PENDING DEVICE TEST | v50 (HANDOFF) |
| REG-023 | Multi-pack animgrp.dat | v47 → v52 | Animasi pack hilang | Merge animgrp | `animgrp_merge.h` | — | — | UNVERIFIED | PENDING DEVICE TEST | v52 (HANDOFF) |
| REG-024 | IMG folder dan standalone TXD | P6 fix 4 → v54 | TXD salah | Kebijakan pack | `modloader_policy.h` | — | model_policies | PASS | PENDING DEVICE TEST | P00 host |
| REG-025 | Saitama DFF/TXD pairing | v54 → v54 | Slot `saitama` mendapat sprite | TXD folder-IMG untuk stream, `models/txd` untuk byBase | `modloader_policy.h` | Pemenang v53 | model_policies | PASS | PENDING DEVICE TEST | P00 host |
| REG-026 | DXT1A skin alpha | P7D → v47 | Alpha skin | Dekoder DXT | `DXTTextureSwizzler.cpp` | — | — | UNVERIFIED | PENDING DEVICE TEST | v47 (HANDOFF) |
| REG-027 | White skin | P7I → v54 | Skin putih | = REG-025 (satu defect terbukti); H4c/H4d tetap hipotesis | `modloader_policy.h` | = REG-025 | model_policies | PASS (defect terbukti) | PENDING DEVICE TEST | P00 host |
| REG-028 | Duplicate basename resolution | v54 → v54 | Basename bentrok | Hanya konflik TXD yang terbukti yang diubah | `modloader_policy.h` | Konflik lain ikut diubah | model_policies | PASS | PENDING DEVICE TEST | P00 host |
| REG-029 | ModLoader cache dan stamp | P2 → v54 | Image basi | Versi kebijakan dalam signature | `modloader_policy.h` `kPackPolicyVersion` | Versi tidak naik | model_policies | PASS (versi) | PENDING DEVICE TEST | P00 host |
| REG-030 | Profile enable/disable | P2 → P7B | Mod disable masih jalan | `modloader.ini` profile | `modloader.cpp` | — | — | UNVERIFIED | PENDING DEVICE TEST | P7B (HANDOFF) |
| REG-031 | IDE model store overflow | v54 → v54 | Weapon ke-52 menimpa clump store | Keputusan store + kapasitas baru | `model_store_policy.h` | `>=` jadi `>` | model_policies | PASS | PENDING DEVICE TEST | P00 host |
| REG-032 | Invalid model type override | v54 → v54 | ID ditimpa tipe lain | REJECT_TYPE_CONFLICT | `model_store_policy.h` | Cek tipe dilepas | model_policies | PASS | PENDING DEVICE TEST | P00 host |
| REG-033 | Parent TXD resolution | v54 → v54 | TXD parent belum siap | Dependency streaming | `stream_dependency.h` | — | stream_dependency | PASS (klasifikasi) | PENDING DEVICE TEST | P00 host |

## Streaming dan render

| ID | Bug | Found → Fixed | Gejala / bukti | Root cause → mekanisme perbaikan | File / fungsi | Pemicu regresi | Suite | Host | Device | Last verified |
|---|---|---|---|---|---|---|---|---|---|---|
| REG-034 | Streaming priority counter | v54 → v54 | Antrean macet | Resync counter dari list nyata | `stream_dependency.h` | Counter negatif | stream_dependency | PASS | PENDING DEVICE TEST | P00 host |
| REG-035 | Dependency scheduling | v54 → v54 | "txd missing" 232/238 | Tunggu dependency in-flight, kecuali batch sama | `stream_dependency.h` | In-flight diizinkan | stream_dependency | PASS | PENDING DEVICE TEST | P00 host |
| REG-036 | Pending TXD dan IFP | v54 → v54 | Slot TXD −1 | `PortValidSlot` | `stream_dependency.h` | Slot tak dicek | stream_dependency | PASS | PENDING DEVICE TEST | P00 host |
| REG-037 | Streaming queue progress | v54 → v54 | Channel idle | Fallback + in-flight stale 2000 ms | `stream_dependency.h` | Tunggu selamanya | stream_dependency | PASS | PENDING DEVICE TEST | P00 host |
| REG-038 | Texture loading latency | v54 → v54 | — | Telemetri `[stream]` | `stream_telemetry.h` | — | — | UNVERIFIED | PENDING DEVICE TEST | v54 (HANDOFF) |
| REG-039 | Streaming failure recovery | v54 → v54 | Model rusak di-request terus | `gPortModelFailures` cap 2 | `streaming.cpp` | — | — (P01a menambah) | UNVERIFIED | PENDING DEVICE TEST | v54 (HANDOFF) |
| REG-040 | Grass batching | P7F → v52 | Draw call rumput | Batching RwIm3D | `grass_order.h` | — | — | UNVERIFIED | PENDING DEVICE TEST | v52 (HANDOFF) |
| REG-041 | Grass distribution | v50 → v52 | — | Urutan grass | `grass_order.h` | — | — | UNVERIFIED | PENDING DEVICE TEST | v52 (HANDOFF) |
| REG-042 | Render lifecycle | v54 → v54 | Frame ke surface mati | Bind ulang sebelum proses | `render_lifecycle.h` | Proses tanpa surface | render_lifecycle | PASS | PENDING DEVICE TEST | P00 host |
| REG-043 | Low-memory handling | v49 → v54 | lmkd kill tanpa crash line (TECNO KL4) | Watch MemAvailable + trim sesuai pemakaian | `mem_policy.h` | Lantai/target diubah | mem_policy | PASS | PENDING DEVICE TEST | P00 host |
| REG-044 | Android Go performance tier | P7A → v49 | OOM di Go | Tier 192/256/384/512 + lantai Go | `mem_policy.h`, `GameFolder.java` | Tier/lantai berubah | mem_policy, StorageAndTiersTest | PASS | PENDING DEVICE TEST | P00 host |

## Input dan HUD

| ID | Bug | Found → Fixed | Gejala / bukti | Root cause → mekanisme perbaikan | File / fungsi | Pemicu regresi | Suite | Host | Device | Last verified |
|---|---|---|---|---|---|---|---|---|---|---|
| REG-045 | Controller input | P6 fix 3 → v50 | Binding pad hilang | Default dipertahankan bila file tidak mengikat tombol | `play_policy.h` | Default ditimpa | play_policy | PASS (helper) | PENDING DEVICE TEST | P00 host |
| REG-046 | Gamepad | P6 fix 3 → v50 | = REG-045 | = REG-045 | `GamepadMonitor.java` | — | play_policy | PASS (helper) | PENDING DEVICE TEST | P00 host |
| REG-047 | Floating shortcuts | v50 → v51 | — | Parse/serialize | `FloatingShortcut.java` | Parse/serialisasi rusak | FloatingShortcutTest | PASS | PENDING DEVICE TEST | P00 host |
| REG-048 | Keyboard shortcuts | v50 → v53 | — | Token key + NUM+ | `FloatingShortcut.java` | Token NUM+ terpecah | FloatingShortcutTest | PASS | PENDING DEVICE TEST | P00 host |
| REG-049 | HUD backup dan restore | v50 → v50 | Layout hilang setelah reinstall | `hud_layout.ini` atomik, batas 1 MiB | `HudBackupStore.java` | Batas/atomic dilepas | StorageAndTiersTest | PASS | PENDING DEVICE TEST | P00 host |
| REG-050 | Android insets dan cutout | P5 → v54 | Tombol di bawah notch | Matematika inset | `SafeInsetMath.java` | — | — | UNVERIFIED | PENDING DEVICE TEST | v54 (HANDOFF) |
| REG-051 | Map size | v50 → v50 | — | Ukuran Peta | `RadarScale.java` | — | — | UNVERIFIED | PENDING DEVICE TEST | v50 (HANDOFF) |
| REG-052 | Sniper scope black mask | v53 → v54 | Celah dunia di 1600×720 | Satu sumber geometri mask dan scope | `sniper_scope.h` | Lebar/640 | sniper_scope | PASS | PENDING DEVICE TEST | P00 host |
| REG-053 | Toggle scope sniper | v54 → v54 | — | Toggle latch, default OFF | `SniperScopeToggle.java` | — | SniperScopeToggleTest | PASS | PENDING DEVICE TEST | P00 host |
| REG-054 | Scope reset saat ganti senjata | v54 → v54 | Aim nyangkut | hardReset + UP sekali | `SniperScopeToggle.java` | Reset dilepas | SniperScopeToggleTest | PASS | PENDING DEVICE TEST | P00 host |
| REG-055 | Multitouch dan focus loss | v54 → v54 | Toggle ganda | Pointer pemilik | `SniperScopeToggle.java` | Guard jari kedua dilepas | SniperScopeToggleTest | PASS | PENDING DEVICE TEST | P00 host |

## Plugin dan launcher

| ID | Bug | Found → Fixed | Gejala / bukti | Root cause → mekanisme perbaikan | File / fungsi | Pemicu regresi | Suite | Host | Device | Last verified |
|---|---|---|---|---|---|---|---|---|---|---|
| REG-056 | Native EffectLoader | v47 → v49 | — | Port native | `effect_loader*` | — | — | UNVERIFIED | PENDING DEVICE TEST | v49 (HANDOFF) |
| REG-057 | IMFX | P4 → P7F | — | Port native | `imfx_port.h` | — | — | UNVERIFIED | PENDING DEVICE TEST | P7F (HANDOFF) |
| REG-058 | Neon | P6 fix 4 → v52 | Laporan V2507 v54: tidak menyala | Aktivasi belum terbukti; urutan cheat NEONON tervalidasi di host | `cleo_cheat.h`, pcbridge | — | text_input (urutan karakter) | PASS (input saja) | FAIL (laporan V2507 v54) | P00 host |
| REG-059 | Turn indicators | P6 fix 4 → v52 | V2507: `turn_indicators2.1.cs` NOT DETECTED di 10 sesi | Diagnosis di P01 | `cleo.cpp` Scan | — | — | UNVERIFIED | FAIL (laporan V2507 v54) | v54 tester log |
| REG-060 | Native ASI loading | P5 → P5 | — | ELF ABI cek | `play_policy.h` `PortPluginError` | ABI salah diterima | play_policy | PASS | PENDING DEVICE TEST | P00 host |
| REG-061 | Windows ASI handling | P5 → P5 | — | PE ditolak dengan alasan | `play_policy.h` | PE diterima | play_policy | PASS | PENDING DEVICE TEST | P00 host |
| REG-062 | Native MoonLoader | P7F → v41 | — | Lua 5.1 VM per script | `moonloader.cpp` | — | — (P10) | UNVERIFIED | PENDING DEVICE TEST | v41 (HANDOFF) |
| REG-063 | Lua typing isolation | v41 → v41 | — | — | `moonloader.cpp` | — | — (P10) | UNVERIFIED | PENDING DEVICE TEST | v41 (HANDOFF) |
| REG-064 | Lua execution budget | P7F → v41 | — | Hook 500 instruksi + budget frame | `moonloader.cpp` | — | — (P10) | UNVERIFIED | PENDING DEVICE TEST | v41 (HANDOFF) |
| REG-065 | Save compatibility | P4 → v49 | — | — | save code | — | — (P08) | UNVERIFIED | PENDING DEVICE TEST | v49 (HANDOFF) |
| REG-066 | Update checker | v47 → v47 | — | Semver + URL allowlist | `UpdateChecker.java` (butuh stub Android) | — | — (P12: 1.0.4 < 1.1.0) | UNVERIFIED | PENDING DEVICE TEST | v47 (HANDOFF) |
| REG-067 | Native vault | P7D → v54 | — | ChaCha20 terikat sertifikat; hanya `JNI_OnLoad` | `libgtaind_vault.so` | Ekspor/plaintext bocor | `tests/tools/secret_scan.py` (APK v54: 0 hit) | PASS (APK v54) | PENDING DEVICE TEST | P00 scan v54 APK |
| REG-068 | Signing certificate | P7D → v54 | — | Sertifikat pinned `90e701da…a9e9` | build.gradle | Sertifikat berbeda | P12 `apksigner verify --print-certs` pada `gtaind-v1.1.0-release.apk`: SHA-256 `90e701da…a9e9` (skema v2) | PASS (P12) | NOT APPLICABLE | v1.1.0 (55) |
| REG-069 | ARM64 dan ARMv7 | P7E → v54 | — | Dua ABI | build.gradle | ABI hilang | play_policy (ABI ELF) + P12 badging | PASS (ELF helper) | PENDING DEVICE TEST | P00 host |
| REG-070 | Upgrade dari launcher lama | — | — | Prefs lama dipertahankan | `LauncherSettings.java` | Reset prefs | — (P02/P03/P04 menambah) | UNVERIFIED | PENDING DEVICE TEST | — |

## Tambahan v54 (laporan tester)

| ID | Bug | Found → Fixed | Gejala / bukti | Root cause → mekanisme perbaikan | File / fungsi | Pemicu regresi | Suite | Host | Device | Last verified |
|---|---|---|---|---|---|---|---|---|---|---|
| REG-071 | New Game airport cutscene CJ | v54 (5033D) → P01 | Karakter tidak terlihat | Belum terbukti (H1–H4) | `CutsceneMgr_overlay.cpp` | — | — (P01) | BLOCKED (butuh diagnostik P01) | FAIL (laporan 5033D v54) | v54 tester log |
| REG-072 | Airport NPC visibility | v54 → P01 | = REG-071 | = REG-071 | = REG-071 | — | — (P01) | BLOCKED | FAIL (laporan 5033D v54) | v54 tester log |
| REG-073 | Cutscene skinning dan animation | v54 → P01 | — | H1/H2 | `CutsceneObject.cpp` | — | — (P01) | UNVERIFIED | PENDING DEVICE TEST | — |
| REG-074 | Cutscene object lifetime | P7G → P7G | — | Cleanup LoadScene | `play_policy.h` | Load saat menu | play_policy | PASS (helper) | PENDING DEVICE TEST | P00 host |
| REG-075 | Automatic shortcut detection | — → P03 | — | `parseAuto` | `FloatingShortcut.java` | — | — (P03) | NOT APPLICABLE (belum ada; P03) | PENDING DEVICE TEST | — |
| REG-076 | Legacy shortcut migration | v50 → v51 | — | Tipe tersimpan dipertahankan | `FloatingShortcut.deserialize` | Tipe ditafsir ulang | FloatingShortcutTest | PASS | PENDING DEVICE TEST | P00 host |
| REG-077 | Cheat sequence input integrity | v52 → v53 | — | Karakter cheat + 0ADC sekali | `cheat_char.h`, `cleo_cheat.h` | String tidak dikosongkan | text_input | PASS | PENDING DEVICE TEST | P00 host |
| REG-078 | Turn indicator discovery | v54 (V2507) → P01 | NOT DETECTED | Diagnostik P01/P05 | `cleo.cpp`, `modloader.cpp` | — | — (P01) | UNVERIFIED | FAIL (laporan V2507 v54) | v54 tester log |
| REG-079 | Neon activation dan rendering | v54 (V2507) → P01 | Neon tidak menyala | = REG-058 | `cleo.cpp` 0ADC | — | text_input (input) | UNVERIFIED (render) | FAIL (laporan V2507 v54) | v54 tester log |
| REG-080 | ABOUT log reporting | — → P01 | Header sesi tanpa versi | Fingerprint sesi | `osw_linux.cpp` | — | — (P01) | UNVERIFIED | PENDING DEVICE TEST | — |
| REG-081 | Removal of Music & Log card | — → P03 | — | — | `GateActivity.buildGeneral` | — | — (P03) | NOT APPLICABLE (P03) | PENDING DEVICE TEST | — |
| REG-082 | Entry-level frame pacing | — → P02 | Overshoot catch-up 26,8 ms (5033D) | — | — | — | — (P02) | UNVERIFIED | PENDING DEVICE TEST | — |
| REG-083 | Memory pressure recovery | v49 → v54 | V2507: trim 15, cap 256 → 224 | = REG-043 | `mem_policy.h` | = REG-043 | mem_policy | PASS | PENDING DEVICE TEST | P00 host |
| REG-084 | Texture deletion lifecycle | v54 (V2507) → P01 | Crash `RQ_Command_rqDeleteTexture` | Build yang berjalan belum dipastikan (v53?) | `RenderQueue.cpp` | — | — (P01) | UNVERIFIED | FAIL (log V2507, build belum pasti) | v54 tester log |
| REG-085 | Multiple consecutive New Games | v54 → P01 | 3 siklus di 5033D | — | — | — | — (P01/P01a) | UNVERIFIED | PENDING DEVICE TEST | — |
| REG-086 | Performance preset migration | — → P02 | — | Preset lama dipertahankan | `LauncherSettings.java` | — | — (P02) | NOT APPLICABLE (P02) | PENDING DEVICE TEST | — |

## HOME original

| ID | Bug | Found → Fixed | Gejala / bukti | Root cause → mekanisme perbaikan | File / fungsi | Pemicu regresi | Suite | Host | Device | Last verified |
|---|---|---|---|---|---|---|---|---|---|---|
| REG-087 | Original three-card HOME preservation | — | Baseline v54 | Hash method + struktur 64:36 dan 2 side card | `GateActivity.buildHome` | Redesign | HomeLayoutGuardTest | PASS | PENDING DEVICE TEST | P00 host |
| REG-088 | Original artwork preservation | — | 4 JPG | SHA-256 artwork | `res/drawable-nodpi` | Artwork diganti | HomeLayoutGuardTest | PASS | PENDING DEVICE TEST | P00 host |
| REG-089 | Hero crossfade behavior | — | Interval 8000 ms, durasi 1200 ms | Dua assertion terpisah | `HERO_ROTATE_MS`, `crossFadeHero` | Nilai tertukar | HomeLayoutGuardTest | PASS | PENDING DEVICE TEST | P00 host |
| REG-090 | PLAY active installation | — → P04 | — | PLAY → `startGame()` (instalasi aktif di P04) | `startGame` | — | HomeLayoutGuardTest (binding) | PASS (binding) | PENDING DEVICE TEST | P00 host |
| REG-091 | MODS navigation | — | — | → `TAB_MODS` | `buildHome` | Navigasi diubah | HomeLayoutGuardTest | PASS | PENDING DEVICE TEST | P00 host |
| REG-092 | SETTINGS navigation | — | — | → `TAB_GENERAL` | `buildHome` | Navigasi diubah | HomeLayoutGuardTest | PASS | PENDING DEVICE TEST | P00 host |
| REG-093 | ABOUT report functionality | — | — | ABOUT → `sendLog()` | `GateActivity` | — | — (P03) | UNVERIFIED | PENDING DEVICE TEST | — |
| REG-094 | No unexpected HOME layout changes | — | — | = REG-087 | — | — | HomeLayoutGuardTest | PASS | PENDING DEVICE TEST | P00 host |

## Kasus baru Next Generation

### P01a — DYOM broken model recovery

Bukti:
- `port_23021RAA2Y_v54.log` L3164-3177: model 16 broken, lalu layar faded to black 10 s.
- `port (12).log` L16197: pola model 16 yang sama.
- bmyap.dff/bmybar.dff stub kosong di gta3.img GTA EI.
- Disassembly MPACK5/9: thread ACTLOAD (`0x137AC`) menjalankan REQUEST/LOAD_ALL/WAIT/HAS `$9AE8` (`0x13D94`/`0x13FD3`), lalu `$9AEC := $9AE8`. Thread aktor menunggu `$9AEC`, lalu memanggil `CREATE_CHAR 4 $9AEC` (5 situs per pack) atau `SET_PLAYER_MODEL $PLAYER $9AEC` (4 situs), kemudian `MARK $9AEC`.

| ID | Kasus | Root cause → mekanisme | File / fungsi | Suite | Host | Device | Last verified |
|---|---|---|---|---|---|---|---|
| REG-095 | Model ped DYOM yang TERMINAL_BROKEN diganti civilian sejenis | Loop HAS tanpa batas → peta original→pengganti global (maks 16). Hanya TERMINAL_BROKEN, konteks DYOM, CIVMALE/CIVFEMALE non-reserved. Kandidat 7/14/15 dan 9/10/12/13 diverifikasi runtime. | `dyom_model_recovery.h`, `dyom_recovery.cpp`, `script3.cpp` 0247/0248 | dyom_model_recovery | PASS | PENDING DEVICE TEST | P01a host |
| REG-096 | HAS_MODEL_LOADED tidak pernah TRUE palsu | `LoadedForScript`: pengganti harus loaded + RwObject | `script3.cpp` 0248 | dyom_model_recovery | PASS | PENDING DEVICE TEST | P01a host |
| REG-097 | CREATE_CHAR tidak membuat ped dari model yang tidak loaded | Guard umum (paritas CREATE_CAR v54): `-1` + `StoreParameters(1)` + `return 0`. DYOM memakai pengganti. | `script.cpp` 009A, `script13.cpp` 09C7 | dyom_model_recovery (keputusan) | PASS (keputusan) | PENDING DEVICE TEST | P01a host |
| REG-098 | Kepemilikan lintas thread tanpa release ganda/prematur | Klaim per (script, original); KEEP bila script masih memegang pengganti; UNTRACKED = perilaku vanilla | `dyom_model_recovery.h` Claim/Unclaim, `script3.cpp` 0249 | dyom_model_recovery | PASS | PENDING DEVICE TEST | P01a host |
| REG-099 | Tidak ada state bocor antar game/instalasi | `PortDyomRecoveryReset` di `CTheScripts::Init`; proses `:game` mati per permainan | `script.cpp` Init, `GameActivity.onDestroy` | dyom_model_recovery | PASS | PENDING DEVICE TEST | P01a host |
| REG-100 | Tanpa infinite retry/timeout palsu; RECOVERY_FAILED jelas | Kandidat terbatas + latch failed. Telemetri `[dyom-model]` sekali per transisi. Pesan subtitle Indonesia. Waktu tunggu memakai jam game (berhenti saat pause). Baris DARK_SCREEN menyebut model yang ditunggu. | `dyom_recovery.cpp`, `osw_linux.cpp` | dyom_model_recovery | PASS | PENDING DEVICE TEST | P01a host |
| REG-101 | Data nyata DYOM | Byte loop MPACK5 `0x13D94`→`0x13D9B` dan MPACK9 `0x13FD3`→`0x13FDA`; DYOM5 aktor #2/#12 = 16 → 15 aktor dibuat; fixture DYOM7 lama #7/#24; kontrol tanpa 16 | — | dyom_model_recovery (baca read-only) | PASS | PENDING DEVICE TEST | P01a host |

Mutasi P01a: 9/9 tertangkap (`tests/mutations/p01a_dyom_recovery.json`).

**Keputusan yang didokumentasikan:**
- Peta pengganti dipertahankan sampai `CTheScripts::Init` (New Game/Load/start pack), bukan di setiap mission cleanup. Model aslinya tetap rusak sepanjang game itu, dan `ScriptResourceManager` vanilla juga tidak dibersihkan per misi.
- Tabel broken `gPortModelFailures` tidak di-reset di dalam proses. Proses `:game` berakhir per permainan, sehingga launch dengan instalasi/profile lain selalu mulai bersih.

### P01 — Bug fix tester v54 (+ FIX 5 tambahan user)

| ID | Kasus | Bukti → mekanisme | File / fungsi | Suite | Host | Device | Last verified |
|---|---|---|---|---|---|---|---|
| REG-102 | LOCATE_CHAR_* / LOCATE_OBJECT_* dengan handle NULL | Crash 17 Des `[1]bukit+0x16` di 00FE (`$PLAYER_ACTOR` sebelum aktor ada, fault 0x561). Guard NULL → FALSE ditambahkan setelah `CollectParameters`, di 5 command (paritas LOCATE_CAR v53). | `script5.cpp` Locate{Char,CharChar,CharCar,CharObject,Object}Command | locate_guards (kontrak source) | PASS | PENDING DEVICE TEST | P01 host |
| REG-103 | Fingerprint sesi port.log | Header v54 hanya berisi "GTA SA Port 1.0.9". Ditambah baris `[session] gtaind <ver> (<code>), build <build-id>, abi <abi>, pid`, dengan build-id dari `PT_NOTE` libmain sendiri dan versi dari Gradle → CMake. | `main.c`, `session_fingerprint.h`, `build.gradle`, CMake | session_fingerprint | PASS | PENDING DEVICE TEST | P01 host |
| REG-104 | Bunny hop sepeda (FIX 5) | Jalur terverifikasi: slot BIKE R1 (ikon jump) → `PAD_RIGHT_SHOULDER` → SDL RIGHTSHOULDER → DI 8 → VEHICLE_HANDBRAKE → `RightShoulder1`. `CBmx::ProcessBunnyHop` membaca `LeftShoulder1` (DI 7, VEHICLE_FIREWEAPON_ALT). Fix: hanya HUD Mobile + BIKE yang mengirim L1. Slot id, ikon, ukuran, dan posisi tersimpan tetap; quick tap ditahan 140 ms; binding berbeda dilepas saat ganti konteks. Physics dan `Bmx.cpp` tidak diubah. | `HudLayoutManager.bikeJumpOnL1/pressedSlot`, `TouchControlsView.bikeJump/addSlots/press` | BikeJumpTest | PASS | PENDING DEVICE TEST | P01 host |
| REG-105 | cleo_text tanpa script (sein V2507) | Ekstraksi `Lampu sen.rar` di PC ini hanya menghasilkan `cleo_text/turn_indicators2.1.txt`. Kini scan CLEO menulis `text without script: …`, dan modloader menulis nama setiap mod yang di-disable. | `cleo_text_orphans.h`, `cleo.cpp` Scan, `modloader.cpp` | cleo_text_orphans | PASS | PENDING DEVICE TEST | P01 host |
| REG-106 | Uji cheat 0ADC tercatat (neon V2507) | Dicatat sekali per (script, kata): "tests cheat" dan "cheat matched". Tabel tetap 64 entri, tanpa log per frame. | `cleo_cheat_trace.h`, `cleo.cpp` 0ADC | cleo_cheat_trace | PASS | PENDING DEVICE TEST | P01 host |

Mutasi P01: 15/15 tertangkap (`tests/mutations/p01_tester_fixes.json`), termasuk "jump sepeda kembali ke R1".

**Temuan forensik P01:**
- **REG-084 rqDeleteTexture (V2507 14:52), FAKTA.** `llvm-symbolizer` atas 0x798c80 / 0x78fbc0 / 0x79fb64 / 0x8259cc cocok konsisten di simbol **v1.0.3 (v53)**: `RQ_Command_rqDeleteTexture` (RQES2Texture.cpp:327) ← `RenderQueue::ProcessCommand` ← `RenderQueue::Process` ← `GraphicsThread` ← `ThreadMain` / `CrashHandler`. Di simbol v54 alamat yang sama jatuh ke fungsi lain (`ATCConvertFromDXT1`, `EmuShader…`), dan di v52 ke `RQ_Command_rqTextureMipMode`. Jadi sesi itu menjalankan v53.
  - Fault `0x7400740007007c` = pointer sampah di antrean.
  - v54 menulis ulang sebagian besar `RenderQueue.cpp` (render lifecycle).
  - Tidak ada defect v54 yang terbukti, sehingga tidak ada perubahan kode. Status: historis, PENDING DEVICE TEST di v55. Fingerprint REG-103 mencegah salah klasifikasi berikutnya.
- **REG-071/072 cutscene bandara.** Root cause belum terbukti. Ditambahkan telemetri `[cutscene-model]` saat start dan pada 2 s: per objek model, clump/RwObject, anim (compressed), attached, posisi (finite?), dan radius bound. Tidak ada force visible. H1–H4 tetap hipotesis.
- **Audit GetAt.** 638 lookup pool di `script*.cpp`, 532 di antaranya tanpa tes NULL dalam 11 baris berikutnya. Ini desain asli game (script mengasumsikan handle valid). Hanya situs dengan bukti crash (00FE) dan saudaranya yang ditutup. Sisanya risiko residual yang terdokumentasi.

**Status kasus lama yang diperbarui:**

| ID | Status baru |
|---|---|
| REG-058/079 neon | Device FAIL tetap (laporan v54). Diagnostik 0ADC ditambahkan (REG-106). |
| REG-059/078 sein | Device FAIL tetap. Diagnostik cleo_text dan nama mod disabled ditambahkan (REG-105). |
| REG-080 ABOUT log | Host PASS (REG-103). |
| REG-084 | Root cause build terbukti v53 (lihat di atas). |

### P02 — Optimasi entry-level

| ID | Kasus | Bukti → mekanisme | File / fungsi | Suite | Host | Device | Last verified |
|---|---|---|---|---|---|---|---|
| REG-107 | Overshoot catch-up streaming | 5033D v54: "longest 39.40 ms, overshoot 35.40 ms" dengan budget 4 ms. Pass baru dimulai hanya bila sisa budget ≥ estimasi biaya pass (peak yang meluruh 1/8 per frame). Simulasi host: total overshoot 356 → 91 ms, pass tetap ≥ 80%. Outlier pertama tidak bisa diprediksi. | `stream_telemetry.h` PortCatchUpPacer, `streaming.cpp` PortStreamingCatchUp | stream_pacing | PASS | PENDING DEVICE TEST (A/B frame time v54 vs v55) | P02 host |
| REG-108 | Adaptive quality EKSPERIMENTAL | Default OFF, toggle terpisah dari AUTO. Jendela 10 s, hysteresis 0,80–1,15 × target 33,3 ms, cooldown 30 s. Jendela dengan cutscene/menu/DYOM/non-gameplay dibuang. Hanya multiplier draw distance (1,0/0,9/0,8) dan density grass (1,0/0,75/0,5). | `adaptive_quality.h`, `perf_tuning.cpp`, `osw_linux.cpp` SampleFrameRate, `main.c` | adaptive_quality, AutoPresetTest | PASS | PENDING DEVICE TEST (tetap OFF di rilis) | P02 host |
| REG-109 | Spam log save | 5033D: 383 baris `slot N … missing` (8 slot × 48 scan). V2507: 308 baris `save: block`. Kini baris slot muncul hanya saat status berubah dan tanpa baris per blok. Baris kegagalan dan total tetap ada. Baris asli dipertahankan di `#elif defined(GTA_PORT)`. | `PCSave.cpp`, `GenericGameStorage_overlap.cpp` | save_log_rate (kontrak source) | PASS | PENDING DEVICE TEST | P02 host |
| REG-110 | Preset AUTO | Hanya untuk instalasi baru (tanpa `gfx_preset`). Pilihan user lama tidak diganti. Keputusan memakai Go + RAM + piksel layar + GPU dari port.log sesi terakhir; tanpa GPU tidak pernah TINGGI. `launcher.conf` tetap berisi nama preset yang dikenal native. Ada chip CUSTOM. HOME tidak berubah. | `LauncherSettings.autoPreset/gpuClass/lastRenderer`, `GateActivity` | AutoPresetTest, HomeLayoutGuardTest | PASS | PENDING DEVICE TEST | P02 host |

Mutasi P02: 11/11 tertangkap (`tests/mutations/p02_performance.json`).

### P03 — Shortcut terpadu, hapus RINGKAS dan MUSIC & LOG, shortcut tanpa batas

| ID | Kasus | Mekanisme | File / fungsi | Suite | Host | Device | Last verified |
|---|---|---|---|---|---|---|---|
| REG-111 | Hanya QWERTY dan NUM/FN | `KeyboardModes.normalize`: compact/kosong/invalid → qwerty, ext tetap. Normalisasi dipakai di semua titik baca (launcher, in-game, GameActivity, TouchControlsView, ModToolbar) dan ditulis balik sekali hanya untuk `kb_mode`. Default panel QWERTY. Header berisi 2 tab yang memakai lebar 3 tab lama. Y/N tetap `padKey` D-pad untuk menu DYOM; badge KETIK DYOM ada di kedua layout. | `KeyboardModes`, `ModToolbar`, `GateActivity`, `InGameSettingsDialog`, `GameActivity`, `TouchControlsView` | ShortcutsKeyboardTest | PASS | PENDING DEVICE TEST | P03 host |
| REG-112 | Satu kolom input shortcut | `FloatingShortcut.parseAuto` dengan prioritas: nama key tunggal → SINGLE; ada `+` → COMBO (S+T+M kini COMBO, sesuai spesifikasi); alfanumerik → SEQUENCE (STM, NEONON); token dipisah spasi → SEQUENCE. Shortcut tersimpan tetap memakai tipe tersimpan. | `FloatingShortcut.parseAuto`, dialog `GameActivity.showAddShortcut` | ShortcutsKeyboardTest | PASS | PENDING DEVICE TEST | P03 host |
| REG-113 | Floating shortcut tanpa batas jumlah | `MAX_SHORTCUTS` dihapus, juga `full`/`floatingFull` dan toast "Maksimal". Encode/decode tidak memotong; 16/17/32/64/100/256 round-trip utuh. Entri rusak dilewati dan dilaporkan (toast), entri lain dipertahankan. Backup di atas `MAX_BYTES` ditolak tanpa menulis (file lama utuh, toast). `MAX_COMBO`/`MAX_SEQUENCE`/`MAX_LABEL` tidak berubah. ACTION_CANCEL → `releaseAll`. | `FloatingShortcut`, `FloatingShortcutOverlay`, `TouchControlsView`, `HudBackupStore.write`, `HudBackup.saveSoon` | ShortcutsKeyboardTest | PASS | PENDING DEVICE TEST | P03 host |
| REG-114 | Smart placement | `ShortcutPlacement.place`: grid di area aman, dimulai di 60%/40% (posisi lama). Slot bebas pertama dipilih; bila penuh, overlap minimum. Tidak pernah ditolak; hanya tombol baru yang ditempatkan. Diuji pada 4 ukuran layar + inset notch, 300 tombol. Lebar label di-cache per tombol, dan touch dibaca sekali per frame. | `ShortcutPlacement`, `FloatingShortcutOverlay.add/halfW/draw` | ShortcutsKeyboardTest | PASS | PENDING DEVICE TEST | P03 host |
| REG-115 | Kartu MUSIC & LOG dihapus | Kartu dan helper musik (`addMusic`, `showMusicFolder`, `copyMusic`, `isMusicFile`, `uniqueMusicFile`, `displayName`, `onActivityResult`, `userFolder`, `closeQuietly`) dihapus karena tidak dirujuk lagi. KIRIM LOG tetap di ABOUT, dengan `copyLog` sebagai fallback. Folder User Tracks dan musik user tidak disentuh. HOME tidak berubah. | `GateActivity` | ShortcutsKeyboardTest, HomeLayoutGuardTest | PASS | PENDING DEVICE TEST | P03 host |
| REG-116 | Game Library: `installations.json` aman | Registry murni (`GameInstallationRegistry`): `schemaVersion`, ID stabil (tidak pernah dipakai ulang), path canonical, nama, cover, favorit, terakhir main, waktu main (maks. 12 j per sesi), profile. Ditulis utuh atau tidak sama sekali (`AtomicText`: tmp + fsync + rename, salinan lama ke `.bak`). File rusak → `.bak` → daftar baru dari `KEY_DIR` v1.0.4 (migrasi). Daftar tidak valid tidak pernah dibaca setengah. Folder game tidak pernah disentuh. | `GameInstallationRegistry`, `AtomicText`, `GateActivity` | GameLibraryTest | PASS | PENDING DEVICE TEST | P04 host |
| REG-117 | Proses game memakai konfigurasi launch | PLAY menulis `launch.json` + intent extra (`sessionId` baru, installation ID, gameDir absolut, profile, safe mode, versionCode). `GameActivity` membacanya sekali (extra lebih dulu, lalu file). `HudBackup`, toolbar/CLEO prescan dan KIRIM LOG in-game memakai `LaunchConfiguration.gameDirOr`, sehingga ganti instalasi di launcher tidak memindah game yang sedang jalan. Tanpa konfigurasi valid: `KEY_DIR` seperti v1.0.4, dengan log. `launcher.conf` memuat `session_id`/`installation_id`. | `LaunchConfiguration`, `GameActivity`, `HudBackup`, `InGameSettingsDialog`, `GateActivity` | GameLibraryTest | PASS | PENDING DEVICE TEST | P04 host |
| REG-118 | Status kompatibilitas instalasi | `InstallationStatus.check`, berdasarkan file yang dibuka engine (`paths.cpp`: `models/gta3.img` + `data/gta.dat` wajib; file lain → Warning). Status: Compatible / Warning / Missing Required Files / Unsupported Data Layout (data mobile `texdb/`) / Permission Required / Folder Not Found. Tidak peka huruf besar/kecil. `gta_sa.exe` tidak diperlukan. | `InstallationStatus` | GameLibraryTest | PASS | PENDING DEVICE TEST | P04 host |
| REG-119 | Tanpa silent fallback; Remove hanya daftar | PLAY dengan folder aktif hilang → dialog "Folder game tidak ditemukan" → Game Library (Locate Missing / game lain). Pencarian otomatis hanya mengisi folder pertama (instalasi baru/migrasi). Path yang tidak ada tidak masuk library. Hapus dari library = hanya registry; tidak ada `delete` di kode Game Library. Locate Missing mempertahankan ID dan riwayat, dan menolak folder milik instalasi lain. | `GateActivity`, `GameInstallationRegistry` | GameLibraryTest | PASS | PENDING DEVICE TEST | P04 host |
| REG-120 | Pembaca JSON launcher terbatas | `MiniJson` (tanpa `org.json`, bisa diuji di host): kedalaman maks. 32, teks maks. 4 MiB, escape lengkap, karakter kontrol mentah/angka tak hingga/teks sisa ditolak. `quote` tidak pernah menghasilkan baris baru mentah. | `MiniJson` | GameLibraryTest | PASS | — | P04 host |
| REG-121 | SHA-256 untuk izin plugin | `sha256.h` (C++98) lulus vektor FIPS 180-4 (kosong, abc, 448-bit, 1 juta a, tepi padding 55–65 byte, potongan 1 byte). Hash file dibaca per 64 KiB, maks. 64 MiB. Sisi Java (`MessageDigest`) dan C++ membaca fixture bersama yang sama. | `sha256.h`, `PluginScanner` | test_plugin_policy, PluginManagerTest | PASS | — | P05 host |
| REG-122 | Kebijakan plugin sebelum `dlopen`/skrip jalan | `.gtaind/plugins.conf` (`gtaind-plugins 1`, `approve <sha256> <path>`, `disable <path>`). Tanpa file → seperti v1.0.4. Tanpa header → tidak ada yang jalan (fail closed). Disable selalu menang; approve hanya untuk hash yang sama (lain → CHANGED); selain itu PENDING. Safe Mode → tidak ada yang jalan. Path tanpa beda huruf/slash; `..` ditolak. ASI: cek header (PE/ABI) → kebijakan → `dlopen`. CLEO: kebijakan sebelum skrip didaftarkan (tidak dimulai, tidak ditemukan nama). Lua: kebijakan sebelum dibaca. Fixture `tests/fixtures/plugin_policy_cases.txt` dijalankan oleh C++ **dan** Java. | `plugin_policy.h`, `plugin_runtime.cpp`, `asi_loader.cpp`, `cleo.cpp`, `moonloader.cpp`, `PluginPolicyFile` | test_plugin_policy, test_plugin_wiring, PluginManagerTest | PASS | PENDING DEVICE TEST | P05 host |
| REG-123 | `runtime_status.json` per sesi | Native menulis `<game>/.gtaind/runtime_status.json` lewat thread pekerja (tmp + rename; pemanggil tidak pernah menulis): `sessionId`, `installationId`, `versionCode`, `buildId` (libmain), `safeMode`, tahap startup, entri per file (loaded/running/failed/runtime_error/unsupported/disabled/pending_approval/…), maks. 1024 + hitungan dropped. Launcher hanya menampilkannya sebagai status terkini bila `sessionId` = PLAY terakhir folder itu; selain itu "sesi sebelumnya". `launcher.conf` → `session_id`, `installation_id`, `safe_mode` → env. Error opcode CLEO hanya dicatat untuk thread `.cs` (`ctx.thread` dicek). | `runtime_status.h`, `plugin_runtime.cpp`, `main.c`, `RuntimeStatus` | test_plugin_policy, test_plugin_wiring, PluginManagerTest | PASS | PENDING DEVICE TEST | P05 host |
| REG-124 | Scanner kompatibilitas tanpa eksekusi | `PluginScanner` mencari seperti loader: `.so/.asi` di root + scripts/plugins/update (1 subfolder); CLEO di pack modloader aktif (modloader.ini), CLEO/ (8 tingkat, tanpa .staging/.installed/mods-removed); Lua moonloader/*.lua. Header: ELF ABI (arm64/armv7), Windows PE i386/x64 (sampai 1 KiB), Lua bytecode, Lua ≥256 KiB, teks cleo_text tanpa skrip, nama ganda (keduanya jalan). DLL milik game di root bukan plugin. Tidak ada file yang dijalankan atau dihapus. Laporan memisahkan hasil statis dan runtime. | `PluginScanner`, `CompatibilityReport` | PluginManagerTest | PASS | PENDING DEVICE TEST | P05 host |
| REG-125 | PLAY menanyakan plugin/skrip baru | Pertama kali (tanpa `plugins.conf`): semua file yang bisa jalan saat itu diizinkan apa adanya (mod v1.0.4 tetap jalan). Berikutnya: file baru/berubah ditampilkan sebelum main (Izinkan & Main / Main tanpa itu / Batal), dipindai di thread latar. `plugins.conf` rusak → dialog tulis ulang. MODS › KELOLA MOD › PLUGIN & KOMPATIBILITAS: BUILT-IN SYSTEMS, INSTALLED PLUGINS, SCRIPT SYSTEMS, COMPATIBILITY REPORT, aktif/nonaktif, IZINKAN, SALIN LAPORAN KOMPATIBILITAS. Tidak ada klaim CLEO+/NewOpcodes sebelum P05b. | `GateActivity`, `PluginScanner` | PluginManagerTest, GameLibraryTest | PASS | PENDING DEVICE TEST | P05 host |
| REG-126 | Walker dependensi CLEO tanpa tebakan | `cleo_script_walker.h` dan `CleoDependencyScanner` (salinan Java) mendekode `.cs` per instruksi dari tabel faktual (`cleo_opcode_table.inc` / `.tsv`, 3738 definisi, dari snapshot sa.json 1.70 yang di-pin SHA-256 dan TIDAK di-commit) dan byte tipe operand, mengikuti target label dari offset 0. Bukan pencarian byte mentah. Data di belakang GOTO tidak dibaca; label 0AC6 (pointer data) tidak dieksekusi. Perintah/tipe tak dikenal, layout ambigu (0B21), lompatan keluar/ke tengah instruksi, file terpotong → ANALYSIS INCOMPLETE + alasan + offset. Skrip FYP didekripsi seperti `cleo_cryptor.h`. 0AA7/0AA8: variabel hasil di dalam daftar ber-terminator (seperti `CallCommand`). 23 kasus fixture bersama C++ = Java. 36 skrip `.cs` GTA EI referensi terbaca lengkap. | `cleo_script_walker.h`, `gen_cleo_opcode_table.py`, `CleoDependencyScanner` | test_cleo_script_walker, CleoDependencyScanTest | PASS | — | P05b host |
| REG-127 | SCM eksternal tetap memakai CLEO yang ada (0A9D) | MPACK5 (6 situs) dan MPACK9 (1 situs) READ_FILE `9D 0A 02 8C 9A 05 90 01 02 5C C4`: 3 operand, 11 byte, handle global 0x9A8C, size int16 400, buffer global 0xC45C, dibaca read-only dari referensi + salinan sintetis. 0A9D punya `case` sendiri di `cleo.cpp` sebelum `default:`; skrip game tidak pernah ditolak menyeluruh (tidak ada cek ≥0A8C/0B20 sebelum `HandleOpcode`); loop model DYOM (0247/038B/0001/0248/004D) berada di bawah 0A8C sehingga tidak lewat dispatcher. `turn_indicators2.1.cs` tidak memakai CLEO+/NewOpcodes. | `cleo.cpp`, `cleo_script_walker.h` | test_cleo_script_walker, test_cleo_ext_wiring | PASS | PENDING DEVICE TEST | P05b host |
| REG-128 | Registri tunggal CLEO+/NewOpcodes | `cleo_ext_status.def` (433 baris: CLEO+ 318, NewOpcodes 115; 397 ID; 36 bersama, 5 identik) = sumber dispatch native, asset launcher `cleo_ext_registry.tsv` (+ perintah `cleo.cpp` sendiri, BUILTIN/UNSUPPORTED) dan `docs/CLEO_EXTENSIONS_COMPATIBILITY.md`. Handler ada tepat bila status NATIVE/TRANSLATED/EMULATED; tanpa baris ganda; ID bersama sepakat atau AMBIGUOUS keduanya; tidak ada ID `.def` yang juga `case` di `cleo.cpp`; asset dan dokumen sama dengan `.def` baris per baris. | `cleo_ext_status.def`, `cleo_ext_handlers.cpp`, asset, dokumen | test_cleo_ext | PASS | — | P05b host |
| REG-129 | Kontrak operand handler | Setiap dari 62 handler membaca + menulis tepat jumlah operand tabel, dan hanya perintah kondisi yang menyentuh flag (NOT diurus `UpdateCompareFlag` game). | `cleo_ext_handlers.cpp` | test_cleo_ext | PASS | — | P05b host |
| REG-130 | Dispatcher hanya dari `default:` | `cleo_ext::Dispatch` dipanggil sekali, di `default:` `HandleOpcode` setelah semua `case`: perintah lama selalu menang. UNSUPPORTED/AMBIGUOUS tidak mengonsumsi operand dan mengambil jalur lama (skrip CLEO berhenti, skrip game di-park) + log `[cleo-ext] … status=unsupported reason=…` sekali per skrip+perintah (maks. 512) + status runtime. `NEEDS_THREAD` (list) dari skrip game → `needs_cleo_thread`, tanpa owner palsu; owner = `ctx.thread`. | `cleo.cpp`, `cleo_ext_handlers.cpp` | test_cleo_ext, test_cleo_ext_wiring | PASS | PENDING DEVICE TEST | P05b host |
| REG-131 | Perintah prioritas A–D | 0D52 DRAW_TEMPORARY_LIGHT (operand red, BLUE, GREEN → AddLight r,g,b; tipe 0..5, radius/posisi finite; NUM_POINTLIGHTS oleh engine); 0D5C/0D5D lampu `CDamageManager` (indeks 0..3 seperti PC, kendaraan tanpa damage manager tidak disentuh); cuaca 0D59/0E04/0E05 (0..22)/0E06/0E07 (0..1, NaN diabaikan)/0EB0/0E6D; jam 0E40/0E41/0D2D; kondisi 0E45/0E4D/0E1D/0E20/0E25; ped/kendaraan/objek via pool (handle mati → 0/false); LOCATE 3D 0EE4–0EEC; LERP/CLAMP/strlen. | `cleo_ext_handlers.cpp`, `cleo_plus.cpp` | test_cleo_ext | PASS | PENDING DEVICE TEST | P05b host |
| REG-132 | Verdict skrip dari registri build | POTENTIALLY COMPATIBLE (vanilla + CLEO bawaan), NATIVE PARTIAL (memakai CLEO+/NewOpcodes yang didukung), UNSUPPORTED COMMAND DETECTED (dengan ID, nama, ekstensi, alasan), ANALYSIS INCOMPLETE (tidak pernah dianggap kompatibel), DISABLED (kebijakan). ID bersama tidak dihitung ganda. | `CleoDependencyScanner` | CleoDependencyScanTest | PASS | — | P05b host |
| REG-133 | Plugin Manager memakai scanner | Analisis di executor latar (asset dibaca sekali), cache per instalasi + profil + versi registri + path + ukuran + mtime + SHA-256. BUILT-IN SYSTEMS menghitung dari registri (CLEO+ 55/318, NewOpcodes 7/115); `CLEO+.cleo`/`NewOpcodes.cleo` Windows disebut tidak dijalankan. Laporan salin memuat bagian "Dependensi CLEO (analisis statis, bukan bukti berjalan)". | `CompatibilityReport`, `GateActivity` | CleoDependencyScanTest | PASS | PENDING DEVICE TEST | P05b host |
| REG-134 | Sumber daya per skrip & binding aman | List CLEO+ dimiliki thread pembuatnya: dilepas di `StopThread` dan `PortCleoReset`; handle basi mati (generasi), batas 256 list/skrip, 1024 total, 65536 entri, string 127 byte. `cleo_plus.cpp`: entitas hanya lewat `GetAt(handle)` pool, tanpa `reinterpret_cast`/PcBridge/pointer dari nilai skrip, cast `CAutomobile` hanya setelah cek damage manager. | `cleo_ext_logic.h`, `cleo.cpp`, `cleo_plus.cpp` | test_cleo_ext, test_cleo_ext_wiring | PASS | PENDING DEVICE TEST | P05b host |
| REG-135 | Pembaca arsip native | `mod_archive.cpp` di atas libarchive 3.8.11 + liblzma 5.8.5 (hash di-pin, daftar sumber sama untuk APK dan test host): ZIP (deflate/stored), RAR, RAR5, 7z (LZMA2 solid, BCJ+LZMA, PPMd). Nama/jenis/ukuran apa adanya; link dan device ditandai, tidak pernah diekstrak. Batas per entri, total dan jumlah entri ditegakkan saat dekode. File tujuan dibuat baru (O_EXCL, no-follow), dihapus bila gagal/dibatalkan. Error jelas: format, method (BZip2/Deflate64), password (entri/header terenkripsi), multivolume (flag volume di header RAR4/RAR5), corrupt (CRC), cancelled. `libgtaind_archive.so` hanya dimuat launcher, ekspor hanya `JNI_OnLoad`, tanpa tabel simbol. | `mod_archive.cpp`, `archive_jni.cpp`, `fetch_libarchive.py` | test_mod_archive | PASS | PENDING DEVICE TEST | P06 host |
| REG-136 | Nama entri tidak dipercaya | Ditolak: path absolut, drive, `..` (juga dengan `\`), nama tersembunyi, karakter kontrol/terlarang, akhiran titik/spasi, terlalu panjang/dalam, non-UTF-8, link, device, nama ganda (beda huruf), jalur terhalang file, tujuan di luar folder game (canonical + cek link per komponen). Rencana diblokir: arsip tidak terbaca, terenkripsi, entri >1 GiB, total >4 GiB, rasio >200× di atas 64 MiB, ruang tidak cukup, tidak ada file yang bisa dipasang. | `ModInstallPlanner` | ModInstallerTest | PASS | — | P06 host |
| REG-137 | Tujuan sesuai loader | Folder pembungkus tunggal = nama mod. `.cs/.csa/.csi/.fxt` (+ `.ini` di sampingnya) → CLEO/ (ejaan folder yang ada), `cleo_text` → CLEO/cleo_text/, `.lua` → moonloader/, ELF `.so` → scripts/, model/tekstur/data → pack ModLoader `modloader/<mod>/` (file asli game tidak pernah ditimpa secara default), `modloader/<pack>/` dipertahankan. Windows `.asi/.dll/.exe/.cleo` ditolak; dokumen/gambar/tidak dikenal dilewati; `modloader.ini`, `user/`, `.gtaind/` tidak pernah jadi tujuan. | `ModInstallPlanner` | ModInstallerTest | PASS | — | P06 host |
| REG-138 | Transaksi instalasi | Ekstrak sekali jalan ke `.gtaind/staging/<tx>/`, cek ukuran + SHA-256, jurnal `.gtaind/install/<tx>.journal`, lalu pindah. Menimpa hanya setelah persetujuan kedua; file lama dicadangkan ke `.gtaind/backups/originals/<tx>/`. Gagal di tengah → rollback (hanya file yang hash-nya milik transaksi). Jurnal sisa launcher yang mati: dibatalkan, atau dirampungkan bila manifest sudah mencatat semua langkah; jurnal rusak tidak menyentuh apa pun. Update (nama mod sama): file sendiri diganti tanpa tanya, file yang hanya ada di versi lama dihapus dengan aturan aman, cadangan asli dibawa. | `ModInstaller` | ModInstallerTest | PASS | PENDING DEVICE TEST | P06 host |
| REG-139 | Manifest tidak dipercaya & copot aman | `.gtaind/mods/<id>.json` divalidasi: skema, id = nama file, path bersih di bawah CLEO/moonloader/modloader/scripts, SHA-256 64 hex; entri buruk dibuang dan dilaporkan, manifest rusak tidak dipakai. COPOT menghapus file hanya bila (a) tidak diklaim mod lain, (b) di dalam folder game tanpa link, (c) hash = saat dipasang; sisanya dipertahankan dan dilaporkan. File asli dikembalikan bila cadangannya utuh. Folder kosong dirapikan, folder loader tetap. Riwayat di `.gtaind/mods/history.log`. | `ModManifest`, `ModInstaller` | ModInstallerTest | PASS | PENDING DEVICE TEST | P06 host |
| REG-140 | Skrip/plugin terpasang menunggu izin | Bila `plugins.conf` belum ada, file yang sudah ada disetujui dulu (seperti PLAY), lalu `.cs/.lua/.so` baru berstatus PENDING sampai pemain mengizinkan (dialog PLAY P05). `plugins.conf` rusak → tidak ada yang jalan (fail closed). | `ModInstaller`, `PluginScanner`, `PluginPolicyFile` | ModInstallerTest | PASS | PENDING DEVICE TEST | P06 host |
| REG-141 | Protokol JNI | Teks `ok/err` + baris entri (`tipe\tukuran\tenkripsi\tnama-hex`); baris rusak = corrupt (tidak ada daftar sebagian); tabel `RegisterNatives` = deklarasi `ModArchiveNative`; setiap kode error native punya penjelasan Indonesia. Pratinjau INSTALL MOD menampilkan laporan dependensi CLEO (P05b) untuk setiap `.cs` sebelum konfirmasi. | `ModArchive`, `ModArchiveNative`, `archive_jni.cpp`, `GateActivity` | ModInstallerTest | PASS | PENDING DEVICE TEST | P06 host |
| REG-142 | Lampu sen.rar | Arsip RAR tester (read-only): 6 entri, `Lampu sen/cleo/turn_indicators2.1.cs` 2998 byte identik dengan referensi GTA EI; rencana memasangnya ke `CLEO/turn_indicators2.1.cs` + `CLEO/cleo_text/turn_indicators2.1.txt`, `Cara Instal!.txt` dilewati. | `mod_archive.cpp`, `ModInstallPlanner` | test_mod_archive, ModInstallerTest | PASS | PENDING DEVICE TEST | P06 host |
| REG-143 | Profil di modloader.ini | Satu sumber: `[Folder.Config] Profile` + `[Profiles.<nama>.*]`. Aktifkan, buat, duplikat, ganti nama (profil aktif ikut), hapus (bukan yang aktif) mengubah hanya baris yang dimaksud; baris lain, CRLF/LF dan byte Latin-1 tetap. Nama: huruf/angka/spasi/_/-, tanpa titik, ≤32. Golden per operasi. | `ModProfiles` | ModProfilesTest | PASS | PENDING DEVICE TEST | P07 host |
| REG-144 | Engine membaca yang ditulis launcher | `ParseModloaderIni` (engine) dan `GameFolder.ModSettings` (launcher) memberi status/prioritas yang sama untuk setiap golden (`tests/fixtures/modloader/expect.tsv`), termasuk IgnoreFiles dan tampilan profil lain; `SetModEnabled` layar PENGATURAN MOD menulis ke profil yang diaktifkan launcher. | `mod_formats.h`, `GameFolder` | test_mod_profiles, ModProfilesTest | PASS | — | P07 host |
| REG-145 | Urutan muat & prioritas | Urutan = aturan engine (`ModFileBefore`: prioritas, lalu path ASCII tanpa beda huruf, lalu byte); prioritas 1–100 per profil; `[Priority]` global yang masih menentukan dilaporkan, tidak diedit diam-diam. | `ModProfiles` | ModProfilesTest | PASS | — | P07 host |
| REG-146 | Impor profil tidak dipercaya | Hanya satu profil, hanya bagian/kunci yang dibaca engine (Config: IgnoreAllMods/IgnoreAllFiles/ExcludeAllMods; Priority; IgnoreMods; IncludeMods; IgnoreFiles), ≤256 KiB/4000 baris, tanpa karakter kontrol; `[Folder.Config]` atau bagian lain ditolak; tidak menimpa profil yang ada dan tidak langsung aktif. | `ModProfiles` | ModProfilesTest | PASS | PENDING DEVICE TEST | P07 host |
| REG-147 | Cadangan & PULIHKAN | Setiap tulis: salinan file lama ke `.gtaind/profiles/backups/modloader-<waktu>.ini` (10 terbaru), lalu tmp + fsync + rename. PULIHKAN hanya dari folder cadangan dan menyimpan versi yang digantinya. | `ModProfiles` | ModProfilesTest | PASS | — | P07 host |
| REG-148 | Konflik menurut aturan engine | PASTI: file (game path sama), model (nama streaming sama; TXD `.img` vs `models/txd` diselesaikan seperti `modloader_policy.h`), suara bank, skrip CLEO bernama sama di dua folder (keduanya jalan), skrip Lua beda huruf. MUNGKIN: data yang digabung per baris, ID IDE dari dua pack, modul Lua beda huruf. Pemenang = yang dimuat terakhir; pack mati, IgnoreFiles, catatan root, IPL teks tidak dihitung. Bisa dilihat untuk profil yang belum aktif. | `ModConflicts` | ModProfilesTest | PASS | PENDING DEVICE TEST | P07 host |
| REG-149 | Cache modloader.img A→B→A | `PackSignature` (dipindah murni ke `modloader_policy.h`, rumus identik v54 sehingga stamp lama tetap sah): profil B mengubah file yang dipak → pack ulang; kembali ke A → signature A (image A dipakai lagi); profil lain dengan file sama → image sama; versi aturan, path, ukuran, mtime ikut. | `modloader_policy.h`, `modloader.cpp` | test_mod_profiles | PASS | PENDING DEVICE TEST | P07 host |
| REG-150 | Wiring PROFIL & KONFLIK | MODS › KELOLA MOD › PROFIL & KONFLIK: baca/tulis/scan/ekspor/impor di `libraryWork`; perubahan dan PULIHKAN ditolak saat proses game hidup; PLAY membawa profil aktif modloader.ini ke LaunchConfiguration dan Game Library. HOME tidak disentuh. | `GateActivity` | ModProfilesTest, HomeLayoutGuardTest | PASS | PENDING DEVICE TEST | P07 host |
| REG-151 | Kategori Save Manager | Daftar path tetap per kategori: save `user/GTASAsf1..8.b`, DYOM `user/DYOM1..99.dat`, HUD `user/hud_layout.ini`, profil `modloader/modloader.ini`, konfigurasi MoonLoader (`moonloader/*.ini`, `moonloader/config/**.ini/.json`, bukan skrip), `user/gta_sa.set`. Path relatif, tanpa `..`, tanpa komponen bertitik, tanpa symlink; dicocokkan tanpa beda huruf. Di luar daftar = ditolak (backup, impor, pulihkan). | `SaveManager` | SaveRecoveryTest | PASS | — | P08 host |
| REG-152 | Validasi save SA | Aturan `CheckDataNotCorrupt`: ukuran `SAVE_FILE_SIZE` 0x31800, tag `BLOCK`, 4 byte terakhir = jumlah byte sebelumnya (LE). Nama misi di offset 9 (100 byte), SYSTEMTIME di 5+0x11E. Dicek pada save referensi `GTASAsf2.b` (read-only): valid, "Sudah Tamat". | `SaveManager.inspectSave` | SaveRecoveryTest | PASS | — | P08 host |
| REG-153 | Backup terverifikasi | Disalin ke `.gtaind/backups/<installationId>/<kategori>/<waktu>-<jenis>.partial`, tiap salinan dibaca ulang dan dicocokkan SHA-256, `manifest.json` ditulis terakhir lalu rename. Folder `.partial` tidak pernah dipakai; folder tanpa manifest valid = "belum selesai", tidak bisa dipulihkan. Manifest dibaca sebagai input tidak tepercaya (skema, kategori, path per kategori, hash, ukuran). Kategori yang tidak berubah dilewati (backup otomatis). | `SaveManager.backup/verify/parseManifest` | SaveRecoveryTest | PASS | — | P08 host |
| REG-154 | Pulihkan transaksional | Cadangan diverifikasi dulu (rusak = ditolak sebelum apa pun berubah); file yang akan ditimpa dicadangkan (`pre-restore`); tiap file ditulis ke `.gtaind-new`, dicek hash, file lama jadi `.gtaind-old`, lalu rename; kegagalan di tengah mengembalikan semua file yang sudah diganti. Hanya file yang dipilih. Cadangan instalasi lain butuh persetujuan. Ditolak saat proses game hidup (UI). | `SaveManager.restore` | SaveRecoveryTest | PASS | PENDING DEVICE TEST | P08 host |
| REG-155 | Retensi & hapus | Hanya cadangan otomatis/pre-restore yang dipangkas (N terbaru per kategori; 3/5/10); manual dan impor tetap. Hapus hanya di dalam `.gtaind/backups` (path kanonik), tanpa mengikuti symlink. | `SaveManager.prune/deleteBackup` | SaveRecoveryTest | PASS | — | P08 host |
| REG-156 | Ekspor/impor ZIP | ZIP = `manifest.json` lalu `files/<path>`. Impor tidak dipercaya: manifest harus pertama dan valid; hanya file manifest, masing-masing sekali, ukuran dan SHA-256 cocok; batas jumlah/total; lengkap. Disimpan sebagai cadangan "import" yang mengingat instalasi asalnya (memulihkannya meminta persetujuan). Impor tidak mengganti file game. Ditolak = tidak meninggalkan apa pun. | `SaveManager.export/importZip` | SaveRecoveryTest | PASS | PENDING DEVICE TEST | P08 host |
| REG-157 | Klasifikasi sesi | Dari launch.json (sessionId), `.gtaind/session.json` (tahap terakhir) dan `.gtaind/crash.marker`: marker sesi itu = crash; tidak ada session.json sesi itu = gagal mulai; native-init = gagal mulai; menu/in-game tanpa exit = diduga crash (bukan pasti); background = ditutup Android; exit = normal; rusak/tahap asing = tidak diketahui; proses hidup = masih berjalan. Marker sesi lain tidak dihitung. | `SessionTracker.classify` | SaveRecoveryTest | PASS | PENDING DEVICE TEST | P08 host |
| REG-158 | Riwayat & profil terakhir yang baik | `.gtaind/sessions.log`: satu baris per sesi (tidak dobel), 200 baris terakhir. Gagal berulang dihitung per instalasi. `modloader.ini` saat launch disimpan bersama sessionId-nya; hanya sesi itu yang selesai normal/ditutup Android menjadikannya "terakhir yang baik"; Safe Mode tidak. Pulihkan lewat `ModProfiles.write` (file lama ke cadangan profil). Laporan crash = blok `*** CRASH:` terakhir di port.log + baris sesinya. | `SessionTracker` | SaveRecoveryTest | PASS | PENDING DEVICE TEST | P08 host |
| REG-159 | Tahap sesi & marker (format) | `session_stage.h`: native-init → menu → in-game, background di atas (pause), exit final. `SessionJson` dan `FormatMarker` byte-identik dengan yang dibaca `SessionTracker`. FormatMarker tidak mengalokasi dan tidak melampaui buffer. | `session_stage.h` | test_session_stage (clang++/g++) | PASS | — | P08 host |
| REG-160 | Wiring native sesi & crash | CrashHandler menulis marker (open/write/close dari teks dan path yang disiapkan saat sehat) sebelum backtrace; pause/resume Android → background; tahap per frame dari gGameState (satu load atomik bila sama); EXIT ditulis sinkron sebelum `return 0`; tahap lain lewat worker thread. | `osw_linux.cpp`, `plugin_runtime.cpp` | test_session_stage | PASS | PENDING DEVICE TEST | P08 host |
| REG-161 | Backup otomatis | MATI / SETIAP MAIN (default) / HARIAN (jam mundur = jatuh tempo); dijalankan sebelum game memulai, per kategori, kategori tak berubah dilewati, lalu retensi. | `SaveManager.autoBackup` | SaveRecoveryTest | PASS | PENDING DEVICE TEST | P08 host |
| REG-162 | Wiring Save Manager & Crash Recovery | PLAY: putusan sesi lalu, backup otomatis, baru scan plugin (semua di `libraryWork`); gagal berulang → dialog (JALANKAN LAGI / SAFE MODE SEKALI / PULIHKAN PROFIL BAIK / LAPORAN CRASH / EKSPOR LOG), tidak ada launch di belakang dialog. Safe Mode hanya satu sesi. Perubahan Save Manager lewat `saveWork` (ditolak saat game hidup, kerja di `libraryWork`). SETTINGS › GAME: SAVE MANAGER, CRASH RECOVERY. HOME tidak disentuh. | `GateActivity` | SaveRecoveryTest, HomeLayoutGuardTest | PASS | PENDING DEVICE TEST | P08 host |
| REG-163 | Monitor OFF = tanpa kerja | `perf_monitor.h`: mode dari `perf_monitor=` (0..3, selain itu OFF), interval 250..5000 ms (selain itu 1000). OFF: `Frame` langsung false, penghitung kerja tetap 0, tidak ada snapshot. | `perf_monitor.h` | test_perf_monitor (clang++/g++) | PASS | — | P09 host |
| REG-164 | Statistik frame & snapshot | Ring 600 frame tetap (tanpa alokasi): FPS, rata-rata, P95/P99 (nearest rank), terburuk; CLEO/Lua ms dari selisih total berjalan; seqlock (baca ulang saat tulis sedang/baru terjadi); float disimpan sebagai bit `unsigned`. Ganti mode = reset. | `perf_monitor.h` | test_perf_monitor | PASS | — | P09 host |
| REG-165 | Wiring native monitor | Sekali per frame sesudah `SampleFrameRate(); LodWatchTick();`: `PerfMonitorTick()`; penghitung engine (RSS = baca file, streaming, pool, trim, CLEO/Lua) hanya di dalam cek `Enabled() && Frame()`. `cleo.cpp`: total CLEO tanpa Lua + total Lua. `main.c`: `perf_monitor=`/`perf_interval=` → env, JNI `nativePerfSnapshot`/`nativePerfConfigure`. | `osw_linux.cpp`, `cleo.cpp`, `main.c` | test_perf_monitor (kontrak sumber) | PASS | PENDING DEVICE TEST | P09 host |
| REG-166 | Teks overlay | FPS saja / RINGKAS / DETAIL; metrik −1 = N/A; tidak ada angka GPU/VRAM/suhu (ditulis N/A). Scope sniper → satu baris FPS. | `PerfMonitor.java` | PerfMonitorTest | PASS | PENDING DEVICE TEST | P09 host |
| REG-167 | Riwayat & laporan | Riwayat sampel (dedupe per sequence, maks. 600), laporan rata-rata/P95/terburuk tanpa menghitung N/A, `.gtaind/perf_report.txt`. | `PerfMonitor.java` | PerfMonitorTest | PASS | — | P09 host |
| REG-168 | Wiring overlay & pengaturan | Default OFF; poll hanya saat ON (interval terpilih), berhenti saat pause; laporan ditulis di thread lain saat pause; GRAPHICS › PERFORMANCE MONITOR (mode, posisi, ukuran, opasitas, interval, SALIN LAPORAN di `libraryWork`); PENGATURAN in-game mengubah mode langsung. FPS counter lama tetap. | `GameActivity`, `GateActivity`, `InGameSettingsDialog` | PerfMonitorTest | PASS | PENDING DEVICE TEST | P09 host |
| REG-169 | Registry API MoonLoader | Setiap nama `moon_api.def` terdaftar sesuai statusnya: SUPPORTED/PARTIAL = fungsi (atau modul built-in), UNSUPPORTED = berhenti dengan alasan (`unsupported: x` / `io`/`os` "not available on Android"); `main` + `lua_thread.create` kooperatif di waktu game, `wait(0)` = frame berikut; vkeys, konversi layar, SA-MP = false, CLEO = true. | `moonloader.cpp`, `moon_api.def` | tests/lua 01, 02 (clang++/g++) | PASS | — | P10 host |
| REG-170 | Error / selesai = skrip berakhir, resource dilepas | Error di thread mana pun menghentikan seluruh skrip (thread, font, texture, tombol) dan dicatat `failed <alasan>` ke runtime_status; skrip tanpa job = `finished`; skrip lain tetap jalan. | `moonloader.cpp` | tests/lua 03, 04 | PASS | — | P10 host |
| REG-171 | `require` | Hanya `moonloader/lib` (`a.b` → `lib/a/b.lua` / `lib/a/b/init.lua`), di-cache, siklik = error, nama tidak valid / bytecode / FFI / mimgui / SA-MP / modul C ditolak dengan alasan; `require 'memory'`. | `moonloader.cpp` | tests/lua 05, 06, 07 | PASS | — | P10 host |
| REG-172 | inicfg atomik | Tipe (angka, boolean, teks) dipertahankan, default digabung, `config/<nama>.ini` terurut (tanpa nama: script_name); simpan tmp → lama jadi `.bak` → rename; file rusak/hilang dibaca dari `.bak`; file v54 di samping skrip tetap terbaca. | `moonloader.cpp` | tests/lua 08, 09, 10 | PASS | — | P10 host |
| REG-173 | Antrean render per frame | Perintah per frame (256/skrip, 512 total, teks 255 B), digambar sekali lalu hilang; 8 font/skrip, ukuran 4..200; handle salah / milik skrip lain ditolak; ukuran teks dari font. | `moon_render.h`, `moonloader.cpp` | tests/lua 11, 12, 13 | PASS | — | P10 host |
| REG-174 | Texture | PNG hanya dari `moonloader/` atau `moonloader/resource/` (path penuh PC diterima), ekstensi + isi PNG dicek, sisi terpanjang ≤1024, budget 8 MiB/skrip & 32 MiB total, dilepas saat skrip berakhir. | `moonloader.cpp`, `moon_render.h` | tests/lua 14, 15, 16 | PASS | PENDING DEVICE TEST | P10 host |
| REG-175 | Tombol `gtaind.*` | Tampil di snapshot, satu press dan satu release terbaca masing-masing sekali, posisi jari selama ditahan, toggle berubah saat press, menyembunyikan tombol yang ditahan = melepasnya. | `moon_touch.h`, `moonloader.cpp` | tests/lua 17, 18 | PASS | PENDING DEVICE TEST | P10 host |
| REG-176 | Suspend / cancel / pemilik | DYOM mengetik dan alasan overlay (HUD tersembunyi, cutscene, menu, sniper scope) menyembunyikan semua tombol dan melepas yang ditahan; pause / hilang fokus / ACTION_CANCEL melepas sekali; handle tombol yang dihapus ditolak; tombol skrip yang gagal hilang, milik skrip lain tetap. | `moon_touch.h`, `moonloader.cpp` | tests/lua 19, 20, 21 | PASS | PENDING DEVICE TEST | P10 host |
| REG-177 | Widget `gtaind.ui` | Window, label, button, checkbox, slider, menu dari satu area sentuh (baris = tinggi layar / 16); window yang tidak di-`begin` 200 ms melepas areanya. | `moon_ui.lua` | tests/lua 22, 26 | PASS | PENDING DEVICE TEST | P10 host |
| REG-178 | Subset ImGui EKSPERIMENTAL | OFF kecuali `lua_imgui=1` (`GTASA_PORT_LUA_IMGUI=1`): `require 'imgui'` gagal dengan alasan; ON: Begin/Text/tab/Checkbox/SliderInt/ColorEdit3 lewat gtaind.ui, fungsi di luar subset = error (bukan nil). | `moon_ui.lua`, `moonloader.cpp`, `main.c` | tests/lua 23, 24 | PASS | PENDING DEVICE TEST | P10 host |
| REG-179 | Budget frame & reset sesi | Skrip yang tidak pernah yield dihentikan budget 2 ms ("frame budget exceeded"), skrip lain jalan; waktu I/O file/texture tidak dihitung sebagai waktu Lua (maks. 250 ms); reset sesi melepas semua lalu memuat ulang (leak counter 0). | `moonloader.cpp` | tests/lua 25 | PASS | — | P10 host |
| REG-180 | Satu sumber API | `moon_api.def` = `assets/moon_api.tsv` = tabel `docs/MOONLOADER_COMPATIBILITY.md` (nama, grup, impl, status, catatan, hitungan); NONE ⇔ UNSUPPORTED; status terbatas wajib beralasan; dibuat `gen_moon_ui.py` (cek di suite Lua). | `moon_api.def`, `gen_moon_ui.py`, `LuaScanner.java` | LuaScannerTest + tests/lua (gen check) | PASS | — | P10 host |
| REG-181 | Tokenizer Lua | Komentar (`--`, `--[==[ ]==]`), string (escape), long bracket menyembunyikan nama; string/komentar terbuka = ANALYSIS INCOMPLETE. | `LuaScanner.java` | LuaScannerTest | PASS | — | P10 host |
| REG-182 | Putusan scanner | UNSUPPORTED (FFI, SA-MP, mimgui, Win32/D3D, io/os, fungsi sandbox) > INCOMPLETE > modul hilang > API tidak dikenal > butuh ImGui > Potentially Compatible (tertinggi, tidak pernah "running/verified"); metadata script_*; bytecode / ≥256 KiB tidak didukung; dipindai di `libraryWork`; ImGui OFF kecuali dipilih. | `LuaScanner.java`, `GateActivity` | LuaScannerTest | PASS | — | P10 host |
| REG-183 | Snapshot tombol di Android | Baris `moon_touch.h` diparse dan di-clamp (NaN/inf gaya C), baris rusak dan handle 0 dilewati, maks. 32; alasan overlay = bit 4..32 (1/2 milik native). | `LuaTouchButtons.java` | LuaTouchButtonsTest | PASS | — | P10 host |
| REG-184 | Kepemilikan jari | Press yang diterima native = milik overlay; move diperhalus; tepat satu release untuk up / up lagi / lost / releaseAll / tombol hilang dari snapshot; press yang ditolak tidak diklaim; urutan menu → floating → Lua → toolbar; poll 150 ms hanya membaca snapshot saat berubah, berhenti saat pause; JNI empat fungsi. | `LuaTouchButtons`, `TouchControlsView`, `GameActivity`, `main.c` | LuaTouchButtonsTest | PASS | PENDING DEVICE TEST | P10 host |
| REG-185 | Buffer render | Dua buffer bergantian, tiap buffer kosong lagi saat dibangun; batas per skrip/total/pool teks; angka tidak valid ditolak dan dihitung dropped. | `moon_render.h` | test_moon_render (clang++/g++) | PASS | — | P10 host |
| REG-186 | Resource render | Font/texture per skrip dengan generasi (handle lama ditolak), budget texture, ReleaseOwner mengembalikan native untuk dihancurkan, leak counter 0; wiring EndScript → ReleaseResources, Commit tiap tick, teks font di-flush sebelum bentuk, tanpa I/O saat menggambar. | `moon_render.h`, `moonloader.cpp` | test_moon_render | PASS | — | P10 host |
| REG-187 | Registry tombol | Posisi di-clamp ke layar, 16/skrip & 32 total, label satu baris; press/release sekali, tanpa press ganda saat ditahan; toggle. | `moon_touch.h` | test_moon_touch (clang++/g++) | PASS | — | P10 host |
| REG-188 | Tombol tersembunyi / suspend | Hidden/removed/milik skrip lain/handle basi tidak bisa ditekan; suspend melepas semua sekali dan snapshot hanya baris hitungan; export `PortLuaTouch*` terkunci, bit pause/DYOM milik native. | `moon_touch.h`, `moonloader.cpp` | test_moon_touch | PASS | — | P10 host |
| REG-189 | Plugin API: kompatibel mundur | Plugin hanya `InitializeASI` dipanggil persis seperti v1.0.x; hanya API (`GtaIndPluginGetApiVersion` + `GtaIndPluginInit`) → tabel API; keduanya → API lalu `InitializeASI`; tanpa entry → failed. | `plugin_api_state.h` (`PlanAsiLoad`) | test_asi_plugin_api (clang++/g++) | PASS | — | P11 host |
| REG-190 | Plugin API: mayor lain / tidak lengkap | Versi mayor lain atau hanya satu simbol API menolak jalur API saja; `InitializeASI` tetap dipanggil bila ada; refusal `GtaIndPluginInit` melepas tabel. | `plugin_api_state.h`, `asi_loader.cpp` | test_asi_plugin_api | PASS | — | P11 host |
| REG-191 | Plugin API: HUD & konfigurasi | Slot 0–3, x/y 0..1, ukuran 8–96, NaN/kosong ditolak, 63 byte, kontrol → spasi; ini `key=value` (komentar, bagian, terakhir menang, 64 kunci, int32 walau `long` 32-bit/armv7); 8 tabel, slot dilepas dipakai ulang bersih. | `plugin_api_state.h` | test_asi_plugin_api | PASS | — | P11 host |
| REG-192 | Plugin API: callback | `on_pause` sekali per perubahan; `on_frame` hanya saat bermain dan tidak pause; NULL menghapus; plugin yang dilepas tidak dipanggil. | `plugin_api_state.h`, `plugin_api.cpp` | test_asi_plugin_api | PASS | — | P11 host |
| REG-193 | Loader ASI: wiring P11 | Header + kebijakan sebelum `dlopen`; `StartPlugin` mengikuti `PlanAsiLoad`; PoC hanya bila `GTASA_PORT_ASI_POC=1`, tidak di Safe Mode, `RTLD_LOCAL`; frame dipanggil dari loop game; owner render 40–47; target CMake + `launcher.conf asi_poc`. | `asi_loader.cpp`, `plugin_api.cpp`, `osw_linux.cpp`, `moonloader.cpp`, CMake, `main.c` | test_asi_plugin_api | PASS | — | P11 host |
| REG-194 | Plugin PoC | Versi API, tabel lebih kecil/mayor lain ditolak, konfigurasi + clamp, baris HUD "… FPS n" maks. 10×/detik, tampil lagi setelah pause, default tanpa ini. | `poc/gtaind_poc.c` | test_asi_plugin_api | PASS | Di HP: PENDING DEVICE TEST | P11 host |
| REG-195 | ASI Inspector: PE | PE32/PE32+, mesin, DLL impor sampai deskriptor nol, entry point; padanan bawaan hanya dari database; 9 `.asi` GTA EI referensi (read-only) = PE32 i386, `wshps.asi` tanpa klaim. | `AsiInspector.java` | AsiInspectorTest | PASS | — | P11 host |
| REG-196 | ASI Inspector: ELF | ABI/tipe, `DT_NEEDED`, library yang tidak ada di Android/APK, simbol entry terdefinisi global/weak saja, `GtaIndPluginInit` sendiri bukan entry; 4000 file rusak tanpa exception. | `AsiInspector.java` | AsiInspectorTest | PASS | — | P11 host |
| REG-197 | Launcher ASI | Header dibaca di `libraryWork` sebelum UI diberi tahu, tidak pernah `loadLibrary`; sakelar PoC dan `asi_poc=` default OFF. | `GateActivity.java`, `LauncherSettings.java` | AsiInspectorTest | PASS | — | P11 host |
| REG-198 | Versi rilis | `build.gradle` satu baris `versionCode 55` dan `versionName '1.1.0'`, keduanya diteruskan ke CMake (fingerprint sesi). | `app/build.gradle` | VersionBumpTest | PASS | — | P12 host |
| REG-199 | UpdateChecker semver | Kelas `Version` produksi (dikompilasi dari sumbernya): 1.0.4 < 1.1.0, `v1.1.0` = `1.1.0+55` = 1.1.0, angka bukan teks (1.0.10 > 1.0.9), empat bagian ditolak. Metadata update remote tidak disentuh. | `UpdateChecker.java` | VersionBumpTest | PASS | — | P12 host |
| REG-200 | port.log per instalasi | Sampai v54 port.log dibuka di folder default gtaind sebelum folder launcher dibaca, sehingga sesi instalasi lain tercatat di sana dan KIRIM PORT.LOG mengirim file yang lebih panjang. Sekarang log dibuka di folder instalasi aktif (default hanya bila tidak bisa ditulis) dan ABOUT mengirim log instalasi aktif. | `main.c`, `GateActivity.java` | InstallationLogTest | PASS | Di HP: PENDING DEVICE TEST | P12 host |
| REG-201 | CLEO 0AE1/0AE2/0AE3: operand | Semua operand input dibaca sesuai `cleo_opcode_table.inc` (0AE1/0AE2 6 input, 0AE3 5) lalu satu output variabel; bentuk NOT (8AEx) sama. Sampai v55 `pass_wrecked` 0AE2 tidak dibaca sehingga handle ditulis di atas immediate `04 01` (log v55: `unmapped READ 0x00000590`). | `cleo_sphere_enum.h`, `cleo.cpp` | test_cleo_sphere_enum | PASS | Lampu sein terlihat di HP: PENDING DEVICE TEST | v56 P04 host |
| REG-202 | CLEO 0AE2: cursor enumerasi | find_next 0 mulai dari slot 0; hit menaruh cursor di slot berikut; miss menulis -1 dan me-reset cursor sehingga loop find_next 1 selalu berakhir; cursor per skrip per pool. | `cleo_sphere_enum.h`, `cleo.cpp` | test_cleo_sphere_enum | PASS | — | v56 P04 host |
| REG-203 | CLEO 0AE1/0AE2: filter CLEO 4 | 0AE2: kendaraan fade-out selalu dilewati, wrecked hanya bila pass_wrecked ≠ 0; 0AE1: pass_deads -1 = tanpa filter, selain itu pemain dan ped fade-out dilewati, ped mati bila ≠ 0; jarak 3D, radius ≥ 1000 = semua. 0AE3 tanpa filter (bit fade objek belum terverifikasi). | `cleo_sphere_enum.h`, `cleo.cpp` | test_cleo_sphere_enum | PASS | — | v56 P04 host |
| REG-204 | Lampu Sein bytecode asli | `turn_indicators2.1.cs` (SHA `ff3caab7…d3fa`, read-only): 0AE2 di +0x18A berakhir tepat di +0x1A1 (004D), 0A97 +0x1A8, 0A8D +0x1BB, 8AE2 +0x2ED find_next 1 pass_wrecked 1 → output 0@; pembacaan v55 terbukti menaruh output di immediate. | fixture asli | test_cleo_sphere_enum | PASS | Di HP: PENDING DEVICE TEST | v56 P04 host |
| REG-205 | Capability kendaraan v56 | Aturan per model dari source: HUNTER/HYDRA Circle+L1, RUSTLER/SEASPAR/RCBARON hanya L1, MAVERICK tanpa senjata, RHINO/RCTIGER/FIRETRUK/SWATVAN turret dua sumbu, model moving-collision/TOWTRUCK/TRACTOR/FIRELA sumbu vertikal, hidrolik hanya tanpa kontrol khusus, NOS hanya pengemudi mobil/quad dengan boost tersisa; penumpang tanpa aksi pengemudi. | `native_state.h` | test_native_state | PASS | Di HP: PENDING DEVICE TEST | v56 P06 host |
| REG-206 | Capability on-foot v56 | Jetpack (lepas hanya berdiri + lebih lambat dari jalan), parasut (freefall/opening/canopy/landing dari anim skrip; buka hanya freefall + parasut), renang (dive hanya SWIM_IDLE/BREAST), melee (tidak saat renang/jetpack), zoom sniper/kamera, gang (anggota grup > 0); di kendaraan tidak ada set on-foot. | `native_state.h`, `osw_linux.cpp` | test_native_state | PASS | Di HP: PENDING DEVICE TEST | v56 P06 host |
| REG-207 | Snapshot satu frame (koreksi #4) | Legacy + caps + kategori + model ditulis bersama di bawah seqlock (ganjil sebelum field pertama, genap setelah field terakhir, tepat dua store); frame pertama selalu 0x8001; 0x8001 hanya bila legacy berubah, 0x8006 bila hanya sisanya; frame sama tidak dikirim ulang. | `native_state.h`, `native_input.cpp` | test_native_state | PASS | — | v56 P06 host |
| REG-208 | Aksi kontekstual per Mode pad | Jetpack Cross/Square/Triangle (Mode 2 L1, Mode 3 RightStickY), parasut Circle + rem LeftStickY>100 (X tetap), zoom Square/Cross (Mode 2 Triangle/Square; tidak pernah L2/R1), turret/special RightStick (Mode 3 D-pad), look L2/R2 (keduanya = behind; AIR tidak), alt fire L1 (Mode 3 tidak ada), nitro tanpa tombol, dive Circle/Cross/R1, kick Triangle dengan lock-on, gang D-pad atas/bawah, percakapan D-pad kanan/kiri, wheelie/lean hanya motor/sepeda; arah berlawanan saling meniadakan; tidak ada aksi saat cutscene/loading/kontrol dikunci (kecuali jawaban percakapan). | `native_actions.h` | test_native_state | PASS | Di HP: PENDING DEVICE TEST | v56 P06 host |
| REG-209 | Tombol pad skrip per pemilik | Overlay, keyboard, sniper toggle, gamepad, shortcut, Lua punya mask sendiri; ACTION_DOWN overlay hanya melepas milik overlay; pause/focus melepas semua. | `pad_owner.h`, `native_input.cpp` | test_native_state | PASS | — | v56 P06 host |
| REG-210 | Scan kendaraan dekat dibatasi | Bit 2048 memindai vehicle pool hanya saat turun/naik kendaraan atau tiap 100 ms (aman saat jam ms wrap), bukan tiap frame. | `native_state.h`, `osw_linux.cpp` | test_native_state | PASS | Biaya di HP: PENDING DEVICE TEST | v56 P06 host |
| REG-211 | Wiring state/aksi v56 | `CPad::Update` (guarded) menerapkan tombol + sumbu aksi; NitrousControl (guarded, `#else` PC utuh) memicu NOS dari aksi hanya untuk pad 0 dan di dalam syarat look asli; satu publish per frame; JNI `nativeStateSnapshot`/`nativeScriptPadOwner`/`nativeAction`; GameActivity membaca snapshot untuk 0x8001/0x8006; releaseAll melepas semua pemilik + aksi. | `Pad.cpp`, `Automobile.cpp`, `osw_linux.cpp`, `main.c`, Java | test_native_state | PASS | — | v56 P06 host |
| REG-212 | InputContract.java = header native | Semua CAP_/CAT_/ACT_/OWNER_ dan urutan field snapshot di Java diparse dan dibandingkan dengan `native_state.h`/`native_actions.h`/`pad_owner.h`. | `InputContract.java` | InputContractTest | PASS | — | v56 P06 host |
| REG-213 | Java menerapkan snapshot utuh | Legacy dan caps dari snapshot yang sama; frame lama/sama ditolak (aman saat seq wrap); fallback legacy-only tanpa caps lalu snapshot nyata berikutnya selalu diterapkan. HUD rebuild satu kali per perubahan state. | `InputContract.java`, `GameActivity.java`, `TouchControlsView.java` | InputContractTest | PASS | Di HP: PENDING DEVICE TEST | v56 P06 host |
| REG-214 | Peta VK keyboard PC | Scancode SDL → VK Windows: A–Z, 0–9, F1–F24, numpad 0–9 / * - + . Enter, panah, INS/DEL/HOME/END/PGUP/PGDN, ESC/TAB/CAPS, modifier kiri/kanan (+ netral SHIFT/CTRL/ALT), tanda baca US, tombol ISO, LMB/RMB/MMB/X1/X2. Roda mouse bukan VK Windows (tidak dipetakan). | `key_state.h` | test_key_state | PASS | — | v56 P01 host |
| REG-215 | VK ditahan per sumber | Overlay, panel keyboard, gamepad, shortcut, Lua menahan VK masing-masing; satu melepas tidak melepas yang lain; `ReleaseOwner` melepas semua milik satu sumber. | `key_state.h`, `cleo_input.cpp`, GameActivity | test_key_state | PASS | Di HP: PENDING DEVICE TEST | v56 P01 host |
| REG-216 | Tap 15–120 FPS & multi-WAIT | Tap tetap 5–8 frame / 110 ms (tidak dinaikkan global); loop 4× WAIT 0, WAIT 100, WAIT 250 melihat tap minimal sekali dan paling banyak dua frame. | `key_pulse.h`, `key_state.h` | test_key_state | PASS | Cheat Indonesia di HP: PENDING DEVICE TEST | v56 P01 host |
| REG-217 | Edge-latch per skrip (koreksi #3) | Skrip CLEO yang pernah menanyakan VK mendapat tekanan yang terlewat sekali (dan untuk sisa frame itu), hanya bila dilihat ≤ 600 ms DAN ≤ 90 frame sejak tekanan; skrip yang belum pernah bertanya tidak mendapat tekanan lama; skrip game (main.scm/DYOM) membaca VK apa adanya; tekanan L/R juga tekanan tombol netral. | `key_state.h`, `cleo.cpp` | test_key_state | PASS | Di HP: PENDING DEVICE TEST | v56 P01 host |
| REG-218 | Cleanup latch (anti ghost input) | Tekanan tertunda hilang saat pause/focus/reset (`ReleaseAll`), skrip berakhir/slot dipakai skrip baru (`ForgetSlot`), dan sumber melepas semua tombolnya. | `key_state.h`, `cleo.cpp` | test_key_state | PASS | — | v56 P01 host |
| REG-219 | Double tap tetap dua tekanan | Frame naik di antara dua tap cepat (blink key_pulse) tetap terlihat; latch tidak menggabungkan dua tap. | `key_state.h` | test_key_state | PASS | — | v56 P01 host |
| REG-220 | Teks diketik & STM | Teks: 3 frame turun / 3 naik, Shift untuk kapital dan layout DYOM; urutan STM 2/1 frame — sama dengan v55. | `key_state.h` | test_key_state | PASS | — | v56 P01 host |
| REG-221 | Wiring input v56 | `cleo_input.cpp` memegang `key_state::Keys`; 0AB0 skrip custom → `PortCleoIsVirtualKeyDownFor(slot)`; Start/StopThread melupakan slot; JNI `nativeSetVirtualKeyOwner`; panel keyboard → OWNER_KEYBOARD, panah gamepad → OWNER_GAMEPAD; set panah/Y gamepad dilepas saat pause/focus hilang (v55 menyisakan panah sehingga tekanan berikutnya diabaikan). | `cleo_input.cpp`, `cleo.cpp`, `main.c`, `GameActivity.java` | test_key_state | PASS | — | v56 P01 host |
| REG-222 | CLEO+ input | 0E10/0E11 roda mouse, 0E23 sensitivitas (float), 0E3D key just pressed (VK 1–255), 0E3E button just pressed (pad 0–1, tombol 4–19, stick tidak), 0E67 aim, 0F13 ms tanpa input (pad salah → 0); 0E68/0E69/0E8D/0F14/0F15 tetap UNSUPPORTED tanpa konsumsi operand. | `cleo_ext_handlers.cpp`, `cleo_plus.cpp`, `cleo_ext_status.def` | test_cleo_ext | PASS | — | v56 P02 host |
| REG-223 | Layout CKeyboardState PC | 12 + 256 + 44 int16 = 0x270, urutan nama = `Pad.h`, offset 0x18/0x218/0x23C/0x254/0x25A, alamat Temp/Old/New berurutan; peta field → VK unik (102 VK). | `pc_keyboard_mirror.h` | test_pc_keyboard_mirror | PASS | — | v56 P02 host |
| REG-224 | Baca/tulis memori keyboard PC | Baca: field engine menang, lalu VK virtual = 255; byte order little-endian; ukuran 1/2/4 dalam batas. Tulis: hanya field engine dalam batas; tidak melepas VK virtual. | `pc_keyboard_mirror.h` | test_pc_keyboard_mirror | PASS | — | v56 P02 host |
| REG-225 | State lama / just pressed | `Keys::WasDown` = IsDown saat Advance (netral ikut sisi); tap tepat satu frame just pressed; ReleaseAll/Reset melupakan; registrasi 3 global (Old memakai WasDown). | `key_state.h`, `pc_compat_game.cpp`, `cleo_input.cpp` | test_pc_keyboard_mirror | PASS | — | v56 P02 host |
| REG-226 | user32.dll virtual: nama | LoadLibrary: case diabaikan, tanpa ekstensi, path; library lain 0. GetProcAddress: tiga nama persis (case-sensitive); window alamat sintetis di luar window bridge. | `win32_virtual.h` | test_win32_input | PASS | — | v56 P02 host |
| REG-227 | user32.dll virtual: jawaban | GetAsyncKeyState/GetKeyState 0xFFFF8000 / 0, bit 0 = 0; GetKeyboardState 0x80 per VK turun. | `win32_virtual.h` | test_win32_input | PASS | — | v56 P02 host |
| REG-228 | Bridge __stdcall | `pc_compat_bridge.cpp` asli: native stdcall hanya dengan pop 0, jumlah argumen tepat, bukan method; cdecl tetap pop = count; bentuk salah dilog; GetKeyboardState menulis 256 byte memori skrip atau FALSE. | `pc_compat_bridge.cpp` | test_win32_input | PASS | — | v56 P02 host |
| REG-229 | Wiring 0AA2–0AA4 | 0AA2 library tak dikenal → skrip berhenti (tanpa sukses palsu); 0AA3 hanya handle sendiri; 0AA4 nama lalu handle, fungsi tak ada → 0 + false; slot pemanggil dipasang di sekitar PcBridgeCall lalu dihapus; jalur skrip game tetap. | `cleo.cpp`, `cleo_input.cpp`, `pc_compat_game.cpp` | test_win32_input | PASS | — | v56 P02 host |
| REG-230 | 8AB0 = 0AB0 dinegasi | Decode `raw & 0x7FFF`, flag negasi 0x8000; satu instruksi 4 byte; tombol yang hanya diuji negatif = KONTROL "(lepas)", tidak pernah aktivasi; dipakai positif di tempat lain → aktivasi; 8ADC tetap cheat; 8AB0 dalam "and" bukan anggota kombinasi. | `CleoDependencyScanner.java`, `CleoInputAnalyzer.java` | CleoSmartAutoTest | PASS | — | v56 P03 host |
| REG-231 | Klasifikasi Smart Auto | AND ≥2 tombol → KOMBINASI (modifier dulu); AND tombol + kondisi state → KONTEKSTUAL; OR → alternatif (masing-masing aktivasi, bukan kombinasi/kontekstual); cheat → CHEAT, tombol tunggal jadi KONTROL; pad combo; tombol pad tunggal & stik → KONTROL; tombol gerak (noise) KONTROL; 0E3D/0E3E CLEO+; grup IF terputus; pad/VK di luar rentang diabaikan. | `CleoInputAnalyzer.java` | CleoSmartAutoTest | PASS | — | v56 P03 host |
| REG-232 | VK di variabel | Konstanta 0004/0006 garis lurus dipakai; label (target lompatan) atau perintah lain yang menyebut variabel melupakannya; tak diketahui → TIDAK TERBACA (tidak ditebak). | `CleoInputAnalyzer.java` | CleoSmartAutoTest | PASS | — | v56 P03 host |
| REG-233 | Jalur PC di analisis | 0A8D dari `CKeyboardState` New/Old/Temp (tabel = `pc_keyboard_mirror.h`, 44 field bernama dibandingkan); user32 `GetAsyncKeyState`/`GetKeyState` dengan argumen konstan → tombol; prosedur lain bukan tombol; library selain user32 → TIDAK TERBACA "skrip berhenti". | `CleoInputAnalyzer.java` | CleoSmartAutoTest | PASS | — | v56 P03 host |
| REG-234 | Tanpa batas v55 | Batas 3 baris/skrip, 2 tunggal, 8 baris/pack, 64 temuan dihapus; semua tombol disimpan (lebihnya sebagai KONTROL); pack 12 sub-skrip → 12 baris; batas keamanan `MAX_FINDINGS` 256. | `CleoAutoScanner.java`, `CleoInputAnalyzer.java` | CleoSmartAutoTest | PASS | — | v56 P03 host |
| REG-235 | Fallback, cache, konflik, [+] | Walk tidak selesai → pindai pola v55 (semua temuan) + "analisis sebagian" dengan alasan; cache (path, ukuran, mtime, versi tabel) menyalin hasil; file diubah dibaca ulang; konflik "juga aktivasi di X" / "kontrol di X (kondisi berbeda)"; shortcut yang sudah ada di controls_cleo.ini tidak diulang; [+] mengisi dialog shortcut melayang (tombol/kombinasi/cheat; pad tidak). | `CleoAutoScanner.java`, `GtaMenu.java`, `GameActivity.java` | CleoSmartAutoTest | PASS | — | v56 P03 host |
| REG-236 | Skrip v7.1 asli + wiring | 78 skrip folder v7.1 (read-only): walk selesai 78/78; ke-59 baris v55 tetap tercakup (11 diperhalus mis. `X` → `RMB+X`, `M` → `Ctrl+M`); 143 tombol ditawarkan; game memakai analyzer dari aset APK; tab AUTO menampilkan semua kelas, catatan, konflik, [+]. | `CleoAutoScanner.java`, `GameActivity.java`, `GtaMenu.java`, `TouchControlsView.java` | CleoSmartAutoTest | PASS | — | v56 P03 host; tampilan HP PENDING DEVICE TEST |
| REG-237 | Discovery: nama hampir skrip | 5 ekstensi skrip (huruf besar/kecil); `x.cs.txt`, `.cs.bak`, `.cs_`, `.cs~`, `.cs (1)`, `.cs.disabled`, spasi/titik di belakang → near_miss; `.zip/.rar/.7z` → archive; file biasa tidak dilaporkan. | `cleo_discovery.h` | test_cleo_discovery | PASS | — | v56 P04 host |
| REG-238 | Discovery: laporan terbatas | Hitung per jenis, 16 baris per jenis + "N more", duplicate tidak dihitung "dilewati", ringkasan: skrip yang tidak ada di daftar mana pun tidak ditemukan di CLEO/, cleo/, modloader/ (koreksi V56 #5). | `cleo_discovery.h` | test_cleo_discovery | PASS | — | v56 P04 host |
| REG-239 | Discovery: wiring | ScanFolder mencatat too_deep, disabled_pack, near_miss/archive; Scan memindai akar folder game (game_root) dan nama ganda; log laporan; 0A93 / lewat akhir kode → runtime_status "ended"; penolakan kebijakan tetap dicatat plugin_runtime.cpp. | `cleo.cpp`, `RuntimeStatus.java` | test_cleo_discovery | PASS | — | v56 P04 host; log HP PENDING DEVICE TEST |
| REG-240 | Byte menu Cheat Indonesia | `modloader/Cheat Menu/cleo/Cheat Indonesia.cs` (read-only, 69036 B): CHT20 +6333, wait/RIGHT/LEFT/CROSS/TRIANGLE, 004D −6356; CH245 +49627, wait +49645, RIGHT/LEFT/UP/DOWN, 0002 −49645 (satu frame per siklus). | (fixture) | test_cheat_menu_replay | PASS | — | v56 P04 host (skip bila folder tak ada) |
| REG-241 | Menu waktu: satu langkah per tap | Uji sekali per frame: tap shortcut / sentuhan panel ≤150 ms = tepat 1 langkah di 15–120 FPS (P03: 5–8 langkah); tahan 1 s tetap berulang; keyboard fisik & gamepad tidak berubah; dua tap = 2. | `key_state.h`, `cleo.cpp`, `cleo_input.cpp` | test_cheat_menu_replay | PASS | — | v56 P04 host; HP PENDING DEVICE TEST |
| REG-242 | Menu cuaca + IsDownAt | Uji sekali per 4 frame: 1 langkah di semua fase (P03: 2 langkah ≥4 kasus di 60 FPS); frame yang sama boleh dua kali; situs lain melihat tap sekali; slot/ReleaseAll/ForgetSlot; sisi modifier (fisik kanan + tap kiri = tahan); fisik + tap = tahan; tabel 32 situs, lebih dari itu = jawaban P03. | `key_state.h` | test_cheat_menu_replay | PASS | — | v56 P04 host |
| REG-243 | input_trace: batas | OFF default; 20 baris/detik, 2000 per sesi + satu baris batas; Configure ulang = sesi baru. | `input_trace.h` | test_input_trace | PASS | — | v56 P04 host |
| REG-244 | input_trace: privasi & isi | Tombol teks (huruf, angka, spasi, tanda baca, numpad) = "a text key"; panah/F/modifier/Enter disebut; alasan jawaban 0AB0 (tap sudah dibaca / latch / DYOM); jam: tick sendiri diam, set dicatat; jawaban dicatat saat berubah saja. | `input_trace.h` | test_input_trace | PASS | — | v56 P04 host |
| REG-245 | input_trace: wiring | Switch Plugin Manager → `input_trace=` launcher.conf → main.c `GTASA_PORT_INPUT_TRACE` → cleo_input.cpp (atomic, tanpa lock saat OFF); keyboard fisik tidak dicatat; 0AB0 + jam/cuaca dari cleo.cpp. | `cleo_input.cpp`, `cleo.cpp`, `main.c`, `GateActivity.java`, `LauncherSettings.java` | test_input_trace | PASS | — | v56 P04 host |
| REG-246 | Udara: kebijakan dasar | Di darat & <400 ms pertama di udara = aturan game; di udara: entitas terlihat ≤140 m dari kamera diminta, jauh = jawaban PC (tidak diminta), model sudah dimuat disentuh tanpa budget, 6 permintaan baru/frame, keluar udara seketika, masuk lagi perlu 400 ms. | `aerial_policy.h` | test_aerial_policy | PASS | — | v56 P05 host |
| REG-247 | Udara: look-ahead & memori | Titik depan = posisi + kecepatan × 2,5 s (maks 220 m, radius 110 m); memori streaming >85% budget → tidak ada permintaan baru (sentuh tetap); budget 0 = tanpa klaim tekanan. | `aerial_policy.h` | test_aerial_policy | PASS | — | v56 P05 host |
| REG-248 | Udara: skenario terbang | Lepas landas → atap (gedung di depan selalu diminta, 400 m ke samping tidak) → hover di tepi 50 m (≤1 masuk/detik) → mendarat → lompat/jatuh bebas/parasut (jalan kaki: tidak pernah "di udara", aturan darat). | `aerial_policy.h` | test_aerial_policy | PASS | — | v56 P05 host; HP PENDING DEVICE TEST |
| REG-249 | Udara: wiring | Renderer.cpp di bawah `#if defined(PLATFORM_LINUX)` (baris PC di `#else`): `PortAerialFrame` per frame, ENTITY_STREAM_MODEL di udara lewat kebijakan tanpa menaikkan loading priority; aturan LOD >50 m di streaming.cpp tidak diubah; `[aerial]` opt-in (launcher.conf aerial_trace, maks 600 baris). | `Renderer.cpp`, `perf_tuning.cpp`, `main.c`, `GateActivity.java` | test_aerial_policy | PASS | — | v56 P05 host |
| REG-250 | Tombol kontekstual: aturan | `NativeControls.allowed/neededCaps` sama dengan `native_actions.h` (dibaca dari header): cutscene/tidak bermain = tidak ada; kontrol nonaktif = hanya jawaban percakapan; kick = melee + lock-on; wheelie/lean = motor/sepeda pengemudi; hanya GTA Mobile, konteks FOOT/VEHICLE/BIKE/AIR. | `NativeControls.java` | NativeControlsTest | PASS | — | v56 P07 host |
| REG-251 | 25 ikon | 25 PNG 256×256 RGBA di `assets/touch`, byte-identik dengan `launcher_art/touch_icons_v3`, terdaftar di `TouchIconAtlas.NAMES`; look-behind jalan kaki = `behind.png`. | assets, `TouchIconAtlas.java` | NativeControlsTest | PASS | — | v56 P07 host |
| REG-252 | Penempatan tombol kontekstual | 11 layar × 3 ukuran × 2 gaya HUD × notch × 4 ukuran radar × 16 momen nyata + stres 26 aksi: di separuh kanan (bukan area stick), tidak menimpa tombol lain/zona HUD/radar/notch/sesama, pasangan berdampingan; 0 tombol hilang pada momen nyata (pasangan terakhir boleh terpisah hanya di momen 8 tombol pada 4:3 ukuran 1.3, ≤1%). | `NativeControls.java` | NativeControlsTest | PASS | — | v56 P07 host; HP PENDING DEVICE TEST |
| REG-253 | Tombol kontekstual: wiring | Tekan → `nativeAction(a,true)`; lepas → `false` (tap singkat ditahan 140 ms, tekan ulang tidak dilepas oleh rilis tertunda); binding mencakup aksi (rebuild melepas yang berubah); `releaseAll` melepas semua; sprite = ikon slot. | `TouchControlsView.java`, `HudLayoutManager.java` | NativeControlsTest | PASS | — | v56 P07 host |
| REG-254 | Bentuk minimap: konfigurasi | `radarshape` round/square/auto (case-insensitive) menang atas `radarrect`; nilai rusak = AUTO (bukan kotak paksa); `launcher.conf` lama: radarrect 1 = kotak, 0 = bulat. | `radar_shape.h` | test_radar_shape | PASS | — | v56 P08 host |
| REG-255 | Bentuk minimap: OTOMATIS | radardisc kotak → kotak (GTA EI), bulat → bulat (clean), tidak jelas/hilang + radarrect.asi → kotak, selain itu bulat; tekstur dipakai hanya bila bentuknya sama, selain itu bingkai native — 24 kombinasi. | `radar_shape.h` | test_radar_shape | PASS | — | v56 P08 host |
| REG-256 | Deteksi radardisc | Alpha cincin/kotak/kosong/sudut-terpotong di 16–128 px; TXD DXT1/3/5, 8888, 1555, 4444, PAL8, D3D8 DXT3, 565 opak; file rusak/terpotong tidak crash dan tidak menebak; `hud.txd` GTA EI asli = kotak. | `radar_shape.h` | test_radar_shape | PASS | — | v56 P08 host |
| REG-257 | Geometri radar | Mask 4×16 langkah pada lingkaran satuan; cincin native = poligon mask yang sama (radius mask = radius cincin), tertutup; tebal 1,5 px @720p proporsional; tap: sudut radar bulat tidak menangkap. | `radar_shape.h` | test_radar_shape | PASS | — | v56 P08 host |
| REG-258 | Tanpa oval | Lebar radar = tinggi dalam piksel di 11 resolusi (720p…1440p, 4:3, 16:10) × skala 70/100/135/185, kecuali ini mengatur `RadarWidthScale`. | `gtaind_formats.h` | test_radar_shape | PASS | — | v56 P08 host |
| REG-259 | Bentuk minimap: wiring | Mask/bingkai/clamp/tap memakai satu bentuk; kode PC utuh di `#else`; disc hanya di cabang tekstur; render state bingkai dipulihkan; peta penuh tidak di-clamp; resolve dan log `[radar]` sekali; override modloader `hud.txd` dipakai. | Radar.cpp, hud.cpp, gtaind_mods.cpp, osw_linux.cpp | test_radar_shape | PASS | — | v56 P08 host; HP PENDING DEVICE TEST |
| REG-260 | BENTUK MINIMAP per instalasi | Nilai per `installationId`; nilai rusak/tipe salah = OTOMATIS; ganti instalasi memuat nilainya sendiri. | `RadarShapeSetting.java` | RadarShapeSettingTest | PASS | — | v56 P08 host |
| REG-261 | Migrasi radarrect v55 | Sekali dan idempoten; radarrect false → BULAT untuk instalasi yang ada; true/bawaan → OTOMATIS; nilai eksplisit tidak ditimpa; instalasi baru tidak mewarisi global; layout/shortcut/ukuran radar/backup utuh. | `RadarShapeSetting.java` | RadarShapeSettingTest | PASS | — | v56 P08 host |
| REG-262 | launcher.conf dan catatan game | `radarshape=`/`radarrect=`/`install_id=`; `user/radar_shape.txt` dibaca untuk pratinjau OTOMATIS, catatan dengan pilihan lain diabaikan; status Indonesia dengan pemberitahuan restart. | `RadarShapeSetting.java`, gtaind_mods.cpp | RadarShapeSettingTest | PASS | — | v56 P08 host |
| REG-263 | Bentuk minimap: launcher dan editor | Pilihan di tempat sakelar lama; simpan per instalasi + key lama; bawaan OTOMATIS; muat ulang saat ganti instalasi; main.c env; HUD Editor menggambar bentuknya di kotak radar yang persegi dan di dalam zona MINIMAP (88 kasus). | GateActivity, HudEditorActivity, HudLayoutManager, main.c | RadarShapeSettingTest | PASS | — | v56 P08 host |
| REG-264 | Sub-context editor | 14 sub-context ID stabil di atas FOOT/VEHICLE/BIKE/AIR; tombol = aturan `shown()` momen itu; gabungan = 26 aksi; editor: hanya tombol konteks yang bisa digeser, drop dicek `fits`, SIMPAN/RESET; game memakai tempat tersimpan. | `NativeControls.java`, `HudEditorActivity.java`, `TouchControlsView.java` | HudMigrationTest | PASS | — | v56 P08 host; HP PENDING DEVICE TEST |
| REG-265 | Tempat tersimpan tombol konteks | Parse defensif (NaN/di luar layar/ukuran salah diabaikan); tempat bebas dipakai persis termasuk ukuran; tertutup tombol pad/separuh kiri/tepi/radar/notch/sesama → otomatis; tombol pad tidak pernah bergeser; ikut backup. | `NativeControls.java`, `HudBackupStore.java` | HudMigrationTest | PASS | — | v56 P08 host |
| REG-266 | hud_layout.ini schema 2 | Migrasi v1→v2 sekali dan idempoten; `hud_layout.v1.bak` dibuat atomik sebelum menulis dan tidak menimpa salinan lama; nilai sama persis; baris tak dikenal tetap di file, tidak masuk prefs; schema lebih baru tidak disentuh; file rusak dicadangkan dulu; `sync` migrasi lalu restore. | `HudBackupStore.java` | HudMigrationTest | PASS | — | v56 P08 host |
| REG-267 | Zero overlap layout | 11 layar × 3 ukuran × PC/Android × notch × radar 70/100/135/185 × 14 sub-context × steering analog/tombol × 3 skenario tempat tersimpan (22.176 penempatan): semua tombol konteks tampil, di separuh kanan dan dalam inset, tanpa tumpang-tindih dengan tombol pad (termasuk dock/keyboard/CLEO), zona HUD/minimap, atau sesama. | `NativeControls.java`, `HudLayoutManager.java` | HudMigrationTest | PASS | — | v56 P08 host; HP PENDING DEVICE TEST |
| REG-268 | Registry adapter ASI | Adapter hanya dari SHA-256 tepat 64 hex (huruf besar/kecil), bukan nama; tabel cacmods 12 fitur: 4 NATIVE, 4 MAPPED, 1 EKSPERIMENTAL, 3 TIDAK ADA (Auto Bike Spam/Fake FPS/Y-Axis). | `asi_adapters.h` | test_asi_adapters | PASS | — | v56 P09 host |
| REG-269 | Status Plugin Manager | PE tanpa adapter selalu "tidak didukung"; adapter: Safe Mode → diblokir, OFF → terdeteksi saja, error → error runtime, ON → sebagian; ELF: ABI, dependensi, Safe Mode, nonaktif, entry. | `asi_adapters.h` | test_asi_adapters | PASS | — | v56 P09 host |
| REG-270 | Kebijakan cacmods | Nilai rusak = bawaan; tidak pernah di Safe Mode; cuaca dipasang lagi bila dilepas skrip; kunci jam maks 1×/detik; thermal hanya dimatikan bila milik adapter; Stop melepas; perintah 1–7 dengan wrap; damage informer terbatas 4 baris, kedaluwarsa, health ≥ 0; teks FPS aman. | `cacmods_policy.h` | test_asi_adapters | PASS | — | v56 P10 host; HP PENDING DEVICE TEST |
| REG-271 | Subset 2D (Layer E) | Rect/line/text dipotong scissor; blend selain alpha ditolak dan dihitung; push/pop maks 8 dan dipulihkan; 64 perintah, teks 63 karakter, ukuran 6–96 px. | `d2d_subset.h` | test_asi_adapters | PASS | — | v56 P09 host |
| REG-272 | Wiring adapter | Hook damage di `ComputeDamageResponse` di bawah `PLATFORM_LINUX`; frame hook setelah PluginApi; layanan cuaca 0–22/jam/Safe Mode; 9 env `GTASA_PORT_CACMODS*`; JNI perintah; owner render 48; CMake. | Events.cpp, osw_linux.cpp, adapter_services.cpp, cacmods_native.cpp, main.c, moonloader.cpp | test_asi_adapters | PASS | — | v56 P10 host |
| REG-273 | Inspector Layer B | Fungsi impor per DLL (nama & ordinal) PE32/PE32+, maks 2048 dan ditandai terpotong; ciri dari impor + string; SHA-256; 4000 file rusak tanpa exception; `.asi` GTA EI tidak diklaim adapter; cacmods asli (bila ada salinan analisis). | `AsiInspector.java` | AsiAdapterTest | PASS | — | v56 P09 host |
| REG-274 | Sinkron registry | ID, label, dukungan, SHA-256 dan nama status Java = `asi_adapters.h`. | `AsiAdapterRegistry.java` | AsiAdapterTest | PASS | — | v56 P09 host |
| REG-275 | Status dan kolom launcher | `decide` sama dengan C++; kolom "Diverifikasi runtime" selalu PENDING DEVICE TEST. | `AsiAdapterRegistry.java` | AsiAdapterTest | PASS | — | v56 P09 host |
| REG-276 | Pengaturan cacmods | Per instalasi, OFF bawaan, nilai rusak = bawaan; `cacmods=1` hanya bila file cocok (ukuran lalu SHA-256, nama apa pun) dan bukan Safe Mode; kunci = main.c = native; 23 cuaca = weather.h; menu 7 perintah = cacmods_policy.h; tab Cacmods hanya saat adapter aktif. | `CacmodsSetting.java`, GateActivity, GtaMenu, TouchControlsView | AsiAdapterTest | PASS | — | v56 P10 host; HP PENDING DEVICE TEST |
| REG-277 | Biaya per frame v56 (benchmark host) | Jalur diam/OFF tiap frame diukur di host -O0: keyboard diam (O(256 VK)), udara di darat, snapshot tak berubah, uji radar, cacmods sudah diterapkan, reset daftar 2D; batas longgar; angka dicetak suite. | key_state.h, aerial_policy.h, native_state.h, radar_shape.h, cacmods_policy.h, d2d_subset.h | test_v56_perf | PASS | — | v56 P11 host; metrik HP PENDING DEVICE TEST |
| REG-278 | Fungsi per frame tanpa alokasi/file/env/log | 15 fungsi per frame v56 (adapter, radar, snapshot, input, render adapter) tidak memanggil malloc/new/std::string/fopen/getenv/printf/log. | cacmods_native.cpp, gtaind_mods.cpp, native_input.cpp, cleo_input.cpp, moonloader.cpp, adapter_services.cpp | test_v56_perf | PASS | — | v56 P11 host |
| REG-279 | Dibaca sekali, log sekali, scan dibatasi | env cacmods & log `[adapter]` sekali (thread game); bentuk radar di-cache, `[radar]` sekali; scan kendaraan dekat berjeda kecuali state berubah; font adapter dibuat sekali per ukuran; antrean 8, riwayat 4, 64 perintah 2D, budget udara ≤ 64. UI thread hanya membaca status adapter (atomik). | cacmods_native.cpp, gtaind_mods.cpp, native_state.h, moonloader.cpp, aerial_policy.h | test_v56_perf, test_asi_adapters | PASS | — | v56 P11 host |
| REG-280 | Matriks regresi konsisten | ID baris unik (catatan status 2 kolom tidak dihitung); setiap REG yang dirujuk bagian A–G dan XF-49+ ada barisnya; XF-49..64 ada; setiap suite yang disebut baris REG-201+ ada di `tests/`. | `docs/REGRESSION_MATRIX.md` | test_v56_perf | PASS | — | v56 P11 host |
| REG-281 | Budget Lua = waktu CPU skrip sendiri | Batas 2 ms per resume dihitung dari waktu CPU thread skrip itu (jam dinding dicek dulu, CPU hanya setelah 2 ms dinding); thread yang di-preempt 30 ms tidak dihentikan; skrip tanpa yield tetap dihentikan; skrip yang mulai di akhir frame tidak dihentikan karena waktu skrip lain; batas frame (berhenti memulai job baru) tetap jam dinding. Ditemukan di P11: fixture 08/22 gagal sesekali di host karena preemption. | `moonloader.cpp`, `osw_linux.cpp` (`PortThreadNanoseconds`) | moonloader (Lua 25, 27) | PASS | — | v56 P11 host; HP PENDING DEVICE TEST |
| REG-282 | LUT kecerahan PC, 256 input | Rumus `CGamma::setGamma` untuk semua 256 input × brightness 0..384 = referensi PC; golden 8-bit pada 0/128/256/384; exponent 1,2 / 0,85 / 0,675; monoton, makin terang tidak pernah menggelapkan, ujung tidak terpotong, tidak pernah identitas; pembulatan 8-bit present pass. | `graphics_parity.h`, `osw_linux.cpp`, `rwmbr_os.cpp` | test_graphics_parity | PASS | — | v56 P11B host; tampilan HP PENDING DEVICE TEST |
| REG-283 | Gamma diterapkan tepat sekali | Satu tabel (SetGammaRamp → `PortRendererSetGammaRamp`), satu pembaca (swap), satu pass (ramp ATAU FXAA+ramp), satu draw, lookup di tengah texel, tanpa sRGB; `setGamma`/`init` Android = PC; menu memberi `m_field3c / 512`. | `rwmbr_gl.cpp`, `rwmbr_os.cpp`, `osw_linux.cpp`, Frontend.cpp | test_graphics_parity | PASS | — | v56 P11B host |
| REG-284 | Jalur present, fallback, latch shader, generasi konteks | Keputusan jalur (window tanpa back buffer / blit langsung / ramp / FXAA+ramp / fallback) dan alasan; shader gagal tidak dibuat ulang tiap frame (dulu ya) dan dilog sekali; konteks baru melupakan objek ramp dan meng-upload LUT ulang; LUT di-upload hanya saat versi berubah; baris `[graphics-parity] present` hanya saat berubah; baris brightness maks. 64. | `rwmbr_gl.cpp`, `graphics_parity.h`, `window_sdl2.cpp`, `window_null.cpp`, `window_win32.cpp` | test_graphics_parity | PASS | — | v56 P11B host; HP PENDING DEVICE TEST |
| REG-285 | Brightness di gta_sa.set (native) | Layout dicek terhadap file PC asli (read-only): 2900 B, versi ≥ 6, 4×59 record kontrol, brightness di 2848, check byte 2862/2883/2899; `brightness=` launcher hanya 0..384, menggantikan `m_field3c` (tanpa pengali) lalu disimpan game; `main.c` membersihkan env tiap sesi. | `graphics_parity.h`, `osw_linux.cpp`, `main.c` | test_graphics_parity | PASS | — | v56 P11B host |
| REG-286 | timecyc.dat GTA EI dan TimeCycle PC | File EI (read-only) 184 × 52 nilai, SHA-256 sama dengan konstanta; parser 52 kolom, perbaikan baris pendek hanya untuk baris rusak; `TimeCycle.cpp` tanpa perubahan port; pengali ambient brightness PC (1,0 di 256); modloader lebih dulu, file hanya dibaca. | `graphics_parity.h`, `osw_linux.cpp`, Init_overlay.cpp, TimeCycle.cpp | test_graphics_parity | PASS | — | v56 P11B host |
| REG-287 | Color filter, preset, baris start, teks cacmods | Color filter tanpa salinan = PC tepat (1+q1)(1+q2)=1+s; KENTANG tanpa grade (dilog), SEIMBANG copy-free, TINGGI jalur PC; baris `[graphics-parity] start` sekali dengan semua field; Brightness Fix cacmods jujur (tanpa klaim GLES). | `perf_tuning.cpp`, `osw_linux.cpp`, `asi_adapters.h` | test_graphics_parity | PASS | — | v56 P11B host |
| REG-288 | KECERAHAN: format file & penulisan | Pemeriksaan sama dengan game; hanya 4 byte brightness berubah; file yang tidak dimuat game tidak ditulis; tulis lewat file sementara lalu dibaca ulang; file PC asli hanya dibaca. | `GameBrightness.java` | GameBrightnessTest | PASS | — | v56 P11B host |
| REG-289 | KECERAHAN: per instalasi & wiring | Per instalasi; ORIGINAL PC (256) / CUSTOM / RESET; nilai menunggu hanya tanpa file valid dan kalah dari file game; file lama tidak ditulis ulang tanpa perubahan; APPLY & SAVE; mengikuti ganti instalasi; tanpa kecerahan layar Android/izin; teks cacmods jujur. | `GameBrightness.java`, GateActivity, LauncherUi, AsiAdapterRegistry | GameBrightnessTest | PASS | — | v56 P11B host; HP PENDING DEVICE TEST |
| REG-290 | LOW | Pusat bayangan tetap dekat kaki, termasuk saat matahari tepat di atas kepala. Mobil berhenti tetap memakai proyeksi dinamis. | `shadow_policy.h`, Shadows.cpp | test_shadow_modes | PASS | — | v58 host, visual menunggu uji HP |
| REG-291 | OFF dan perpindahan mode | Perubahan berlaku di awal frame, antrean lama dibersihkan, kamera hanya untuk HIGH. | `shadow_quality.cpp`, Main.cpp, Ped.cpp, RealTimeShadow.cpp | test_shadow_modes | PASS | — | v58 host, siklus GPU menunggu uji HP |
| REG-292 | Bingkai darah | Keempat sisi hitam sama tebal, isi HP tetap di dalam bingkai. | `health_bar.h`, hud.cpp | test_health_bar | PASS | — | v58 host, visual menunggu uji HP |

**Inventaris tombol RINGKAS dan penggantinya:**

| Tombol RINGKAS | Pengganti |
|---|---|
| Y, N (`padKey`), ENTER, BACK, SPACE, KB, H/C/B/P/S, 0–9, F, L | Ada di QWERTY |
| CAPS | Ada di NUM/FN |
| SHIFT/CTRL sticky | SHIFT sticky di QWERTY saat DYOM mengetik; selain itu pakai TAHAN + key |
| Y+N, CTRL+P (combo sekali tap) | Floating shortcut `Y+N` / `CTRL+P` lewat + PIN |

Mutasi P03: 11/11 tertangkap (`tests/mutations/p03_shortcuts_keyboard.json`).

Kasus baru berikutnya ditambahkan per fase:
- P01a DYOM recovery;
- P01 (00FE `LocateChar`, fingerprint);
- P03 keyboard/shortcut;
- P05b CLEO+/NewOpcodes;
- dan seterusnya.

## Cross-feature (XF-01 … XF-48)

Status awal semuanya **PENDING**. Setiap kasus diisi saat fitur yang terlibat selesai, sebagai test host (bila mungkin) ditambah checklist HP. Daftar lengkap ada di master prompt Bagian 8:
- XF-01..07: Game Library × subsistem;
- XF-08..10: Installer;
- XF-11..15: Profiles;
- XF-16..20: Performa;
- XF-21..25: Floating shortcut;
- XF-26..28: Sniper;
- XF-29..32: Recovery/Safe Mode/Lua/ASI;
- XF-33..40: Migrasi/memori/lifetime/storage/isolasi/laporan;
- XF-41..47: HOME;
- XF-48: Legacy config.

| XF | Status v1.1.0 (P12) | Bukti host |
|---|---|---|
| XF-01 Game Library × ModLoader | HOST (sebagian) | REG-117 (proses game memakai folder launch), REG-149 (cache per profil/instalasi) |
| XF-02 Game Library × CLEO | HOST (sebagian) | REG-117, REG-099 (state DYOM/broken model di-reset per instalasi) |
| XF-03 Game Library × MoonLoader | HOST (sebagian) | REG-117 (`GTASA_DATA` per launch), REG-179 (reset sesi) |
| XF-04 Game Library × Save Manager | HOST | REG-151, REG-153, REG-154 (backup per installationId, lintas instalasi butuh persetujuan) |
| XF-05 Game Library × HUD | HOST (sebagian) | REG-117 (pembacaan KEY_DIR di proses game dialihkan ke konfigurasi launch, termasuk HUD backup) |
| XF-06 Game Library × Logs | HOST | REG-200 (port.log di folder instalasi aktif), REG-103 (fingerprint sesi) |
| XF-07 Game Library × Plugins | HOST | REG-121 (izin per instalasi + SHA-256), REG-123 (runtime_status per sesi) |
| XF-08 Mod Installer × Plugin Manager | HOST | REG-140 (skrip/plugin terpasang menunggu izin) |
| XF-09 Mod Installer × Profiles | HOST (sebagian) | REG-137 (tujuan modloader/), REG-143 (profil di modloader.ini tidak ditimpa) |
| XF-10 Mod Installer × Archive security | HOST | REG-135, REG-136, REG-139 |
| XF-11 Profiles × Streaming cache | HOST | REG-149 (modloader.img A→B→A) |
| XF-12 Profiles × Saitama | PENDING DEVICE TEST | — |
| XF-13 Profiles × DBALL Z | PENDING DEVICE TEST | — |
| XF-14 Profiles × DYOM | HOST (sebagian) | REG-099 (state recovery di-reset saat profil/instalasi berganti) |
| XF-15 Profiles × Lua | PENDING DEVICE TEST | — |
| XF-16 Performance preset × Neon | PENDING DEVICE TEST | — |
| XF-17 Performance preset × Turn indicators | PENDING DEVICE TEST | — |
| XF-18 Performance preset × Airport cutscene | PENDING DEVICE TEST | — |
| XF-19 Performance preset × Streaming | HOST (sebagian) | REG-107 (catch-up), REG-110 (AUTO tidak menimpa pilihan lama) |
| XF-20 Performance Monitor × Entry-level | HOST (sebagian) | REG-163 (OFF = tanpa kerja); angka di HP PENDING |
| XF-21 Floating shortcuts × CLEO | HOST (sebagian) | REG-112 (format), REG-106 (jejak cheat 0ADC) |
| XF-22 Floating shortcuts × Lua | HOST (sebagian) | REG-183, REG-184 (tombol Lua sesudah floating shortcut, kepemilikan jari) |
| XF-23 Floating shortcuts × NEONON | HOST | REG-112 (NEONON = SEQUENCE), REG-106 |
| XF-24 Floating shortcuts × DYOM typing | HOST | REG-111 (Y/N vs mengetik DYOM) |
| XF-25 Floating shortcuts × Legacy HUD backup | HOST | REG-113 (data v54, backup/restore >16) |
| XF-26 Sniper scope × HUD | HOST | sniper_scope (geometri) |
| XF-27 Sniper scope × Performance overlay | HOST | REG-166 (overlay menjadi satu baris saat scope) |
| XF-28 Sniper scope × Multitouch | HOST | SniperScopeToggleTest |
| XF-29 Crash Recovery × Plugin settings | HOST (sebagian) | REG-158 (sesi Safe Mode tidak mempromosikan profil), REG-122 |
| XF-30 Safe Mode × All mod systems | HOST | REG-122 (ASI/CLEO/Lua ditolak di Safe Mode), REG-193 (PoC tidak dimuat) |
| XF-31 Lua error × Game stability | HOST | REG-170 (error mengakhiri skrip itu saja, resource dilepas) |
| XF-32 ASI experimental OFF × Normal gameplay | HOST | REG-193 (PoC default OFF, tanpa plugin API = satu cek per frame) |
| XF-33 Multiple installations × Upgrade migration | HOST | REG-116 (KEY_DIR v1.0.4 menjadi instalasi pertama) |
| XF-34 Low-memory trim × Cutscene | PENDING DEVICE TEST | — |
| XF-35 Low-memory trim × Texture streaming | PENDING DEVICE TEST | — |
| XF-36 Repeated New Game × Resource lifetime | HOST (sebagian) | REG-099, REG-179, REG-134 (resource per skrip dilepas) |
| XF-37 Pause/resume × Render context | HOST | render_lifecycle |
| XF-38 Archive installation × Storage full | HOST | REG-138 (rencana diblokir bila ruang kurang, transaksi) |
| XF-39 Backup restore × Installation isolation | HOST | REG-154 (restore lintas instalasi butuh persetujuan eksplisit) |
| XF-40 About reporting × Active installation | HOST | REG-200 (KIRIM PORT.LOG = log instalasi aktif), REG-115 |
| XF-41 Original HOME × Game Library | HOST | HomeLayoutGuardTest |
| XF-42 Original HOME × Active installation | HOST (sebagian) | HomeLayoutGuardTest (hanya teks status yang di-whitelist), REG-119 (PLAY membuka Game Library bila folder hilang) |
| XF-43 Original HOME × PLAY | HOST | HomeLayoutGuardTest |
| XF-44 MODS card × New submenu | HOST | HomeLayoutGuardTest |
| XF-45 SETTINGS card × New submenu | HOST | HomeLayoutGuardTest |
| XF-46 HOME artwork × Memory optimization | HOST | HomeLayoutGuardTest (artwork identik) |
| XF-47 Custom covers × Original HOME artwork | HOST | HomeLayoutGuardTest (artwork identik) |
| XF-48 Legacy configuration × All new features | HOST | REG-110, REG-111, REG-113, REG-116, REG-125 (preset, keyboard, shortcut, folder, mod v1.0.4 tetap) |

HOST = interaksi diuji di host; HOST (sebagian) = sebagian interaksi diuji, sisanya perlu HP. Semua 48 tetap ada di checklist HP (perilaku runtime di perangkat = PENDING DEVICE TEST).

## Perlindungan historis v1.1.0 (56) — daftar A–G (P11)

Setiap kasus dipetakan ke ID yang sudah ada (tidak ada ID didaur ulang). "HOST" = dilindungi suite host yang lulus;
perilaku di HP tetap **PENDING DEVICE TEST** untuk semua baris. "BLOCKED" = bahan uji tidak tersedia.

### A. Startup dan engine

| Kasus | Dilindungi oleh | Status |
|---|---|---|
| Startup crash sebelum gameplay, safe loading | REG-042, REG-043, REG-157, REG-159, REG-160 | HOST (sebagian) |
| ARMv7 dan ARM64 | REG-069; build kedua ABI tiap fase (ninja) | HOST (build) |
| Main menu, intro, New Game, cutscene bandara, csplay | REG-071, REG-072, REG-073, REG-074, REG-085 | HOST (sebagian) |
| Loading save, restart game | REG-065, REG-152, REG-154 | HOST (sebagian) |
| Pause/resume, surface recreation, black screen | REG-018, REG-042, REG-055, REG-218 | HOST (sebagian) |
| Render queue gagal, tanpa selesai palsu | REG-018, REG-042, REG-100, REG-173 | HOST |

### B. Streaming dan grafis

| Kasus | Dilindungi oleh | Status |
|---|---|---|
| Tekstur lambat entry-level, starvation, dua channel idle | REG-034, REG-035, REG-037, REG-038, REG-082, REG-107 | HOST |
| Dependensi model, TXD parent/missing, IFP, MALE01 | REG-033, REG-035, REG-036 | HOST |
| DFF/RenderWare stream invalid | REG-039 | HOST |
| Model store overflow, type override IDE | REG-031, REG-032 | HOST |
| GTA SA clean vs modded, LOD/IPL | REG-021, REG-118, REG-255 | HOST |
| Gedung saat terbang | REG-246, REG-247, REG-248, REG-249 | HOST; HP PENDING DEVICE TEST |
| Ground collision | — (tidak diubah di v56; kebijakan udara tidak menyentuh collision) | PENDING DEVICE TEST |
| Grass batching, DXT, skin putih Saitama | REG-026, REG-027, REG-040, REG-041 | HOST |
| Standalone TXD vs IMG, lifecycle GLES | REG-024, REG-084, REG-186 | HOST |

### C. DYOM

| Kasus | Dilindungi oleh | Status |
|---|---|---|
| MPACK5/9, DYOM5/7, DYOM PC penuh, main.scm & Mission Pack | REG-014, REG-101 | HOST (data nyata bila ada) |
| Model ped rusak (BMYAP 16), black screen load misi | REG-095, REG-096, REG-097, REG-018 | HOST |
| Pilihan karakter Y/N, NUM/FN, SHIFT, BACKSPACE, submit/cancel, keyboard Android | REG-011, REG-012, REG-013, REG-111, REG-220 | HOST |
| Spawn kendaraan, CREATE_CAR, stale handle | REG-005, REG-006, REG-017, REG-102 | HOST |
| Kamera editor, ANIMSEL | REG-015, REG-016 | HOST (sebagian) |
| SCM eksternal, 0A9D | REG-127 | HOST |

### D. CLEO dan mod

| Kasus | Dilindungi oleh | Status |
|---|---|---|
| Madara Jutsu/jump, Saitama, DBALL Z | REG-008, REG-009, REG-025, REG-236 | HOST |
| Neon | REG-058, REG-079, REG-106, REG-237, REG-238 | BLOCKED (file Neon asli tidak tersedia; discovery generik HOST) |
| Lampu Sein | REG-059, REG-201, REG-202, REG-203, REG-204, REG-142 | HOST; HP PENDING DEVICE TEST |
| Cheat Indonesia (cuaca/waktu), kode cheat | REG-077, REG-240, REG-241, REG-242 | HOST |
| Skin Selector, WPM V2, Vehicle Spawner, Mission Selector | REG-231, REG-235, REG-236 | HOST (scanner); HP PENDING DEVICE TEST |
| CLEO+, NewOpcodes, konflik ID opcode | REG-128, REG-129, REG-130, REG-222 | HOST |
| Memory Bridge, budget skrip, loading skrip | REG-004, REG-010, REG-223, REG-224, REG-225 | HOST |
| MoonLoader, Lua API, ImGui eksperimental | REG-062, REG-169, REG-170, REG-178 | HOST |
| Prioritas modloader, animgrp.dat, IDE/IPL lepas | REG-021, REG-023, REG-145 | HOST |
| Mod Profiles, installer arsip, Conflict Resolver | REG-030, REG-135, REG-138, REG-143, REG-148 | HOST |
| Safe Mode, izin plugin | REG-121, REG-122, REG-269, REG-276 | HOST |

### E. Kontrol

| Kasus | Dilindungi oleh | Status |
|---|---|---|
| QWERTY, NUM/FN, tanpa RINGKAS | REG-111, REG-112 | HOST |
| Floating shortcut tanpa batas 16, multi-touch | REG-047, REG-055, REG-113, REG-114 | HOST |
| Keyboard mengetik, keyboard fisik, controller, gamepad takeover | REG-011, REG-045, REG-046, REG-214, REG-215 | HOST (sebagian) |
| Sniper Toggle Scope, mask hitam penuh | REG-052, REG-053, REG-054 | HOST |
| Bunny hop sepeda, setir, yaw heli, throttle pesawat | REG-104, REG-208, REG-250 | HOST (sebagian) |
| Jetpack, parasut, zoom kamera, turret, nitro, perintah geng, percakapan NPC, renang | REG-205, REG-206, REG-208, REG-250, REG-252, REG-264 | HOST; HP PENDING DEVICE TEST |
| Telepon, minigame PS | REG-208 | PENDING DEVICE TEST |
| Tombol tidak macet setelah pause | REG-209, REG-218 | HOST |
| Keyboard tidak memicu jutsu saat mengetik DYOM | REG-020, REG-063, REG-220 | HOST |

### F. Launcher

| Kasus | Dilindungi oleh | Status |
|---|---|---|
| HOME tiga kartu bergambar, HomeLayoutGuard, artwork & animasi hero | REG-087, REG-088, REG-089, REG-094 | HOST |
| Desain utama tidak berubah, kartu Music & Log tidak kembali | REG-081, REG-094, REG-115 | HOST |
| Game Library, folder kustom, multi-instalasi | REG-116, REG-117, REG-119, REG-260 | HOST |
| Save Manager, Crash Recovery | REG-151 … REG-162 | HOST |
| Backup HUD | REG-049, REG-266 | HOST |
| Plugin Manager | REG-133, REG-269, REG-275 | HOST |
| Installer ZIP/RAR/7Z | REG-135 … REG-140 | HOST |
| Performance Monitor | REG-163 … REG-168 | HOST |
| About, kirim log, port.log per instalasi | REG-080, REG-093, REG-200 | HOST |
| UpdateChecker | REG-066, REG-199 | HOST |
| Migrasi konfigurasi pengguna | REG-070, REG-076, REG-086, REG-261, REG-266 | HOST |

### G. Keamanan data

Tidak ada migrasi v56 yang menghapus atau mereset save, misi DYOM, User Files, mod, shortcut, layout HUD, profil,
instalasi kustom atau pengaturan lama.

| Data | Dilindungi oleh | Status |
|---|---|---|
| Save game, User Files | REG-065, REG-152, REG-153, REG-154 | HOST |
| Misi DYOM | REG-014, REG-101 | HOST |
| Mod pengguna, profil | REG-030, REG-139, REG-147 | HOST |
| Shortcut keyboard | REG-048, REG-076 | HOST |
| Layout HUD (atomik, backup sebelum tulis) | REG-049, REG-266 | HOST |
| Instalasi kustom | REG-116, REG-119 | HOST |
| Pengaturan lama (radarrect v55, preset) | REG-086, REG-261 | HOST |

## Cross-feature v1.1.0 (56) (XF-49 … XF-64)

| Kasus | Status | Bukti |
|---|---|---|
| XF-49 Bentuk minimap × HUD Editor sub-context | HOST | REG-263, REG-267 (kotak radar sama di editor dan game; tombol konteks tidak menutup minimap) |
| XF-50 Tombol kontekstual native × tombol pad skrip | HOST | REG-209, REG-250 (pemilik per tombol, rilis satu pemilik tidak melepas yang lain) |
| XF-51 Edge-latch per skrip × menu Cheat Indonesia | HOST | REG-217, REG-241, REG-242 (satu langkah per tap) |
| XF-52 Cuaca cacmods × menu cuaca skrip | HOST | REG-270: cuaca yang dipilih di adapter dipasang lagi bila skrip menggantinya; pilih GAME (bawaan) agar menu cuaca skrip berlaku |
| XF-53 Adapter cacmods × Safe Mode | HOST | REG-269, REG-270, REG-276 (Status diblokir, `cacmods=0`, native tidak aktif) |
| XF-54 Smart Auto Controls × floating shortcut [+] | HOST | REG-113, REG-235 |
| XF-55 Memory bridge keyboard PC × user32 virtual × edge-latch | HOST | REG-217, REG-224, REG-227 |
| XF-56 Snapshot native × rebuild HUD × tombol kontekstual | HOST | REG-207, REG-213, REG-252 |
| XF-57 hud_layout schema 2 × backup v55 × instal ulang | HOST (sebagian) | REG-049, REG-266; instal ulang di HP PENDING DEVICE TEST |
| XF-58 Migrasi bentuk minimap × multi-instalasi | HOST | REG-116, REG-260, REG-261 |
| XF-59 Damage Informer × skrip/DYOM yang memberi damage | HOST (sebagian) | REG-272: hanya bila penyerang pemain (ped/kendaraan) dan bukan dirinya; runtime PENDING DEVICE TEST |
| XF-60 Kebijakan udara × tekanan memori × preset entry-level | HOST (sebagian) | REG-110, REG-247 |
| XF-61 input_trace × privasi mengetik DYOM | HOST | REG-011, REG-244 |
| XF-62 Lampu Sein 0AE2 × discovery Neon generik | HOST (sebagian) | REG-201 … REG-204, REG-237; Neon BLOCKED |
| XF-63 Sniper Toggle Scope × tombol zoom sniper | HOST | REG-053, REG-250 |
| XF-64 Ganti instalasi × pengaturan per instalasi (radar, cacmods, tempat tombol) | HOST | REG-260, REG-265, REG-276 |

Biaya fitur OFF di HP, FPS rata-rata, P95/P99, startup, heap, memori native, latensi input: **PENDING DEVICE TEST**
(tidak ada perangkat di sesi ini). Angka host ada di keluaran `test_v56_perf` (REG-277).
