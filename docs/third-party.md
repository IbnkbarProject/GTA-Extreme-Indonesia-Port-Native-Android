# Third-party code

Android build 63 uses [iced-x86 Java 1.21.0](https://github.com/icedland/iced/tree/v1.21.0) under the MIT license.
The APK includes the license at `assets/iced-LICENSE.txt`. JAR and license hashes are pinned in
`port/android/tools/fetch_iced.py`. The optional visual profile interpreter uses the instruction decoder.

Library code the exe links is built or taken from the library itself, not decompiled, and isn't counted
(`tools/libraries.py`, `config/libraries.csv`, `config/libraries/<library>.csv` for where each code section goes and
`<library>-data.csv` for each data section, which `tools/library-rows.py` and `tools/library-data.py` write). What a
library's sections read that isn't placed from its objects, the asm's label for it, is in `<library>-references.csv`.

## Vendored: committed under thirdparty/

The three open-source libraries are compiled from their upstream release's files, committed byte for byte under
`thirdparty/`, as gtasa-android does. Nothing of them is downloaded.

| Library | Folder | In the exe | Compiled with |
|---|---|---|---|
| zlib 1.1.3 | `thirdparty/zlib-1.1.3` | RenderWare's rtpng, 7cfe00-7eb5c0 | VC6 SP5 + Processor Pack, RenderWare's flags (`/O2 /Gy /GX /MT /G5 /Ob2`) |
| libpng 1.0.12 | `thirdparty/libpng-1.0.12` | RenderWare's rtpng, 7cfe00-7eb5c0 | VC6 SP5 + Processor Pack, RenderWare's flags and libpng's configuration |
| IJG libjpeg 6b | `thirdparty/jpeg-6b` | the game's, 5c26b0-5d0240 | cl 13 (the game's), as C++ |

- **Upstream only.** Each folder has the sources the exe has code of, the headers they include and the licence, and
  a `VENDOR.md` with the release's URL and sha256 and what was taken and left out. `.gitattributes` keeps git from
  converting their line endings.
- **Our changes are patches**, in `thirdparty/patches/<folder>/`: headers that go next to the library's files
  (libjpeg's `jconfig.h`, libpng's `pngrwreal.h`) and unified diffs (`*.patch`). libjpeg's are its configuration and
  the game's two changes; libpng's are RenderWare's float to int conversion. zlib has none.
