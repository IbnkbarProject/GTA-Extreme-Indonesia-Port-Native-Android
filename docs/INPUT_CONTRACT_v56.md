# Kontrak Input v1.1.0 (56)

LMB memakai VK 1 dan RMB memakai VK 2. Keyboard memakai owner 1 dan shortcut memakai owner 4.
Untuk DirectInput, satu tap cepat tetap terbaca pada polling pertama walau jari sudah lepas.
Penekanan panjang mengikuti jari atau TAHAN. Bit tombol SDL fisik dan sentuh digabung dengan OR.
Durasi pulsa pembacaan CLEO terpisah dari tombol DirectInput. Dua shortcut yang sama-sama
menahan RMB melepasnya setelah jari terakhir terangkat. Data shortcut lama dibaca menurut tipe tersimpan.

Satu tempat untuk semua angka input yang dipakai lebih dari satu fitur. Sumber kebenaran mesin (C++98, diuji host):
`port/linux/platform/native_state.h` (snapshot, capability, kategori), `native_actions.h` (aksi kontekstual →
tombol/sumbu per Mode), `pad_owner.h` (pemilik tombol pad skrip); disimpan di `native_input.cpp`. Java membaca
angka yang sama lewat `InputContract.java`; `tests/java/.../InputContractTest` mem-parse ketiga header dan
memastikan setiap angka sama. Tabel VK lengkap (P01) ditambahkan ke tempat yang sama.

Semua angka di bawah diambil dari source (baris dicantumkan) — tidak ada alamat atau opcode karangan.

## 1. Pesan native → Java (`SDL_AndroidSendMessage`, `COMMAND_USER = 0x8000`)

| ID | Arah | Isi | Sumber |
|---|---|---|---|
| 0x8001 | game → UI | word state legacy (bit 0–17, tetap) | `osw_linux.cpp` loop frame |
| 0x8002 | game → UI | prompt misi gagal | `mission_tools.cpp:56` |
| 0x8003 | game → UI | relaunch setelah PENGATURAN MOD | `port_mods_menu.cpp:21` |
| 0x8004 | game → UI | buka PENGATURAN LAUNCHER | `port_mods_menu.cpp:23` |
| 0x8005 | game → UI | LAYAR LEBAR diubah dari menu game | `osw_linux.cpp:1975` |
| **0x8006** | game → UI | **baru v56**: capability/kategori/model berubah tanpa perubahan legacy (param 0; Java membaca snapshot) | `native_state.h`, `osw_linux.cpp` |

