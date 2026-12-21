#include "pool_controls.h"
// win/osw.cpp for Linux: the game's platform layer (skeleton/platform.h's ps* functions, osw.h's and win.h's), its
// entry point and its main loop, on the port's window layer (platform.h: SDL2, or headless).
//
// It follows osw.cpp's logic where that is the game's: WinMain's state machine (start-up splashes, the two movies,
// the front end, the game), psSelectDevice's choice of a video mode, MainWndProc's handling of focus, keys and the
// mouse, gtaTranslateShiftKey, InitUserDirectories' folders and CGamma. What is Windows' only has no counterpart: the
// single-instance event, sticky keys, the multi-monitor dialog, the CPU, OS, DirectX and memory checks, the code
// checksum and the DVD drive search. The movies are osw.cpp's own code (CreateVideoPlayer and the rest, the movie
// states, their pause on focus) on movie/dshow_ffmpeg.cpp's DirectShow (FFmpeg). DirectInput's mouse and pads are
// osw.cpp's own code, on platform/dinput_port.cpp's DirectInput (the window layer's mouse and pads).
#include "platform.h"
#include "asi_loader.h"
#include "cleo.h"
#include "cleo_audio.h"
#include "coop.h"
#include "limits.h"
#include "mem_policy.h"
#include "menu_touch.h"
#include "sha256.h"           // v1.1.0 (56) P11B: timecyc.dat told apart
#include "graphics_parity.h"  // v1.1.0 (56) P11B: [graphics-parity], the launcher's KECERAHAN
#include "display_tuning.h"
#include "modloader.h"
#include "mpack_port.h"
#include "port_log.h"

#include <windows.h>
#include <d3d9.h>
#include <prerelease/dinput.h>
#include <prerelease/dshow.h>

#include <rwcore.h>
#include <rwplcore.h>

#if defined(__ANDROID__)
#include <SDL_system.h>
#endif

#include <execinfo.h>
#include <math.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>  // v1.1.0 (56) P11B: strcasecmp
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#if defined(__ANDROID__)
#include <dlfcn.h>
#include <ucontext.h>
#include <unwind.h>
#endif

#include "Animation/CutsceneMgr.h"
#include "Core/Camera.h"
#include "Vehicles/Vehicle.h"
#include "ModelInfo/VehicleModelInfo.h"
#include "Peds/Ped.h"
#include "Peds/PlayerPed.h"
#include "Peds/PedIntelligence.h"  // Phase 7G: the phone task (the overlay's bit 4096)
#include "Task/TaskTypes.h"
#include "Weapons/WeaponInfo.h"
#include "win/GameState.h"
#include "win/osw.h"
#include "win/win.h"
#include "skeleton/skeleton.h"
#include "skeleton/platform.h"
#include "Core/controllerconfig.h"
#include "Core/Pad.h"
#include "Core/Main.h"
#include "Core/player.h"
#include "Core/World.h"  // v1.0.4 (v54): CWorld::Players' state (Toggle Scope Sniper's bit)
#include "FrontEnd/Frontend.h"
#include "FrontEnd/Radar.h"
#include "Core/dma.h"
#include "FrontEnd/loadingscreen.h"
#include "RwStuff/MemoryMgr.h"
#include "RwStuff/setup.h"
#include "SaveLoad/pcsave.h"
#include "Text/text.h"
#include "Core/FileMgr.h"
#include "Core/Game.h"
#include "Core/Timer.h"
#include "Core/Pools.h"
#include "Core/PtrList.h"
#include "Buildings/Building.h"
#include "Peds/copped.h"
#include "Objects/CutsceneObject.h"
#include "Vehicles/Heli.h"
#include "play_policy.h"
#include "render_lifecycle.h"
#include "plugin_runtime.h"  // v1.1.0 (55) P08: the session's stage and crash marker
#include "session_stage.h"
#include "perf_monitor.h"
#include "adapter_services.h"  // v1.1.0 (56) P10: PortAdapterFrame (native ASI adapters)
#include "plugin_api.h"  // v1.1.0 (55) P11: the native plugin API's frame (callbacks, HUD lines)  // v1.1.0 (55) P09: the Performance Monitor
#include "cleo_audio.h"
#include "cleo_path.h"
#include "Control/cheat.h"
#include "Control/conversations.h"
#include "Control/script.h"
#include "Control/replay.h"
#include "Audio/AudioEngine.h"
#include "Audio/PC/GameAudioEvents.h"
#include "Renderer/PostEffects.h"
#include "Renderer/Streaming.h"
#include "Buildings/IplStore.h"
#include "Core/Renderer.h"
#include "FrontEnd/Menus.h"  // PortModsMenuTexts
#include "FrontEnd/menusystem.h"
#include "FrontEnd/hud.h"  // v1.0.0: CHud::m_HelpMessage (the DYOM editor), gtaind_mods.h
#include "Renderer/Draw.h"  // v1.0.0: LAYAR LEBAR live
#include "Peds/population.h"  // v1.0.0 (v43): Lalu Lintas live
#include "Control/carctrl.h"

// ---- osw.cpp's globals that other units read (osw.h, win.h) ----

extern "C" {
char **arrayOfVideomode;
D3DGAMMARAMP gammaTable;
D3DGAMMARAMP savedGamma;
}
RwBool dontCreateVideoPlayer;
IUnknown *videoFilter;
IVideoWindow *videoWindow;
IMediaEventEx *mediaEvent;
IMediaControl *mediaControl;
IUnknown *graphBuilder;
bool8 bGammaSaved;
int32 PC_Scratch[4096];
uint32 gGameState;
psGlobalType PsGlobal;
RwUInt32 dwTotalVideoMemory = 256u << 20;  // what GetVideoModeStringArray_ weighs a mode against
RwBool bWindowActive;
// The co-op chat dialog is a window of its own: Android takes the focus from
// the game's window while the player types, and a focus loss would freeze the
// game. While locked, a focus loss is ignored, and so is the gain that follows
// it when the dialog closes (there was no loss to recover from).
static RwBool windowFocusLocked;
static RwBool windowFocusIgnored;
extern "C" void PortWindowLockFocus(int locked)
{
    windowFocusLocked = locked ? TRUE : FALSE;
}
RwBool bRWInitialised;
RwBool videoModeNotSelected = TRUE;
RwBool ForegroundApp = TRUE;
static RwBool windowMinimised;
static RwInt32 GcurSelVM = -1;
static RwInt32 nVideoModeListSubSystem = -1;
RwMemoryFunctions memFuncs = {CMemoryMgr::Malloc, CMemoryMgr::Free, CMemoryMgr::Realloc, CMemoryMgr::Calloc};
CGamma gamma;
CJoySticks AllValidWinJoys;
float padY1;
float padX1;
float padY2;
float padX2;

#define PSDINPUT ((LPDIRECTINPUT8A)PSGLOBAL(m_field18))
#define PSMOUSE ((LPDIRECTINPUTDEVICE8A)PSGLOBAL(m_field1c))

CGamma::CGamma() {}
CGamma::~CGamma() {}

// osw.cpp's, on the renderer's D3D9 device (stubs/render_null.cpp): the GL ES 2 renderer's takes a gamma ramp, which
// its swap applies (docs/linux-port.md#gamma); the null renderer has no device, as an adapter with no gamma caps
void CGamma::init()
{
    m_field0 = 1;
    m_field4 = 0.5f;
    m_field8 = -1000.0f;
    m_fieldc = 1000.0f;

    // PC D3D9: GetDeviceCaps' D3DCAPS2_FULLSCREENGAMMA and D3DCAPS2_CANCALIBRATEGAMMA, and RwD3D9GetCaps' DeclTypes
    // without D3DDTCAPS_DEC3N: RWMBR has no packed normals to drop
    int count = RwD3D9GetCurrentD3DDevice() != NULL ? 1 : 0;

    if (!count)
    {
        m_field0 = count;
    }
}

void CGamma::setGamma(float fGamma, bool bApply)
{
    fGamma *= 0.7f;

    if (m_field0)
    {
        m_fieldc = fGamma;

        if (fGamma != m_field8)
        {
            m_field8 = fGamma;
        }
        else if (!bApply)
        {
            return;
        }

        IDirect3DDevice9 *device = (IDirect3DDevice9 *)RwD3D9GetCurrentD3DDevice();

        if (device)
        {
            float exponent = 1.0f - fGamma + 0.2f;

            if (!bGammaSaved)
            {
                bGammaSaved = true;
                ((IDirect3DDevice9 *)RwD3D9GetCurrentD3DDevice())->GetGammaRamp(0, &savedGamma);
            }

            for (int i = 0; i < 256; i++)
            {
                WORD value = (WORD)(pow((i + 1) * (1.0f / 256.0f), exponent) * 65535.0);

                gammaTable.blue[i] = value;
                gammaTable.green[i] = value;
                gammaTable.red[i] = value;
            }

            device->SetGammaRamp(0, D3DSGR_CALIBRATE, &gammaTable);
            // v1.1.0 (56) P11B: a [graphics-parity] line when the brightness changes (not when it's set again)
            static int lastNoted = -1;
            static int notes;
            int brightness = FrontEndMenuManager.m_field3c;
            if (brightness != lastNoted && notes < 64) {
                lastNoted = brightness;
                notes++;
                fprintf(stderr, "[graphics-parity] brightness %d: gamma ramp exponent %.3f, entry 128 -> %u of 255%s\n",
                        brightness, exponent, (unsigned)((gammaTable.red[128] * 255u + 32767u) / 65535u),
                        brightness == graphics_parity::kBrightnessDefault ? " (PC's default)" : "");
            }
        }
    }
}

void CJoySticks::ClearJoyInfo(int JoyNumber)
{
    JoyStickNum[JoyNumber].wDeviceID = 0;
    JoyStickNum[JoyNumber].bJoyAttachedToPort = false;
    JoyStickNum[JoyNumber].bZAxisPresent = false;
    JoyStickNum[JoyNumber].bZRotPresent = false;
}

CJoySticks::CJoySticks()
{
    for (int JoyNumber = 0; JoyNumber < 2; JoyNumber++)
        ClearJoyInfo(JoyNumber);
}

// ---- the user's folders: "GTA San Andreas User Files" is the port's user folder (paths.cpp) ----

char *InitUserDirectories()
{
    static char gUserFilesDir[256];
    static char gGalleryDir[256];
    static char gUserTracksDir[256];
    snprintf(gUserFilesDir, sizeof(gUserFilesDir), "%s", PortGameUserDirectory());
    snprintf(gGalleryDir, sizeof(gGalleryDir), "%s/Gallery", gUserFilesDir);
    snprintf(gUserTracksDir, sizeof(gUserTracksDir), "%s/User Tracks", gUserFilesDir);
    mkdir(gUserFilesDir, 0755);
    char child[272];
    snprintf(child, sizeof(child), "%s/DSL", gUserFilesDir);
    mkdir(child, 0755);
    snprintf(child, sizeof(child), "%s/SD", gUserFilesDir);
    mkdir(child, 0755);
    mkdir(gGalleryDir, 0755);
    mkdir(gUserTracksDir, 0755);
    return gUserFilesDir;
}

const char *PortMissionPackPath(int pack, const char *file)
{
    static char path[512];
    snprintf(path, sizeof(path), "%s/MPACK/MPACK%d/%s", PortGameUserDirectory(), pack, file);
    return path;
}

void PortMissionPackLog(const char *format, ...)
{
    char message[768], folder[256];
    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    if (!getcwd(folder, sizeof(folder)))
        snprintf(folder, sizeof(folder), "?");
    PortLogf("[mpack] ", "%s (cwd %s)", message, folder);
}

// osw.cpp's registry helpers, on settings.ini's [GTA:San Andreas] (the frame limit's FrameLimit under GTA_FIXES, #4932)
LONG ReadRegistryValue(const char *name, void *data, DWORD *type, DWORD size)
{
    if (!PortSettingsGetString("GTA:San Andreas", name, (char *)data, size))
        return -1;
    if (type)
        *type = 1;  // REG_SZ
    return 0;
}

LONG WriteRegistryString(const char *name, const char *value)
{
    PortSettingsSetString("GTA:San Andreas", name, value);
    return 0;
}

LONG WriteRegistryDword(const char *name, DWORD value)
{
    PortSettingsSetInt("GTA:San Andreas", name, (int)value);
    return 0;
}

// ---- skeleton/platform.h ----

void psWindowSetText(const RwChar *text) { PortWindowSetTitle(text); }
void psErrorMessage(const RwChar *message) { PortWindowMessageBox(true, RsGlobal.appName, message); }
void psWarningMessage(const RwChar *message) { PortWindowMessageBox(false, RsGlobal.appName, message); }

RwBool psCameraBeginUpdate(RwCamera *pCamera)
{
    if (!RwCameraBeginUpdate(Scene.camera)) {
        RsEventHandler(rsACTIVATE, (void *)FALSE);
        return FALSE;
    }
    return TRUE;
}

#if defined(GTA_FIXES)
int32 GetFrameLimit();  // Frontend_PC.cpp's: the menu's frame limit, 0 uncapped (#4932)

// osw.cpp's WaitForFrameLimit (#4932, GTA_FIXES), on CLOCK_MONOTONIC: each frame starts 1000 / limit ms after the one
// before, sleeping to the last millisecond or two and spinning through those; a frame late by more than a frame
// starts the count again; uncapped, no wait; a replay's playback or a beat keeps PC's 30 at most
static void WaitForFrameLimit()
{
    static unsigned long long next;
    int32 limit = GetFrameLimit();

    if ((limit == 0 || limit > RsGlobal.maxFPS) &&
        (CReplay::Mode == REPLAY_MODE_PLAYBACK ||
         (gGameState == GS_PLAYING_GAME && AudioEngine.IsBeatInfoPresent())))
        limit = RsGlobal.maxFPS;
    if (limit <= 0) {
        next = 0;
        return;
    }
    unsigned long long period = 1000000000ull / limit;
    unsigned long long now = PortNanoseconds();
    if (next == 0 || (long long)(now - next) > (long long)period)
        next = now;
    for (;;) {
        now = PortNanoseconds();
        long long left = (long long)(next - now);
        if (left <= 0)
            break;
        if (left >= 2000000)
            usleep((useconds_t)((left - 1000000) / 1000));
    }
    next += period;
}
#endif

void psCameraShowRaster(RwCamera *camera)
{
    // the port's: the window system's events read at a frame's present if none were for 100 ms. PC's title fades and
    // loading screens (CLoadingScreen's, GS_START_UP's ten seconds and more at vsync) draw with no message loop, and
    // a Wayland compositor calls a window that doesn't answer its pings for a few seconds not responding (#4742);
    // what was read waits in SDL's queue for MessageLoop, as Windows' messages wait for PeekMessage
    PortWindowKeepAlive("a frame's present");
    PortHangBeat();
#if defined(GTA_FIXES)
    // the limit is kept by WaitForFrameLimit (#4932): vsync only for the loading screens, as with PC's limiter off
    if (CLoadingScreen::IsActive())
#else
    if (FrontEndMenuManager.m_PrefsFrameLimiter || CLoadingScreen::IsActive())
#endif
        RwCameraShowRaster(camera, PSGLOBAL(m_field0), rwRASTERFLIPWAITVSYNC);
    else
        RwCameraShowRaster(camera, PSGLOBAL(m_field0), 0);
}

RwUInt32 psTimer() { return GetTickCount(); }

// PC's (osw.cpp) reads the D3D9 front buffer into a 32-bit image. Here it's the camera raster's, through RenderWare
// (the driver's camera lock reads the back buffer, as D3D9's X8R8G8B8, #4579); the null renderer has none (NULL, as
// before: the gallery's JPegCompressScreen and RwGrabScreen need an image)
RwImage *psGrabScreen(RwCamera *camera)
{
    RwRaster *raster = camera ? RwCameraGetRaster(camera) : NULL;
    RwImage *image;

    if (raster == NULL || RwRasterGetWidth(raster) <= 0 || RwRasterGetHeight(raster) <= 0)
        return NULL;
    image = RwImageCreate(RwRasterGetWidth(raster), RwRasterGetHeight(raster), 32);
    if (image == NULL)
        return NULL;
    RwImageAllocatePixels(image);
    if (!RwImageSetFromRaster(image, raster)) {
        RwImageDestroy(image);
        return NULL;
    }
    return image;
}

void psMouseSetVisibility(RwBool visible) { PortWindowShowCursor(visible != FALSE); }

void psMouseSetPos(RwV2d *pos)
{
    PortWindowWarpMouse((int)pos->x, (int)pos->y);
    PSGLOBAL(lastMousePos).x = (RwReal)(LONG)pos->x;
    PSGLOBAL(lastMousePos).y = (RwReal)(LONG)pos->y;
}

RwChar *psPathnameCreate(const RwChar *srcBuffer)
{
    // the game's paths keep Windows' separator: the file calls resolve it (win32.cpp)
    RwChar *dstBuffer = (RwChar *)CMemoryMgr::Malloc(rwstrlen(srcBuffer) + 1, 0);
    if (dstBuffer) {
        RwChar *charToConvert;
        rwstrcpy(dstBuffer, srcBuffer);
        while ((charToConvert = rwstrchr(dstBuffer, '/')))
            *charToConvert = '\\';
    }
    return dstBuffer;
}

void psPathnameDestroy(RwChar *buffer)
{
    if (buffer)
        RwFree(buffer);
}

RwChar psPathGetSeparator() { return '\\'; }
RwMemoryFunctions *psGetMemoryFunctions() { return &memFuncs; }
RwBool psInstallFileSystem() { return TRUE; }
RwBool psNativeTextureSupport() { return RwD3D9DeviceSupportsDXTTexture(); }
void psTerminate() {}
RwBool psAlwaysOnTop(RwBool) { return TRUE; }

// InitialiseLanguage: the locale's language where Windows' gives the user's and the keyboard layout's
static void InitialiseLanguage()
{
    const char *names[] = {getenv("LC_ALL"), getenv("LC_MESSAGES"), getenv("LANG")};
    const char *locale = "";
    for (unsigned i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        if (names[i] && *names[i]) {
            locale = names[i];
            break;
        }
    }
    LANGUAGE keyboard = LANGUAGE_ENGLISH;
    if (!strncmp(locale, "fr", 2))
        keyboard = LANGUAGE_FRENCH;
    else if (!strncmp(locale, "de", 2))
        keyboard = LANGUAGE_GERMAN;
    else if (!strncmp(locale, "it", 2))
        keyboard = LANGUAGE_ITALIAN;
    else if (!strncmp(locale, "es", 2))
        keyboard = LANGUAGE_SPANISH;
    // Windows' LANG_ codes, which the movies' choice reads (LANG_FRENCH 0x0c, LANG_GERMAN 0x07, else LANG_ENGLISH 9)
    FrontEndMenuManager.OS_Language = keyboard == LANGUAGE_FRENCH ? 0x0c : keyboard == LANGUAGE_GERMAN ? 0x07 : 0x09;
    FrontEndMenuManager.m_PrefsKeyboardLanguage = keyboard;
    FrontEndMenuManager.m_PrefsLanguage = keyboard == LANGUAGE_SPANISH ? LANGUAGE_SPANISH : LANGUAGE_ENGLISH;
    TheText.Unload(false);
    TheText.Load(false);
}

RwBool psInitialize()
{
    PsGlobal.lastMousePos.y = 0.0f;
    PsGlobal.lastMousePos.x = 0.0f;
    PsGlobal.fullScreen = FALSE;
    PsGlobal.m_field18 = NULL;
    PsGlobal.m_field1c = NULL;
    PsGlobal.m_field20 = NULL;
    PsGlobal.m_field24 = NULL;
    RsGlobal.ps = &PsGlobal;

    CFileMgr::Initialise();
    C_PcSave::SetSaveDirectory(InitUserDirectories());
    InitialiseLanguage();

    gGameState = GS_START_UP;
    PortSessionStage(session_stage::NATIVE_INIT);  // v1.1.0 (55) P08: the crash marker is ready from here

    FrontEndMenuManager.LoadSettings();
    TheText.Unload(false);
    return TRUE;
}

// ---- video modes ----

RwInt32 j__RwEngineGetNumVideoModes() { return RwEngineGetNumVideoModes(); }

static RwBool FreeVideoModeList()
{
    RwInt32 numModes = RwEngineGetNumVideoModes();
    if (arrayOfVideomode) {
        for (RwInt32 i = 0; i < numModes; i++)
            RwFree(arrayOfVideomode[i]);
        RwFree(arrayOfVideomode);
        arrayOfVideomode = NULL;
    }
    return TRUE;
}

extern "C" char **GetVideoModeStringArray_()
{
    RwVideoMode vm;
    if (arrayOfVideomode) {
        if (nVideoModeListSubSystem == RwEngineGetCurrentSubSystem())
            return arrayOfVideomode;
        FreeVideoModeList();
    }
    nVideoModeListSubSystem = RwEngineGetCurrentSubSystem();
    RwInt32 numModes = RwEngineGetNumVideoModes();
    arrayOfVideomode = (char **)CMemoryMgr::Calloc(numModes, sizeof(char *), 0);
    for (RwInt32 i = 0; i < numModes; i++) {
        RwEngineGetVideoModeInfo(&vm, i);
        // PC lists 4:3, 5:4 and 16:10 modes only; the port lists every full-screen mode of 640x480 and up
#if defined(__ANDROID__)
        // Phase 7G: and the launcher's scaled mode (window_sdl2.cpp offers it down to 320 lines, KENTANG's 960x432)
        const RwInt32 minWidth = 320, minHeight = 320;
#else
        const RwInt32 minWidth = 640, minHeight = 480;
#endif
        if ((vm.flags & rwVIDEOMODEEXCLUSIVE) && vm.width >= minWidth && vm.height >= minHeight) {
            char *text = (char *)CMemoryMgr::Calloc(100, 1, 0);
            arrayOfVideomode[i] = text;
            rwsprintf(text, "%lu X %lu X %lu", (unsigned long)vm.width, (unsigned long)vm.height,
                      (unsigned long)vm.depth);
        } else
            arrayOfVideomode[i] = NULL;
    }
    return arrayOfVideomode;
}

