# MoonLoader di GTA Extreme Indonesia (Android) — EOL (End of Life) · build 68

Build 68 juga membaca skrip di `modloader/<pack>/*.lua` dan `modloader/<pack>/moonloader/*.lua`.
Aktifkan pack, setujui skrip tepercaya di launcher, lalu mulai ulang game. Pilihan profil, IgnoreFiles,
Safe Mode, izin per berkas dan pemeriksaan hash skrip tetap berlaku. Skrip utama dimuat dahulu.
Batas gabungan tetap 32 skrip. Dua salinan aktif di jalur berbeda dapat berjalan bersamaan.

Setiap skrip memakai direktori tempat skrip berada untuk konfigurasi dan resource.
`require` memeriksa `lib/` lokal lebih dulu lalu `moonloader/lib/` bersama. Modul pendamping berbagi izin
skrip pemanggil. Periksa isi pack sebelum menyetujuinya. Modul di dalam `lib/` tidak berjalan sendiri.
`getModuleHandle` dan `getModuleProcAddress` hanya memberi ID simbolis dari daftar kompatibilitas bawaan.
DLL Windows, LuaJIT FFI dan panggilan ke alamat bebas tetap tidak tersedia.

Build 63 menambahkan jam monoton `os.clock()`, waktu Unix `os.time()` tanpa argumen, pemeriksaan
berkas PNG/MP3, heading, jumlah amunisi, tugas serangan terbatas dan dukungan `wait` di dalam
`pcall` untuk fungsi Lua hingga 8 tingkat. Perintah sistem dan pustaka coroutine tetap tertutup.
Status awal skrip dapat berubah menjadi gagal saat `main()` berjalan. Periksa laporan runtime.
Pemeriksaan file audio tidak mencakup pemutaran MP3. Efek dan animasi mod PC mungkin berbeda.

Runtime Lua di game ini **bukan** MoonLoader PC. Ia adalah subset Lua 5.1 (bukan LuaJIT) yang dijalankan oleh
`port/linux/platform/moonloader.cpp`, dengan API yang dipetakan ke engine native. Tabel di bawah dibuat dari
`port/linux/platform/moon_api.def`, sumber yang sama dengan yang dipakai:

- runtime: setiap nama didaftarkan sesuai statusnya;
- launcher: `LuaScanner.java` membaca `assets/moon_api.tsv`, yang dibuat dari file yang sama;
- test host: `tests/lua` (fixture 01) membandingkan nama yang terdaftar dengan file ini.

Tidak ada fungsi yang mengembalikan hasil palsu. Nama yang berstatus UNSUPPORTED terdaftar sebagai fungsi yang
**menghentikan skrip** dengan alasannya (tercatat di `moonloader/moonloader.log`), atau sebagai modul yang `require`-nya
gagal dengan alasan.

## Cara kerja

- Skrip: `moonloader/*.lua`, berupa source (bukan bytecode), di bawah 256 KiB. Setiap skrip punya VM sendiri dengan
  batas memori 4 MiB.
- `main()` dan `lua_thread.create` berjalan sebagai thread kooperatif. `wait(ms)` memakai waktu game, dan `wait(0)`
  berarti frame berikutnya. Semua skrip bersama mendapat 2 ms Lua per frame (setelah itu tidak ada thread baru yang
  dimulai di frame itu). Skrip yang tidak pernah `wait` dihentikan dengan alasan "frame budget exceeded", sementara
  skrip lain tetap jalan. Sejak build 56 batas itu dihitung dari **waktu CPU skrip itu sendiri** dalam satu giliran:
  thread game yang sedang di-preempt sistem, atau skrip yang mendapat giliran di akhir frame, tidak dihentikan karena
  waktu yang tidak ia pakai.
- Error di thread mana pun menghentikan **seluruh** skrip itu. Thread, font, texture, dan tombolnya dilepas, lalu
  statusnya ditulis ke `.gtaind/runtime_status.json` (dibaca halaman MOONLOADER (LUA) di launcher).
