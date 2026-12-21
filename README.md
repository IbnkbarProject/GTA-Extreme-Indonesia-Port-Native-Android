<p align="center">
  <img src="port/android/app/src/main/res/mipmap-xxxhdpi/ic_launcher.png" width="120" alt="GTA Extreme Indonesia Android icon">
</p>

<h1 align="center">GTA Extreme Indonesia — Native Android Port</h1>

<p align="center">
  <b>Native Android port of GTA San Andreas PC v1.0 US tailored for GTA Extreme Indonesia v7.1 &amp; full PC DYOM.</b><br>
  Universal <code>arm64-v8a</code> &amp; <code>armeabi-v7a</code> engine with native CLEO 4, ModLoader, Lua/MoonLoader, and mobile touch controls.
</p>

<p align="center">
  <a href="https://github.com/IbnkbarProject/GTA-Extreme-Indonesia-Port-Native-Android/releases"><img alt="Release" src="https://img.shields.io/badge/Release-EOL_(Build_77)-F3D27A?style=flat"></a>
  <a href="https://github.com/IbnkbarProject/GTA-Extreme-Indonesia-Port-Native-Android/releases"><img alt="Android 7.0+" src="https://img.shields.io/badge/Android-7.0%2B_(API_24)-3DDC84?logo=android&logoColor=white"></a>
  <a href="https://github.com/IbnkbarProject/GTA-Extreme-Indonesia-Port-Native-Android/releases"><img alt="ABI" src="https://img.shields.io/badge/ABI-arm64--v8a_%7C_armeabi--v7a-0A66C2"></a>
  <a href="LICENSE"><img alt="License: GPL-3.0" src="https://img.shields.io/badge/License-GPL--3.0-blue.svg"></a>
</p>

<p align="center">
  <img src="docs/images/launcher-main.jpg" width="860" alt="GTA Extreme Indonesia Native Android Launcher">
</p>

> **No game files included.** This repository contains only the open-source engine port, Android launcher, and mod runtimes. You must provide your own legal copy of *Grand Theft Auto: San Andreas* PC v1.0 US / *GTA Extreme Indonesia v7.1* data files.

---

## Features

**Native PC Engine on Android**
- **Universal APK (`arm64-v8a` &amp; `armeabi-v7a`)** built natively in C++/JNI with SDL2, OpenGL ES 2.0 (RWMBR), and OpenAL Soft.
- **GPU-resident rendering &amp; streaming fixes**: buildings stay on GPU VBOs across dawn/dusk lighting updates, shared VBO/IBO buffers per multi-split model, opaque building batching, expanded streaming &amp; render queue limits, and full Hor+ Widescreen with display-cutout safe insets.
- **Built-in Limit Adjuster &amp; High-FPS Physics Guard**: expanded `IMG`/streaming/entity/collision pools and frame-rate physics protection for 60–120 FPS mobile displays.

**PC Modding Stack on Android**
- **Native CLEO 4 runtime (including encrypted PC scripts)**: runs plain and self-decrypting (`XOR 0xFF` &amp; `FYP CLEO Cryptor`) PC scripts and custom sub-script extensions with a PC v1.0 memory/function bridge (`ProcessLineOfSight`, `GetBonePosition`, `Find3rdPersonCamTargetVector`), automatic hotkey/combo detection into the in-game CLEO menu, and live QWERTY cheat-word + `TAB`/`TAHAN` combo latch input.
- **Native ModLoader &amp; EffectLoader**: loads `modloader/` packs (including nested `modloader/<pack>/modloader/` archives), `modloader.ini` priorities, custom `.img`, `.ide`, `.ipl`, `gta.dat` merges, `.txd`, `.dff`, `.col`, `.fxt`, `.wav` SFX, and native `.fxs`/`.png` particle effects (`EffectLoader`, expanded 16 MB FX pool).
- **Lua 5.1 / MoonLoader support** and native Android equivalents of core GTA Extreme Indonesia `.asi` features (IMFX, RadarRect, DriverView, Limit Adjuster).

**Full PC DYOM Support (Play &amp; Create)**
- **Play PC DYOM missions** (`MPACK5` + custom mission files in `user/` and audio in `SD/`) with proper cutscene Skip (`⏭`) detection.
- **Create DYOM missions on touch screens**:
  - Automatic **`KETIK DYOM`** typing guard so QWERTY letters &amp; Backspace never trigger CLEO/Jutsu scripts while naming missions or objectives.
  - Dedicated **`DYOM_CAM`** placement layout (`NAIK`, `TURUN`, `PILIH`, `BATAL` + floating left stick movement + right-side drag camera rotation) for camera placement, separate from mission cutscenes.