// PC's RwD3D9ChangeVideoMode resizes the window with SetWindowPos, whose WM_SIZE (sent at once) resizes the camera
// (rsCAMERASIZE) to the mode's size before SetupBackBufferVertex sizes the post effects' front buffer from it. SDL's
// resize comes at the next message loop, and never while full screen, so the camera's resize is done here, as the
// WM_SIZE would; a windowed resize event of the same size then changes nothing. Without it the front buffer kept the
// old mode's size under a larger camera (#4637)
extern "C" void CSettings__SetCurrentVideoMode(RwInt32 Mode)
{
    RwD3D9ChangeVideoMode(Mode);
    RwVideoMode vm;
    if (bRWInitialised && RwEngineGetVideoModeInfo(&vm, RwEngineGetCurrentVideoMode())) {
        RwRect rect = {0, 0, vm.width, vm.height};
        RsEventHandler(rsCAMERASIZE, &rect);
    }
#if defined(GTA_FIXES)
    // Fix from SilentPatch (MIT, by Silent): the heat haze is set up again for the new resolution. PC sets up the post
    // effects before the screen's new size is in RsGlobal, and HeatHazeFXInit, which sizes the haze's scan and render
    // squares by the HUD scale, does nothing while the haze's type is the one it last set up, so after a change of
    // resolution the haze kept the old one's sizes. Here the size comes first and the type is forgotten
    RsGlobal.screenWidth = RwRasterGetWidth(RwCameraGetRaster(Scene.camera));
    RsGlobal.screenHeight = RwRasterGetHeight(RwCameraGetRaster(Scene.camera));
    CPostEffects::m_HeatHazeFXTypeLast = -1;
    CPostEffects::SetupBackBufferVertex();
#else
    CPostEffects::SetupBackBufferVertex();
    RsGlobal.screenWidth = RwRasterGetWidth(RwCameraGetRaster(Scene.camera));
    RsGlobal.screenHeight = RwRasterGetHeight(RwCameraGetRaster(Scene.camera));
#endif
}

RwUInt8 isCurrentModeFullscreen()
{
    RwVideoMode vm;
    RwEngineGetVideoModeInfo(&vm, GcurSelVM);
    return (vm.flags & rwVIDEOMODEEXCLUSIVE) != 0;
}

// osw.cpp's single-monitor path: the front end's resolution if it's a mode, else the first 800x600x32 one
// ---- the start-up selection window (#4686) ----
//
// PC's psSelectDevice shows its device selection dialog (resource 104) only when there's more than one adapter; the
// non-matching builds show it on every start, with the renderer as a third choice. Here it comes before the game's
// window opens, as the window is made for the renderer (GL or Vulkan): PortSelectDevice, from main. The choices are
// saved where osw.cpp keeps its registry values (settings.ini's [GTA:San Andreas]: Renderer, Display), and the mode
// is the menu's resolution (gta_sa.set's, FrontEndMenuManager.m_PrefsResolution), so the next start offers them again.

// stubs/render_null.cpp: the render queue's backends linked in (rq/RQBackend.h, #4685)
bool PortRenderBackendLinked(const char *name);
bool PortRenderBackendSelect(const char *name);

namespace {

// the renderers the Linux port offers (no D3D9: user, 2026-12-01), by the render queue backend's name
const struct
{
    const char *backend;
    const char *label;
} rendererOptions[] = {
#if defined(__APPLE__)
    // macOS: Metal's (#4680); it has no GL ES, and Vulkan only through MoltenVK
    {"metal", "Metal"},
#else
    {"gles2", "OpenGL"},
    {"vulkan", "Vulkan"},
#endif
};

const char SETTINGS_SECTION[] = "GTA:San Andreas";

// the dialog's mode, or -1 when it didn't run: psSelectDevice takes it
RwInt32 dialogMode = -1;
// psSelectDevice changed the menu's resolution to the dialog's: gta_sa.set is saved once WinMain has read the controls
// back from it, since SaveSettings writes the controls too and before that they're still the defaults
bool dialogModeToSave;

// a display's modes, labelled as Resolutions (osw.cpp) labels PC's, with the menu's resolution selected (else 800x600)
void ListDialogModes(PortSelectionDialog *dialog)
{
    PortVideoMode modes[PortSelectionDialog::MAX_ITEMS];
    dialog->numModes = PortWindowGetVideoModes(modes, PortSelectionDialog::MAX_ITEMS);
    dialog->mode = 0;
    for (int i = 0; i < dialog->numModes; i++) {
        float aspect = (float)modes[i].height / modes[i].width;
        const char *kind = aspect == 0.75f || aspect == 0.8f                                 ? " (FULLSCREEN)"
                           : aspect == 0.6f || aspect == 0.625f || aspect == 0.5625f ? " (WIDESCREEN)"
                                                                                       : "";
        snprintf(dialog->modes[i].label, sizeof(dialog->modes[i].label), "%d x %d x %d%s", modes[i].width,
                 modes[i].height, modes[i].depth, kind);
        dialog->modes[i].enabled = true;
        if (modes[i].width == 800 && modes[i].height == 600 && dialog->mode == 0)
            dialog->mode = i;
    }
    if (FrontEndMenuManager.m_PrefsResolutionDisp > 0 && FrontEndMenuManager.m_PrefsResolutionDisp < dialog->numModes)
        dialog->mode = FrontEndMenuManager.m_PrefsResolutionDisp;
}

}  // namespace

// From main, before the game's window: the display, the mode and the renderer, from the window or (headless, one
// renderer as on macOS, or $GTASA_PORT_SELECT=skip) the saved ones. $GTASA_RENDERER names a renderer to select first
// ("gles2", "vulkan"). False for EXIT
bool PortSelectDevice()
{
    static PortSelectionDialog dialog;
    memset(&dialog, 0, sizeof(dialog));
    dialog.listModes = ListDialogModes;

    int display = 0;
    PortSettingsGetInt(SETTINGS_SECTION, "Display", &display);
    dialog.numDisplays = PortWindowGetNumDisplays();
    if (dialog.numDisplays > PortSelectionDialog::MAX_ITEMS)
        dialog.numDisplays = PortSelectionDialog::MAX_ITEMS;
    for (int i = 0; i < dialog.numDisplays; i++) {
        PortWindowGetDisplayName(i, dialog.displays[i].label, sizeof(dialog.displays[i].label));
        dialog.displays[i].enabled = true;
    }
    dialog.display = display >= 0 && display < dialog.numDisplays ? display : 0;
    PortWindowSetDisplay(dialog.display);
    ListDialogModes(&dialog);

    // the launcher's resolution ($GTASA_PORT_VIDEOMODE, "WxH", set by the Android app) picks the mode of that size;
    // without one, an Android build takes the display's largest mode, so the game fills the phone instead of starting
    // at PC's 800x600 in a box on a 20:9 screen
    {
        PortVideoMode modes[PortSelectionDialog::MAX_ITEMS];
        int modeCount = PortWindowGetVideoModes(modes, PortSelectionDialog::MAX_ITEMS);
        const char *wanted = getenv("GTASA_PORT_VIDEOMODE");
        bool found = false;
        if (wanted && *wanted) {
            int width = 0, height = 0;
            if (sscanf(wanted, "%dx%d", &width, &height) == 2) {
                for (int i = 0; i < modeCount && i < dialog.numModes; i++)
                    if (modes[i].width == width && modes[i].height == height) {
                        dialog.mode = i;
                        found = true;
                        break;
                    }
            }
            if (!found)
                fprintf(stderr, "selection: no %s in the display's modes\n", wanted);
        }
#if defined(__ANDROID__)
        if (!found && dialog.numModes > 0)
            dialog.mode = dialog.numModes - 1;
#endif
    }

    char saved[32] = "";
    PortSettingsGetString(SETTINGS_SECTION, "Renderer", saved, sizeof(saved));
    if (getenv("GTASA_RENDERER"))
        snprintf(saved, sizeof(saved), "%s", getenv("GTASA_RENDERER"));
    dialog.renderer = -1;
    dialog.numRenderers = sizeof(rendererOptions) / sizeof(rendererOptions[0]);
    int linkedRenderers = 0;
    for (int i = 0; i < dialog.numRenderers; i++) {
        PortSelectionItem &item = dialog.renderers[i];
        item.enabled = PortRenderBackendLinked(rendererOptions[i].backend);
        if (item.enabled)
            linkedRenderers++;
        snprintf(item.label, sizeof(item.label), "%s%s", rendererOptions[i].label,
                 item.enabled ? "" : " (not in this build)");
        if (item.enabled && (dialog.renderer < 0 || strcmp(saved, rendererOptions[i].backend) == 0))
            dialog.renderer = i;
    }

    // what the last start's renderer said (#4745), or that it never finished starting: RendererStarting still names
    // it, so it stopped the game (a crash in its driver, say)
    PortSettingsGetString(SETTINGS_SECTION, "RendererNote", dialog.note, sizeof(dialog.note));
    char starting[32] = "";
    PortSettingsGetString(SETTINGS_SECTION, "RendererStarting", starting, sizeof(starting));
    for (int i = 0; i < dialog.numRenderers; i++)
        if (strcmp(starting, rendererOptions[i].backend) == 0)
            snprintf(dialog.note, sizeof(dialog.note), "%s stopped the game while starting (a crash in its driver?)",
                     rendererOptions[i].label);

    // a build with one renderer has nothing to choose: macOS, whose only one is Metal, starts directly (user,
    // 2026-12-04, #4682), with the choices the window would have preselected: the saved display, the menu's resolution
    // (gta_sa.set's) else 800x600, full screen on the desktop as every mode is. The menu's Display Setup still changes
    // them. Linux and Windows, with several renderers, keep the window
    const char *select = getenv("GTASA_PORT_SELECT");
    bool skip = (select && strcmp(select, "skip") == 0) || linkedRenderers <= 1;
    if (!skip) {
        // the window waits for the user, which the hang watchdog doesn't count
        PortHangWaitForUser(true);
        bool chosen = PortWindowSelectionDialog(&dialog);
        PortHangWaitForUser(false);
        if (!chosen)
            return false;
    } else if (linkedRenderers <= 1 && getenv("GTASA_PORT_TRACE")) {
        fprintf(stderr, "selection: one renderer linked, no window\n");
    }

    PortSettingsSetInt(SETTINGS_SECTION, "Display", dialog.display);
    PortWindowSetDisplay(dialog.display);
    dialogMode = dialog.numModes > 0 ? dialog.mode : -1;
    if (dialog.renderer >= 0) {
        PortSettingsSetString(SETTINGS_SECTION, "Renderer", rendererOptions[dialog.renderer].backend);
        PortRenderBackendSelect(rendererOptions[dialog.renderer].backend);
    }
    // until the renderer started or said why not (PortRendererStarted, PortRendererStartFailed)
    PortSettingsSetString(SETTINGS_SECTION, "RendererStarting", PortRenderSelected());
    if (getenv("GTASA_PORT_TRACE"))
        fprintf(stderr, "selection: display %d, mode %d, renderer %s\n", dialog.display, dialogMode,
                dialog.renderer >= 0 ? rendererOptions[dialog.renderer].backend : "none");
    return true;
}

// ---- the renderer's start, said (#4745) ----

// The renderer didn't start: what failed, on stderr and in a message box (no black window), with the diagnostics line;
// the game then ends. No other renderer is taken in its place (user, 2026-12-01): the reason is kept for the next
// start's selection window (settings.ini's RendererNote), where the saved renderer stays chosen and the player picks
static void PortRendererStartFailed(const char *why)
{
    PortDiagnosticsPrintLine();
    const char *renderer = strcmp(PortRenderSelected(), "vulkan") == 0  ? "Vulkan"
                           : strcmp(PortRenderSelected(), "metal") == 0 ? "Metal"
                                                                        : "OpenGL";
    char note[256];
    snprintf(note, sizeof(note), "%s didn't start: %s", renderer, why && *why ? why : "(no reason given)");
    PortSettingsSetString(SETTINGS_SECTION, "RendererNote", note);
    PortSettingsSetString(SETTINGS_SECTION, "RendererStarting", "");
    char text[2048];
    snprintf(text, sizeof(text),
             "The %s renderer could not start.\n\n%s\n\nThe graphics drivers for this %d-bit build may be missing "
             "(docs/linux-port.md, Troubleshooting). `gta_sa --diagnose` prints a full report of the system's OpenGL "
             "and Vulkan.",
             renderer, why && *why ? why : "(no reason given)", (int)sizeof(void *) * 8);
    PortWindowMessageBox(true, "GTA: San Andreas", text);
}

// The renderer started: the diagnostics line, and what the selection window says next time (settings.ini's
// RendererNote): that GL ran in software; nothing once the chosen one runs on a GPU
static void PortRendererStarted()
{
    PortDiagnosticsPrintLine();
    char note[256] = "";
    if (strcmp(PortRenderSelected(), "gles2") == 0 && PortDiagnosticsSoftwareGL())
        snprintf(note, sizeof(note), "OpenGL ran in software (%s): no GPU driver?", PortDiagnosticsSoftwareGL());
    PortSettingsSetString(SETTINGS_SECTION, "RendererNote", note);
    PortSettingsSetString(SETTINGS_SECTION, "RendererStarting", "");
}

RwBool psSelectDevice()
{
    RwVideoMode vm;
    if (!RwEngineGetNumSubSystems() || !RwEngineSetSubSystem(RwEngineGetCurrentSubSystem()))
        return FALSE;

    char **modes = GetVideoModeStringArray_();
    RwInt32 numModes = RwEngineGetNumVideoModes();
    if (dialogMode >= 0 && dialogMode < numModes) {
        // the selection window's (#4686), which the menu's resolution then keeps (gta_sa.set)
        GcurSelVM = dialogMode;
        if (FrontEndMenuManager.m_PrefsResolution != dialogMode || FrontEndMenuManager.m_PrefsResolutionDisp != dialogMode) {
            FrontEndMenuManager.m_PrefsResolution = FrontEndMenuManager.m_PrefsResolutionDisp = dialogMode;
            dialogModeToSave = true;
        }
    } else if (FrontEndMenuManager.m_PrefsResolutionDisp > 0 && FrontEndMenuManager.m_PrefsResolutionDisp < numModes &&
        modes[FrontEndMenuManager.m_PrefsResolutionDisp]) {
        FrontEndMenuManager.m_PrefsResolution = FrontEndMenuManager.m_PrefsResolutionDisp;
        GcurSelVM = FrontEndMenuManager.m_PrefsResolutionDisp;
    } else {
        GcurSelVM = -1;
        for (RwInt32 i = 0; i < numModes && GcurSelVM < 0; i++) {
            RwEngineGetVideoModeInfo(&vm, i);
            if (vm.width == 800 && vm.height == 600 && vm.depth == 32 && (vm.flags & rwVIDEOMODEEXCLUSIVE))
                GcurSelVM = i;
        }
        if (GcurSelVM < 0) {
            PortWindowMessageBox(true, "GTA: San Andreas", "Cannot find 800x600x32 video mode");
            return FALSE;
        }
    }
    RwEngineGetVideoModeInfo(&vm, GcurSelVM);
    FrontEndMenuManager.CurrentOption = 0;
    if (!RwEngineSetVideoMode(GcurSelVM))
        return FALSE;
    if (vm.flags & rwVIDEOMODEEXCLUSIVE) {
        RsGlobal.screenWidth = vm.width;
        RsGlobal.screenHeight = vm.height;
        PSGLOBAL(fullScreen) = TRUE;
    }
    RwD3D9EngineSetMultiSamplingLevels(FrontEndMenuManager.m_PrefsAntiAliasing);
    return TRUE;
}

// ---- the movies: osw.cpp's player as it is, on movie/dshow_ffmpeg.cpp's DirectShow ----

RwCamera *PortMainCamera() { return Scene.camera; }

void videoPlayerWaitState(OAFilterState state)
{
    OAFilterState current;

    do
    {
        mediaControl->GetState(10, &current);
    } while (state != current);
}

HRESULT videoPlayerEvent()
{
    long code;
    LONG_PTR param1;
    LONG_PTR param2;
    HRESULT hr = S_OK;

    while (SUCCEEDED(mediaEvent->GetEvent(&code, &param1, &param2, 0)))
    {
        hr = mediaEvent->FreeEventParams(code, param1, param2);

        if (code == EC_COMPLETE)
        {
            switch (gGameState)
            {
            case GS_LOGO_MPEG:
                gGameState = GS_INIT_INTRO_MPEG;
                break;

            case GS_INTRO_MPEG:
                gGameState = GS_INIT_ONCE;
                break;
            }

            mediaEvent->SetNotifyWindow(NULL, 0, 0);
        }
    }

    return hr;
}

HRESULT videoPlayerShow()
{
    RECT rect;
    HRESULT hr;

    GetClientRect((HWND)PSGLOBAL(m_field0), &rect);

    hr = videoWindow->SetWindowPosition(rect.left, rect.top, rect.right, rect.bottom);

    if (SUCCEEDED(hr))
    {
        hr = videoWindow->put_MessageDrain((OAHWND)PSGLOBAL(m_field0));
        SetFocus((HWND)PSGLOBAL(m_field0));
    }

    return hr;
}

void ReleaseVideoPlayer()
{
    if (mediaEvent)
    {
        mediaEvent->Release();
    }

    mediaEvent = NULL;

    if (videoFilter)
    {
        videoFilter->Release();
    }

    videoFilter = NULL;

    if (mediaControl)
    {
        mediaControl->Release();
    }

    mediaControl = NULL;

    if (videoWindow)
    {
        videoWindow->Release();
    }

    videoWindow = NULL;

    if (graphBuilder)
    {
        graphBuilder->Release();
    }

    graphBuilder = NULL;
}

void StopVideoPlayer()
{
    if (mediaControl)
    {
        mediaControl->Stop();
    }

    ReleaseVideoPlayer();
}

void CreateVideoPlayer(int cmdShow, const char *file)
{
    WCHAR wideFile[256];
    HRESULT hr;

    UpdateWindow((HWND)PSGLOBAL(m_field0));

    MultiByteToWideChar(CP_ACP, 0, file, -1, wideFile, 255);

    hr = CoInitialize(NULL);

    if (FAILED(hr))
    {
        return;
    }

    hr = CoCreateInstance(CLSID_FilterGraph, NULL, CLSCTX_INPROC, IID_IGraphBuilder, (void **)&graphBuilder);

    if (FAILED(hr))
    {
        return;
    }

    // osw.cpp calls RenderFile through a slot table of its own (IGraphBuilderSlots), for the original's vtable offset
    hr = ((IGraphBuilder *)graphBuilder)->RenderFile(wideFile, NULL);

    if (FAILED(hr))
    {
        return;
    }

    hr = graphBuilder->QueryInterface(IID_IMediaControl, (void **)&mediaControl);

    if (FAILED(hr))
    {
        return;
    }

    hr = graphBuilder->QueryInterface(IID_IMediaEventEx, (void **)&mediaEvent);

    if (FAILED(hr))
    {
        return;
    }

    hr = graphBuilder->QueryInterface(IID_IMediaSeeking, (void **)&videoFilter);

    if (FAILED(hr))
    {
        return;
    }

    hr = graphBuilder->QueryInterface(IID_IVideoWindow, (void **)&videoWindow);

    if (FAILED(hr))
    {
        return;
    }

    hr = videoWindow->put_Owner((OAHWND)PSGLOBAL(m_field0));

    if (FAILED(hr))
    {
        return;
    }

    hr = videoWindow->put_WindowStyle(WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN);

    if (FAILED(hr))
    {
        return;
    }

    hr = mediaEvent->SetNotifyWindow((OAHWND)PSGLOBAL(m_field0), WM_USER + 13, 0);

    if (FAILED(hr))
    {
        return;
    }

    videoPlayerShow();

    hr = mediaControl->Run();

    if (FAILED(hr))
    {
        return;
    }

    SetFocus((HWND)PSGLOBAL(m_field0));
}

// user32's window calls the player makes: the window layer's window is the screen, and has the focus while it plays
extern "C" BOOL WINAPI UpdateWindow(HWND) { return TRUE; }

extern "C" BOOL WINAPI GetClientRect(HWND, LPRECT rect)
{
    rect->left = 0;
    rect->top = 0;
    PortWindowGetDrawableSize((int *)&rect->right, (int *)&rect->bottom);
    return TRUE;
}

extern "C" HWND WINAPI SetFocus(HWND window) { return window; }

// MainWndProc's WM_ACTIVATEAPP, its movie part: a movie pauses while the window is away and plays on when it's back;
// going away while full screen at start-up means no movies
static void ActivateMovie(bool active)
{
    switch (gGameState)
    {
    case GS_START_UP:
        if (!active && PSGLOBAL(fullScreen))
        {
            dontCreateVideoPlayer = TRUE;
        }

        break;

    case GS_LOGO_MPEG:
    case GS_INTRO_MPEG:
    {
        OAFilterState state;

        // the port's: osw.cpp asks a graph that couldn't be made (mediaControl NULL) too
        if (!mediaControl)
        {
            break;
        }

        mediaControl->GetState(10, &state);

        if (!active)
        {
            if (state == 2 && mediaControl)
            {
                if (mediaControl->Pause())
                {
                    OutputDebugStringA("Failed to pause the MPEG");
                }
                else
                {
                    videoPlayerWaitState(1);
                }
            }
        }
        else
        {
            videoPlayerShow();

            if (state != 2 && mediaControl)
            {
                if (mediaControl->Run())
                {
                    OutputDebugStringA("Failed to run the MPEG");
                }
                else
                {
                    videoPlayerWaitState(2);
                    SetFocus((HWND)PSGLOBAL(m_field0));
                }
            }
        }

        break;
    }
    }
}