- `require`:
  - modul source dari `lib/` lokal atau `moonloader/lib/` (`a.b` = `lib/a/b.lua` atau `lib/a/b/init.lua`);
  - di-cache, dan require siklik adalah error;
  - tanpa bytecode dan tanpa modul C;
  - FFI, SA-MP dan `lfs` ditolak dengan alasannya.
  - v62 membaca source UTF-8 dengan atau tanpa BOM. Awalan `lib.` mengarah ke modul yang sama.
    `require 'lib.moonloader'` menyediakan tabel tombol. Tersedia juga `vector3d` dasar,
    operasi bilangan bulat 32-bit lewat `bit` dan akses integer 8/16/32-bit lewat `memory`
    untuk alamat yang sudah dipetakan oleh port.
  - `wait(-1)` menidurkan thread tersebut. Thread lain dan callback gambar tetap diproses.
    `onD3DPresent` yang didefinisikan saat skrip dimuat berjalan pada giliran Lua, tanpa akses perangkat D3D.
- `inicfg`:
  - `moonloader/config/<nama>.ini`, disimpan atomik (tmp → file lama menjadi `.bak` → rename);
  - file rusak atau hilang dibaca dari `.bak`;
  - file `<nama>.ini` lama di samping skrip (v54) tetap terbaca.
- Render:
  - perintah gambar diantrekan per frame (256 per skrip, 512 total) dan digambar sekali di pass HUD, sesudah teks
    script game;
  - yang tidak digambar ulang pada frame berikutnya hilang;
  - font memakai empat gaya font game (8 per skrip);
  - texture hanya PNG dari `moonloader/` atau `moonloader/resource/`, dimuat di tick Lua (tidak pernah saat
    menggambar), dengan sisi terpanjang dipotong ke 1024 dan budget 8 MiB per skrip / 32 MiB total.
- Sentuh (khusus Android, `gtaind.*`):
  - tombol dan area dalam pecahan layar 0..1, maksimal 16 per skrip / 32 total;
  - jari yang menekan sebuah tombol menjadi miliknya sampai diangkat;
  - pause, hilang fokus, `ACTION_CANCEL`, DYOM mengetik, HUD tersembunyi, cutscene, menu, dan sniper scope melepas
    semua tombol yang ditahan (masing-masing satu kali) dan menyembunyikannya.
- `gtaind.ui` membuat jendela, label, tombol, checkbox, slider, dan menu dari antrean render dan satu area sentuh.
- ImGui: subset **EKSPERIMENTAL**, OFF kecuali sakelar "Lua ImGui" di launcher dinyalakan. Ia berjalan di atas
  `gtaind.ui`. Subset `mimgui` memakai sakelar yang sama dan menyediakan `OnFrame`, `OnInitialize`,
  `new.bool/int/float` dengan indeks 0 serta widget di atas. Fungsi yang belum tersedia menghasilkan error.

## Pemindai launcher (LuaScanner)

Pemindai membaca source tanpa menjalankannya, dengan tokenizer yang memahami komentar, string, dan long bracket. Ia
mencatat:

- `require` literal;
- penggunaan FFI, SA-MP, Win32/D3D, dan mimgui;
- nama API dari tabel ini;
- metadata `script_name` / `script_author` / `script_version`.

Status tertinggi yang bisa diberikan adalah **Potentially Compatible**. Analisis statis tidak pernah menjadi bukti
bahwa skrip berjalan. Status Loaded / Running / Error hanya berasal dari `runtime_status.json` sesi terakhir.

## Tabel API

<!-- BEGIN moon_api.def (gen_moon_ui.py --write) -->

164 names: 100 SUPPORTED, 41 PARTIAL, 23 UNSUPPORTED (of 164).

### script