**Mobile Controls &amp; Live Launcher Settings**
- **GTA Mobile-style touch overlay**: free-floating left analog stick (auto-fades when idle), context-aware controls (On-Foot, Vehicle, Bicycle with dedicated pedal icon, Aircraft, Cutscene, D-Pad, DYOM Camera, and automatic **PlayStation Controller layout** for rhythm/button minigames like Lowrider Challenge &amp; Dance), **Skin Selector Menu (`L1+L2+R2`)**, **Auto Aim**, 180° landscape cutout-safe HUD, and an interactive **HUD Editor**.
- **Draggable In-Game Panels**: CLEO menu, PC Cheat panel, and transparent **Ringkas / QWERTY** keyboard that can be dragged anywhere on screen.
- **Live In-Game Launcher Settings**: switch Shadows, Traffic density, Widescreen (`Layar Lebar`), Auto Aim, HUD Style (`PC` / `Android`), and FPS counter live without restarting the game.
- **Graphics Presets, Clean PC Support &amp; Update Checker**: `KENTANG`, `SEIMBANG`, and `TINGGI` presets, fixed `DXT1A` 16-bit texture decoding, case-insensitive clean/original GTA SA PC folder detection, and a lightweight offline-safe GitHub Release update checker.

---

## Installation

1. Download **`gtaind-EOL-v77-release.apk`** from [Releases](https://github.com/IbnkbarProject/GTA-Extreme-Indonesia-Port-Native-Android/releases/latest) and install it on Android 7.0+ (32-bit or 64-bit ARM).
2. Grant storage permission when prompted by the launcher.
3. Extract your PC GTA Extreme Indonesia v7.1 (or clean PC GTA SA v1.0 US) data into:
   ```text
   /storage/emulated/0/gtaind/
   ├── CLEO/
   ├── modloader/
   ├── plugins/
   ├── imfx/
   ├── models/
   ├── data/
   ├── audio/
   ├── text/
   └── user/          # Save games, DYOM missions (DYOM1.dat..), & SD/ audio
   ```
4. Open **GTA Extreme Indonesia**, choose your graphics preset (`KENTANG` / `SEIMBANG` / `TINGGI`), and tap **PLAY**.

### Installing DYOM Missions
- Copy mission `.dat` files (for example `DYOM1.dat` .. `DYOM9.dat`) into `/storage/emulated/0/gtaind/user/`.
- If a mission pack includes custom voice/SFX folders (`SD/...`), copy the `SD/` folder into `/storage/emulated/0/gtaind/user/SD/`.
- In-game, choose **New Game → Design Your Own Mission**, then press `Y` (via the Keyboard dock) to open the DYOM menu.

---

## Building from Source

### Prerequisites
- **Android SDK** (`compileSdk 34`, `build-tools 34.0.0`), **Android NDK `26.1.10909125`**, **CMake `3.22.1`**
- **JDK 17** and **Gradle 8.7** (included via `gradlew`)
- Native third-party headers/libraries fetched via the scripts in `port/android/tools/` (`fetch-sdl2.sh`, `fetch-openal.sh`, `fetch-rw36.sh`, `fetch-eax.sh`).

### Build Commands
On Windows, map the repository to a short drive letter (`subst G:`) to avoid NDK/CMake long-path limits:

```powershell
subst G: "C:\path\to\GTA-Extreme-Indonesia-Port-Native-Android"
cd G:\port\android
.\gradlew.bat assembleDebug --no-daemon
.\gradlew.bat --stop
subst G: /d
```

For signed release builds, supply `keystore.properties` outside the repository via `-Pgtaind.keystoreProps=/path/to/keystore.properties` (or `GTAIND_KEYSTORE_PROPS`). Optional launcher vault items are generated locally with `port/android/tools/gen_vault.py`; this public repository ships a zeroed placeholder `vault_blob.inc` with no private keys or tokens.

For details on the upstream byte-matching PC decompilation build, see [docs/UPSTREAM_GTASA_PC_MATCHING.md](docs/UPSTREAM_GTASA_PC_MATCHING.md).

---

## Credits & License

- **IbnkbarProject** — GTA Extreme Indonesia Android Port, Launcher, Touch UI, DYOM/CLEO/ModLoader integration & optimizations.
- **Naufal Irfan** — Creator of *GTA Extreme Indonesia v7.1*.
- **Upstream Base**: Built on [Yexclsv25/gtasa-pc-matching](https://github.com/Yexclsv25/gtasa-pc-matching) and [Almamu/gtasa-pc-matching](https://github.com/Almamu/gtasa-pc-matching).

Licensed under the **GNU General Public License v3.0** — see [LICENSE](LICENSE) for full terms.