// ---- focus, input ----

bool IsForeground() { return ForegroundApp != FALSE; }
bool isForegroundWindow() { return ForegroundApp != FALSE; }

// ---- DirectInput: osw.cpp's, as it is, on platform/dinput_port.cpp ----

HRESULT unused_DiCreate8()
{
    HRESULT hr;

    if (!PSGLOBAL(m_field18))
    {
        hr = DirectInput8Create(NULL, DIRECTINPUT_VERSION, IID_IDirectInput8A, &PSGLOBAL(m_field18), NULL);

        if (FAILED(hr))
        {
            return hr;
        }
    }

    return S_OK;
}

long DInput_InitMouseDevice(bool exclusive)
{
    HRESULT hr;
    DWORD flags;

    if (exclusive)
    {
        flags = DISCL_FOREGROUND | DISCL_EXCLUSIVE;
    }
    else
    {
        flags = DISCL_FOREGROUND | DISCL_NONEXCLUSIVE;
    }

    hr = PSDINPUT->CreateDevice(GUID_SysMouse, (LPDIRECTINPUTDEVICE8A *)&PSGLOBAL(m_field1c), NULL);

    if (FAILED(hr))
    {
        return hr;
    }

    hr = PSMOUSE->SetDataFormat(&c_dfDIMouse2);

    if (FAILED(hr))
    {
        return hr;
    }

    hr = PSMOUSE->SetCooperativeLevel((HWND)PSGLOBAL(m_field0), flags);

    if (FAILED(hr))
    {
        return hr;
    }

    PSMOUSE->Acquire();

    return S_OK;
}

int CapturePad(unsigned int padID)
{
    DIJOYSTATE2 state;
    LPDIRECTINPUTDEVICE8A *pad = NULL;
    HRESULT hr;

    if (padID == 0)
    {
        pad = (LPDIRECTINPUTDEVICE8A *)&PSGLOBAL(m_field20);
    }
    else if (padID == 1)
    {
        pad = (LPDIRECTINPUTDEVICE8A *)&PSGLOBAL(m_field24);
    }

    if (!*pad)
    {
        return 0;
    }

    hr = (*pad)->Poll();

    if (FAILED(hr))
    {
        hr = (*pad)->Acquire();

        while (hr == DIERR_INPUTLOST)
        {
            hr = (*pad)->Acquire();
        }

        if (FAILED(hr))
        {
            return hr;
        }

        hr = (*pad)->Poll();

        if (FAILED(hr))
        {
            return hr;
        }
    }

    hr = (*pad)->GetDeviceState(sizeof(DIJOYSTATE2), &state);

    if (FAILED(hr))
    {
        return hr;
    }

    if (ControlsManager.m_bJoyJustInitialised == true)
    {
        ControlsManager.m_OldJoyState = state;
        ControlsManager.m_NewJoyState = state;
        ControlsManager.m_bJoyJustInitialised = false;
    }
    else
    {
        ControlsManager.m_OldJoyState = ControlsManager.m_NewJoyState;
        ControlsManager.m_NewJoyState = state;
    }

    RsPadEventHandler(rsPADBUTTONUP, &padID);

    if (*pad)
    {
        padX1 = state.lX * 0.0005f;
        padY1 = state.lY * 0.0005f;

        DWORD pov = state.rgdwPOV[0];

        if (LOWORD(pov) != 0xffff)
        {
            float degrees = pov * 0.01f;
            float angle = degrees * 0.017453292f;

            padX1 = sinf(angle);
            padY1 = cosf(angle) * -1.0f;
        }

        if (AllValidWinJoys.JoyStickNum[padID].bZRotPresent && AllValidWinJoys.JoyStickNum[padID].bZAxisPresent)
        {
            padX2 = state.lZ * 0.0005f;
            padY2 = state.lRz * 0.0005f;
        }
    }

    padID = CPad::GetMapPadOneToPadTwo() != 0;

    RsPadEventHandler(rsPADBUTTONUP, &padID);
    RsPadEventHandler(rsPADBUTTONDOWN, &padID);

    padID = CPad::GetMapPadOneToPadTwo() != 0;

    CPad *pPad = CPad::GetPad(padID);

    if (fabs(padX1) > 0.3f)
    {
        if (FrontEndMenuManager.m_PrefsJoyLeftXInvert)
        {
            padX1 = -padX1;
        }

        if (!FrontEndMenuManager.m_PrefsJoyLeftAxisInvert)
        {
            pPad->PCTempJoyState.LeftStickX = padX1 * PAD_STICK_RANGE;
        }
        else
        {
            pPad->PCTempJoyState.LeftStickY = padX1 * PAD_STICK_RANGE;
        }
    }

    if (fabs(padY1) > 0.3f)
    {
        if (FrontEndMenuManager.m_PrefsJoyLeftYInvert)
        {
            padY1 = -padY1;
        }

        if (!FrontEndMenuManager.m_PrefsJoyLeftAxisInvert)
        {
            pPad->PCTempJoyState.LeftStickY = padY1 * PAD_STICK_RANGE;
        }
        else
        {
            pPad->PCTempJoyState.LeftStickX = padY1 * PAD_STICK_RANGE;
        }
    }

    if (fabs(padX2) > 0.3f)
    {
        if (FrontEndMenuManager.m_PrefsJoyRightXInvert)
        {
            padX2 = -padX2;
        }

        if (!FrontEndMenuManager.m_PrefsJoyRightAxisInvert)
        {
            pPad->PCTempJoyState.RightStickX = padX2 * PAD_STICK_RANGE;
        }
        else
        {
            pPad->PCTempJoyState.RightStickY = padX2 * PAD_STICK_RANGE;
        }
    }

    if (fabs(padY2) > 0.3f)
    {
        if (FrontEndMenuManager.m_PrefsJoyRightYInvert)
        {
            padY2 = -padY2;
        }

        if (!FrontEndMenuManager.m_PrefsJoyRightAxisInvert)
        {
            pPad->PCTempJoyState.RightStickY = padY2 * PAD_STICK_RANGE;
        }
        else
        {
            pPad->PCTempJoyState.RightStickX = padY2 * PAD_STICK_RANGE;
        }
    }

    return 0;
}

HRESULT diPadSetRanges(LPDIRECTINPUTDEVICE8A pad, DWORD padNum)
{
    DIPROPRANGE range;
    DIDEVICEOBJECTINSTANCEA instance;

    instance.dwSize = sizeof(instance);
    range.diph.dwSize = sizeof(DIPROPRANGE);
    range.diph.dwHeaderSize = sizeof(DIPROPHEADER);
    range.diph.dwHow = DIPH_BYOFFSET;
    range.diph.dwObj = DIJOFS_X;
    range.lMin = -2000;
    range.lMax = 2000;

    if (pad && SUCCEEDED(pad->GetObjectInfo(&instance, DIJOFS_X, DIPH_BYOFFSET)))
    {
        if (FAILED(pad->SetProperty(DIPROP_RANGE, &range.diph)))
        {
            return 1;
        }
    }

    range.diph.dwObj = DIJOFS_Y;

    if (pad && SUCCEEDED(pad->GetObjectInfo(&instance, DIJOFS_Y, DIPH_BYOFFSET)))
    {
        if (FAILED(pad->SetProperty(DIPROP_RANGE, &range.diph)))
        {
            return 1;
        }
    }

    range.diph.dwObj = DIJOFS_Z;

    if (pad && SUCCEEDED(pad->GetObjectInfo(&instance, DIJOFS_Z, DIPH_BYOFFSET)))
    {
        if (FAILED(pad->SetProperty(DIPROP_RANGE, &range.diph)))
        {
            return 1;
        }

        AllValidWinJoys.JoyStickNum[padNum].bZAxisPresent = true;
    }

    range.diph.dwObj = DIJOFS_RZ;

    if (pad && SUCCEEDED(pad->GetObjectInfo(&instance, DIJOFS_RZ, DIPH_BYOFFSET)))
    {
        if (FAILED(pad->SetProperty(DIPROP_RANGE, &range.diph)))
        {
            return 1;
        }

        AllValidWinJoys.JoyStickNum[padNum].bZRotPresent = true;
    }

    return 0;
}

long DInput8_GetMouseState(DIMOUSESTATE2 *state)
{
    HRESULT hr;

    if (!PSMOUSE)
    {
        return 1;
    }

    ZeroMemory(state, 20);

    hr = PSMOUSE->GetDeviceState(20, state);

    if (FAILED(hr))
    {
        hr = PSMOUSE->Acquire();

        while (hr == DIERR_INPUTLOST)
        {
            hr = PSMOUSE->Acquire();
        }

        ZeroMemory(state, 20);

        return PSMOUSE->GetDeviceState(20, state);
    }

    return S_OK;
}

void DIReleaseMouse()
{
    if (PSMOUSE)
    {
        PSMOUSE->Unacquire();
        PSMOUSE->Release();
        PSGLOBAL(m_field1c) = NULL;
    }
}

// osw.cpp has it as diPadEnum's static; the port keeps it at file scope so that a hot-plug's enumeration
// (ReenumeratePads) starts again from pad 0
static RwInt32 nPadsEnumerated; // real name unknown: named from its use in diPadEnum (was unk_c92468)

BOOL CALLBACK diPadEnum(LPCDIDEVICEINSTANCEA instance, LPVOID context)
{
    LPDIRECTINPUTDEVICE8A *pad = NULL;

    if (nPadsEnumerated == 0)
    {
        pad = (LPDIRECTINPUTDEVICE8A *)&PSGLOBAL(m_field20);
    }
    else if (nPadsEnumerated == 1)
    {
        pad = (LPDIRECTINPUTDEVICE8A *)&PSGLOBAL(m_field24);
    }

    if (!PSDINPUT->CreateDevice(instance->guidInstance, pad, NULL))
    {
        if ((*pad)->SetDataFormat(&c_dfDIJoystick2))
        {
            (*pad)->Release();
            return DIENUM_CONTINUE;
        }

        nPadsEnumerated++;

        if ((*pad)->SetCooperativeLevel((HWND)PSGLOBAL(m_field0), DISCL_FOREGROUND | DISCL_NONEXCLUSIVE))
        {
            (*pad)->Release();
            return DIENUM_CONTINUE;
        }

        return nPadsEnumerated != 2;
    }

    return DIENUM_CONTINUE;
}

HRESULT initPads()
{
    HRESULT hr;

    hr = PSDINPUT->EnumDevices(DI8DEVCLASS_GAMECTRL, diPadEnum, NULL, DIEDFL_ATTACHEDONLY);

    if (hr)
    {
        return hr;
    }

    if (PSGLOBAL(m_field20))
    {
        hr = diPadSetRanges((LPDIRECTINPUTDEVICE8A)PSGLOBAL(m_field20), 0);

        if (PSGLOBAL(m_field24))
        {
            hr = diPadSetRanges((LPDIRECTINPUTDEVICE8A)PSGLOBAL(m_field24), 1);
        }

        return 0;
    }

    return 1;
}

void diPadInit()
{
    DIPROPDWORD property;
    DIDEVCAPS caps;

    int i = 0;
    while (i < 2)
    {
        AllValidWinJoys.ClearJoyInfo(i);
        i++;
    }

    initPads();

    if (PSGLOBAL(m_field20))
    {
        AllValidWinJoys.JoyStickNum[0].bJoyAttachedToPort = true;

        caps.dwSize = sizeof(caps);
        ((LPDIRECTINPUTDEVICE8A)PSGLOBAL(m_field20))->GetCapabilities(&caps);

        property.diph.dwSize = sizeof(DIPROPDWORD);
        property.diph.dwHeaderSize = sizeof(DIPROPHEADER);
        property.diph.dwObj = 0;
        property.diph.dwHow = 0;

        ((LPDIRECTINPUTDEVICE8A)PSGLOBAL(m_field20))->GetProperty(DIPROP_VIDPID, &property.diph);

        AllValidWinJoys.JoyStickNum[0].wVendorID = LOWORD(property.dwData);
        AllValidWinJoys.JoyStickNum[0].wProductID = HIWORD(property.dwData);

        ControlsManager.InitDefaultControlConfigJoyPad(32);
    }

    if (PSGLOBAL(m_field24))
    {
        ((LPDIRECTINPUTDEVICE8A)PSGLOBAL(m_field24))->GetProperty(DIPROP_VIDPID, &property.diph);

        AllValidWinJoys.JoyStickNum[1].wVendorID = LOWORD(property.dwData);
        AllValidWinJoys.JoyStickNum[1].wProductID = HIWORD(property.dwData);
        AllValidWinJoys.JoyStickNum[1].bJoyAttachedToPort = true;
    }
}

// ---- hot-plug (#4641; the port's: PC finds its pads once, in WinMain) ----

// What WinMain does after diPadInit, for the joypad's bindings: gta_sa.set's, as ControlsManager.LoadSettings reads
// them. Only the JOY_STICK column is taken from the file (the keys and the mouse stay as they are now); a file with
// no joypad binding at all (saved while no pad was plugged in) leaves InitDefaultControlConfigJoyPad's defaults.
#if defined(__ANDROID__)
static void EnsureTouchDPadBindings();
#endif
static void ReloadSavedPadBindings()
{
    static CControllerConfig now[NUM_OF_CONTROLLER_ACTIONS][MAX_WAYS_OF_CONTROL];
    memcpy(now, ControlsManager.ConfigurationForAction, sizeof(now));

    bool loaded = false;
    CFileMgr::SetDirMyDocuments();
    s_native file = CFileMgr::OpenFile("gta_sa.set", "rb");
    if (file) {
        loaded = ControlsManager.LoadSettings(file);
        CFileMgr::CloseFile(file);
    }
    CFileMgr::SetDir("");

    int saved = 0;
    for (int action = 0; action < NUM_OF_CONTROLLER_ACTIONS; action++) {
        if (ControlsManager.ConfigurationForAction[action][JOY_STICK].m_uiActionInitiator != NO_JOYBUTTONS)
            saved++;
    }
    if (!loaded || !saved) {
        memcpy(ControlsManager.ConfigurationForAction, now, sizeof(now));
    } else {
        for (int action = 0; action < NUM_OF_CONTROLLER_ACTIONS; action++) {
            for (int type = KEYBOARD; type < MAX_WAYS_OF_CONTROL; type++) {
                if (type != JOY_STICK)
                    ControlsManager.ConfigurationForAction[action][type] = now[action][type];
            }
        }
    }
    fprintf(stderr, "pads: %s\n",
            saved && loaded ? "the joypad bindings saved in gta_sa.set" : "the default joypad bindings");
#if defined(__ANDROID__)
    EnsureTouchDPadBindings();
#endif
}

#if defined(__ANDROID__)
// The phone's overlay has a D-pad and no keyboard, so its right and left arrows are
// the only way to answer a conversation (a girlfriend's invitation, a story prompt):
// the game's CONVERSATION_YES/NO actions. A gta_sa.set copied from a PC may bind the
// pad differently or not at all, or restore the mouse's bindings, so the D-pad's own
// bindings are put back after every settings load and pad re-enumeration.
static void EnsureTouchDPadBindings()
{
    ControlsManager.SetControllerKeyAssociatedWithAction(CONVERSATION_YES, JOYBUTTON_FOURTEEN, JOY_STICK);
    ControlsManager.SetControllerKeyAssociatedWithAction(CONVERSATION_NO, JOYBUTTON_SIXTEEN, JOY_STICK);
    ControlsManager.SetControllerKeyAssociatedWithAction(GROUP_CONTROL_FWD, JOYBUTTON_THIRTEEN, JOY_STICK);
    ControlsManager.SetControllerKeyAssociatedWithAction(GROUP_CONTROL_BWD, JOYBUTTON_FIFTHTEEN, JOY_STICK);
    ControlsManager.SetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_UP, JOYBUTTON_THIRTEEN, JOY_STICK);
    ControlsManager.SetControllerKeyAssociatedWithAction(VEHICLE_RADIO_STATION_DOWN, JOYBUTTON_FIFTHTEEN, JOY_STICK);
}
#endif

// SDL saw a pad plugged in or unplugged: PC's pads are found again as WinMain finds them (diPadInit, which gives a
// new pad 0 InitDefaultControlConfigJoyPad's defaults), then the saved bindings are put back over the defaults
static void ReenumeratePads()
{
    if (!PSDINPUT)
        return;
    LPDIRECTINPUTDEVICE8A *slots[] = {(LPDIRECTINPUTDEVICE8A *)&PSGLOBAL(m_field20),
                                      (LPDIRECTINPUTDEVICE8A *)&PSGLOBAL(m_field24)};
    for (int i = 0; i < 2; i++) {
        if (*slots[i]) {
            (*slots[i])->Unacquire();
            (*slots[i])->Release();
            *slots[i] = NULL;
        }
    }
    nPadsEnumerated = 0;
    diPadInit();
    ReloadSavedPadBindings();

    // nothing held over from a pad that's gone: its buttons as released, its POV centred
    memset(&ControlsManager.m_OldJoyState, 0, sizeof(ControlsManager.m_OldJoyState));
    memset(&ControlsManager.m_NewJoyState, 0, sizeof(ControlsManager.m_NewJoyState));
    for (int i = 0; i < 4; i++)
        ControlsManager.m_OldJoyState.rgdwPOV[i] = ControlsManager.m_NewJoyState.rgdwPOV[i] = 0xffffffff;
    CPad::GetPad(0)->Clear(false, true);
    CPad::GetPad(1)->Clear(false, true);
    fprintf(stderr, "pads: %d attached\n", (PSGLOBAL(m_field20) != NULL) + (PSGLOBAL(m_field24) != NULL));
}

char *getDvdGamePath() { return NULL; }

extern "C" void gtaTranslateShiftKey(RsKeyCodes *ck, int down)
{
    (void)down;
    *ck = PortWindowIsShiftDown(false) ? rsLSHIFT : rsNULL;
    if (*ck != rsNULL)
        RsKeyboardEventHandler(rsKEYDOWN, ck);
    *ck = PortWindowIsShiftDown(true) ? rsRSHIFT : rsNULL;
    if (*ck != rsNULL)
        RsKeyboardEventHandler(rsKEYDOWN, ck);
    *ck = !PortWindowIsShiftDown(false) ? rsLSHIFT : rsNULL;
    if (*ck != rsNULL)
        RsKeyboardEventHandler(rsKEYUP, ck);
    *ck = !PortWindowIsShiftDown(true) ? rsRSHIFT : rsNULL;
    if (*ck != rsNULL)
        RsKeyboardEventHandler(rsKEYUP, ck);
}

// MainWndProc's cases, for the window layer's events
static void HandleEvent(const PortEvent &event)
{
    switch (event.type) {
    case PORT_EVENT_QUIT:
        RsGlobal.quit = TRUE;
        break;
    case PORT_EVENT_FOCUS:
        if (getenv("GTASA_PORT_TRACE"))
            fprintf(stderr, "SDL2: focus %s\n", event.down ? "gained" : "lost");  // #4681
        if (!event.down) {
            // The co-op chat dialog has the focus: keep the game running while
            // the player types instead of freezing the world behind it.
            if (windowFocusLocked) {
                windowFocusIgnored = TRUE;
                break;
            }
            windowFocusIgnored = FALSE;
            AudioEngine.PauseAllSounds();
            PortCleoHold(PORT_CLEO_PAUSE_FOCUS, 1);
            ForegroundApp = FALSE;
            RsEventHandler(rsACTIVATE, (void *)FALSE);
        } else {
            if (windowFocusIgnored) {
                windowFocusIgnored = FALSE;
                break;
            }
            AudioEngine.ResumeAllSounds();
            PortCleoHold(PORT_CLEO_PAUSE_FOCUS, 0);
            PortWindowShowCursor(false);
            RsEventHandler(rsACTIVATE, (void *)TRUE);
            CGame::InitAfterLostFocus();
            ForegroundApp = TRUE;
        }
        CPad::GetPad(0)->Clear(false, true);
        CPad::GetPad(1)->Clear(false, true);
        ActivateMovie(event.down);
        break;
    case PORT_EVENT_MINIMISED:
        windowMinimised = event.down;
        break;
    case PORT_EVENT_RESIZE:
        if (bRWInitialised && event.x > 0 && event.y > 0) {
            RwRect rect = {0, 0, event.x, event.y};
            RsEventHandler(rsCAMERASIZE, &rect);
        }
        break;
    case PORT_EVENT_KEY: {
        RsKeyCodes ck = (RsKeyCodes)event.key;
        if (ck != rsNULL)
            RsKeyboardEventHandler(event.down ? rsKEYDOWN : rsKEYUP, &ck);
        else
            gtaTranslateShiftKey(&ck, event.down);
        break;
    }
    case PORT_EVENT_MOUSE_MOVE:
        FrontEndMenuManager.WinMousePosX = event.x;
        FrontEndMenuManager.WinMousePosY = event.y;
        break;
    case PORT_EVENT_PADS_CHANGED:
        ReenumeratePads();
        break;
    default:
        break;
    }
}