| Name | Impl | Status | Note |
|---|---|---|---|
| `main` | CORE | SUPPORTED | the script's main function runs as a thread once the file has run |
| `wait` | CORE | SUPPORTED | milliseconds of game time; wait(0) = the next frame |
| `lua_thread.create` | CORE | SUPPORTED | up to 128 threads in all; 2 ms of Lua per frame for every script together |
| `print` | CORE | SUPPORTED | to moonloader/moonloader.log |
| `require` | CORE | SUPPORTED | source modules from script-local lib then moonloader/lib (a.b = lib/a/b.lua or lib/a/b/init.lua), cached, a cycle is an error; no bytecode, no C modules |
| `thisScript` | CORE | PARTIAL | name, author, version, description from the script_* calls; no reload/unload methods |
| `script_name` | CORE | SUPPORTED |  |
| `script_author` | CORE | SUPPORTED |  |
| `script_version` | CORE | SUPPORTED |  |
| `script_version_number` | CORE | SUPPORTED | thisScript().version_num |
| `script_authors` | CORE | SUPPORTED | author list and first author |
| `script_description` | CORE | SUPPORTED |  |
| `script_properties` | CORE | PARTIAL | accepted and kept; no property changes behaviour |
| `script_dependencies` | CORE | PARTIAL | accepted and kept; dependencies are not fetched |
| `inicfg` | CORE | SUPPORTED | require 'inicfg': load/save under moonloader/config/<name>.ini, saved atomically (tmp, .bak, rename), a damaged file falls back to its .bak |
| `getWorkingDirectory` | CORE | PARTIAL | the current script folder's path; io is not available to open files there |
| `isSampAvailable` | CORE | SUPPORTED | always false: there is no SA-MP on Android |
| `isSampLoaded` | CORE | SUPPORTED | always false: there is no SA-MP on Android |
| `isSampfuncsLoaded` | CORE | SUPPORTED | always false: there is no SAMPFUNCS on Android |
| `isCleoLoaded` | CORE | SUPPORTED | true: the native CLEO runtime is part of the game |
| `localClock` | CORE | SUPPORTED | seconds since the game started (monotonic) |
| `getGameTimer` | CORE | SUPPORTED | game time in milliseconds |
| `getDistanceBetweenCoords2d` | CORE | SUPPORTED |  |
| `getDistanceBetweenCoords3d` | CORE | SUPPORTED |  |
| `doesFileExist` | CORE | PARTIAL | PNG and MP3 resource files in the moonloader sandbox |

### memory

| Name | Impl | Status | Note |
|---|---|---|---|
| `memory.read` | CORE | PARTIAL | PC addresses only through the bridge's mapped globals (pc_compat_bridge); no raw native memory |
| `memory.write` | CORE | PARTIAL | PC addresses only through the bridge's mapped globals (pc_compat_bridge); no raw native memory |
| `readMemory` | CORE | PARTIAL | as memory.read |
| `writeMemory` | CORE | PARTIAL | as memory.write |
| `memory.getint8` | CORE | PARTIAL | signed 8-bit, mapped PC globals only |
| `memory.getuint8` | CORE | PARTIAL | unsigned 8-bit, mapped PC globals only |
| `memory.getint16` | CORE | PARTIAL | signed 16-bit, mapped PC globals only |
| `memory.getuint16` | CORE | PARTIAL | unsigned 16-bit, mapped PC globals only |
| `memory.getint32` | CORE | PARTIAL | signed 32-bit, mapped PC globals only |
| `memory.getuint32` | CORE | PARTIAL | unsigned 32-bit, mapped PC globals only |
| `memory.setint8` | CORE | PARTIAL | as memory.write with width 1 |
| `memory.setuint8` | CORE | PARTIAL | as memory.write with width 1 |
| `memory.setint16` | CORE | PARTIAL | as memory.write with width 2 |
| `memory.setuint16` | CORE | PARTIAL | as memory.write with width 2 |
| `memory.setint32` | CORE | PARTIAL | as memory.write with width 4 |
| `memory.setuint32` | CORE | PARTIAL | as memory.write with width 4 |
| `callFunction` | NONE | UNSUPPORTED | calls a PC function by address: no arbitrary native calls |
| `callMethod` | NONE | UNSUPPORTED | calls a PC method by address: no arbitrary native calls |
| `getModuleHandle` | CORE | PARTIAL | built-in CLEO, Mod Loader, MoonLoader and limited user32/kernel32 compatibility handles only |
| `getModuleProcAddress` | CORE | PARTIAL | symbolic IDs for allowlisted exports only, no native function pointers |

### player