- **Compiled from checked-in copies** (#4817): `thirdparty/prepared/<folder>/` is the folder's `.c` and `.h` files with
  the headers added and the diffs applied, written by `tools/libsource.py` (run as a script; `--check` compares). Both
  `tools/build.py` (libsource.py's compile into `build/obj/libraries/<library>/`) and every IDE's Matching
  configuration compile these files in place with `config/libraries.csv`'s flags, so no tool prepares anything at
  build time; zlib is compiled from `thirdparty/zlib-1.1.3` as it is. The diffs stay as the record of what changed:
  `tools/gen-ide.py` runs libsource.py too, and its `--check` gate fails when a copy isn't upstream's with the diffs
  applied. Don't edit the copies: change a patch and run `tools/gen-ide.py`.
- **Checking or updating a folder:** download the release from the URL in its `VENDOR.md` and run
  `tools/vendor-thirdparty.py <tarball>`. It tells the release by its sha256, reads the files out of it as data
  (nothing in it is run) and diffs them with the folder; `--update` writes them over it instead, keeping `VENDOR.md`.
- `config/libraries.csv` names the folder in a library's `path` (a path under `thirdparty/` is the repository's;
  every other is one of `deps/`), and no sha256: the vendor script is the check. How each is compiled (its files, cl
  and flags) is its project's, `ide/vs2025/<library>.vcxproj`'s Matching configuration (#4817). zlib's and libpng's
  flags are RenderWare's whole build setting, `/MT` included, as they're members of its rtpng
  library (#3752): `/MT` changes nothing but the default library their objects ask for, LIBCMT.
- **As libraries for LINK 7.0:** LIB.EXE 7.0 builds RenderWare's libraries from `link/lib/`'s response files (their source
  since #4817, `config/archives.csv` until then; `tools/archives.py` reads them), with libpng's and zlib's objects in rtpng.lib after rtpng.obj, d3dx9.lib's members in
  rpworld.lib and d3d9.lib's in rwcore.lib, as the RW 3.6 SDK's libraries have them; `tools/link7.py` links with
  them. ld's link takes the objects as before.

## The SecuROM pass's disassembler

Not linked into any exe of the game: capstone's C library, which the SecuROM pass (`tools/securom/securom.c`, #4822,
the user's option 2 of 2026-12-03) links to disassemble cl's code, so that the compact exe's post-build steps run no
Python. It's capstone 5.0.9, the release `tools/securom.py`'s Python capstone is, its x86 disassembler only, committed
byte for byte as the libraries above are, with its C89 changes for cl 13 in `thirdparty/patches/capstone-5.0.9/` and
the prepared copy in `thirdparty/prepared/capstone-5.0.9/` (its `.c` and `.h` files, folders kept; the `.inc` tables
are compiled from the vendored folder). cl 13 builds it from `deps/` into `capstone.lib` in every Matching build
(`tools/postlink.py`'s `build_securom`, `ide/matching.targets`, vs2005's and VS.NET 2002's projects). Its `VENDOR.md`
has the patches, what was taken and the check that it disassembles as Python's capstone does.

| Library | Folder | Upstream | Licence |
|---|---|---|---|
| capstone 5.0.9 | `thirdparty/capstone-5.0.9` | capstone's GitHub release `capstone-5.0.9.tar.xz` (28 May 2026): the x86 disassembler | BSD-3-Clause, LLVM's for its LLVM parts |

## Headers for the clang-built exe's renderers

Not linked into any matching build: the headers `tools/modern.py --link`'s OpenGL and Vulkan renderers compile
against (`tools/modernrender.py`, #4713), committed so that a Windows machine with only LLVM's installer has them.
Each folder's `VENDOR.md` gives the upstream commit, the files taken (only the ones the build includes) and their
sha256; the files are byte for byte upstream's, with their licence headers. `GTASA_RENDER_INCLUDE` overrides them.

| Headers | Folder | Upstream | Licence |
|---|---|---|---|
| GL ES 2, EGL, KHR | `thirdparty/khronos` | OpenGL-Registry `6af574a1`, EGL-Registry `aa39a347` | MIT (`gl2.h`, `gl2ext.h`, `khrplatform.h`), Apache-2.0 (`gl2platform.h`, `egl.h`, `eglplatform.h`) |
| Vulkan 1.4.357 | `thirdparty/vulkan-headers-1.4.357` | Vulkan-Headers `v1.4.357` (`e3b1eec0`) | Apache-2.0 OR MIT |

## Libraries for the IDE projects' Normal configuration

Not linked into any matching build: the libraries the IDE projects' Normal configuration (`ide/README.md`, #4835)
compiles as static-library projects of its solutions, for Win32 and x64, in place of the Ogg Vorbis 1.0.1 SDK's
32-bit `vorbisfile.lib` (the game's `vorbisFile.dll`). Each folder's `VENDOR.md` gives the release's URL, sha256 and
what was taken; the files are byte for byte upstream's, and `tools/vendor-thirdparty.py` checks them against the
release's tarball. The Linux port takes its system's libogg and libvorbis instead.

| Library | Folder | Upstream | Licence |
|---|---|---|---|
| libogg 1.3.6 | `thirdparty/libogg-1.3.6` | Xiph's `libogg-1.3.6.tar.gz` (16 June 2025) | BSD-3-Clause |
| libvorbis 1.3.7 | `thirdparty/libvorbis-1.3.7` | Xiph's `libvorbis-1.3.7.tar.gz` (4 July 2020): the decoder and `vorbisfile`, no encoder | BSD-3-Clause |

## Open source, prebuilt: kept in deps/

The IDE projects' Normal configuration in vs2025 (#4835, the user's choice of 2026-12-02) links two LGPL libraries
dynamically, from their publishers' Windows builds: `tools/fetch-deps.py` downloads them (each checked against its
sha256), `extract-deps.sh` keeps what the build needs in `build/` and `package-deps.py` packs that into the deps zip.
Their DLLs go next to `gta_sa.exe` with their licences. They're not committed: they're binaries, and large.

- **OpenAL Soft 1.25.2** (`deps/openal-soft`, `openal-soft-1.25.2-bin.zip` from openal-soft.org, 18,574,944 bytes,
  sha256 `67a0c4b8...`, the same file as the GitHub release's, whose sha256 GitHub lists; no signature is published):
  its `AL/` headers, Win32's and Win64's `OpenAL32.lib` and `soft_oal.dll` (kept as `OpenAL32.dll`), `COPYING`
  (LGPL-2.1-or-later) and `LICENSE-pffft`. The Linux port's DirectSound on OpenAL (`port/linux/audio/dsound_openal.cpp`)
  runs on it, with EAX's reverb on EFX, in place of DirectSound and Creative's `EAX.DLL`.
- **FFmpeg 8.1.4, LGPL shared build for 64-bit Windows** (`deps/ffmpeg-win64`, BtbN's FFmpeg-Builds
  `ffmpeg-n8.1.4-win64-lgpl-shared-8.1.zip` of the 2026-12-02 autobuild, 81,589,117 bytes, sha256 `0bb240b7...` as the
  GitHub release lists it): the `libavformat`, `libavcodec`, `libavutil` and `libswresample` headers, import
  libraries and DLLs, and the build's `LICENSE.txt` (LGPL-3.0-or-later: the build enables version 3). x64's user
  tracks decoder (`port/linux/audio/usertracks_ffmpeg.cpp`) in place of QuickTime. BtbN keeps an autobuild for a
  limited time, so the URL may go: the deps zip carries the files.

## Proprietary: kept in deps/

These are SDK binaries whose licences don't allow committing them. `tools/fetch-deps.sh` downloads them,
`extract-deps.sh` unpacks them and `package-deps.py` packs them into the CI zip. `libraries.py` checks a library
file `config/libraries.csv` names against its sha256 before taking its members.

- **Visual Studio .NET 2002's C runtime** (`deps/vc7`), the game's own, with the compiler itself, and the
  MSOBJ10.DLL that LINK's /DEBUG loads (from the image's COMMON7/IDE, as MSPDB70.DLL is).
- **The DirectX 9.0b SDK's `d3dx9.lib`** (`deps/dx90bsdk`): D3DX.
- **The QuickTime 6 SDK's `qtmlClient.lib`** (`deps/qt6sdk`): QuickTime for Windows' glue.
- **Microsoft's `Microsoft.DXSDK.D3DX` package 9.29.952.8** (`deps/dxsdk-d3dx`, nuget.org's
  `microsoft.dxsdk.d3dx.9.29.952.8.nupkg`, sha256 `ead0906a...`, signed by Microsoft Corporation and countersigned by
  nuget.org): the June 2010 DirectX SDK's D3DX9 for the IDE projects' Normal x64 only, which links its x64
  `d3dx9.lib` (`d3dx9_43.dll`'s import library) and copies `d3dx9_43.dll` next to the exe. DirectX 9.0b has no 64-bit
  `d3dx9.lib`. Its licence (`build/LICENSE.txt`) lets the DLL be distributed with an application, not the package
  itself, so it's fetched from nuget.org, not committed.
- **The DirectX 9.0b SDK's `dinput8.lib`** (`deps/dx90bsdk`): its `c_rgodfDIMouse2` and `c_rgodfDIJoy2` object
  formats (`dilib5.obj`, `dilib4.obj`), which the linker put in `.text` after `DirectInput8Create`'s thunk, and
  their `c_dfDIMouse2` and `c_dfDIJoystick2` data formats in `.rdata` (885660-885a6c).
- **The Windows Media Format 9 Series SDK** (`deps/wmfsdk9`, Microsoft's `WMFormatSDK.exe` from the Wayback Machine):
  not from `wmvcore.lib`, which has none of it, but from its headers, which AEUserRadioTrackManager.cpp and
  AEWMADecoder.cpp include (`#include "../../../deps/wmfsdk9/sdk/include/wmsdk.h"`). `wmsdkidl.h`'s 139 GUIDs
  (85f440-860178) are `EXTERN_GUID`'s `selectany` definitions (RpcNdr.h's, `<initguid.h>` isn't needed), each a COMDAT
  placed one by one, and between them are `drmexternals.h`'s 28 `g_wszWMDRM_*` strings, last defined first; its `static
  const WCHAR *` pointers to them are each file's own `.data` (AEUserRadioTrackManager.cpp's at 8cbab8,
  AEWMADecoder.cpp's at 8cc208). The `g_wszWM*` arrays of `wmsdkidl.h` are unreferenced `static const WCHAR[]` and
  dropped.
- **The Ogg Vorbis win32 SDK 1.0.1** (`deps/oggvorbis-win32sdk-1.0.1`, vorbis.com's `OggVorbis-win32sdk-1.0.1.zip` of
  Nov 2003 from the Wayback Machine): AEVorbisDecoder.h includes its `<vorbis/vorbisfile.h>` (with `codec.h` and
  `<ogg/ogg.h>`; `build.py` has its `include` folder on the path) for `ov_callbacks`, `OggVorbis_File`, `vorbis_info`
  and the seven `ov_*` functions the game calls, and both links take its `lib/vorbisfile.lib`, a VC6 import library
  whose hints are the exe's (`ov_clear` 2, `ov_info` 7, `ov_open_callbacks` 9, `ov_read` 20, `ov_time_seek` 28,
  `ov_time_tell` 32, `ov_time_total` 33). It replaced a hand-written `config/imports/vorbisfile.def` and declarations.
- **Creative's EAX 4.0 `eax.h`** (`deps/eax40/include`, revision 1.6.3 of 21 February 2003, as Jedi Academy's released
  source has it): `EAXDirectSoundCreate8`'s declaration and the SDK's 22 GUIDs, which equal the exe's 85eedc-85f03c
  byte for byte, last defined first.
- **Creative's EAX Unified `eax.lib`** (`deps/eax-unified/lib`, 2,432 bytes, as the EAX 2.0 SDK in Dark Basic Pro's
  released source has it; OpenXRay's copy has the same entries): EAX.DLL's import library, by ordinal only
  (`EAXDirectSoundCreate` 5, `EAXDirectSoundCreate8` 6, `GetCurrentVersion` 7); both links take it for the exe's one
  EAX import. It replaced a hand-written `config/imports/eax.def`; Creative's EAX 4.0 Unified SDK download is
  login-only and was never archived.
- **The DirectX 9.0b SDK's `dxguid.lib` and `strmiids.lib`, and the Platform SDK's `Uuid.Lib`** (`deps/dx90bsdk`,
  `deps/vc7`): the GUIDs in `.rdata`, one 16-byte section each, in their members' section order (`cguid_i.obj`'s
  `GUID_DEVINTERFACE_*` among them, which nothing in the game uses: the linker took the whole member). They're data
  alone, so these libraries have no code rows, only `-data.csv`.

## Not on disk: kept in asm/

- **Aladdin's HASP4 API** (401000-403d60, 77 functions, `Libraries/HASP`). Every code section of every `.lib` and
  `.obj` under `deps/` (445 files, about 145,000 sections of 5 bytes or more) was looked for in that range with its
  relocations masked (2026-11-16, lib11). None is there but one 11-byte run of VC10's `libcmt.lib` in the middle of
  `sub_4024C0`, which is chance. Without Aladdin's own object it stays asm/.

## What's left in asm/ of the libraries

Counted on 2026-11-21 (lib12), with `string.obj`'s `_Iosb`/`_Locbase` constants placed and the C runtime's commons
(c9c080-c9e000) placed by #3682. `asm/text` has 77 files, all HASP's; `asm/bss` has none of a library's. The data left:

| Library | File | Bytes | Why it stays |
|---|---|---|---|
| HASP4 | `asm/text`, 77 files (401000-403d60) | 11,616 | no object of it under `deps/` (above) |
| Import tables | ~~`asm/imports/00858000`~~ (the IAT) | 0x378 | gone (iatc, 2026-11-28): imports.py writes it, with the dump's values, the loader's addresses, from `config/import-tables.csv`'s `dumped` column |
| Import tables | ~~`asm/rdata/008a1fa4`~~ (delay-load hint/names) | 0x40 | gone (iatc, 2026-11-28): imports.py writes it, the two padding bytes after odd-length names, the linker's buffer, from `config/libraries/imports-padding.csv` |
| The linker (/DEBUG) | `asm/rdata/0088df44` | 0x6c | the CodeView record, zeroed: LINK 7.0's `.rdata$debug`, between the `.rdata` group (`strupr.obj`'s scope table last) and `.rdata$r`. The cracked exe's moved debug directory gives it 0x69 bytes (RSDS, GUID, age and an 80-character PDB path), and the padding to 4 makes 0x6c. link7.py links with /DEBUG and a `/PDBALTPATH` of 80 characters, leaves the asm/ object out, and postlink.py zeroes the record (dat2, dbg, #3736); ld's link still takes the asm/ file |
| C runtime | `asm/data/008a5a4c` | 0x34 | zeros between `crt0init.obj`'s `__xt_z` (the last `.CRT$X*` entry) and the game's first `.data` (streaming.cpp's, 8a5a80); no section has them |
| The linker | ~~`asm/rdata/00858378`~~, `00858380` | 0x24 | zeros after the IAT, before `string.obj`'s `_Iosb<int>` constants (85839c): 858378's 8 were the IAT's terminating zero and the `.rdata` group's alignment, imports.py's IAT and its row's fill since iatc (2026-11-28), and 858380's 0x1c the debug directory of a /DEBUG link, zeroed, which LINK 7.0 puts first in the `.rdata` group (dat2, #3736): link7.py leaves both out, and postlink.py zeroes LINK's directory (dbg) |
| EAX SDK | ~~`asm/rdata/0085eedc`~~ (85eedc-85f03c) | 0x160 | gone (adt, sdki, 2026-11-28): Creative's EAX 4.0 GUIDs, from the SDK's `eax.h` (`deps/eax40`, rev 1.6.3), which AEAudioChannel.cpp includes under `<initguid.h>`; its 22 equal the exe's byte for byte, last defined first |

Two runs of SDK GUIDs are the game's own, from its headers, as wmsdkidl.h's and d3dx9.h's are (#3339, #3504), and no
library of `deps/` has them as the original linked them:

- `asm/rdata/00859704` (859704-859814): d3d9.h's 17 IIDs, last defined first (`IID_IDirect3DQuery9` ...
  `IID_IDirect3D9`). Only d3dx9.lib's `init.obj` (and RenderWare's copy of it in rpworld.lib) has them, as COMDATs
  57-73 of 71 GUIDs, and the other 54 aren't in the exe, so it isn't what was linked: a game file defined them, with
  `<initguid.h>` before d3d9.h. Nothing reads them. They follow entryexits.cpp's `.rdata` and ddraw.h's GUIDs
  (859604-859704, placed from dxguid.lib, in the same reverse order) and come before gamelogic.cpp's
  `MAX_HORIZ_MOUSE_ACCEL` (859814): one of those two files, d3d9.h's then ddraw.h's included under INITGUID.
- `asm/rdata/00874738`: `IID_IAMFilterGraphCallback`, strmif.h's `EXTERN_GUID` (a `selectany` definition, no INITGUID
  needed), which no library has. It's right before osw.cpp's `MAX_HORIZ_MOUSE_ACCEL` (874748), after the run of
  strmiids.lib's and dxguid.lib's GUIDs that starts after osw.cpp's first string (872ed8): osw.cpp's, once it includes
  the DirectX 9.0b SDK's strmif.h. Nothing reads it.

## Fixes from SilentPatch

Some `GTA_FIXES` fixes come from SilentPatch for GTA San Andreas, by Adrian Zdanowicz (Silent), used with his permission
(the user, 2026-12-04) and under its MIT licence, kept in `thirdparty/silentpatch/LICENSE` (from
https://github.com/CookiePLMonster/SilentPatch, `LICENSE` on master). SilentPatch patches the released exe at run time;
here a fix is rewritten as plain source under `GTA_FIXES`, with no hooks or byte patches, so the matching builds are
unchanged and only the builds with the fixes on carry it.

- **Each fix is credited where it is:** a `// Fix from SilentPatch (MIT, by Silent): <what>` comment at the code, and
  "from SilentPatch" in its pull request and in its entry on the wiki's
  [Fixes](https://github.com/Almamu/gtasa-pc-matching/wiki/Fixes) page.
- **Only SilentPatch, only for fixes.** The matching code comes from the Android decompilation and our own reversing
  alone, and no other fix or patch project, mod or decompilation is a source.

## Android launcher: fetched at build time (v1.1.0 / 55, P06)

The mod installer's archive reader (`libgtaind_archive.so`, loaded only by the launcher) is built from upstream
release tarballs that `port/android/tools/fetch_libarchive.py` downloads once and checks against a pinned SHA-256
before anything is extracted (into the ignored `port/android/third_party/`). Nothing of them is committed except the
licence texts the APK ships (`port/android/app/src/main/assets/libarchive-license.txt`, `xz-license.txt`).

| Library | Release | SHA-256 of the tarball | Licence | Used |
|---|---|---|---|---|
| libarchive | 3.8.11 (`libarchive-3.8.11.tar.gz`) | `900fe9fc7237c2b04f090f3c3648de8fe597525771f5035016537ce2d667d12b` | BSD-2-Clause | read side only: ZIP, RAR, RAR5, 7z |
| XZ Utils (liblzma) | 5.8.5 (`xz-5.8.5.tar.gz`) | `7393bd41ebac79c9817547f27b599a55db5574978f5902453f5a9e6665fec789` | 0BSD | decoders only (LZMA1/2, delta, BCJ filters) |
| zlib | 1.3.2 (`zlib-1.3.2.tar.gz`) | `bb329a0a2cd0274d05519d61c667c062e06990d72e125ee2dfa8de64f0119d16` | zlib | host test suites only; the APK links the NDK's system `libz` |

- The sources compiled are listed once in `port/android/tools/libarchive_sources.txt`, read by the app's CMake and by
  `tests/tools/run_all.py` (`// BUILD-WITH-LIBARCHIVE` suites), so the host tests build the same files as the APK.
- Configuration: libarchive's own `contrib/android/config/android.h` (Windows host: `windows_host.h`) through
  `port/linux/platform/archive_config/gtaind_archive_config.h`, and `archive_config/config.h` for liblzma. No iconv,
  bzip2, zstd, lz4, OpenSSL or XML: archives that need them are reported as unsupported, never guessed.
- Only `JNI_OnLoad` is exported; the library has no symbol table (`--strip-all`, `--exclude-libs,ALL`).

## Android port: Lua, CLEO extension facts, plugins (v1.1.0 / 55)

| What | Where | Licence / status |
|---|---|---|
| Lua 5.1.5 | `port/android/third_party/lua` (git-ignored; `port/android/tools/fetch_lua.py` from lua.org) | MIT; the APK ships `assets/lua-license.txt` |
| Sanny Builder Library GTA SA database (sa.json 1.70, SHA-256 `8a408056619581baa5415a547435da8846fdc561e12b7230ab48fb7f87947168`) | **not in the repository**: kept outside it; `port/android/tools/gen_cleo_opcode_table.py` derives a factual table (opcode ID, extension, name, operand count/kinds, condition flag) into `port/linux/platform/cleo_opcode_table.inc` and `assets/cleo_opcode_table.tsv`, attributed in their headers | upstream repository carries no licence; only facts are kept, with attribution |
| CLEO+ / NewOpcodes commands | `cleo_plus.cpp`, `cleo_ext_*` | clean-room "CLEO+ compatible" implementation from the public command list and this engine; no CLEO+ (MIT, JuniorDjjr) or NewOpcodes code is copied. CLEO+'s README asks mobile porters to contact its author before a public release |
| GTA IND PoC plugin | `port/android/app/src/main/cpp/poc/gtaind_poc.c` | original code of this project |

## Android 1.1.0 (59)

- [PL_MPEG](https://github.com/phoboslab/pl_mpeg/tree/c871f2be022ece7ef4f64230b4fb8e1fb9eb6023), Dominic Szablewski, MIT. Single header in port/android/audio with trailing whitespace stripped. Original SHA-256 3a8cb30c83c2a1147719c30fe0c8b93da2987aa43140077c575b39aaa75fc2c9. No movies or game audio are packaged.
- [AMD FidelityFX FSR 1](https://github.com/GPUOpen-Effects/FidelityFX-FSR/blob/a21ffb8f6c13233ba336352bdff293894c706575/ffx-fsr/ffx_fsr1.h), 2021 Advanced Micro Devices, Inc., MIT. GLES fragment adaptation of the FP32 EASU and RCAS paths with explicit clamped texture loads. No dependency on a vendor runtime.
- APK notices in assets/render-media-licenses.txt.

## Android EOL (65) — Optional Offline AI Runtime

- [llama.cpp](https://github.com/ggml-org/llama.cpp/tree/b13540) (tag `b13540`, MIT license). Source tarball fetched by `port/android/tools/fetch_llama.py`, verified against pinned SHA-256 `40a9ff079b3ea4b0f96b3268032ae9ba768858cd0a073b6c1831e7e1f2a18dda` before extraction into git-ignored `port/android/third_party/llama.cpp`. Compiled exclusively for `arm64-v8a` CPU NEON (`-march=armv8-a`, no KleidiAI download, no OpenMP, no Vulkan) into the isolated library `libgtaind_asi_ai.so`. License bundled as `assets/llama-LICENSE.txt`.
- Optional downloadable GGUF models (NOT bundled in the APK or Git; downloaded only on explicit user action or imported offline):
  - `Qwen/Qwen2.5-Coder-1.5B-Instruct-GGUF` (Apache-2.0), rev `f86cb2c1fa58255f8052cc32aeede1b7482d4361`, `qwen2.5-coder-1.5b-instruct-q4_k_m.gguf` (`1,117,320,768` bytes, SHA-256 `cc324af070c2ecbfd324a30884d2f951a7ff756aba85cb811a6ec436933bb046`).
  - `Qwen/Qwen3-4B-GGUF` (Apache-2.0), rev `bc640142c66e1fdd12af0bd68f40445458f3869b`, `Qwen3-4B-Q4_K_M.gguf` (`2,497,280,256` bytes, SHA-256 `7485fe6f11af29433bc51cab58009521f205840f5b4ae3a32fa7f92e8534fdf5`).