static void PortMenuTouchFrame(void);  // below

void MessageLoop()
{
    PortEvent event;
    PortHangBeat();
    while (PortWindowPollEvent(&event))
        HandleEvent(event);
    PortMenuTouchFrame();

    // what DirectShow's threads do while a movie plays, and their message to the notify window: MainWndProc's
    // WM_USER + 13
    if (PortDirectShowPump() == WM_USER + 13)
    {
        if (gGameState == GS_INTRO_MPEG || gGameState == GS_LOGO_MPEG)
        {
            videoPlayerEvent();
        }
    }
}

// user32's cursor calls (windows.h's subset): the window's client area is the screen
extern "C" BOOL WINAPI ClientToScreen(HWND, LPPOINT) { return TRUE; }

extern "C" BOOL WINAPI SetCursorPos(int x, int y)
{
    PortWindowWarpMouse(x, y);
    return TRUE;
}

extern "C" int WINAPI ShowCursor(BOOL show)
{
    PortWindowShowCursor(show != FALSE);
    return show ? 0 : -1;
}

// The map screen, noted by its input handler (Frontend.cpp's SCR_MAP case) so the
// touch overlay can give Circle its waypoint meaning there: the screen itself is
// private to CMenuManager, and the handler runs once a frame while it is open.
static unsigned long long s_mapScreenTime;

extern "C" void PortNoteMapScreen(void) { __atomic_store_n(&s_mapScreenTime, PortNanoseconds(), __ATOMIC_RELAXED); }

static bool PortIsMapScreen(void)
{
    unsigned long long noted = __atomic_load_n(&s_mapScreenTime, __ATOMIC_RELAXED);
    return noted != 0 && PortNanoseconds() - noted < 250000000ULL;
}

// The map screen as the overlay must see it: the pause menu's map runs while the game state is still
// GS_PLAYING_GAME (the menu is FrontEndMenuManager.m_field5c), only the title menus' in GS_FRONTEND. Fix 3 tested
// GS_FRONTEND alone, so the touch pad never knew it was on the map and its OK sent Enter, which leaves the map
// the screens of Options (Opsi): display, advanced display, audio and its MP3 player, language, the controller
// pages, and the port's PENGATURAN MOD. The main and pause menus, the map, saves, stats and briefs are not
static bool PortIsSettingsScreen(int screen)
{
    switch (screen) {
    case SCR_OPTIONS:
    case SCR_DISPLAY:
    case SCR_DISPLAY_ADVANCED:
    case SCR_AUDIO:
    case SCR_AUDIO_MP3:
    case SCR_LANGUAGE:
    case SCR_CONTROLLER_CONFIG_PC:
    case SCR_REDEFINE_CHOICE:
    case SCR_CONTROLLER_REDEFINE:
    case SCR_CONTROLLER_MOUSESETTINGS:
    case SCR_CONTROLLER_JOYPADSETTINGS:
    case SCR_PORT_MODS:
        return true;
    default:
        return false;
    }
}

static bool PortMapScreenShown(void)
{
    return (gGameState == GS_FRONTEND || FrontEndMenuManager.m_field5c) && PortIsMapScreen();
}

extern "C" int PortIsMapScreenNow(void) { return PortMapScreenShown() ? 1 : 0; }

// A tap on the map screen (main.c's JNI, 0 to 1 across the screen): the map's input handler (Frontend.cpp) takes it
// on the game thread and puts the waypoint there
static volatile float s_mapTapX, s_mapTapY;
static volatile int s_mapTapPending;

extern "C" void PortMapTap(float x, float y)
{
    s_mapTapX = x;
    s_mapTapY = y;
    __atomic_store_n(&s_mapTapPending, 1, __ATOMIC_SEQ_CST);
}

extern "C" int PortTakeMapTap(float *x, float *y)
{
    if (!__atomic_exchange_n(&s_mapTapPending, 0, __ATOMIC_SEQ_CST))
        return 0;
    *x = s_mapTapX;
    *y = s_mapTapY;
    return 1;
}

// ---- a finger on the game's menus (menu_touch.h) ----
// TouchControlsView sends what the finger did (main.c's nativeMenuPointer); each frame the game thread moves the PC
// cursor (WinMousePosX/Y, which UserInput copies into MousePos) and the left button follows
// (window_sdl2.cpp's PortWindowGetMouseState ORs PortMenuTouchButton into DirectInput's button 0)
static pthread_mutex_t s_menuTouchLock = PTHREAD_MUTEX_INITIALIZER;
static menutouch::State s_menuTouch;
static bool s_menuTouchReady;
static volatile int s_menuTouchButton;
// Phase 7G: touch or mouse, kept apart from the queue (menu_touch.h's Source)
#if defined(__ANDROID__)
static const bool kAndroidPointer = true;
static volatile int s_menuTouchSource = menutouch::SOURCE_TOUCH;
#else
static const bool kAndroidPointer = false;
static volatile int s_menuTouchSource = menutouch::SOURCE_NONE;
#endif

extern "C" void PortMenuPointer(int action, float x, float y)
{
    pthread_mutex_lock(&s_menuTouchLock);
    if (!s_menuTouchReady) {
        menutouch::Reset(s_menuTouch);
        s_menuTouchReady = true;
    }
    menutouch::Push(s_menuTouch, action, x, y);
    pthread_mutex_unlock(&s_menuTouchLock);
    __atomic_store_n(&s_menuTouchSource,
                     menutouch::MenuSource(__atomic_load_n(&s_menuTouchSource, __ATOMIC_RELAXED), true, false, kAndroidPointer),
                     __ATOMIC_RELAXED);
}

// a physical mouse moved (window_sdl2.cpp: SDL motion from a real mouse, or GameActivity's captured pointer): the
// desktop menus draw the PC arrow again. Android uses one hardware pointer.
extern "C" void PortMenuMouseMoved(void)
{
    __atomic_store_n(&s_menuTouchSource,
                     menutouch::MenuSource(__atomic_load_n(&s_menuTouchSource, __ATOMIC_RELAXED), false, true, kAndroidPointer),
                     __ATOMIC_RELAXED);
}

static void PortMenuTouchFrame(void)
{
    pthread_mutex_lock(&s_menuTouchLock);
    if (!s_menuTouchReady) {
        pthread_mutex_unlock(&s_menuTouchLock);
        return;
    }
    bool setPos = false;
    int x = 0, y = 0;
    bool button = menutouch::Step(s_menuTouch, RsGlobal.screenWidth > 0 ? RsGlobal.screenWidth : 640,
                                  RsGlobal.screenHeight > 0 ? RsGlobal.screenHeight : 448, &setPos, &x, &y);
    pthread_mutex_unlock(&s_menuTouchLock);
    if (setPos) {
        FrontEndMenuManager.WinMousePosX = x;
        FrontEndMenuManager.WinMousePosY = y;
    }
    __atomic_store_n(&s_menuTouchButton, button ? 1 : 0, __ATOMIC_RELAXED);
}

extern "C" int PortMenuTouchDragging()
{
    pthread_mutex_lock(&s_menuTouchLock);
    bool dragging = s_menuTouch.phase == menutouch::HOLD || s_menuTouch.phase == menutouch::WAIT_THEN_HOLD;
    pthread_mutex_unlock(&s_menuTouchLock);
    return dragging;
}

extern "C" void PortMenuTouchClear()
{
    pthread_mutex_lock(&s_menuTouchLock);
    // Phase 7G: the queue only; the input source stays touch
    menutouch::ClearQueue(s_menuTouch);
    __atomic_store_n(&s_menuTouchButton, 0, __ATOMIC_RELAXED);
    pthread_mutex_unlock(&s_menuTouchLock);
}

extern "C" int PortMenuTouchButton(void) { return __atomic_load_n(&s_menuTouchButton, __ATOMIC_RELAXED); }

// A finger has driven the menus: Frontend.cpp then leaves out the PC mouse pointer, which would sit where the
// finger last was
extern "C" int PortMenuTouchActive(void)
{
    // Phase 7G: the source, not the queue's frame count, so a screen change keeps the arrow hidden
    return __atomic_load_n(&s_menuTouchSource, __ATOMIC_RELAXED) == menutouch::SOURCE_TOUCH ? 1 : 0;
}

// ---- the map screen's pan and pinch (TouchControlsView, main.c's nativeMapGesture) ----
// Summed until the map's input handler takes them (Frontend.cpp's SCR_MAP case, PortTakeMapGesture): a pan in
// 0..1 view fractions, a zoom as the product of the pinch's span ratios around its latest centre
static pthread_mutex_t s_mapGestureLock = PTHREAD_MUTEX_INITIALIZER;
static float s_mapPanX, s_mapPanY, s_mapZoom = 1.0f, s_mapZoomX = 0.5f, s_mapZoomY = 0.5f;
static bool s_mapGesturePending;

extern "C" void PortMapGesture(float dx, float dy, float zoom, float cx, float cy)
{
    pthread_mutex_lock(&s_mapGestureLock);
    s_mapPanX += dx;
    s_mapPanY += dy;
    if (zoom > 0.0f && zoom != 1.0f) {
        s_mapZoom *= zoom;
        s_mapZoomX = cx;
        s_mapZoomY = cy;
    }
    s_mapGesturePending = true;
    pthread_mutex_unlock(&s_mapGestureLock);
}

extern "C" int PortTakeMapGesture(float *dx, float *dy, float *zoom, float *cx, float *cy)
{
    pthread_mutex_lock(&s_mapGestureLock);
    int had = s_mapGesturePending ? 1 : 0;
    *dx = s_mapPanX;
    *dy = s_mapPanY;
    *zoom = s_mapZoom;
    *cx = s_mapZoomX;
    *cy = s_mapZoomY;
    s_mapPanX = s_mapPanY = 0.0f;
    s_mapZoom = 1.0f;
    s_mapGesturePending = false;
    pthread_mutex_unlock(&s_mapGestureLock);
    return had;
}

// A cutscene, for the overlay to step aside: the game's own (CCutsceneMgr) and the scripts' cinematic ones, which
// switch the widescreen borders on (SWITCH_WIDESCREEN 02A3: DYOM's cutscenes, a mission's intro). Not in a menu
// v1.0.0 (v46): DYOM's editor camera screen (CUTHLP / CACHLP via PRINT_HELP_FOREVER 0512) switches widescreen on with
// an active permanent help box (CHud::ZONE_ON + CHud__HelpMessagePermanence), whereas a finished temporary PRINT_HELP
// (DYOMIN1/2/3) leaves stale bytes in CHud::m_HelpMessage[] at ZONE_OFF; only an active permanent help box or open
// script menu suppresses CUTSCENE (SKIP) during widescreen.
extern bool8 CHud__HelpMessagePermanence;

void PortDyomRecoveryDescribe(char *out, int size);  // v1.1.0 (55) P01a: dyom_recovery.cpp

static bool PortDyomEditorShown(void)
{
    bool helpActive = PortDyomHelpActive(CHud::m_HelpMessageState, CHud::ZONE_ON, CHud__HelpMessagePermanence != 0,
                                         CHud::m_HelpMessageToPrint);
    return PortDyomEditorActive(gGameState == GS_PLAYING_GAME, FrontEndMenuManager.m_field5c != 0,
                                CGame::bMissionPackGame != 0, CCutsceneMgr::IsCutsceneRunning() != 0,
                                TheCamera.m_WideScreenOn != 0, helpActive, CMenuSystem::NumMenusInUse());
}

// v1.0.0 (v41, v46): the editor's camera placing screen (CUTHLP: "Use Cursor keys to rotate the camera",
// PED_FIREWEAPON moves it, PED_JUMPING its height), not DYOM's menus, not typing, and not actor-follow browsing
// (CACHLP needs D-pad Y/N). The overlay gives it GTA Mobile's DYOM_CAM set (state bit 8192)
static bool PortDyomCamEditorShown(void)
{
    return PortDyomCamEditorActive(PortDyomEditorShown(), CMenuSystem::NumMenusInUse(), PortIsDyomTyping() != 0,
                                   CHud::m_HelpMessageToPrint);
}

static bool PortCutsceneShown(void)
{
    return PortCutsceneActive(gGameState == GS_PLAYING_GAME, FrontEndMenuManager.m_field5c != 0,
                              CCutsceneMgr::IsCutsceneRunning() != 0, TheCamera.m_WideScreenOn != 0,
                              PortDyomEditorShown());
}

extern "C" int PortIsCutscene(void) { return PortCutsceneShown() ? 1 : 0; }

// v1.0.0: the Display menu's LAYAR LEBAR was switched (Frontend.cpp): the aspect, the Hor+ FOV and the HUD's scale follow
// at once, and the launcher keeps the choice (GameActivity saves KEY_WIDESCREEN on message 0x8005)
void PortWidescreenMenuToggled(bool on)
{
    PortSetWidescreenLive(on);
    CDraw::CalculateAspectRatio();
#if defined(__ANDROID__)
    SDL_AndroidSendMessage(0x8005, on ? 1 : 0);
#endif
}

// v1.0.0 Auto Aim: on unless the launcher says GTASA_PORT_AUTO_AIM=0; the in-game settings switch it live
static int s_autoAim = -1;

bool PortAutoAimEnabled()
{
    int on = __atomic_load_n(&s_autoAim, __ATOMIC_ACQUIRE);
    if (on < 0) {
        const char *value = getenv("GTASA_PORT_AUTO_AIM");
        on = !(value && strcmp(value, "0") == 0);
        __atomic_store_n(&s_autoAim, on, __ATOMIC_RELEASE);
        fprintf(stderr, "[gtaind] auto aim: %s\n", on ? "on" : "off");
    }
    return on != 0;
}

void PortSetAutoAimEnabled(bool on)
{
    if (PortAutoAimEnabled() != on)
        fprintf(stderr, "[gtaind] auto aim: %s (live)\n", on ? "on" : "off");
    __atomic_store_n(&s_autoAim, on ? 1 : 0, __ATOMIC_RELEASE);
}

// v1.0.0: the overlay's JNI (android/app/src/main/cpp/main.c is C)
extern "C" void PortJniSetSafeInsets(float left, float right, float top, float bottom)
{
    PortSetSafeInsets(left, right, top, bottom);
}
extern "C" void PortJniRequestWidescreen(int on) { PortRequestWidescreen(on != 0); }
extern "C" void PortJniSetAutoAim(int on) { PortSetAutoAimEnabled(on != 0); }
extern "C" int PortJniAutoAim(void) { return PortAutoAimEnabled() ? 1 : 0; }

// The scripts' minigame flag (SET_MINIGAME_IN_PROGRESS, 0x09BD): the dance floor and
// Life's a Beach's dance challenge set it while they read the left stick with
// GET_POSITION_OF_ANALOGUE_STICKS (0x0494). window_sdl2.cpp turns the touch D-pad
// into that stick for as long as it is set, so the overlay's arrows play the game.
extern "C" bool PortMiniGameInProgress(void)
{
    return CTheScripts::bMiniGameInProgress != 0;
}

// v1.0.1: one of the button minigames that set 09BD is running (play_policy.h's PortPsMinigameScriptName: not the
// shops, whose own menus have the D-pad bar, nor the cranes, which need both sticks)
#if defined(__ANDROID__)
extern "C" int PortTakeGameOption(int item);
static void ApplyPlayerSkin(int id)
{
    CPlayerPed *ped = FindPlayerPed();
    if (!ped || !ped->IsAlive() || FindPlayerVehicle(0) || !ped->GetRwObject() || CStreaming::IsStreamingDisabled()
        || (id != 0 && id < 7) || id > 311 || id == ped->m_nModelIndex)
        return;
    CBaseModelInfo *info = CModelInfo::GetModelInfo(id);
    if (!info || info->GetModelType() != MI_TYPE_PED) return;
    // Mirrors the guarded SET_PLAYER_MODEL path. Never tear down the old clump before validation.
    if (!info->GetRwObject()) {
        CStreaming::RequestModel(id, STRFLAG_FORCE_LOAD);
        CStreaming::LoadAllRequestedModels(false);
    }
    if (!info->GetRwObject()) {
        fprintf(stderr,"[skin] native picker: no clump for %d\n", id);
        return;
    }
    const auto group = ped->m_motionAnimGroup;
    ped->DeleteRwObject();
    ped->m_nModelIndex = -1;
    ped->SetModelIndex(id);
    ped->m_motionAnimGroup = group;
    fprintf(stderr,"[skin] native picker: applied %d\n", id);
}
static void ApplyLauncherOptions()
{
    int width = PortTakeGameOption(0), fill = PortTakeGameOption(1);
    if (width >= 80 && width <= 135) {
        __atomic_store_n(&display_tuning::LiveWidth(),width,__ATOMIC_RELAXED);
        CDraw::CalculateAspectRatio();
    }
    if (fill >= 0 && fill <= 100)
        __atomic_store_n(&display_tuning::LiveFill(),fill,__ATOMIC_RELAXED);
    int weather = PortTakeGameOption(2), minutes = PortTakeGameOption(3), skin = PortTakeGameOption(4);
    if (gGameState != GS_PLAYING_GAME || PortCutsceneShown() || CLoadingScreen::IsActive()) return;
    if (weather == 0) PortSvcReleaseWeather();
    else if (weather > 0 && weather <= 20) PortSvcForceWeather(weather-1);
    if (minutes >= 0 && minutes < 1440) PortSvcSetClock(minutes/60,minutes%60);
    if (skin >= 0) ApplyPlayerSkin(skin);
}
#endif

extern "C" bool PortPoolControlsActive()
{
    if (gGameState != GS_PLAYING_GAME || FrontEndMenuManager.m_field5c) return false;
    // Called only on the game thread. Don't walk the list on every key poll.
    static unsigned frame = ~0u;
    static bool active;
    if (frame != CTimer::m_FrameCounter) {
        frame = CTimer::m_FrameCounter;
        active = false;
        for (CRunningScript *s=CTheScripts::pActiveScripts; s; s=s->pNext)
            if (PortPoolPlayer(s->ScriptName)) { active = true; break; }
    }
    return active;
}

static bool PortButtonMinigameRunning(void)
{
    for (CRunningScript *script = CTheScripts::pActiveScripts; script; script = script->pNext)
        if (PortPsMinigameScriptName(script->ScriptName))
            return true;
    return false;
}

// v1.0.1: which stick the touch D-pad pushes too (window_sdl2.cpp's PortPadGetState, on the game's thread as the
// pad is read): the right one for LOWGAME's beat in a vehicle (Lowrider, Cesar Vialpando), the left one for the
// minigame flag (as before) or a beat on foot (DANCE)
extern "C" int PortDpadStickTarget(void)
{
    bool playing = gGameState == GS_PLAYING_GAME && !FrontEndMenuManager.m_field5c;
    bool beat = playing && AudioEngine.IsBeatInfoPresent();
    if (playing && PortPoolControlsActive()) return PORT_DPAD_STICK_LEFT;
    return PortDpadStickTargetFor(CTheScripts::bMiniGameInProgress != 0, beat, playing && FindPlayerVehicle(0) != NULL);
}

// Whether the game is waiting for the player's yes/no answer to a conversation.
// The PC pad answers it with D-pad right (yes) and left (no); the touch overlay
// shows those two arrows as YES/NO while this is true.
static bool PortConversationPrompt()
{
    for (int i = 0; i < NUM_CONVERSATIONS; i++) {
        CConversationForPed &conversation = CConversations::m_aConversations[i];
        if (!conversation.m_pPed || !conversation.m_bEnabled)
            continue;
        if (conversation.m_Status != CConversationForPed::STATUS_PED_SPEAKING &&
            conversation.m_Status != CConversationForPed::STATUS_WAITINGFORINPUT)
            continue;
        if (conversation.m_CurrentNode < 0 || conversation.m_CurrentNode >= NUM_CONVERSATION_NODES)
            continue;
        const CConversationNode &node = CConversations::m_aNodes[conversation.m_CurrentNode];
        if (node.m_NodeYes >= 0 || node.m_NodeNo >= 0)
            return true;
    }
    return false;
}

// The minimap's tap, as mobile San Andreas has: a touch on the radar sets the
// waypoint, and a second one clears it. The UI thread only records the point
// (PortRadarTap, main.c's JNI); the game thread places the blip in PortRadarTick,
// next to the radar state it changes.
static volatile float s_radarTapX, s_radarTapY;  // 0 to 1 across the screen
static volatile int s_radarTapPending;

extern "C" void PortRadarTap(float x, float y)
{
    s_radarTapX = x;
    s_radarTapY = y;
    __atomic_store_n(&s_radarTapPending, 1, __ATOMIC_SEQ_CST);
}