Aturan v56 (koreksi user #4): word legacy dan capability dibangun dari **satu evaluasi per frame** dan
dipublikasikan bersama (seqlock, satu `seq`). Saat 0x8001 atau 0x8006 tiba, Java membaca snapshot terbaru
(`nativeStateSnapshot`) dan menerapkan legacy + capability **sekaligus** dari snapshot yang sama; tidak pernah
menggabungkan legacy frame N dengan capability frame M. Snapshot dengan `seq` yang sudah diterapkan diabaikan.

## 2. Word state legacy (TIDAK BOLEH dipakai ulang)

| Bit | Nilai | Arti |
|---|---|---|
| 0 | 1 | di kendaraan |
| 1 | 2 | frontend |
| 2 | 4 | layar peta |
| 3 | 8 | percakapan menunggu ya/tidak |
| 4 | 16 | menu skrip / skrip memegang pemain |
| 5 | 32 | cutscene |
| 6 | 64 | loading / tidak bermain |
| 7 | 128 | layar pengaturan |
| 8 | 256 | senjata (granat..kamera) di tangan |
| 9 | 512 | pesawat/heli |
| 10 | 1024 | sepeda/BMX |
| 11 | 2048 | kendaraan dalam jangkauan |
| 12 | 4096 | telepon |
| 13 | 8192 | kamera editor DYOM |
| 14 | 16384 | DYOM mengetik |
| 15 | 32768 | minigame PS |
| 16 | 65536 | sniper di tangan |
| 17 | 131072 | scope sniper aktif |

## 3. Capability snapshot v56 (`caps`, uint32, bit independen)

| Bit | Nama | Sumber engine |
|---|---|---|
| 0 | JETPACK | task `CTaskSimpleJetPack` aktif |
| 1 | JETPACK_CAN_DROP | jetpack + syarat lepas source (`TaskJumpFall.cpp` ProcessControlInput) |
| 2 | PARACHUTE_EQUIPPED | slot senjata parasut dipegang |
| 3 | FREEFALL | anim FALL_SKYDIVE* atau PARA_OPEN (parachute.scm), on foot |
| 4 | PARACHUTE_OPEN_ALLOWED | anim FALL_SKYDIVE* + parasut dipegang (skrip menunggu 00E1 0,17 di parachute.scm +0x983) |
| 5 | PARACHUTE_CANOPY | anim PARA_FLOAT / PARA_DECEL / PARA_STEERL / PARA_STEERR |
| 6 | PARACHUTE_LANDING | anim PARA_LAND / PARA_LAND_WATER |
| 7 | SNIPER_ZOOM | kamera MODE_SNIPER/SNIPER_RUNABOUT |
| 8 | CAMERA_ZOOM | WEAPONTYPE_CAMERA + MODE_CAMERA |
| 9 | SWIMMING | task swim aktif |
| 10 | CAN_DIVE | swim state SWIM_IDLE / SWIM_BREAST (`TaskPlayer.cpp` dive syarat `< SWIM_CRAWL`) |
| 11 | MELEE | senjata melee/tangan kosong, on foot |
| 12 | LOCK_ON | pemain mengunci target |
| 13 | GANG_COMMAND | grup pemain punya anggota (`CountMembersExcludingLeader() > 0`) |
| 14 | DRIVER | pemain pengemudi |
| 15 | PASSENGER | pemain penumpang |
| 16 | VEHICLE_ARMED | Circle berbuat sesuatu: HUNTER (rudal), HYDRA (flare), RHINO/RCTIGER (meriam), FIRETRUK/SWATVAN (water cannon) |
| 17 | VEHICLE_SECONDARY | L1 (fire type 2): HUNTER/RUSTLER/SEASPAR/RCBARON (senapan), HYDRA (rudal) — `Vehicle.cpp` SelectPlaneWeapon |
| 18 | NOS | `HF_NOS_INSTALLED` + `m_nNitroBoosts > 0`, pengemudi mobil/quad |
| 19 | HYDRAULICS | `HF_HYDRAULICS_INSTALLED` dan model tanpa kontrol khusus sendiri |
| 20 | SPECIAL_VERTICAL | kendaraan membaca `GetCarGunUpDown` |
| 21 | TURRET_HORIZONTAL | kendaraan membaca `GetCarGunLeftRight` |
| 22 | LOOK_SIDEWAYS | look kiri/kanan berlaku (mobil, motor, sepeda, quad, perahu; AIR memakai yaw) |
| 23 | CONTROLS_DISABLED | `DisablePlayerControls` |
| 24 | ON_FOOT | on foot, PLAYERSTATE_PLAYING |

`category` (uint8): 0 none, 1 car, 2 motorbike, 3 bicycle/BMX, 4 heli, 5 plane, 6 boat, 7 train, 8 quad, 9 other.
`model` (int): model ID kendaraan (bukan pointer), -1 bila tidak ada.

## 4. Tombol pad (nomor skrip 00E1/00E2) dan jalurnya

`CPad::Update` (`src/Game/Core/Pad.cpp`, guarded) menulis OR semua pemilik (`PortScriptPadHeld`, `native_input.cpp`) + tombol aksi native ke `CPad::NewState` pad 0:

| 00E1 | Tombol | Field CPad |
|---|---|---|
| 4 | L1 | LeftShoulder1 |
| 5 | L2 | LeftShoulder2 |
| 6 | R1 | RightShoulder1 |
| 7 | R2 | RightShoulder2 |
| 8 | D-pad atas | DPadUp |
| 9 | D-pad bawah | DPadDown |
| 10 | D-pad kiri | DPadLeft |
| 11 | D-pad kanan | DPadRight |
| 14 | Square | ButtonSquare |
| 15 | Triangle | ButtonTriangle |
| 16 | Cross | ButtonCross |
| 17 | Circle | ButtonCircle |
| 18 | L3 | ShockButtonL |
| 19 | R3 | ShockButtonR |

v56: pemilik terpisah (`pad_owner.h`): 0 overlay, 1 keyboard (EngineKeyHold), 2 sniper toggle, 3 gamepad, 4 shortcut,
5 Lua. Yang ditahan = OR semuanya. `nativeScriptPad(-1)` (ACTION_DOWN overlay) hanya melepas pemilik 0; pause /
focus hilang melepas semua pemilik dan semua aksi native (`nativeScriptPadOwner(-1, -1)`, `nativeAction(-1)`).

## 5. Sumbu (SDL virtual controller, `window_sdl2.cpp:328`)

| Axis | Nama | CPad |
|---|---|---|
| 0 | LEFTX | LeftStickX |
| 1 | LEFTY | LeftStickY |
| 2 | RIGHTX | RightStickX |
| 3 | RIGHTY | RightStickY |
| 4 | TRIGGERLEFT | L2 (> 0.3 travel) |
| 5 | TRIGGERRIGHT | R2 |

Trigger: `-32768` lepas, `32767` tekan. v56: aksi native mengganti **satu sumbu saja** di `CPad::NewState`
(`native_actions.h` `Overlay.axisMask`), setelah analog virtual dibaca: rem parasut / wheelie / lean mengganti Y kiri,
X kiri tetap milik analog/tombol setir. Dua aksi berlawanan pada sumbu yang sama saling meniadakan (0).
Aksi tanpa capability frame itu tidak berbuat apa-apa; karena NewState dibangun ulang tiap frame, tidak ada yang
tertinggal tertahan.

## 6. Aksi engine → tombol (Pad.cpp, Mode 0 default; Mode bisa dimuat dari save, `savegame_overlay.cpp:190`)

| Aksi | Accessor | Mode 0/1 | Mode 2 | Mode 3 |
|---|---|---|---|---|
| jetpack naik | GetAccelerate (997) | Cross | Cross | −RightStickY |
| jetpack turun | GetBrake (821) | Square | Square | RightStickY |
| jetpack lepas | GetExitVehicle (840) | Triangle | L1 | Triangle |
| sniper zoom in | SniperZoomIn (1374) | L2 / Square (aksi v56: Square) | Triangle | L2 / Square (Square) |
| sniper zoom out | SniperZoomOut (1391) | R2 / Cross (aksi v56: Cross) | Square | R2 / Cross (Cross) |
| special atas/bawah | GetCarGunUpDown (542) | RightStickY | RightStickY | D-pad |
| turret kiri/kanan | GetCarGunLeftRight (559) | RightStickX | RightStickX | D-pad |
| lihat kiri/kanan | GetLookLeft/Right (659/672) | L2 / R2 (sendiri) | sama | sama |
| lihat belakang (kendaraan) | GetLookBehindForCar (693) | L2+R2 | sama | sama |
| lihat belakang (jalan kaki) | GetLookBehindForPed (703) | R3 | R3 | R3 |
| tembak kendaraan | GetCarGunFired (757) | Circle=1, L1=2 | sama | R1=1 |
| melee | GetMeleeAttack (956) | Circle; bAllAttacks: Cross/Square/Triangle | sama | sama |
| percakapan ya/tidak | GetConversationYes/No (1621) | D-pad kanan/kiri | sama | sama |
| gang ikut/diam | GetGroupControlForward/Back (1637) | D-pad atas/bawah | sama | sama |
| wheelie/lean | GetSteeringUpDown (523) | LeftStickY | LeftStickY | LeftStickY |
| hidrolik lompat | GetHydraulicJump (749) | R3 | R3 | R3 |
| parasut buka | skrip 00E1 0,17 (parachute.scm +0x983, player_parachute.scm +0x89F) | Circle | Circle | Circle |
| rem parasut | skrip 0494 LY > 100 (parachute.scm +0xEAF/+0xFE6) | +LeftStickY | sama | sama |
| dive (renang) | WeaponJustDown (`TaskPlayer.cpp:1640`) | Circle | Cross | R1 |
| kick (lock-on) | MeleeAttackJustDown(bTargeting) → Triangle = ATTACK_2 (`TaskPlayer.cpp:339-347`) | Triangle | sama | sama |
| alt fire | GetCarGunFired 2 / GetPlaneWeaponFiringStatus | L1 | L1 | (tidak ada) |
| nitro | NitrousControl (pemicu guarded, tanpa tombol) | — | — | — |

Aksi native v56 dikirim sebagai **aksi**, bukan tombol: `nativeAction(action, down)` → native memilih tombol
menurut `CPad::Mode` saat frame dibaca (`native_actions.h`). Dengan begitu tidak ada tombol yang di-hardcode di Java.

## 7. Konteks dan slot HUD

Konteks lama (angka dikunci, `HudLayoutManager.java:22-37`): FOOT 0, VEHICLE 1, BIKE 2, AIR 3, CUTSCENE 4,
DPAD 5, SETTINGS 6, DYOM_CAM 7, PS_MINIGAME 8.

Slot baru v56 (ID string stabil, tidak mengganti ID lama): `jetpack_drop`, `jetpack_up`, `jetpack_down`,
`parachute_open`, `parachute_brake`, `sniper_zoom_in`, `sniper_zoom_out`, `camera_zoom_in`, `camera_zoom_out`,
`special_up`, `special_down`, `turret_left`, `turret_right`, `look_left`, `look_right`, `alt_fire`, `nitro`,
`gang_follow`, `gang_stay`, `dive`, `kick`, `conv_yes`, `conv_no`, `wheelie_up`, `lean_down`, `foot_behind`
(ikon `behind.png` existing).

## 8. Virtual key Windows (0AB0)

Nilai VK = nilai Win32 (`VK_LBUTTON 0x01` … `VK_OEM_*`). Peta scancode → VK dan seluruh siklus hidup VK ada di `key_state.h` (P01): VK ditahan per sumber (nomor pemilik sama dengan `pad_owner.h`), tap `key_pulse.h` (5–8 frame / 110 ms), dan edge-latch per skrip CLEO yang dibatasi 600 ms dan 90 frame, dibersihkan saat pause/focus/reset, skrip berakhir, dan sumber melepas semua tombol (koreksi #3).

### 8a. Jalur PC lain ke VK yang sama (P02)

Semua jalur di bawah membaca state `key_state.h` yang sama; tidak ada state keyboard kedua.

| Jalur skrip PC | Build ini | Sumber |
|---|---|---|
| 0A8D baca `CPad::NewKeyState` 0xB73190 / `OldKeyState` 0xB72F20 / `TempKeyState` 0xB72CB0 (0x270 byte, 312 int16) | Field engine sendiri (keyboard fisik, 255) ATAU 255 bila VK virtual-nya turun. `Old` = VK seperti dilihat skrip frame lalu (`WasDown`). Field tanpa VK (`kNUMPAD_ENTER`, `k98_SHIFT`, kAscii huruf kecil) = engine saja. Ukuran 1/2/4, di luar 0x270 ditolak + log | `pc_keyboard_mirror.h`, `pc_compat_game.cpp` |
| 0A8C tulis ke tiga alamat itu | Hanya ke field engine, dalam 0x270 byte; tidak bisa melepas VK virtual | `pc_keyboard_mirror.h` |
| 0AA2 `"user32.dll"` → 0AA4 → 0AA7 pop 0 | `user32.dll` virtual: `GetAsyncKeyState` / `GetKeyState` (bit 15, SHORT diperluas tanda = 0xFFFF8000; bit 0 dan bit toggle = 0) dan `GetKeyboardState` (256 byte 0x80, TRUE; FALSE bila buffer bukan 256 byte memori skrip). Kunci dibaca dengan latch skrip pemanggil (seperti 0AB0). Fungsi lain → 0 + false (seperti GetProcAddress). Library lain / handle asing → skrip berhenti + log (seperti v55) | `win32_virtual.h`, `cleo.cpp`, `pc_compat_game.cpp`, `pc_compat_bridge.cpp` (__stdcall) |
| CLEO+ 0E3D IS_KEY_JUST_PRESSED | Turun sekarang dan tidak di frame lalu (satu frame per tekanan) | `cleo_ext_handlers.cpp`, `cleo_plus.cpp` |
| CLEO+ 0E10/0E11 roda, 0E23 sensitivitas mouse, 0E3E tombol just pressed (nomor 00E1 4–19), 0E67 aim (`GetTarget`), 0F13 ms tanpa input (`InputHowLongAgo`) | Fungsi/field engine; pad di luar 0–1 → false / 0 | idem |
| CLEO+ 0E68, 0E69, 0E8D, 0F14, 0F15 | UNSUPPORTED `not_implemented`: semantik tidak terverifikasi (dokumentasi publik tidak terbaca) | `cleo_ext_status.def` |

## 9. Prioritas per mode (siapa memegang input)

1. Frontend/peta/pengaturan (bit 2/4/128): hanya navigasi menu; semua aksi gameplay dilepas.
2. Cutscene (32): hanya SKIP. Loading (64): tidak ada.
3. DYOM mengetik (16384): keyboard = teks; VK CLEO dan jutsu tidak menerima ketikan.
4. Menu skrip (16) + percakapan (8) bersamaan: D-pad untuk menu skrip; tombol ya/tidak percakapan tetap
   tampil bila percakapan aktif (dua jalur berbeda: menu memakai D-pad atas/bawah/pilih, percakapan kanan/kiri).
5. Scope sniper / kamera: zoom in/out menggantikan sprint/lompat; R1 tetap milik SniperScopeToggle.
6. Jetpack / parasut / renang: set aksi khusus menggantikan tombol on-foot yang bentrok.
7. Kendaraan: look L/R di darat; AIR tetap pakai yaw_left/yaw_right (look tidak muncul di AIR).

## 10. Konflik yang dicegah

- Nitro vs tembak: `CAutomobile::NitrousControl` (`Automobile.cpp:7628`) memicu NOS dari `GetCarGunFired()`
  (Circle) — tombol yang sama dengan senjata kendaraan, bom, dan remote. Aksi `NITRO` v56 TIDAK menekan Circle:
  ia menjadi pemicu tambahan di dalam syarat NOS asli (`m_fTyreTemp == 1`, `m_nNitroBoosts > 0`, tidak look
  L/R/behind) lewat titik panggil guarded di NitrousControl. Habis/cooldown/infinite tetap aturan engine.
- Look kiri+kanan = look behind; melepas satu memulihkan yang lain (owner trigger terpisah).
- Rem parasut tidak menyentuh X kiri; wheelie/lean juga.
- Turret tidak ditimpa camera-release (owner RightStick prioritas turret).

## 8b. P04 — satu tap = satu pembacaan per 0AB0; diagnostik

- **Akar masalah Cuaca/Waktu (Cheat Indonesia, `modloader/Cheat Menu/cleo/Cheat Indonesia.cs`)** — dibaca dari
  bytecode, bukan ditebak:
  - Menu waktu CH245 (+0xC1DB) memiliki loop `wait 0` → RIGHT/LEFT (jam ±1) → UP/DOWN (menit ±1) → kembali ke
    +49645. Artinya setiap tombol diuji **sekali per frame**.
  - Menu cuaca CHT20 (+0x18BD) memiliki siklus 4 frame: RIGHT, LEFT, CROSS, TRIANGLE.
  - Tap v1.0.3 berlangsung 5–8 frame (`key_pulse.h`, ≥110 ms). Akibatnya satu tap memajukan jam 5–8 kali, dan
    cuaca 1 atau 2 kali (2 kali pada 3 dari 4 tap di 60 FPS).
  - Di PC dengan frame limiter, tap cepat hanya 2–3 frame.
- **Perbaikan (`key_state.h IsDownAt`, dipanggil 0AB0 skrip custom dengan situs = offset instruksi):**
  - Tombol yang turun **hanya** karena tap dibaca turun di situs 0AB0 itu pada frame pertama ia melihatnya saja.
  - Yang terhitung tap: pulse saja, atau tahanan sumber sentuh (overlay, panel keyboard, shortcut) yang ≤150 ms.
  - Jari yang ditahan lebih lama, keyboard fisik, gamepad, dan pulse frame ("hold 3 s") tetap ditahan dan berulang
    seperti di PC.
  - 0AB0 lain di skrip yang sama (mis. cek "masih ditekan?" setelah WAIT) tetap melihat tap sekali.
  - Latch P01 (tap yang terlewat diberikan sekali) tidak berubah.
  - Skrip game (main.scm/DYOM) dan MoonLoader tidak berubah.
  - Tabel 32 situs per skrip. Lebih dari itu, jawabannya sama dengan P03 (tidak pernah ghost).
- **Discovery CLEO (koreksi V56 #5):** port.log kini mencatat file yang dilewati dan alasannya:
  - Jenis: near_miss, archive, too_deep, disabled_pack, game_root, duplicate.
  - Ada ringkasan "skrip yang tidak ada di daftar mana pun tidak ditemukan di CLEO/, cleo/, modloader/".
  - Skrip yang berjalan lalu selesai sendiri tercatat `ended` di runtime_status ("Selesai/berhenti sendiri").
  - Neon: hanya perbaikan generik (keputusan user). Tidak ada klaim Neon diperbaiki, dan tidak ada shortcut NEONON
    otomatis.
- **`input_trace` (opt-in, OFF):** Plugin Manager → "Diagnostik input (port.log)" → `launcher.conf input_trace=1` →
  baris `[input]`:
  - Isinya: tombol virtual dan sumbernya, lama ditekan, tap, perubahan jawaban 0AB0 skrip beserta alasannya, jam
    yang diatur, dan cuaca.
  - Tombol teks tidak disebut, dan keyboard fisik tidak dicatat.
  - Dibatasi 20 baris/detik dan 2000 per sesi.

## 11. P07 — tombol kontekstual GTA Mobile (`NativeControls.java`)

- **Aksi, bukan tombol pad:** `TouchControlsView` mengirim `nativeAction(ACT_*, down)` selama tombol ditahan.
  `native_actions.h Resolve` menentukan tombol/sumbu per mode pad tiap frame. Bila kapabilitasnya hilang, aksi
  tidak melakukan apa-apa.
- **Kapan tampil:** aturan Java `allowed()` sama dengan `native_actions.h Allowed` (dicek dari header oleh
  `NativeControlsTest`). Sumbernya snapshot yang sama dengan word legacy (koreksi V56 #4). Hanya muncul pada gaya
  GTA Mobile, konteks FOOT/VEHICLE/BIKE/AIR. Classic PS Pad sudah punya semua tombol pad.
- **Slot ID stabil:** `jetpack_drop`, `jetpack_up`, `jetpack_down`, `parachute_open`, `parachute_brake`,
  `sniper_zoom_in/out`, `camera_zoom_in/out`, `special_up/down`, `turret_left/right`, `look_left/right`, `alt_fire`,
  `nitro`, `gang_follow/stay`, `dive`, `kick`, `conv_yes/no`, `wheelie_up`, `lean_down`, `foot_behind`
  (ikon `behind.png`).
- **Penempatan otomatis:** separuh kanan layar, karena seluruh separuh kiri adalah area stick. Tombol tidak menimpa
  tombol konteks, zona HUD game (radar, pita senjata/darah, FPS), notch, maupun sesamanya. Pasangan
  (naik/turun, kiri/kanan, in/out, ya/tidak) diletakkan berdampingan. Bila tidak ada ruang, tombol tidak ditampilkan
  (tidak pernah ditumpuk). Posisi kustom per slot di HUD Editor masuk P08.
- **Lepas:** tap singkat ditahan 140 ms (`MIN_PRESS_MS`) agar terbaca satu frame, dan tekan ulang tidak dilepas oleh
  rilis tertunda. Rebuild melepas binding yang berubah. `releaseAll` (cancel, pause, focus loss) memanggil
  `nativeAction(-1)`.

## 12. P08 — sub-context editor dan tempat tersimpan tombol kontekstual

- Context lama 0..8 tidak berubah. Sub-context (`NativeControls.SUB_CONTEXTS`, ID stabil) hanya dipakai editor:
  `COMBAT, JETPACK, PARACHUTE, SNIPER, PHOTO, SWIM, CONVERSATION` di atas FOOT; `CAR, SPECIAL, TANK` di atas VEHICLE;
  `MOTOR, CYCLE` di atas BIKE; `HELI, PLANE` di atas AIR.
- Tombol yang ditampilkan sub-context = `NativeControls.shown()` pada snapshot momen itu (aturan yang sama dengan
  permainan). Gabungan semua sub-context mencakup ke-26 aksi.
- Tempat tersimpan: prefs `layout.native.v1.<context>` = `slot,fx,fy,factor;...`. Nilai ini ikut di-backup ke
  `hud_layout.ini`, dan RESET pad layout ikut menghapusnya.
  - `NativeControls.place(..., overrides)` memakai tempat tersimpan hanya jika masih valid (`fits`): separuh kanan,
    di dalam layar dan inset, bebas tombol lain, zona HUD dan sesama tempat tersimpan.
  - Jika tidak valid, tombol ditempatkan otomatis. Tombol pad tidak pernah dipindah.
  - Nilai rusak (NaN, di luar 0..1, ukuran di luar 0,75–1,5) dianggap tidak ada.
- `hud_layout.ini` schema 2:
  - baris `schema=2`;
  - migrasi v1 → v2 sekali (`HudBackupStore.migrate`, dipanggil oleh `sync`), dengan salinan `hud_layout.v1.bak`
    (atomik, tidak menimpa salinan yang ada);
  - nilai sama persis; baris tak dikenal dipertahankan di file tetapi tidak pernah masuk prefs;
  - schema lebih baru tidak disentuh.