| Name | Impl | Status | Note |
|---|---|---|---|
| `isPlayerPlaying` | ENGINE | SUPPORTED |  |
| `getPlayerMoney` | ENGINE | SUPPORTED | player 0 (PLAYER_HANDLE) |
| `givePlayerMoney` | ENGINE | SUPPORTED | player 0; negative takes money |
| `storeWantedLevel` | ENGINE | SUPPORTED | player 0 |
| `alterWantedLevel` | ENGINE | SUPPORTED | player 0, level 0..6 |
| `doesCharExist` | ENGINE | SUPPORTED | false for a stale or invalid handle (no error) |
| `isCharDead` | ENGINE | SUPPORTED |  |
| `isCharInAnyCar` | ENGINE | SUPPORTED |  |
| `isCharOnFoot` | ENGINE | SUPPORTED |  |
| `isCharInCar` | ENGINE | SUPPORTED |  |
| `storeCarCharIsInNoSave` | ENGINE | SUPPORTED | -1 when on foot |
| `getCharCoordinates` | ENGINE | SUPPORTED |  |
| `setCharCoordinates` | ENGINE | SUPPORTED |  |
| `getCharHeading` | ENGINE | SUPPORTED | degrees; the car's heading while in one, as the script command |
| `setCharHeading` | ENGINE | SUPPORTED | degrees; ignored in a car, as the script command |
| `getCharHealth` | ENGINE | SUPPORTED |  |
| `setCharHealth` | ENGINE | SUPPORTED |  |
| `getCharArmour` | ENGINE | SUPPORTED |  |
| `getCharModel` | ENGINE | SUPPORTED |  |
| `giveWeaponToChar` | ENGINE | SUPPORTED |  |
| `getAllChars` | ENGINE | SUPPORTED | snapshot of occupied ped handles |
| `getCurrentCharWeapon` | ENGINE | SUPPORTED | weapon type in the active slot |
| `getAmmoInCharWeapon` | ENGINE | SUPPORTED | total in the matching weapon slot, zero when absent |
| `taskKillCharOnFoot` | ENGINE | PARTIAL | on-foot primary task for up to 3 seconds |
| `taskShootAtCoord` | ENGINE | PARTIAL | on-foot firearms only, 1 to 3000 ms |
| `getCharSpeed` | ENGINE | SUPPORTED | movement speed in game units per second |

### vehicle

| Name | Impl | Status | Note |
|---|---|---|---|
| `doesVehicleExist` | ENGINE | SUPPORTED | false for a stale or invalid handle (no error) |
| `getCarCoordinates` | ENGINE | SUPPORTED |  |
| `setCarCoordinates` | ENGINE | SUPPORTED |  |
| `getCarHeading` | ENGINE | SUPPORTED | degrees |
| `setCarHeading` | ENGINE | SUPPORTED | degrees |
| `getCarHealth` | ENGINE | SUPPORTED |  |
| `setCarHealth` | ENGINE | SUPPORTED |  |
| `getCarModel` | ENGINE | SUPPORTED |  |
| `getCarSpeed` | ENGINE | SUPPORTED | as GET_CAR_SPEED |
| `requestModel` | ENGINE | SUPPORTED |  |
| `hasModelLoaded` | ENGINE | SUPPORTED |  |
| `loadAllModelsNow` | ENGINE | SUPPORTED |  |
| `markModelAsNoLongerNeeded` | ENGINE | SUPPORTED |  |
| `createCar` | ENGINE | SUPPORTED | the model must be loaded and the pool have room, else -1 |
| `markCarAsNoLongerNeeded` | ENGINE | SUPPORTED | as MARK_CAR_AS_NO_LONGER_NEEDED |
| `getAllVehicles` | ENGINE | SUPPORTED | snapshot of occupied vehicle handles |
| `getCarSpeedVector` | ENGINE | PARTIAL | world-space engine velocity, no local-space transform |

### world