// The game calls this once a frame, after the scripts and the game logic
// (Core/Game.cpp, next to PortMissionTick).
extern "C" void PortRadarTick(void)
{
    if (!__atomic_exchange_n(&s_radarTapPending, 0, __ATOMIC_SEQ_CST))
        return;

    // the map screen has its own cursor and waypoint button, and a menu or a
    // load must not take a stray tap
    if (FrontEndMenuManager.m_MainMenu || FrontEndMenuManager.DisplayingMap || CLoadingScreen::IsActive())
        return;

    // the radar disc, as CRadar::TransformRadarPointToScreenSpace draws it in the HUD (whose proportions the
    // widescreen fix changes)
    PortHudBegin();
    float width = SCALE_HUD_X(RADAR_WIDTH);
    float height = SCALE_HUD_Y(RADAR_HEIGHT);
    float centreX = 0.5f * width + SCALE_HUD_X(RADAR_LEFT);
    float centreY = HUD_BOTTOM_Y(RADAR_TOP_FROM_BOTTOM) + 0.5f * height;
    float screenX = s_radarTapX * RsGlobal.screenWidth;
    float screenY = s_radarTapY * RsGlobal.screenHeight;
    CVector2D radarPt((screenX - centreX) / (0.5f * width), (centreY - screenY) / (0.5f * height));
    PortHudEnd();

    // v1.1.0 (56) P08: the minimap's own shape (radar_shape.h): a round radar's corners take no tap, a square's do
    if (!PortRadarOnRadar(radarPt.x, radarPt.y))
        return;  // not on the minimap

    CRadar::LimitRadarPoint(radarPt);
    CVector2D world;
    CRadar::TransformRadarPointToRealWorldSpace(world, radarPt);

    if (FrontEndMenuManager.m_field2c) {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
        CRadar::ClearBlip(FrontEndMenuManager.m_field2c);
        FrontEndMenuManager.m_field2c = 0;
        fprintf(stderr, "radar: waypoint cleared at the minimap\n");
    } else {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
        FrontEndMenuManager.m_field2c =
            CRadar::SetCoordBlip(BLIPTYPE_COORDS, CVector(world.x, world.y, 0.0f), 0, BLIPDISPLAY_BLIPONLY, "CODEWAY");
        CRadar::SetBlipSprite(FrontEndMenuManager.m_field2c, RADAR_SPRITE_WAYPOINT);
        fprintf(stderr, "radar: waypoint at %.1f %.1f\n", world.x, world.y);
    }
}

#if defined(__ANDROID__)
// GameActivity's onPause and onResume (main.c's JNI), on the UI thread. The render
// queue's thread must let go of the GL context before Android destroys the window's
// surface, and take the new surface when the activity comes back: a context left
// bound to the destroyed surface draws into nothing, and the game shows black.
extern "C" int IsAndroidPaused;
extern "C" int AndroidPausedAck;
extern "C" int skipFrame;
// the render queue (glue/rwmbr_os.cpp): wakes its thread from its wait
void PortRenderQueueWake();
// v1.0.4 (v54): the render queue thread's lifecycle (rq/RenderQueue.cpp, render_lifecycle.h)
extern "C" int PortRenderLifecycleState(void);
extern "C" int PortRenderQueueThreadAlive(void);
extern "C" unsigned PortRenderQueueRequestPauseGen(void);
extern "C" unsigned PortRenderQueuePauseAckGen(void);
extern "C" unsigned PortRenderQueueNextSurfaceGen(void);
extern "C" unsigned PortRenderQueueSurfaceGen(void);

extern "C" void PortAndroidActivityPaused(int paused)
{
    PortCleoHold(PORT_CLEO_PAUSE_APP, paused);
    PortSessionBackground(paused);  // v1.1.0 (55) P08: a kill from here on is Android's
    static int pauseTelemetryLines;
    if (paused)
    {
        // a backgrounded app is a real pause: a chat focus lock is over
        windowFocusIgnored = FALSE;
        const unsigned long long startNs = PortNanoseconds();
        const unsigned targetGen = PortRenderQueueRequestPauseGen();
        __atomic_store_n(&IsAndroidPaused, 1, __ATOMIC_SEQ_CST);
        PortRenderQueueWake();

        // EOL 73 P04: do not stall UI thread if render thread hasn't started yet or already exited/failed.
        bool acked = false;
        if (!PortRenderQueueThreadAlive() || PortRenderLifecycleState() == PORT_RQ_FAILED)
        {
            acked = true;
        }
        else
        {
            // Bounded wait (up to 500 ms, 2 ms poll granularity) for the matching pause generation ack.
            for (int i = 0; i < 250; i++)
            {
                if (!PortRenderQueueThreadAlive() || PortRenderLifecycleState() == PORT_RQ_FAILED ||
                    (int)(PortRenderQueuePauseAckGen() - targetGen) >= 0)
                {
                    acked = true;
                    break;
                }
                usleep(2000);
            }
        }
        const unsigned ackMs = (unsigned)((PortNanoseconds() - startNs) / 1000000ull);
        if (!acked)
        {
            static int ackTimeouts;
            if (ackTimeouts++ < 8)
                PortLogf("[rq-life] ", "pause timeout gen=%u surfaceGen=%u wait=%ums state=%s alive=%d",
                         targetGen, PortRenderQueueSurfaceGen(), ackMs,
                         PortRqStateName(PortRenderLifecycleState()), PortRenderQueueThreadAlive());
        }
        else if (pauseTelemetryLines < 16)
        {
            pauseTelemetryLines++;
            PortLogf("[rq-life] ", "paused gen=%u surfaceGen=%u ack=%ums state=%s alive=%d",
                     targetGen, PortRenderQueueSurfaceGen(), ackMs,
                     PortRqStateName(PortRenderLifecycleState()), PortRenderQueueThreadAlive());
        }
    }
    else
    {
        // the game itself is foreground again even if the window's focus event is late:
        // the loop draws only while ForegroundApp is set
        const unsigned surfaceGen = PortRenderQueueNextSurfaceGen();
        ForegroundApp = TRUE;
        __atomic_store_n(&IsAndroidPaused, 0, __ATOMIC_SEQ_CST);
        // the first frame back is not presented (the surface was just recreated)
        skipFrame = 1;
        PortRenderQueueWake();
        if (pauseTelemetryLines < 16)
        {
            pauseTelemetryLines++;
            PortLogf("[rq-life] ", "resumed surfaceGen=%u state=%s alive=%d",
                     surfaceGen, PortRqStateName(PortRenderLifecycleState()), PortRenderQueueThreadAlive());
        }
    }
}
#endif

// ---- the entry point: osw.cpp's WinMain ----

// $GTASA_PORT_RATE: once a real second in play, the frames drawn and how far the game's clock went in that second
// (CTimer::m_snTimeInMilliseconds, clipped as the world sees it, and the unclipped one), to tell a low frame rate from
// a clock that runs slow (#4645)
bool portRateTrace;
unsigned long long portRateQueueWait, portRateCdWait, portRateCdBytes;
unsigned portRateQueueFlushes, portRateQueueFinishes, portRateCdReads;

unsigned long long PortNanoseconds()
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return now.tv_sec * 1000000000ull + now.tv_nsec;
}

// v1.1.0 (56) P11: a syscall (no vDSO), so its callers ask the wall clock first
unsigned long long PortThreadNanoseconds()
{
    struct timespec now;
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &now) != 0)
        return PortNanoseconds();
    return now.tv_sec * 1000000000ull + now.tv_nsec;
}

// a frame of 100 ms or longer, real time (the time step can't tell: it's 0 in the menu, clipped in play): what the
// main thread waited on in it, the render queue's thread and the CD stream, and how much it read (#4681)
static void TraceLongFrame(bool afterAway)
{
    static unsigned long long frameStart, queueWait, cdWait, cdBytes;
    static unsigned queueFlushes, queueFinishes, cdReads;
    unsigned long long now = PortNanoseconds();
    if (frameStart && !afterAway && now - frameStart >= 100000000ull)
        fprintf(stderr,
                "rate: long frame %.0f ms%s: waited %.0f ms on the render queue (%u flushes, %u finishes), %.0f ms on "
                "the CD stream (%u reads, %.0f KB)\n",
                (now - frameStart) / 1e6, FrontEndMenuManager.m_field5c ? " in the menu" : "",
                (portRateQueueWait - queueWait) / 1e6, portRateQueueFlushes - queueFlushes,
                portRateQueueFinishes - queueFinishes, (portRateCdWait - cdWait) / 1e6, portRateCdReads - cdReads,
                (portRateCdBytes - cdBytes) / 1024.0);
    frameStart = now;
    queueWait = portRateQueueWait;
    queueFlushes = portRateQueueFlushes;
    queueFinishes = portRateQueueFinishes;
    cdWait = portRateCdWait;
    cdReads = portRateCdReads;
    cdBytes = portRateCdBytes;
}

// the rate trace's time with the window away (unfocused): since when (0 while it's there), and how long it was away
// in all since the last rate line
static unsigned long long windowAwaySince, windowAway;

static void TraceGameRate()
{
    static uint64 start;
    static uint32 frames, gameStart, nonClippedStart;
    // while the window is away osw.cpp's loop draws nothing (WinMain sleeps 100 ms a turn), and the game opens its
    // menu when it's back (CGame::InitAfterLostFocus): said as such, and the second it fell in started again, rather
    // than counted as a second of a few frames (the user's single-digit "fps" in the menu, #4681)
    bool afterAway = windowAway != 0;
    if (afterAway) {
        if (start)
            fprintf(stderr, "rate: the window was away %.1f s (no frames drawn while it is, as on PC)\n",
                    windowAway / 1e9);
        windowAway = 0;
        start = 0;
    }
    // each frame's length (its unclipped time step) by Idle's MIN_FRAME_TIME of 14 ms: under 2 ms, 2-14 ms, 14 ms or
    // longer (#4654)
    static uint32 lastFrame, shortFrames, midFrames, longFrames;
    if (CTimer::m_FrameCounter != lastFrame) {
        lastFrame = CTimer::m_FrameCounter;
        TraceLongFrame(afterAway);
        float frameMs = CTimer::ms_fTimeStepNonClipped * 20.0f;
        if (frameMs < 2.0f)
            shortFrames++;
        else if (frameMs < 14.0f)
            midFrames++;
        else
            longFrames++;
    }
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    if (!start) {
        start = now.QuadPart;
        gameStart = CTimer::m_snTimeInMilliseconds;
        nonClippedStart = CTimer::m_snTimeInMillisecondsNonClipped;
        frames = CTimer::m_FrameCounter;
        return;
    }
    double real = (now.QuadPart - start) / 1e9;
    if (real < 1.0)
        return;
    fprintf(stderr, "rate: %.1f fps, game clock %.0f ms (unclipped %.0f) a real second, timestep %.3f\n",
            (CTimer::m_FrameCounter - frames) / real, (CTimer::m_snTimeInMilliseconds - gameStart) / real,
            (CTimer::m_snTimeInMillisecondsNonClipped - nonClippedStart) / real, CTimer::ms_fTimeStep);
    fprintf(stderr, "rate: frames under 2 ms %u, 2-14 ms %u, 14 ms or longer %u\n", shortFrames, midFrames,
            longFrames);
    shortFrames = midFrames = longFrames = 0;
    start = now.QuadPart;
    gameStart = CTimer::m_snTimeInMilliseconds;
    nonClippedStart = CTimer::m_snTimeInMillisecondsNonClipped;
    frames = CTimer::m_FrameCounter;
}

// The frame rate the on-screen counter shows (GameActivity): the frames drawn in the
// last real second, sampled by the loop. 0 until a second has passed.
static int frameRate;

extern "C" int PortFrameRate(void) { return __atomic_load_n(&frameRate, __ATOMIC_RELAXED); }

extern "C" void PortCleoTakeTiming(unsigned long long *ns, unsigned int *ticks);  // cleo.cpp
extern "C" void PortCleoTopScripts(char *out, int size, unsigned int ticks);  // cleo.cpp
extern "C" unsigned int PortCleoTakeHudPastBudget(void);  // cleo.cpp
void PortCleoPathCacheStats(unsigned long long *hits, unsigned long long *misses, bool reset);  // cleo_path.cpp
#include "perf_tuning.h"

const char *PortRendererDescription();  // rwmbr_os.cpp
bool PortRendererFxaa();                // rwmbr_os.cpp

// v1.1.0 (56) P11B: what decides the picture's brightness, once a start (docs/GRAPHICS_PARITY.md): the preset's
// passes, the brightness and its gamma ramp (the present pass's own line follows from the renderer), and the
// timecyc.dat the game reads (a modloader pack's first), told apart from GTA EI v7.1's by its SHA-256
static void GraphicsParityStartLine()
{
    static bool done;
    if (done)
        return;
    done = true;
    const char *mod = PortModLoaderFile("data\\timecyc.dat");
    std::string file = mod ? std::string(mod) : ResolvePath("data\\timecyc.dat");
    char sha[65] = "";
    bool hashed = gtaind_sha256::FileHex(file.c_str(), sha, 1ul << 20);
    const char *which = !hashed ? "tidak terbaca"
                        : !strcasecmp(sha, graphics_parity::kEiTimecycSha256) ? "GTA EI v7.1"
                                                                             : "bukan milik GTA EI v7.1";
    const char *preset = getenv("GTASA_PORT_GFX_PRESET");
    int brightness = FrontEndMenuManager.m_field3c;
    fprintf(stderr, "[graphics-parity] start: preset %s, post-fx %s, colour filter %s, reflections %s, FXAA %s, "
                    "renderer %s, video mode %dx%d, gamma ramp %s, brightness %d (exponent %.3f, ambient x%.2f), "
                    "timecycle %s%s (%s, %.12s), car specular %s, context %u\n",
            preset && *preset ? preset : "default", PortPerfPostFx() ? "on" : "off",
            PortPerfPostFx() ? "full" : PortPerfColorFilter() ? "copy-free" : "off (KENTANG: no timecycle grade)",
            PortPerfReflections() ? "on" : "off", PortRendererFxaa() ? "on" : "off", PortRendererDescription(),
            (int)RsGlobal.screenWidth, (int)RsGlobal.screenHeight, gamma.m_field0 ? "on" : "off (no device)",
            brightness, graphics_parity::RampExponent(brightness), graphics_parity::AmbientMult(brightness),
            mod ? "modloader " : "", file.c_str(), which, hashed ? sha : "-",
#if defined(GTA_FIXES)
            "separate slot, adjustable PC fill",
#else
            "PC (0.25 diffuse, 0.75 ambient)",
#endif
            PortWindowGLContextGeneration());
    const int fill = PortPerfReflections() ? display_tuning::CarFill() : 0;
    fprintf(stderr, "[display] widescreen=%d width=%d%% car_fill=%d%% effective=%d%% ambient=%.3f diffuse=%.3f\n",
            (int)PortWidescreenEnabled(), display_tuning::WorldWidth(), display_tuning::CarFill(), fill,
            display_tuning::Ambient(fill), display_tuning::Diffuse(fill));
}

// Every 30 s of play, one line for the phone tests: the frame rate, what the CLEO scripts took of each frame (and
// the three that ran the most commands), and the streamer's memory and evictions
static void PerfLine(double seconds, uint32 frames)
{
    static double sum;
    static uint32 count;
    sum += seconds;
    count += frames;
    if (sum < 30.0)
        return;
    unsigned long long cleoNs;
    unsigned int ticks;
    PortCleoTakeTiming(&cleoNs, &ticks);
    char top[160];
    PortCleoTopScripts(top, sizeof(top), ticks);
    CStreaming::PortEvictions evictions;
    CStreaming::PortTakeEvictions(&evictions);
    unsigned long long pathHits, pathMisses;
    PortCleoPathCacheStats(&pathHits, &pathMisses, true);
    unsigned int hudPastBudget = PortCleoTakeHudPastBudget();
    CRenderer::PortRenderStats render;
    CRenderer::PortTakeRenderStats(&render);
    char stuck[256];
    CStreaming::PortStuckRequests(stuck, sizeof(stuck), 2000);
    // v1.0.4 (v54): the streamer's counters and latencies (stream_telemetry.h), taken every line so they cover it
    static char streamLines[2048];
    CStreaming::PortTakeStreamLines(streamLines, sizeof(streamLines));
    if (count > 0 && sum >= 1.0 && gGameState == GS_PLAYING_GAME) {
        fprintf(stderr, "[perf] %.1f fps, %.1f ms a frame, CLEO %.2f ms a frame (%u ticks), streaming %d of %u MB\n",
                count / sum, sum * 1000.0 / count, ticks ? cleoNs / 1e6 / ticks : 0.0, ticks,
                (int)(CStreaming::PortMemoryUsed() / (1024 * 1024)),
                (unsigned)(CStreaming::ms_memoryAvailable / (1024 * 1024)));
        fprintf(stderr, "[perf] streaming evictions in %.0f s: %u models freed for space, %u times objects behind the "
                "camera dropped, %u objects dropped for a full list; catch-up %u extra loads in %u frames; CLEO "
                "busiest (commands a tick): %s\n",
                sum, evictions.modelsFreed, evictions.behindCamera, evictions.listFull, evictions.catchUpLoads,
                evictions.catchUpFrames, top[0] ? top : "none");
        fprintf(stderr, "[perf] CLEO file lookups: %llu cached, %llu scanned; HUD script runs past the budget: %u\n",
                pathHits, pathMisses, hudPastBudget);
        // phase 7D: where a frame's time goes (perf_tuning.cpp), and the GRAPHICS knobs it ran with
        double logicMs, renderMs, swapMs;
        // Phase v44: since the last line, the render queue's flushes (each a wait for the queue's thread) and the
        // entities the full alpha list refused
        static unsigned lastQueueFlushes, lastAlphaDropped;
        const unsigned queueFlushes = gPortQueueFlushes - lastQueueFlushes;
        const unsigned alphaDropped = gPortAlphaDropped - lastAlphaDropped;
        lastQueueFlushes = gPortQueueFlushes;
        lastAlphaDropped = gPortAlphaDropped;
        if (PortPerfTakeFrameSplit(&logicMs, &renderMs, &swapMs) > 0)
            fprintf(stderr, "[perf] frame split: logic %.1f ms, render %.1f ms, swap %.1f ms; %d textures capped; "
                    "rqFlushes %u, alphaDrop %u\n",
                    logicMs, renderMs, swapMs, PortPerfCappedTextures(), queueFlushes, alphaDropped);
        PortPerfLogOnce();
        // phase 7B: whether the streamer and the render lists keep up (Jefferson's LODs, the west-facing pop-out)
        // phase 7C: the requests as the purge found them (the list "now" is what the purge left), what it kept, what
        // was thrown away before a read, and the frames the scene was requested past the renderer's loading priority
        fprintf(stderr, "[perf] streaming requests %d before purge (peak %d), %d after it, %d at most; purge kept %u; "
                "big-model loads %u; conversions refused %u, %u dropped before read; priority fairness %u frames; "
                "render lists at most %d entities, %d LODs, %d LOD-list (of %d/%d/%d), %u dropped full; occlusion "
                "hid buildings %u times; requested over 2 s: %s\n",
                (int)evictions.pendingBeforePurge, (int)evictions.pendingBeforePurgePeak,
                (int)CStreaming::PortRequestsPending(), (int)evictions.pendingPeak, evictions.purgeKept,
                evictions.bigModelLoads, evictions.convertFailed, evictions.droppedBeforeRead,
                evictions.priorityFairFrames, (int)render.peakEntities, (int)render.peakLods, (int)render.peakLodList,
                MAX_VISIBLE_ENTITY_PTRS, MAX_VISIBLE_LOD_PTRS, PORT_LOD_LIST_SIZE, render.dropped,
                render.occludedBuildings, stuck[0] ? stuck : "none");
        if (streamLines[0])
            fputs(streamLines, stderr);
    }
    sum = 0;
    count = 0;
}

// The frame counter is the game's: loading a save puts back the one it was saved with (CGenericGameStorage) and a
// new game zeroes it (CTimer::Initialise). Fix 3 counted frames as now minus then in uint32, so a counter that went
// back wrapped to some 4 billion frames: "[perf] 141167538.8 fps" is 2^32 frames over the 30.4 s window. A sample
// whose counter went back, or ran more than 1000 frames a second, starts the count again instead
static bool FrameCountSane(uint32 then, uint32 now, double seconds)
{
    return now >= then && (double)(now - then) <= seconds * 1000.0;
}

// [lod-watch]: for the first 60 s of play, and again after each cutscene, every 5 s: the buildings within 60 m of the
// player that have a LOD and still do not show their HD mesh, with what the streamer and the renderer know of each.
// Silent when there are none, so a clean start prints nothing
static uint32 s_lodWatchFrom;  // the unclipped clock when the window opened, 0 for none
static uint32 s_lodWatchNext;

extern "C" void PortNoteCutsceneEnded(void)
{
    s_lodWatchFrom = CTimer::m_snTimeInMillisecondsNonClipped | 1;
    s_lodWatchNext = s_lodWatchFrom + 5000;
}

// Phase 7G: set by CutsceneMgr_overlay.cpp once DeleteCutsceneData's tidy-up has freed the scene's RwObjects; taken by
// TeleportWatchTick, which reloads the scene once without the 150 m test (Jefferson after the intro: the dark-screen
// jump's LoadScene ran at the same spot just before the wipe, so the spot no longer counted as far)
static bool s_cutCleanupPending;

extern "C" void PortNoteCutsceneCleanedUp(void)
{
    s_cutCleanupPending = true;
}

// Keep transitions pending across cutscenes, blocked streaming, and loading screens.
// Early recovery is one-shot relative to the last successful full scene load.
static bool TeleportWatchTick(bool enteredGame)
{
    static CVector last, loaded;
    static bool haveLast, haveLoad, spawn, disabled, cut, resumePending, cutPending;
    static unsigned previousClock;
    unsigned now = CTimer::m_snTimeInMilliseconds;
    if (enteredGame || now < previousClock || gGameState != GS_PLAYING_GAME) {
        haveLast = haveLoad = disabled = cut = resumePending = cutPending = false;
        spawn = now < 30000;
    }
    previousClock = now;
    if (gGameState != GS_PLAYING_GAME) return false;
    bool intro = CCutsceneMgr::IsCutsceneProcessing() || PortCutsceneShown();
    bool off = CStreaming::IsStreamingDisabled();
    resumePending = now < 30000 && (resumePending || (disabled && !off));
    cutPending = now < 30000 && (cutPending || (cut && !intro));
    cut = intro;
    disabled = off;
    if (FindPlayerPed() && s_cutCleanupPending &&
        PortCleanupLoadDue(true, CGame::currArea == AREA_MAIN_MAP, off, intro, FrontEndMenuManager.m_field5c,
                           CLoadingScreen::IsActive())) {
        CVector at = FindPlayerCoors();
        fprintf(stderr, "[lod-watch] post-cutscene cleanup at %.0f %.0f %.0f: LoadScene (area=%d, streaming=on)\n",
                at.x, at.y, at.z, (int)CGame::currArea);
        s_cutCleanupPending = false;
        cutPending = false;
        loaded = last = at;
        haveLoad = haveLast = true;
        spawn = false;
        CStreaming::LoadScene(at);
        return true;
    }
    // Phase 7H: once a game, when the player first has control (no cutscene, a clear screen, controls on): one full
    // LoadScene if the LOD watch still sees LODs standing in for buildings within 60 m (v37's Jefferson after the
    // intro: every load before that ran while the intro's scene was still on)
    static bool firstControlDone;
    if (enteredGame)
        firstControlDone = false;
    if (FindPlayerPed() &&
        PortFirstControlLoadDue(firstControlDone, intro, TheCamera.GetScreenFadeStatus() == CLEAR_SCREEN,
                                CPad::GetPad(0)->DisablePlayerControls == 0, CGame::currArea == AREA_MAIN_MAP, off,
                                FrontEndMenuManager.m_field5c, CLoadingScreen::IsActive())) {
        firstControlDone = true;
        char text[1024];
        CVector at = FindPlayerCoors();
        int lods = CStreaming::PortLodWatch(text, sizeof(text), at, 60.0f);
        fprintf(stderr, "[lod-watch] first control at %.0f %.0f %.0f: %d LOD(s) within 60 m%s\n", at.x, at.y, at.z,
                lods, lods > 0 ? ": LoadScene" : "");
        if (lods > 0) {
            loaded = last = at;
            haveLoad = haveLast = true;
            spawn = false;
            CStreaming::LoadScene(at);
            return true;
        }
    }
    if (!FindPlayerPed() || FrontEndMenuManager.m_field5c || CLoadingScreen::IsActive() ||
        CGame::currArea != AREA_MAIN_MAP || off || (intro && (spawn || now < 30000)))
        return false;
    CVector pos = FindPlayerCoors();
    bool jumped = haveLast && (CVector2D(pos) - CVector2D(last)).Magnitude() > 150.0f;
    bool far = !haveLoad || (CVector2D(pos) - CVector2D(loaded)).Magnitude() > 150.0f;
    last = pos;
    haveLast = true;
    bool resumed = far && resumePending, finished = far && cutPending;
    resumePending = cutPending = false;
    if (!jumped && !spawn && !resumed && !finished) return false;
    bool dark = TheCamera.GetScreenFadeStatus() == DARK_SCREEN;
    bool fade = TheCamera.GetFadingDirection() == FADING_IN;
    bool full = PortTeleportWantsFullLoad(spawn, dark, fade, resumed, finished);
    const char *reason = resumed ? "SWITCH_STREAMING on" : finished ? "cutscene end" : spawn ? "new game spawn" :
                         dark ? "jump DARK_SCREEN" : fade ? "jump FADE_IN" : "visible jump";
    fprintf(stderr, "[lod-watch] %s at %.0f %.0f %.0f: %s\n", reason, pos.x, pos.y, pos.z,
            full ? "LoadScene" : "LoadSceneCollision");
    spawn = false;
    if (full) {
        loaded = pos;
        haveLoad = true;
        CStreaming::LoadScene(pos);
    } else CStreaming::LoadSceneCollision(pos);
    return true;
}

// in play, 0 while the third-person camera reads the mouse (window_sdl2.cpp then turns a physical pad's right stick
// into mouse motion, pad_filter.h's PortPadUseMouse), 1 when it reads the pad's sticks; -1 in a menu. Phase 7G: from
// CCamera::m_bUseMouse3rdPerson, not m_ControlMethod, which is the joypad again so the pad's buttons are PC's joypad
// table (7F's mouse-and-keyboard mode kept the stick's camera only by way of this)
int PortCameraMethod()
{
    return gGameState == GS_PLAYING_GAME && !FrontEndMenuManager.m_field5c ?
           (CCamera::m_bUseMouse3rdPerson ? 0 : 1) : -1;
}

// Phase 7G: the cellphone's ring, as the scripts play it (script4.cpp's LOAD_MISSION_AUDIO / PLAY_MISSION_AUDIO)
static int s_missionAudioSound[8];
static unsigned s_phoneRingAt;

extern "C" void PortNoteMissionAudioLoad(int slot, int sound)
{
    if (slot >= 0 && slot < (int)(sizeof(s_missionAudioSound) / sizeof(s_missionAudioSound[0])))
        s_missionAudioSound[slot] = sound;
}

extern "C" void PortNoteMissionAudioPlay(int slot)
{
    if (slot >= 0 && slot < (int)(sizeof(s_missionAudioSound) / sizeof(s_missionAudioSound[0])) &&
        s_missionAudioSound[slot] == PORT_PHONE_RING_SOUND)
        s_phoneRingAt = CTimer::m_snTimeInMilliseconds | 1;
}

static unsigned trimFlags;
extern "C" void PortTrimMemory(int level)
{
    if (level == 5 || level == 10 || level == 15 || level == 20)
        __atomic_fetch_or(&trimFlags, 1u << level, __ATOMIC_RELAXED);
}

static int ResidentMb()
{
    unsigned long pages = 0;
    FILE *f = (fopen)("/proc/self/statm", "rb");
    if (f) {
        if (fscanf(f, "%*u %lu", &pages) != 1) pages = 0;
        ::fclose(f);
    }
    return (int)((unsigned long long)pages * sysconf(_SC_PAGESIZE) >> 20);
}

// v1.0.2 (v49): /proc/meminfo's MemTotal and MemAvailable in MB (-1 each when it cannot be read)
static void ReadMemInfo(long *totalMb, long *availMb)
{
    *totalMb = *availMb = -1;
    char text[2048];
    FILE *f = (fopen)("/proc/meminfo", "rb");
    if (!f) return;
    size_t n = fread(text, 1, sizeof(text) - 1, f);
    ::fclose(f);
    text[n] = 0;
    *totalMb = PortMemInfoField(text, "MemTotal:");
    *availMb = PortMemInfoField(text, "MemAvailable:");
}

extern "C" unsigned int PortRenderQueueShrink(void);
int PortCleoThreadCount();
// v1.0.4 (v54): the trims so far, for script.cpp's CREATE_CAR diagnosis
static unsigned gPortTrimGeneration;
static void PortNoteTrimGeneration(unsigned generation) { gPortTrimGeneration = generation; }
unsigned PortTrimGeneration() { return gPortTrimGeneration; }
static void MemoryTick()
{
    static unsigned long long next, nextWatch;
    static PortMemWatch watch;
    static bool watchReady;
    unsigned long long now = PortNanoseconds();
    if (!next) next = now + 120000000000ULL;
    unsigned flags = __atomic_exchange_n(&trimFlags, 0, __ATOMIC_RELAXED);
    // v1.0.2 (v49): Android 14 sends a foreground app no TRIM_MEMORY_RUNNING_LOW / CRITICAL, and lmkd killed the game
    // on Android Go without a word: every 2 s the game reads MemAvailable itself (mem_policy.h)
    if (!watchReady) {
        PortMemWatchInit(watch);
        watchReady = true;
    }
    if (now >= nextWatch) {
        nextWatch = now + 2000000000ULL;
        long totalMb, availMb;
        ReadMemInfo(&totalMb, &availMb);
        bool lowRam = PortLimitsLowRamDevice() != 0;
        int pressure = PortMemPressureFor(availMb, totalMb > 0 ? (unsigned)totalMb : 0u, lowRam);
        int act = PortMemWatchStep(watch, pressure, (unsigned)(now / 1000000ULL));
        if (act != PORT_MEM_NONE) {
            flags |= 1u << act;
            fprintf(stderr, "[mem] watch: MemAvailable %ld of %ld MB (%s under %u MB%s): trim level=%d\n", availMb,
                    totalMb, act == PORT_MEM_CRITICAL ? "critical" : "low",
                    act == PORT_MEM_CRITICAL ? PortMemCriticalMb((unsigned)totalMb, lowRam)
                                             : PortMemLowMb((unsigned)totalMb, lowRam),
                    lowRam ? ", Android Go" : "", act);
        }
    }
    if (flags) {
        int level = flags & (1u << 15) ? 15 : flags & (1u << 10) ? 10 : flags & (1u << 20) ? 20 : 5;
        int before = CStreaming::PortMemoryUsed();
        unsigned capBefore = CStreaming::ms_memoryAvailable;
        // v1.0.4 (v54): a mission's models stay (streaming.cpp's PortTrimUnusedModels; RemoveAllUnusedModels took
        // them from 1000 on, flags and all)
        int trimmedModels = CStreaming::PortTrimUnusedModels();
        static unsigned trimGeneration;
        trimGeneration++;
        PortNoteTrimGeneration(trimGeneration);
        unsigned shrunk = 0;
        if (level == 10 || level == 15) {
            // v1.0.2 (v49): the target from what is in use, not from the cap: at 180 of 320 MB the old target (240 MB)
            // evicted nothing (port_tecno_kl4_v48_latest_10.log's "trim level=20: streaming 39 -> 39 MB")
            int target = (int)PortMemTrimTarget(level, (unsigned)CStreaming::PortMemoryUsed(), capBefore);
            CStreaming::DeleteRwObjectsBehindCamera(target);
            CStreaming::RemoveUnusedTxds(target);
            if (level == 15)
                PortLimitsLowerStreamingMemory(PortMemCapAfter(level, capBefore));
            shrunk = PortRenderQueueShrink();
        }
        int reaped = PortCleoAudioReapEnded(true);
        PortCleoPathCacheInvalidate();
        fprintf(stderr, "[mem] trim level=%d: streaming %u -> %u MB (cap %u -> %u MB), render queue -%u MB, cleo-audio "
                "reaped %d, rss %d MB, models removed %d (trim %u)\n",
                level, before >> 20, CStreaming::PortMemoryUsed() >> 20, capBefore >> 20,
                CStreaming::ms_memoryAvailable >> 20, shrunk >> 20, reaped, ResidentMb(), trimmedModels, trimGeneration);
    }
    if (now < next) return;
    next = now + 120000000000ULL;
#define POOL_STATS(pool) CPools::pool().GetNoOfUsedSpaces(), CPools::pool().GetSize()
    fprintf(stderr, "[mem] rss %d MB, streaming %d/%u MB, pools bldg %d/%d ptrS %d/%d ped %d/%d veh %d/%d obj %d/%d, cleo threads %d audio %d\n",
            ResidentMb(), CStreaming::PortMemoryUsed() >> 20, CStreaming::ms_memoryAvailable >> 20,
            POOL_STATS(GetBuildingPool), POOL_STATS(GetPtrNodeSingleLinkPool), POOL_STATS(GetPedPool),
            POOL_STATS(GetVehiclePool), POOL_STATS(GetObjectPool), PortCleoThreadCount(), PortCleoAudioCount());
#undef POOL_STATS
}

static void LodWatchTick()
{
    static bool wasInGame;
    bool inGame = gGameState == GS_PLAYING_GAME;
    if (inGame && !wasInGame) {
        PortNoteCutsceneEnded();  // the game started (a new game or a loaded save): the window opens
        PortPerfLogOnce();
    }
    if (TeleportWatchTick(inGame && !wasInGame))
        PortNoteCutsceneEnded();  // the window opens again for the new place
    wasInGame = inGame;
    bool playing = inGame && !FrontEndMenuManager.m_field5c && !CLoadingScreen::IsActive();
    if (!playing || s_lodWatchFrom == 0 || PortCutsceneShown())
        return;
    uint32 now = CTimer::m_snTimeInMillisecondsNonClipped;
    // signed: the window's start is the clock | 1, a millisecond ahead of an even clock in the tick that opened it
    if ((int32)(now - s_lodWatchFrom) > 60000) {
        s_lodWatchFrom = 0;
        return;
    }
    if ((int32)(now - s_lodWatchNext) < 0)
        return;
    s_lodWatchNext = now + 5000;
    if (!FindPlayerPed())
        return;
    char text[1024];
    if (CStreaming::PortLodWatch(text, sizeof(text), FindPlayerCoors(), 60.0f) > 0)
        fprintf(stderr, "%s", text);
}

// v1.1.0 (55) P09: the Performance Monitor (perf_monitor.h): configured once from launcher.conf (perf_monitor=,
// perf_interval=), or live from the in-game settings (PortPerfMonitorConfigure). OFF: the frame loop's one check.
extern "C" void PortCleoMonitorTotals(unsigned long long *cleo, unsigned long long *lua);  // cleo.cpp
static perf_monitor::Monitor &PerfMonitor()
{
    static perf_monitor::Monitor monitor;
    static bool configured;
    if (!configured) {
        configured = true;
        monitor.Configure(perf_monitor::ParseMode(getenv("GTASA_PORT_PERF_MONITOR")),
                          perf_monitor::ParseInterval(getenv("GTASA_PORT_PERF_INTERVAL")));
    }
    return monitor;
}

#include "animation_timing.h"
static PortAnimationWindow animWindow;
static bool measureAnimations;
static void ConfigureAnimationTiming()
{
    measureAnimations = PerfMonitor().Enabled();
    unsigned long long cleo = 0, lua = 0;
    if (measureAnimations)
        PortCleoMonitorTotals(&cleo, &lua);
    animWindow.Reset(cleo);
}
unsigned long long PortAnimationStart()
{
    return measureAnimations ? PortNanoseconds() : 0;
}
void PortAnimationEnd(unsigned long long start)
{
    animWindow.Record(start, PortNanoseconds());
}

static int pendingMonitorMode = -1, pendingMonitorInterval = 1000;

extern "C" void PortPerfMonitorConfigure(int mode, int intervalMs)
{
    __atomic_store_n(&pendingMonitorInterval, intervalMs, __ATOMIC_RELAXED);
    __atomic_store_n(&pendingMonitorMode, mode, __ATOMIC_RELEASE);
}

extern "C" int PortPerfMonitorRead(float *out, int n)
{
    return PerfMonitor().Read(out, n) ? 1 : 0;
}

// once a frame, game thread: a live change first, then the frame (nothing more while OFF)
static void PerfMonitorTick()
{
    int mode = __atomic_exchange_n(&pendingMonitorMode, -1, __ATOMIC_ACQUIRE);
    if (mode >= 0)
        PerfMonitor().Configure(mode, (unsigned)__atomic_load_n(&pendingMonitorInterval, __ATOMIC_RELAXED));
    if (mode >= 0 || measureAnimations != PerfMonitor().Enabled())
        ConfigureAnimationTiming();
    if (PerfMonitor().Enabled() && PerfMonitor().Frame(PortNanoseconds())) {
        perf_monitor::Engine e;
        e.rssMb = (float)ResidentMb();
        e.streamMb = (float)(CStreaming::PortMemoryUsed() >> 20);
        e.streamCapMb = (float)(CStreaming::ms_memoryAvailable >> 20);
        e.streamPending = (float)CStreaming::PortRequestsPending();
        if (gGameState == GS_PLAYING_GAME) {
            e.peds = (float)CPools::GetPedPool().GetNoOfUsedSpaces();
            e.pedsMax = (float)CPools::GetPedPool().GetSize();
            e.cars = (float)CPools::GetVehiclePool().GetNoOfUsedSpaces();
            e.carsMax = (float)CPools::GetVehiclePool().GetSize();
            e.objects = (float)CPools::GetObjectPool().GetNoOfUsedSpaces();
            e.objectsMax = (float)CPools::GetObjectPool().GetSize();
        }
        e.trims = (float)PortTrimGeneration();
        PortCleoMonitorTotals(&e.cleoNs, &e.luaNs);
        if (animWindow.samples && gGameState == GS_PLAYING_GAME) {
            fprintf(stderr, "[anim-perf] passes=%u peds=%d anim_avg_ms=%.3f anim_max_ms=%.3f "
                            "pass_gap_max_ms=%.3f cleo_total_ms=%.3f\n",
                    animWindow.samples, (int)e.peds, animWindow.total / 1e6 / animWindow.samples,
                    animWindow.peak / 1e6, animWindow.gap / 1e6, (e.cleoNs - animWindow.cleoBase) / 1e6);
        }
        animWindow.Reset(e.cleoNs);
        PerfMonitor().Publish(PortNanoseconds(), e);
    }
}

static void SampleFrameRate()
{
    static uint64 start;
    static uint32 frames;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    if (!start) {
        start = now.QuadPart;
        frames = CTimer::m_FrameCounter;
        return;
    }
    double real = (now.QuadPart - start) / 1e9;
    if (real < 1.0)
        return;
    uint32 counter = CTimer::m_FrameCounter;
    if (FrameCountSane(frames, counter, real)) {
        __atomic_store_n(&frameRate, (int)((counter - frames) / real + 0.5), __ATOMIC_RELAXED);
        PerfLine(real, counter - frames);
        // v1.1.0 (55) P02: the experimental adaptive quality (off unless the launcher turns it on) counts only plain
        // play: no cutscene, menu, DYOM or other state
        bool suppressed = gGameState != GS_PLAYING_GAME || CCutsceneMgr::IsCutsceneProcessing() ||
                          PortCutsceneShown() || CMenuSystem::NumMenusInUse() > 0 || CGame::bMissionPackGame != 0;
        PortPerfAdaptiveSample(real * 1000.0, counter - frames, suppressed);
    }
    start = now.QuadPart;
    frames = counter;
}

// the hang watchdog's line on the game (hang_watchdog.cpp, #4843)
static void DescribeGameForHang(char *text, unsigned size)
{
    snprintf(text, size, "game state %u, frame %u, game time %u ms%s%s", (unsigned)gGameState,
             (unsigned)CTimer::m_FrameCounter, (unsigned)CTimer::m_snTimeInMilliseconds,
             FrontEndMenuManager.m_field5c ? ", in the menu" : "", CLoadingScreen::IsActive() ? ", loading" : "");
}

// A crash prints the game state and a backtrace to stderr (no Windows crash dialog to fall back on).
// On Android the stderr pipe's reader dies with the process, so the report also goes straight
// to port.log (main.c's PortLogDirect); the addresses are the module's, for addr2line after the fact.
#if defined(__ANDROID__)
extern "C" void PortLogDirect(const char *text, int length);
static void CrashWrite(const char *text)
{
    PortLogDirect(text, (int)strlen(text));
}
#else
static void CrashWrite(const char *text)
{
    if (write(2, text, strlen(text)) < 0) {
    }
}
#endif

extern "C" const char *PortCleoCrashContext();  // cleo.cpp

#if defined(__ANDROID__)
// Android's <execinfo.h> backtrace() gives no frames: the unwinder's own walk, which also crosses the signal frame
struct CrashTrace {
    uintptr_t frames[64];
    int count;
};

static _Unwind_Reason_Code CrashFrame(struct _Unwind_Context *unwind, void *data)
{
    CrashTrace *trace = (CrashTrace *)data;
    uintptr_t address = _Unwind_GetIP(unwind);
    if (trace->count >= 64)
        return _URC_END_OF_STACK;
    if (address)
        trace->frames[trace->count++] = address;
    return _URC_NO_REASON;
}

// "  #03 pc <address> libmain.so+0x1234 (symbol+0x12)": the offset is what llvm-addr2line takes on the unstripped
// library; a static function has no dynamic symbol and shows the offset only
static void CrashFrameLine(const char *label, uintptr_t address, uintptr_t *base)
{
    char text[512];
    Dl_info symbol;
    memset(&symbol, 0, sizeof(symbol));
    if (!dladdr((void *)address, &symbol) || !symbol.dli_fname) {
        snprintf(text, sizeof(text), "  %s pc %p ?\n", label, (void *)address);
        CrashWrite(text);
        return;
    }
    const char *slash = strrchr(symbol.dli_fname, '/');
    const char *module = slash ? slash + 1 : symbol.dli_fname;
    if (!*base && strstr(module, "libmain"))
        *base = (uintptr_t)symbol.dli_fbase;
    int length = snprintf(text, sizeof(text), "  %s pc %p %s+0x%lx", label, (void *)address, module,
                          (unsigned long)(address - (uintptr_t)symbol.dli_fbase));
    if (symbol.dli_sname && length > 0 && length < (int)sizeof(text))
        snprintf(text + length, sizeof(text) - length, " (%s+0x%lx)", symbol.dli_sname,
                 (unsigned long)(address - (uintptr_t)symbol.dli_saddr));
    CrashWrite(text);
    CrashWrite("\n");
}
#endif

// set while a crash is being reported, and by which thread (not a __thread flag: Android's emulated TLS may allocate)
static int crashReported;
static pthread_t crashThread;