| Name | Impl | Status | Note |
|---|---|---|---|
| `setTimeOfDay` | ENGINE | SUPPORTED |  |
| `getTimeOfDay` | ENGINE | SUPPORTED | hours, minutes |
| `forceWeatherNow` | ENGINE | SUPPORTED |  |
| `getCurrentWeather` | ENGINE | SUPPORTED | the weather now (old weather type) |
| `getActiveInterior` | ENGINE | SUPPORTED |  |
| `getGroundZFor3dCoord` | ENGINE | SUPPORTED |  |
| `addOneOffSound` | ENGINE | SUPPORTED |  |
| `printStringNow` | ENGINE | SUPPORTED |  |
| `printHelpString` | ENGINE | SUPPORTED |  |
| `getHeadingFromVector2d` | CORE | SUPPORTED | degrees from forward in [0,360) |
| `releaseWeather` | ENGINE | SUPPORTED | return to the weather cycle |

### input

| Name | Impl | Status | Note |
|---|---|---|---|
| `isKeyDown` | ENGINE | PARTIAL | the touch controls' and keyboard's virtual keys (no key while DYOM takes text); no physical PC keyboard state |
| `isKeyJustPressed` | ENGINE | PARTIAL | as isKeyDown |
| `wasKeyPressed` | ENGINE | PARTIAL | rising edge of the virtual key snapshot |
| `wasKeyReleased` | ENGINE | PARTIAL | falling edge except while DYOM takes text |
| `getCursorPos` | NONE | UNSUPPORTED | no mouse cursor on a touch screen: use gtaind.addArea / gtaind.getTouch |
| `showCursor` | NONE | UNSUPPORTED | no mouse cursor on a touch screen |
| `setVirtualKeyDown` | NONE | UNSUPPORTED | would press keys for other scripts and the controls: not exposed |

### render

| Name | Impl | Status | Note |
|---|---|---|---|
| `isPointOnScreen` | CORE | PARTIAL | projected center only; ignores radius |
| `getScreenResolution` | CORE | SUPPORTED | the game's render size in pixels |
| `convert3DCoordsToScreen` | ENGINE | SUPPORTED | x, y in pixels; nil behind the camera |
| `convertGameScreenCoordsToWindowScreenCoords` | CORE | SUPPORTED | 640 x 448 to pixels |
| `convertWindowScreenCoordsToGameScreenCoords` | CORE | SUPPORTED | pixels to 640 x 448 |
| `renderCreateFont` | RENDER | PARTIAL | the game's four font styles stand in for Windows faces (pricedown, gothic, menu, sans); 8 fonts per script |
| `renderReleaseFont` | RENDER | SUPPORTED |  |
| `renderFontDrawText` | RENDER | PARTIAL | one line, game font characters; colour tags are not parsed |
| `renderGetFontDrawTextLength` | RENDER | SUPPORTED | the game font's width in pixels |
| `renderGetFontDrawHeight` | RENDER | SUPPORTED |  |
| `renderDrawBox` | RENDER | SUPPORTED |  |
| `renderDrawBoxWithBorder` | RENDER | SUPPORTED |  |
| `renderDrawLine` | RENDER | SUPPORTED | width 1..64 |
| `renderLoadTextureFromFile` | RENDER | PARTIAL | PNG from moonloader/ or moonloader/resource/ only, loaded in the Lua tick (never while drawing), longest side 1024, 8 MiB per script |
| `renderReleaseTexture` | RENDER | SUPPORTED |  |
| `renderDrawTexture` | RENDER | SUPPORTED | with rotation in degrees and an ARGB tint |
| `renderGetTextureSize` | RENDER | SUPPORTED |  |
| `renderDrawPolygon` | NONE | UNSUPPORTED | not ported: draw with renderDrawBox / renderDrawLine |
| `renderBegin` | NONE | UNSUPPORTED | Direct3D 9 primitives do not exist on GLES |
| `renderEnd` | NONE | UNSUPPORTED | Direct3D 9 primitives do not exist on GLES |
| `renderVertex` | NONE | UNSUPPORTED | Direct3D 9 primitives do not exist on GLES |
| `renderColor` | NONE | UNSUPPORTED | Direct3D 9 primitives do not exist on GLES |
| `renderSetRenderState` | NONE | UNSUPPORTED | Direct3D 9 render states do not exist on GLES |
| `getD3DDevice` | NONE | UNSUPPORTED | there is no Direct3D device |