static void CrashHandler(int signal, siginfo_t *info, void *context)
{
    char text[512];
    uintptr_t pc = 0, base = 0;
    int length, i;

    // one report: the report's own crash ends the process, and another thread's waits for the report to end it
    if (__atomic_exchange_n(&crashReported, 1, __ATOMIC_SEQ_CST)) {
        if (!pthread_equal(pthread_self(), crashThread))
            sleep(10);
        _exit(128 + signal);
    }
    crashThread = pthread_self();
    // v1.1.0 (55) P08: the launcher's proof of this crash, first, in case the walk below faults
    PortSessionCrashMarker(signal);

#if defined(__aarch64__)
    if (context)
        pc = (uintptr_t)((ucontext_t *)context)->uc_mcontext.pc;
#endif

    length = snprintf(text, sizeof(text), "\n*** CRASH: signal %d code %d fault %p pc %p state %u frame %u\n",
                      signal, info ? info->si_code : 0, info ? info->si_addr : NULL, (void *)pc,
                      (unsigned)gGameState, (unsigned)CTimer::m_FrameCounter);
    CrashWrite(text);
    CrashWrite(PortCleoCrashContext());

#if defined(__ANDROID__)
    // the faulting instruction first, in case the walk stops short
    if (pc)
        CrashFrameLine("pc ", pc, &base);
    static CrashTrace trace;
    trace.count = 0;
    _Unwind_Backtrace(CrashFrame, &trace);
    for (i = 0; i < trace.count; i++) {
        char label[8];
        snprintf(label, sizeof(label), "#%02d", i);
        CrashFrameLine(label, trace.frames[i], &base);
    }
#else
    void *frames[64];
    int count = backtrace(frames, 64);
    for (i = 0; i < count; i++) {
        length = snprintf(text, sizeof(text), "  #%02d %p\n", i, frames[i]);
        CrashWrite(text);
    }
#endif

    length = snprintf(text, sizeof(text), "*** CRASH END base %p (port.log is the game folder's)\n", (void *)base);
    CrashWrite(text);
    _exit(128 + signal);
}

#if !defined(__APPLE__) && !defined(__ANDROID__)  // Mach-O and Android have no __executable_start
// a hardened toolchain's stack protector names the function whose frame was overrun, which glibc's doesn't
extern "C" char __executable_start;
extern "C" void __stack_chk_fail(void)
{
    char text[128];
    int length = snprintf(text, sizeof(text), "stack overrun in the function at %p (base %p, game state %u)\n",
                          __builtin_return_address(0), (void *)&__executable_start, (unsigned)gGameState);
    if (write(2, text, length) < 0) {
    }
    _exit(134);
}
#endif

#if defined(__ANDROID__)
// v1.1.0 (56) P06: the frame's capabilities beside osw_linux.cpp's legacy word (native_state.h: the rules and their
// sources). Read from the engine once a frame, published with the legacy word under one sequence number
#include "native_state.h"
#include "Core/Stats.h"
#include "Peds/PedGroup.h"
#include "Animation/RpAnimBlend.h"
#include "Task/TaskPlayer.h"
extern "C" int PortNativeStatePublish(unsigned legacy, unsigned caps, int category, int model);  // native_input.cpp

static bool PortPlayerAnimPlaying(CPed *pPed, const char *const *names, int count)
{
    RpClump *clump = (RpClump *)pPed->m_pRwObject;
    if (!clump)
        return false;
    for (int i = 0; i < count; i++)
        if (RpAnimBlendClumpGetAssociation(clump, names[i]))
            return true;
    return false;
}

static unsigned PortFrameCaps(CPed *pPlayer, CVehicle *pVehicle, bool playing, int *category, int *model)
{
    using namespace native_state;
    *category = CAT_NONE;
    *model = -1;
    if (!pPlayer)
        return 0;
    PedFacts ped;
    ped.controlsDisabled = CPad::GetPad(0)->DisablePlayerControls != 0;
    ped.playing = playing && CWorld::Players[0].PlayerState == CPlayerInfo::PLAYERSTATE_PLAYING;
    unsigned caps = 0;
    if (ped.playing && pVehicle)
    {
        VehicleFacts v;
        v.model = pVehicle->GetModelIndex();
        v.engineType = pVehicle->GetVehicleType();
        v.driver = pVehicle->pDriver == pPlayer;
        v.passenger = !v.driver;
        v.hydraulics = (pVehicle->hFlagsLocal & HF_HYDRAULICS_INSTALLED) != 0;
        v.nos = (pVehicle->hFlagsLocal & HF_NOS_INSTALLED) != 0 && pVehicle->m_nNitroBoosts > 0;
        caps |= VehicleCaps(v);
        *category = CategoryOf(v.engineType);
        *model = v.model;
    }
    if (ped.playing && !pVehicle)
    {
        CPedIntelligence *brain = pPlayer->GetPedIntelligence();
        ped.onFoot = true;
        ped.jetpack = brain->GetTaskJetPack() != NULL;
        ped.standing = pPlayer->GetIsStanding();
        ped.slowerThanWalk = pPlayer->GetMoveState() < PEDMOVE_WALK;
        ped.haveParachute = pPlayer->DoWeHaveWeaponAvailable(WEAPONTYPE_PARACHUTE);
        CTaskSimpleSwim *swim = brain->GetTaskSwim();
        ped.swimming = swim != NULL;
        ped.swimState = swim ? swim->m_nSwimState : -1;
        int weapon = pPlayer->GetWeapon()->GetWeaponType();
        CWeaponInfo *info = CWeaponInfo::GetWeaponInfo((eWeaponType)weapon, WEAPONSKILL_STD);
        ped.meleeWeapon = info && info->GetWeaponFireType() == FIRETYPE_MELEE;
        ped.lockOn = pPlayer->GetWeaponLockOnTarget() != NULL;
        int group = pPlayer->GetPlayerData() ? pPlayer->GetPlayerData()->m_PlayerGroup : -1;
        ped.groupDisabled = true;
        if (group >= 0 && group < CPedGroups::MAX_NUM_GROUPS && !pPlayer->GetPlayerData()->m_GroupStuffDisabled) {
            ped.groupDisabled = false;
            CPedGroupMembership *members = CPedGroups::ms_groups[group].GetGroupMembership();
            ped.groupMembers = members->CountMembersExcludingLeader();
            CEntity *ent = pPlayer->GetWeaponLockOnTarget();
            if (!ent && CCamera::m_bUseMouse3rdPerson && CPad::GetPad(0)->GetTarget())
                ent = ((CPlayerPed *)pPlayer)->m_pMouseLockOnRecruitPed;
            if (ent && ent->GetIsTypePed() && ent != pPlayer) {
                CPed *target = (CPed *)ent;
                ped.lockOn = true;
                if (!target->IsPlayer() && target->IsAlive()) {
                    ped.member = members->IsMember(target);
                    const bool cheat = CCheat::IsRecruitCheatActive();
                    if (!ped.member && (target->GetPedType() == PEDTYPE_GANG2 || cheat)) {
                        const float cities = CStats::GetStatValue(CITIES_PASSED);
                        ped.recruitable = !target->m_nPedFlags.bDruggedUp &&
                            !target->GetPedIntelligence()->GetTaskManager().FindActiveTaskByType(
                                CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT) &&
                            ped.groupMembers < CPedGroupMembership::LEADER &&
                            (cheat || (cities != 1.0f && cities != 2.0f &&
                             ped.groupMembers < CStats::FindMaxNumberOfGroupMembers() &&
                             ped.groupMembers < pPlayer->GetPlayerData()->m_nScriptLimitToGangSize));
                        if (!ped.recruitable) ped.groupDisabled = true;
                    }
                }
            }
        }
        if (CHud::m_HelpMessageState != CHud::ZONE_OFF)
            ped.interact = EnterHelp(CHud::m_HelpMessageToPrint, sizeof(CHud::m_HelpMessageToPrint)) ||
                           EnterHelp(CHud::m_HelpMessage, sizeof(CHud::m_HelpMessage));
        for (CRunningScript *script = CTheScripts::pActiveScripts; script; script = script->pNext) {
            if (CTheScripts::bMiniGameInProgress && CraneScript(script->ScriptName)) {
                ped.crane = true;
                break;
            }
            if (!ped.interact && GymScript(script->ScriptName)) ped.interact = true;
        }
        Int16 camMode = TheCamera.Cams[TheCamera.ActiveCam].Mode;
        ped.sniperCam = camMode == CCam::MODE_SNIPER || camMode == CCam::MODE_SNIPER_RUNABOUT;
        ped.cameraWeapon = weapon == WEAPONTYPE_CAMERA;
        ped.cameraCam = camMode == CCam::MODE_CAMERA;
        // the parachute scripts' animations (parachute.scm / player_parachute.scm), only in the air or with one
        if (ped.haveParachute || !ped.standing)
        {
            static const char *const skydive[] = {"FALL_SKYDIVE", "FALL_SKYDIVE_L", "FALL_SKYDIVE_R",
                                                  "FALL_SKYDIVE_ACCEL"};
            static const char *const open[] = {"PARA_OPEN"};
            static const char *const canopy[] = {"PARA_FLOAT", "PARA_DECEL", "PARA_STEERL", "PARA_STEERR"};
            static const char *const land[] = {"PARA_LAND", "PARA_LAND_WATER"};
            ParachuteAnims anims;
            anims.skydive = PortPlayerAnimPlaying(pPlayer, skydive, 4);
            anims.open = PortPlayerAnimPlaying(pPlayer, open, 1);
            anims.canopy = PortPlayerAnimPlaying(pPlayer, canopy, 4);
            anims.land = PortPlayerAnimPlaying(pPlayer, land, 2);
            ped.parachutePhase = ParachutePhaseOf(anims);
        }
    }
    return caps | PedCaps(ped);
}
#endif

#if defined(__ANDROID__)
// SDL2's Android activity calls SDL_main, which calls this (port/android/app/src/main/cpp/main.c)
extern "C" int gtasa_main(int argc, char **argv)
#else
int main(int argc, char **argv)
#endif
{
    bool8 firstRun = true;
    RwV2d pos;
    uint32 lastState = ~0u;
    bool trace = getenv("GTASA_PORT_TRACE") != NULL;
    bool rateTrace = portRateTrace = getenv("GTASA_PORT_RATE") != NULL;
    int cmdShow = 1;  // WinMain's (SW_SHOWNORMAL): CreateVideoPlayer takes it and doesn't use it

    // the window and GL context only, then out (CI's check of the renderer's start with no game files)
    if (getenv("GTASA_PORT_RENDER_CHECK"))
        return PortWindowRenderCheck();
    // the system's GL, EGL and Vulkan, reported and out (#4745): no game files needed
    for (int i = 1; i < argc; i++)
        if (strcmp(argv[i], "--diagnose") == 0)
            return PortDiagnose();

    // the game's folder, before anything reads it (CFileMgr::Initialise takes the working directory)
    if (!PortSelectDataDirectory(&argc, argv))
        return 1;

    // The experimental limit adjuster (platform/limits.cpp): its pool sizes are
    // read before CPools::Initialise and its streaming memory before CStreaming's.
    PortLimitsInitialise();

    // The modloader is part of every build now: with an empty GTA-SA/modloader/
    // it changes nothing, and with files in it, it replaces game files and
    // installs IMG archives. The experimental CLEO layer scans the same folder
    // (and CLEO/) for .cs scripts.
    PortModLoaderInitialise();
    // PENGATURAN MOD's labels (port_mods_menu.cpp), in the custom text the menus read first
    PortModsMenuTexts();
    PortCleoInitialise();
    // the player's arm64 plugins, from the folders and global.ini rules of
    // Ultimate ASI Loader (platform/asi_loader.cpp): after the modloader, before
    // the game opens anything
    PortAsiLoaderInitialise();

    // The private LAN co-op (platform/coop.cpp): reads the launcher's coop
    // settings and opens its socket. Off unless the launcher asked for it.
    PortCoopInitialise();

    {
        // on a stack of its own, as a crash may be the stack's
        static char crashStack[65536];
        stack_t alternate;
        alternate.ss_sp = crashStack;
        alternate.ss_size = sizeof(crashStack);
        alternate.ss_flags = 0;
        sigaltstack(&alternate, NULL);
        struct sigaction action;
        memset(&action, 0, sizeof(action));
        action.sa_sigaction = CrashHandler;
        action.sa_flags = SA_ONSTACK | SA_NODEFER | SA_SIGINFO;
        sigaction(SIGSEGV, &action, NULL);
        sigaction(SIGBUS, &action, NULL);
        sigaction(SIGFPE, &action, NULL);
        sigaction(SIGABRT, &action, NULL);
    }
    PortHangWatchdogStart(DescribeGameForHang);

    if (!PortWindowInitialise())
        return 1;

    if (RsEventHandler(rsINITIALIZE, NULL) == rsEVENTERROR)
        return 1;

    for (int i = 1; i < argc; i++)
        RsEventHandler(rsPREINITCOMMANDLINE, argv[i]);

    // the non-matching builds' selection window, on every start (#4686; none on macOS, which has one renderer):
    // EXIT ends the game here, as PC's dialog's does in psSelectDevice
    if (!PortSelectDevice()) {
        RsEventHandler(rsTERMINATE, NULL);
        return 0;
    }

    PSGLOBAL(m_field0) = PortWindowCreate(RsGlobal.appName, RsGlobal.screenWidth, RsGlobal.screenHeight, false);
    // no window for the renderer (no GL path worked, or SDL can't make a Vulkan window): said, and out (#4745)
    if (!PSGLOBAL(m_field0)) {
        PortRendererStartFailed(PortWindowLastError());
        RsEventHandler(rsTERMINATE, NULL);
        return 1;
    }
    // the window class's WM_SETCURSOR: no system cursor over the window (the menus draw their own)
    PortWindowShowCursor(false);

    ControlsManager.MakeControllerActionsBlank();
    ControlsManager.InitDefaultControlConfiguration();
    if (SUCCEEDED(unused_DiCreate8())) {
        DInput_InitMouseDevice(false);
        diPadInit();
    }
#if defined(__ANDROID__)
    // Phase 7G, as 7E: the on-screen pad is a real game controller, so the game runs in its joypad mode from the first
    // frame (IS_PC_USING_JOYPAD missions take the controller path, and the pad's buttons are PC's joypad table, the one
    // HudLayoutManager's GTA Mobile icons are put on). The camera is the mouse's: the touch drag and a physical pad's
    // right stick (window_sdl2.cpp) reach it as relative mouse motion. Mouse steering and flying stay off, so a drag
    // turns the head, not the car
    FrontEndMenuManager.m_ControlMethod = CONTROL_METHOD_JOYPAD;
    CCamera::m_bUseMouse3rdPerson = true;
    CVehicle::m_bEnableMouseSteering = false;
    CVehicle::m_bEnableMouseFlying = false;
#endif
    ControlsManager.InitDefaultControlConfigMouse(MousePointerStateHelper.GetMouseSetUp(),
                                                  FrontEndMenuManager.m_ControlMethod == 0);

    if (!RsEventHandler(rsRWINITIALIZE, PSGLOBAL(m_field0))) {
        PortWindowDestroy();
        PortRendererStartFailed(PortRenderFailure());
        RsEventHandler(rsTERMINATE, NULL);
        return 1;
    }
    PortRendererStarted();

    for (int i = 1; i < argc; i++)
        RsEventHandler(rsCOMMANDLINE, argv[i]);

    {
        RwRect rect = {0, 0, RsGlobal.screenWidth, RsGlobal.screenHeight};
        RsEventHandler(rsCAMERASIZE, &rect);
    }

    PortWindowShow();

    CFileMgr::SetDirMyDocuments();
    s_native file = CFileMgr::OpenFile("gta_sa.set", "rb");
    // Phase 7H: diPadInit's joypad defaults, kept: LoadSettings blanks every binding and then reads the file's, and a
    // gta_sa.set saved on a PC with no pad (GTA IND's own: 0 of 59 joypad bindings) left the touch pad's buttons
    // bound to nothing but the D-pad extras below (the horn, L3, among them)
    static CControllerConfig padDefaults[NUM_OF_CONTROLLER_ACTIONS];
    for (int action = 0; action < NUM_OF_CONTROLLER_ACTIONS; action++)
        padDefaults[action] = ControlsManager.ConfigurationForAction[action][JOY_STICK];
    bool settingsLoaded = false;
    if (file) {
        settingsLoaded = ControlsManager.LoadSettings(file);
        if (!settingsLoaded)
            ControlsManager.ReinitControls();
        CFileMgr::CloseFile(file);
    }
    CFileMgr::SetDir("");
    {
        int savedPad = 0;
        for (int action = 0; action < NUM_OF_CONTROLLER_ACTIONS; action++)
            if (ControlsManager.ConfigurationForAction[action][JOY_STICK].m_uiActionInitiator != NO_JOYBUTTONS)
                savedPad++;
        bool keepDefaults = PortKeepDefaultPadBindings(file != 0, settingsLoaded, savedPad);
        if (keepDefaults)
            for (int action = 0; action < NUM_OF_CONTROLLER_ACTIONS; action++)
                ControlsManager.ConfigurationForAction[action][JOY_STICK] = padDefaults[action];
        fprintf(stderr, "pads: %s (gta_sa.set %s, %d joypad bindings in it); pad mode %d\n",
                keepDefaults ? "the default joypad bindings" : "the joypad bindings saved in gta_sa.set",
                !file ? "absent" : settingsLoaded ? "read" : "unreadable", settingsLoaded ? savedPad : 0,
                (int)CPad::GetPad(0)->Mode);
    }
#if defined(__ANDROID__)
    // gta_sa.set may remember the mouse from a file copied off a PC: the phone's pad is still the controller
    FrontEndMenuManager.m_ControlMethod = CONTROL_METHOD_JOYPAD;
    CCamera::m_bUseMouse3rdPerson = true;
    CVehicle::m_bEnableMouseSteering = false;
    CVehicle::m_bEnableMouseFlying = false;
    // and its D-pad still answers conversations: right = yes, left = no
    EnsureTouchDPadBindings();
#endif
    // v1.0.0: the Display menu's LAYAR LEBAR starts as the launcher's Widescreen switch (GTASA_PORT_WIDESCREEN); a
    // change in the menu goes back to the launcher (PortWidescreenMenuToggled), so the next start keeps it
    FrontEndMenuManager.m_PrefsUseWideScreen = PortWidescreenEnabled();
    fprintf(stderr, "[gtaind] LAYAR LEBAR (m_PrefsUseWideScreen): %s\n",
            FrontEndMenuManager.m_PrefsUseWideScreen ? "NYALA" : "MATI");
    // v1.1.0 (56) P11B: the launcher's KECERAHAN, when it couldn't write gta_sa.set itself (none yet, or one the game
    // wouldn't load): the menu's own brightness takes it (no second multiplier anywhere) and the file keeps it
    int launcherBrightness;
    if (graphics_parity::ParseBrightness(getenv("GTASA_PORT_BRIGHTNESS"), &launcherBrightness)) {
        fprintf(stderr, "[graphics-parity] brightness from the launcher: %d (gta_sa.set had %d)\n", launcherBrightness,
                FrontEndMenuManager.m_field3c);
        FrontEndMenuManager.m_field3c = launcherBrightness;
        dialogModeToSave = true;
    }
    // the selection window's resolution, now that the controls in memory are the file's (see dialogModeToSave)
    if (dialogModeToSave) {
        dialogModeToSave = false;
        FrontEndMenuManager.SaveSettings();
    }

    while (true) {
        pos.x = RsGlobal.screenWidth * 0.5f;
        pos.y = RsGlobal.screenHeight * 0.5f;
        bRWInitialised = TRUE;
        RsMouseSetPos(&pos);
        gamma.init();
        GraphicsParityStartLine();

        while (!RsGlobal.quit && !FrontEndMenuManager.m_WantsToRestartGame) {
            MessageLoop();
            if (RsGlobal.quit)
                break;
            if (!ForegroundApp) {
                if (rateTrace && !windowAwaySince)
                    windowAwaySince = PortNanoseconds();
                bWindowActive = FALSE;
                Sleep(100);
                continue;
            }
            if (windowAwaySince) {
                windowAway += PortNanoseconds() - windowAwaySince;
                windowAwaySince = 0;
            }

            if (trace && gGameState != lastState)
                fprintf(stderr, "game state %u\n", (unsigned)(lastState = gGameState));
#if defined(__ANDROID__)
            // The on-screen pad follows the game: on foot, in a vehicle, or in a menu. Only changes cross into Java;
            // SDL_AndroidSendMessage posts them to GameActivity.onUnhandledMessage.
            {
                // Phase 7G, as 7E: the joypad mode and the mouse camera even if the game's menu or a copied
                // gta_sa.set says otherwise
                if (FrontEndMenuManager.m_ControlMethod != CONTROL_METHOD_JOYPAD ||
                    !CCamera::m_bUseMouse3rdPerson || CVehicle::m_bEnableMouseSteering ||
                    CVehicle::m_bEnableMouseFlying) {
                    FrontEndMenuManager.m_ControlMethod = CONTROL_METHOD_JOYPAD;
                    CCamera::m_bUseMouse3rdPerson = true;
                    CVehicle::m_bEnableMouseSteering = false;
                    CVehicle::m_bEnableMouseFlying = false;
                }
                int now = 0;
                if (gGameState == GS_PLAYING_GAME && FindPlayerVehicle(0))
                    now |= 1;
                if (gGameState == GS_FRONTEND || FrontEndMenuManager.m_field5c)
                    now |= 2;
                // the map screen (the pause menu's too): OK is TARGET there, BACK leaves, a tap puts the waypoint
                if (PortMapScreenShown())
                    now |= 4;
                // a conversation is waiting for D-pad right (yes) or left (no)
                if (gGameState == GS_PLAYING_GAME && PortConversationPrompt())
                    now |= 8;
                // a script's menu (CREATE_MENU: GTA IND's cheat menu, mission selector, vehicle spawner,
                // skin_o's wardrobe) is open: the overlay shows its D-pad / OK / BACK bar
                // Phase 7H: also a script's own screen with no menu: skin_o.cs's skin screen takes the player's
                // controls (01B4 off) and the camera (015F/0160) and tests Cross, Circle, Square, Triangle, L3 and R3
                // with 00E1; GTA Mobile's foot set has no L3/R3 and shows Triangle only by a vehicle
                if (gGameState == GS_PLAYING_GAME && !FrontEndMenuManager.m_field5c &&
                    (CMenuSystem::NumMenusInUse() > 0 || PortDyomEditorShown() ||
                     PortScriptHoldsPlayer(CPad::GetPad(0)->DisablePlayerControls,
                                           TheCamera.WhoIsInControlOfTheCamera == SCRIPT_CAM_CONTROL,
                                           PortCutsceneShown())))
                    now |= 16;
                // a cutscene: the overlay hides itself but for its SHOW pill
                if (PortCutsceneShown())
                    now |= 32;
                // not in play yet: the start-up, the splash and logos, the intro videos and the loading screens. The
                // overlay draws nothing then (a tap skips a video), so the pad never shows over them
                if (gGameState != GS_PLAYING_GAME || CLoadingScreen::IsActive())
                    now |= 64;
                // Phase 7C: a settings screen (the overlay gives it compact arrows and Enter; every other menu screen is
                // touch alone), a firearm in hand (the attack button's bullet), an aircraft and a bicycle (their sets)
                if ((gGameState == GS_FRONTEND || FrontEndMenuManager.m_field5c) &&
                    PortIsSettingsScreen(FrontEndMenuManager.PortCurrentScreen()))
                    now |= 128;
                if (gGameState == GS_PLAYING_GAME && !FrontEndMenuManager.m_field5c) {
                    CPed *pPlayer = FindPlayerPed();
                    CVehicle *pVehicle = FindPlayerVehicle(0);
                    if (pPlayer && !pVehicle) {
                        int weapon = pPlayer->GetWeapon()->GetWeaponType();
                        if (weapon >= WEAPONTYPE_GRENADE && weapon <= WEAPONTYPE_CAMERA)
                            now |= 256;
                    }
                    if (pVehicle) {
                        int type = pVehicle->GetVehicleType();
                        if (type == VEHICLE_TYPE_PLANE || type == VEHICLE_TYPE_HELI)
                            now |= 512;
                        else if (type == VEHICLE_TYPE_BMX)
                            now |= 1024;
                    }
                    // Phase 7G: GTA Mobile's Enter shows only with a vehicle in reach, its phone only for a call
                    // v1.1.0 (56) P06: the pool walk again only when the player got out or in, or every
                    // native_state::kNearScanMs; up to v55 it walked the whole pool every frame
                    {
                        static bool nearEver, nearLast, nearOnFoot;
                        static unsigned nearAt;
                        bool onFoot = pPlayer && !pVehicle;
                        unsigned nowMs = (unsigned)(PortNanoseconds() / 1000000ULL);
                        if (!onFoot)
                            nearLast = false;
                        else if (native_state::NearScanDue(nowMs, nearAt, nearEver, onFoot != nearOnFoot)) {
                            nearEver = true;
                            nearAt = nowMs;
                            nearLast = false;
                            CVector at = FindPlayerCoors();
                            CVehiclePool &vehicles = CPools::GetVehiclePool();
                            for (int32 i = 0; i < vehicles.GetSize(); i++) {
                                CVehicle *v = vehicles.GetSlot(i);
                                if (!v)
                                    continue;
                                CVector d = v->GetPosition() - at;
                                if (PortVehicleInReach(d.x, d.y, d.z, v->GetStatus() == STATUS_WRECKED)) {
                                    nearLast = true;
                                    break;
                                }
                            }
                        }
                        nearOnFoot = onFoot;
                        if (nearLast)
                            now |= 2048;
                    }
                    if (pPlayer) {
                        bool onCall = pPlayer->m_nPedFlags.bUsingMobilePhone ||
                                      pPlayer->GetPedIntelligence()->FindTaskByType(
                                          CTaskTypes::TASK_COMPLEX_USE_MOBILE_PHONE) != NULL;
                        if (PortPhoneActive(onCall, s_phoneRingAt, CTimer::m_snTimeInMilliseconds))
                            now |= 4096;
                    }
                    // v1.0.0 (v41): DYOM's camera / placing screen (the overlay's DYOM_CAM set; a cutscene's bit 32
                    // stays off, PortCutsceneShown), and DYOM taking a text (the CLEO scripts see no key meanwhile;
                    // the keyboard's Y and N type, not answer). 2048 and 4096 are Enter's and the phone's already
                    if (PortDyomCamEditorShown())
                        now |= 8192;
                    if (PortIsDyomTyping())
                        now |= 16384;
                    // v1.0.4 (v54): a screen a script faded to black and left so (telemetry only: no fade is forced
                    // in, the script's own fade-in is the way back)
                    {
                        static unsigned long long darkSince;
                        static bool darkSaid;
                        unsigned long long nowNs = PortNanoseconds();
                        if (TheCamera.GetScreenFadeStatus() == DARK_SCREEN) {
                            if (!darkSince)
                                darkSince = nowNs;
                            else if (!darkSaid && nowNs - darkSince > 10000000000ULL) {
                                darkSaid = true;
                                // v1.1.0 (55) P01a: and the model a DYOM thread waits for, when one does
                                char dyomWait[160];
                                PortDyomRecoveryDescribe(dyomWait, sizeof(dyomWait));
                                fprintf(stderr, "[render] the screen has been faded to black in play for 10 s (a "
                                        "script's fade; render queue %s, DYOM editor %s, menus %d, pack %d%s%s)\n",
                                        PortRqStateName(PortRenderLifecycleState()),
                                        PortDyomEditorShown() ? "shown" : "not shown",
                                        (int)CMenuSystem::NumMenusInUse(), (int)CGame::bMissionPackGame,
                                        dyomWait[0] ? "; " : "", dyomWait);
                            }
                        } else {
                            if (darkSaid)
                                fprintf(stderr, "[render] the screen faded in again after %.1f s\n",
                                        (nowNs - darkSince) / 1e9);
                            darkSince = 0;
                            darkSaid = false;
                        }
                    }
                    // v1.0.4 (v54): Toggle Scope Sniper's eligibility and its scope (play_policy.h)
                    if (pPlayer && !pVehicle && CWorld::Players[0].PlayerState == CPlayerInfo::PLAYERSTATE_PLAYING &&
                        pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_SNIPERRIFLE) {
                        now |= PORT_STATE_SNIPER_EQUIPPED;
                        Int16 camMode = TheCamera.Cams[TheCamera.ActiveCam].Mode;
                        if (camMode == CCam::MODE_SNIPER || camMode == CCam::MODE_SNIPER_RUNABOUT)
                            now |= PORT_STATE_SNIPER_SCOPE;
                    }
                }
                // v1.0.1/v1.0.2: a rhythm or button minigame (play_policy.h): the overlay's PS controller set, the D-pad
                // on the left, the diamond on the right and the bottom middle clear for LD_BEAT's ring and arrows.
                // Guard AudioEngine.IsBeatInfoPresent() behind GS_PLAYING_GAME so state 0 (before AudioEngine init)
                // never touches uninitialized AETrackLoader tables.
                bool playingPs = gGameState == GS_PLAYING_GAME && !FrontEndMenuManager.m_field5c;
                if (playingPs &&
                    PortPsMinigameActive(true, false, PortCutsceneShown(), CMenuSystem::NumMenusInUse(),
                                         AudioEngine.IsBeatInfoPresent(), CTheScripts::bMiniGameInProgress != 0,
                                         CTheScripts::bMiniGameInProgress != 0 && PortButtonMinigameRunning()))
                    now |= PORT_STATE_PS_MINIGAME;
                // v1.1.0 (56) P06: the legacy word and the capabilities of THIS frame, published together (one
                // sequence number, native_state.h); Java reads both from the snapshot (v56 correction 4). 0x8001 as up
                // to v55 when the legacy word changed, 0x8006 when only the rest did
                {
                    bool inPlay = gGameState == GS_PLAYING_GAME && !FrontEndMenuManager.m_field5c;
                    int category = 0, model = -1;
                    unsigned caps = inPlay ? PortFrameCaps(FindPlayerPed(), FindPlayerVehicle(0), true, &category,
                                                           &model)
                                           : 0u;
                    if ((caps & native_state::CAP_PARACHUTE_CANOPY) && !CTimer::m_UserPause &&
                        !CTimer::m_CodePause && !PortCutsceneShown() && CReplay::Mode != REPLAY_MODE_PLAYBACK) {
                        CPed *ped = FindPlayerPed();
                        if (ped && !ped->GetIsStanding() && !FindPlayerVehicle(0)) {
                            CVector dir = ped->GetForward();
                            float len = sqrtf(dir.x*dir.x + dir.y*dir.y);
                            if (len > .1f) {
                                dir.x /= len;
                                dir.y /= len;
                                CVector &v = ped->GetMoveSpeed();
                                float delta = native_state::GlideCorrection(caps, CPad::GetPad(0)->GetLeftStickY(),
                                                                            v.x*dir.x + v.y*dir.y);
                                v.x += dir.x*delta;
                                v.y += dir.y*delta;
                            }
                        }
                    }
                    if (inPlay && PortPoolControlsActive()) {
                        now |= PORT_STATE_PS_MINIGAME;
                        caps |= native_state::CAP_POOL;
                    }
                    if ((now & 2048) && !(caps & native_state::CAP_CRANE)) caps &= ~native_state::CAP_INTERACT;
                    int change = PortNativeStatePublish((unsigned)now, caps, category, model);
                    if (change == 1)
                        SDL_AndroidSendMessage(0x8001, now);
                    else if (change == 2)
                        SDL_AndroidSendMessage(0x8006, 0);
                }
            }
#endif
#if defined(__ANDROID__)
            ApplyLauncherOptions();
#endif
            // v1.0.0: LAYAR LEBAR switched in the in-game PENGATURAN LAUNCHER (JNI, another thread): applied here
            {
                int widescreen = PortTakeWidescreenRequest();
                if (widescreen >= 0) {
                    FrontEndMenuManager.m_PrefsUseWideScreen = widescreen != 0;
                    PortSetWidescreenLive(widescreen != 0);
                    CDraw::CalculateAspectRatio();
                    FrontEndMenuManager.SaveSettings();
                }
            }
            // v1.0.0 (v43): Lalu Lintas switched in the in-game PENGATURAN LAUNCHER (JNI): the game's maxima set here.
            // PortPerfMaxPeds / MaxCars already follow the live value: LOW gives 12 and 8, NORMAL PC's 25 and 12
            {
                int lowTraffic = 0;
                if (PortConsumePendingTraffic(&lowTraffic)) {
                    CPopulation::MaxNumberOfPedsInUse = PortPerfMaxPeds(25);
                    CCarCtrl::MaxNumberOfCarsInUse = PortPerfMaxCars(12);
                    fprintf(stderr, "[perf] live traffic: %s (peds %d, cars %d)\n", lowTraffic ? "low" : "normal",
                            (int)CPopulation::MaxNumberOfPedsInUse, (int)CCarCtrl::MaxNumberOfCarsInUse);
                }
            }
            SampleFrameRate();
            LodWatchTick();
            PerfMonitorTick();  // v1.1.0 (55) P09: one check while OFF
            // v1.1.0 (55) P11: plugins that took the API (one check a frame when none did)
            PortPluginApiFrame(gGameState == GS_PLAYING_GAME, CTimer::m_UserPause || CTimer::m_CodePause);
            // v1.1.0 (56) P10: native ASI adapters (cacmods): one check a frame while off
            PortAdapterFrame(gGameState == GS_PLAYING_GAME, CTimer::m_UserPause || CTimer::m_CodePause);
            // EOL (65) P08: native compatibility engine for validated ASI profiles (one check a frame while off)
            {
                extern void PortAsiCompatFrame(bool inPlay, bool paused);
                PortAsiCompatFrame(gGameState == GS_PLAYING_GAME, CTimer::m_UserPause || CTimer::m_CodePause);
            }
            // v1.1.0 (55) P08: the session's stage for the launcher (one atomic load a frame when unchanged)
            PortSessionStage(gGameState >= GS_INIT_PLAYING_GAME ? session_stage::IN_GAME
                             : gGameState >= GS_INIT_FRONTEND ? session_stage::MENU : session_stage::NATIVE_INIT);
            switch (gGameState) {
            case GS_START_UP:
                CLoadingScreen::LoadSplashes(true, false);
                CLoadingScreen::Init(true, true);
                CLoadingScreen::DoPCTitleFadeIn();
                CLoadingScreen::DoPCTitleFadeOut();
                CLoadingScreen::Shutdown(false);
                CLoadingScreen::LoadSplashes(true, true);
                CLoadingScreen::Init(true, true);
                CLoadingScreen::DoPCTitleFadeIn();
                CLoadingScreen::DoPCTitleFadeOut();
                CLoadingScreen::Shutdown(false);
                gGameState = GS_INIT_LOGO_MPEG;
                break;
            case GS_INIT_LOGO_MPEG:
                if (!dontCreateVideoPlayer)
                {
                    CreateVideoPlayer(cmdShow, "movies\\Logo.mpg");
                }

                gGameState = GS_LOGO_MPEG;
                break;

            // osw.cpp's skip test, one copy per state as there. The port's addition: a movie whose graph couldn't
            // be made (no file, no decoder, the null build's DirectShow) is skipped; osw.cpp waits for a key there
            case GS_LOGO_MPEG:
                CPad::UpdatePads();

                if (dontCreateVideoPlayer || !mediaControl || ControlsManager.GetJoyButtonJustDown() ||
                    CPad::GetPad(0)->NewState.CheckForInput() || CPad::GetPad(0)->GetLeftMouseButtonJustDown() ||
                    CPad::GetPad(0)->GetReturnJustDown() || CPad::GetPad(0)->GetKeyJustDown(' ') ||
                    CPad::GetPad(0)->GetAltJustDown() || CPad::GetPad(0)->GetTabJustDown())
                {
                    gGameState++;
                }

                break;

            case GS_INTRO_MPEG:
                CPad::UpdatePads();

                if (dontCreateVideoPlayer || !mediaControl || ControlsManager.GetJoyButtonJustDown() ||
                    CPad::GetPad(0)->NewState.CheckForInput() || CPad::GetPad(0)->GetLeftMouseButtonJustDown() ||
                    CPad::GetPad(0)->GetReturnJustDown() || CPad::GetPad(0)->GetKeyJustDown(' ') ||
                    CPad::GetPad(0)->GetAltJustDown() || CPad::GetPad(0)->GetTabJustDown())
                {
                    gGameState++;
                }

                break;

            case GS_INIT_INTRO_MPEG:
                if (mediaControl)
                {
                    mediaControl->Stop();
                }

                ReleaseVideoPlayer();

                if (FrontEndMenuManager.OS_Language == 0x0c || FrontEndMenuManager.OS_Language == 0x07)
                {
                    CreateVideoPlayer(cmdShow, "movies\\GTAtitlesGER.mpg");
                }
                else
                {
                    CreateVideoPlayer(cmdShow, "movies\\GTAtitles.mpg");
                }

                gGameState = GS_INTRO_MPEG;
                break;

            case GS_INIT_ONCE:
                if (mediaControl)
                {
                    mediaControl->Stop();
                }

                ReleaseVideoPlayer();

                CLoadingScreen::Init(true, false);
                CLoadingScreen::DoPCTitleFadeIn();
                if (!CGame::InitialiseEssentialsAfterRW())
                    RsGlobal.quit = TRUE;
                CGame::InitialiseCoreDataAfterRW();
                gGameState = GS_INIT_FRONTEND;
                break;
            case GS_INIT_FRONTEND:
                FrontEndMenuManager.m_field33 = true;
                FrontEndMenuManager.m_MainMenu = true;
                if (videoModeNotSelected) {
                    FrontEndMenuManager.m_PrefsResolution = GcurSelVM;
                    FrontEndMenuManager.m_PrefsResolutionDisp = GcurSelVM;
                    videoModeNotSelected = FALSE;
                }
                gGameState = GS_FRONTEND;
                CLoadingScreen::DoPCTitleFadeOut();
                break;
            case GS_FRONTEND:
                if (!windowMinimised)
                    RsEventHandler(rsFRONTENDIDLE, NULL);
                // a test run (no input): $GTASA_PORT_PLAY leaves the menu at once, as "start game" does. The menu
                // also ends the user pause its opening started (CMenuManager's exit, Frontend.cpp), or the game's
                // timer stays paused: no fade in (DoFade returns), and a dark screen over the last loading screen.
                // The exit also sets the brightness's gamma ramp
                if (getenv("GTASA_PORT_PLAY") && FrontEndMenuManager.m_field5c) {
                    FrontEndMenuManager.m_field5c = false;
                    CTimer::EndUserPause();
                    gamma.setGamma(FrontEndMenuManager.m_field3c / BRIGHTNESS_GAMMA_SCALE, true);
                }
                if (FrontEndMenuManager.m_field5c && !FrontEndMenuManager.WantsToLoad)
                    break;
                gGameState = GS_INIT_PLAYING_GAME;
                if (!FrontEndMenuManager.WantsToLoad)
                    break;
                // fall through, as osw.cpp's does
            case GS_INIT_PLAYING_GAME:
                AudioEngine.StartLoadingTune();
                InitialiseGame();
                gGameState = GS_PLAYING_GAME;
                FrontEndMenuManager.m_MainMenu = false;
                AudioEngine.InitialisePostLoading();
                // a test run's: $GTASA_PORT_FRAMELIMITER=0 or 1 sets the menu's frame limiter whatever the settings
                // say, to measure with it off (#4654)
                if (const char *limiter = getenv("GTASA_PORT_FRAMELIMITER"))
                    FrontEndMenuManager.m_PrefsFrameLimiter = atoi(limiter) != 0;
                break;
            case GS_PLAYING_GAME: {
                if (bRWInitialised && !CLoadingScreen::IsActive()) MemoryTick();
#if defined(GTA_FIXES)
                if (bRWInitialised) {  // the frame limit (#4932)
                    WaitForFrameLimit();
                    RsEventHandler(rsIDLE, (void *)TRUE);
                }
#else
                float cycles = (float)CTimer::GetCurrentTimeInCycles();
                float ms = cycles / (float)CTimer::GetCyclesPerMillisecond();
                if (bRWInitialised &&
                    ((!FrontEndMenuManager.m_PrefsFrameLimiter && CReplay::Mode != REPLAY_MODE_PLAYBACK &&
                      !AudioEngine.IsBeatInfoPresent()) ||
                     1000.0f / RsGlobal.maxFPS < ms))
                    RsEventHandler(rsIDLE, (void *)TRUE);
                // the port's: osw.cpp spins through the frame limiter's wait (a core at 100% for the 25 fps of
                // RsGlobal.maxFPS); this sleeps through it but its last millisecond, so the frame starts when it
                // did (#4654)
                else if (bRWInitialised && 1000.0f / RsGlobal.maxFPS - ms > 2.0f)
                    usleep((useconds_t)((1000.0f / RsGlobal.maxFPS - ms - 1.0f) * 1000.0f));
#endif
                if (rateTrace)
                    TraceGameRate();
                // a test pad file's "mode <n>": the menu's resolution change (Frontend_PC.cpp's), for tests of the
                // renderers' mode changes in play (#4719)
                int testMode = PortTakeTestModeRequest();
                if (testMode >= 0 && testMode < RwEngineGetNumVideoModes()) {
                    FrontEndMenuManager.m_PrefsResolution = FrontEndMenuManager.m_PrefsResolutionDisp = testMode;
                    CSettings__SetCurrentVideoMode(testMode);
                    CPostEffects::DoScreenModeDependentInitializations();
                }
                break;
            }
            }
            bWindowActive = TRUE;
        }

        bRWInitialised = FALSE;
        FrontEndMenuManager.UnloadTextures();
        if (!FrontEndMenuManager.m_WantsToRestartGame)
            break;

        CCheat::ResetCheats();
        CPad::StopPadsShaking();
        CTimer::Stop();
        if (FrontEndMenuManager.WantsToLoad) {
            CGame::ShutDownForRestart();
            CGame::InitialiseWhenRestarting();
            FrontEndMenuManager.WantsToLoad = false;
        } else if (firstRun) {
            CTimer::Stop();
            gGameState = FrontEndMenuManager.m_field5e == 1 ? GS_INIT_FRONTEND : GS_INIT_PLAYING_GAME;
        } else {
            CCheat::ResetCheats();
            CGame::ShutDownForRestart();
            CTimer::Stop();
            CGame::InitialiseWhenRestarting();
        }
        firstRun = false;
        FrontEndMenuManager.m_field5e = false;
        FrontEndMenuManager.m_WantsToRestartGame = false;
    }

    if (gGameState == GS_PLAYING_GAME)
        CGame::Shutdown();
    {
        extern void PortAsiCompatShutdown();
        PortAsiCompatShutdown();
    }
    // osw.cpp shuts the audio engine down whatever the state, but it is only initialised in GS_INIT_ONCE
    // (CGame::InitialiseCoreDataAfterRW). Quitting during the start-up movies would reach Shutdown's
    // ReportFrontendAudioEvent, which reads CAEAudioEntity::m_pAudioEventVolumes while it is still NULL: a crash
    // in the original too (AddAudioEvent at 0x4dd5a3). The port skips it until the engine has been set up (#4563).
    if (gGameState > GS_INIT_ONCE)
        AudioEngine.Shutdown();
    FreeVideoModeList();
    RsEventHandler(rsRWTERMINATE, NULL);
    PortWindowDestroy();
    RsEventHandler(rsTERMINATE, NULL);
    PortWindowShutdown();
    CMemoryMgr::Shutdown();
    PortSessionStage(session_stage::EXIT);  // v1.1.0 (55) P08: a normal end, written before the process goes
    return 0;
}