### touch

| Name | Impl | Status | Note |
|---|---|---|---|
| `gtaind.addButton` | TOUCH | SUPPORTED | a drawn button (x, y, w, h in 0..1 of the screen, label, toggle); 16 per script |
| `gtaind.addArea` | TOUCH | SUPPORTED | an invisible touch area, the widgets' backend |
| `gtaind.removeButton` | TOUCH | SUPPORTED |  |
| `gtaind.setButtonPosition` | TOUCH | SUPPORTED |  |
| `gtaind.setButtonSize` | TOUCH | SUPPORTED |  |
| `gtaind.setButtonOpacity` | TOUCH | SUPPORTED | 0.1..1 |
| `gtaind.setButtonVisible` | TOUCH | SUPPORTED | hiding releases it |
| `gtaind.setButtonLabel` | TOUCH | SUPPORTED |  |
| `gtaind.isButtonHeld` | TOUCH | SUPPORTED |  |
| `gtaind.wasButtonPressed` | TOUCH | SUPPORTED | each press seen once |
| `gtaind.wasButtonReleased` | TOUCH | SUPPORTED | each release seen once (a lost finger and a pause count) |
| `gtaind.getButtonToggle` | TOUCH | SUPPORTED |  |
| `gtaind.setButtonToggle` | TOUCH | SUPPORTED |  |
| `gtaind.getTouch` | TOUCH | SUPPORTED | the finger in the button or area, 0..1, while held |
| `gtaind.ui` | CORE | SUPPORTED | require 'gtaind.ui': window, label, button, checkbox, slider, menu over the render queue and one touch area |

### library

| Name | Impl | Status | Note |
|---|---|---|---|
| `vkeys` | CORE | SUPPORTED | require 'vkeys' and the VK_* globals: the PC virtual key codes, id_to_name / name_to_id |
| `imgui` | CORE | PARTIAL | EXPERIMENTAL, off unless the launcher's Lua ImGui switch is on: Begin/End, Text, Button, Checkbox, SliderInt/SliderFloat, tab bar, ColorEdit3 (presets) over gtaind.ui; not Dear ImGui |
| `mimgui` | CORE | PARTIAL | EXPERIMENTAL ImGui switch: OnFrame, OnInitialize, new.bool/int/float and touch widgets only, no FFI |
| `moonloader` | CORE | PARTIAL | built-in globals and virtual key constants, including lib.moonloader |
| `vector3d` | CORE | PARTIAL | constructor, xyz, get, arithmetic with scalars, dot, length and normalize |
| `bit` | CORE | PARTIAL | 32-bit integer band/bor/bxor/bnot, shifts, rotates, bswap, tobit, tohex. No LuaJIT cdata or fractions |
| `ffi` | NONE | UNSUPPORTED | this is Lua 5.1, not LuaJIT: no FFI |
| `samp.events` | NONE | UNSUPPORTED | no SA-MP on Android |
| `sampAddChatMessage` | NONE | UNSUPPORTED | no SA-MP on Android |
| `sampRegisterChatCommand` | NONE | UNSUPPORTED | no SA-MP on Android |
| `sampGetPlayerNickname` | NONE | UNSUPPORTED | no SA-MP on Android |
| `sampSendChat` | NONE | UNSUPPORTED | no SA-MP on Android |
| `io` | NONE | UNSUPPORTED | not opened (sandbox): use inicfg for settings |
| `os` | CORE | PARTIAL | clock and zero-argument time only; all other OS operations blocked |
| `lfs` | NONE | UNSUPPORTED | C modules are not loaded |
| `downloadUrlToFile` | NONE | UNSUPPORTED | no network access for scripts |
| `onWindowMessage` | NONE | UNSUPPORTED | Win32 window messages do not exist on Android |
| `onD3DPresent` | CORE | PARTIAL | top-level callback once per scheduled Lua tick, no Direct3D device |
| `onScriptTerminate` | NONE | UNSUPPORTED | events are not dispatched |

<!-- END moon_api.def -->
