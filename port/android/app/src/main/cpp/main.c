/*
 * The Android entry point.
 *
 * SDLActivity loads libSDL2.so and libmain.so and calls SDL_main (SDL.h renames
 * main() to it). This sets up the folders the game expects, redirects the
 * game's stdout/stderr to logcat, and runs the Linux port's entry point
 * (port/linux/platform/osw_linux.cpp, gtasa_main).
 *
 * The game files are the player's own: /storage/emulated/0/gtaind (by default) must hold
 * models/, data/, audio/ ... (models/gta3.img and data/gta.dat are checked by
 * PortSelectDataDirectory). Nothing of the game ships in the APK.
 */

#include <SDL.h>

#include <android/log.h>
#include <dirent.h>
#include <jni.h>

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <link.h>

/* by its path: the platform folder as an include directory would put its limits.h before the system's */
#include "../../../../../linux/platform/session_fingerprint.h"

#define LOG_TAG "gtasa-android"

/* Bumped with build.gradle's versionName: the launcher shows the same string, so a
 * report can tell a new build from an old one at a glance. */
#ifndef PORT_VERSION
#define PORT_VERSION GTAIND_VERSION_NAME
#endif

/* The folder the player copies the PC game into (GateActivity checks it too). */
#define GAME_DIR "/storage/emulated/0/gtaind"

extern int gtasa_main(int argc, char **argv);

/* The touch overlay's virtual game controller (platform/window_sdl2.cpp). The pad is
 * attached when the window starts; these two calls move its sticks and press its
 * buttons, so the game runs in its console mode without a physical controller. */
extern void PortVirtualPadAxis(int axis, int value);
extern void PortVirtualPadButton(int button, int down);

/* The activity's pause and resume (platform/osw_linux.cpp): the render thread lets go
 * of the GL context before Android destroys the surface, and takes it back on return. */
extern void PortAndroidActivityPaused(int paused);

/* The frame rate the game drew in the last second (platform/osw_linux.cpp). */
extern int PortFrameRate(void);

/* A tap on the minimap, 0 to 1 across the screen (platform/osw_linux.cpp). */
extern void PortRadarTap(float x, float y);

/* The map screen and cutscenes (platform/osw_linux.cpp). The overlay is told of both through the
 * pushed state bits (4 and 32); these answer the same question when asked. A tap on the map screen,
 * 0 to 1 across the screen, places the waypoint there. */
extern int PortIsMapScreenNow(void);
extern int PortIsCutscene(void);
extern void PortMapTap(float x, float y);

/* A finger on the game's own menus (platform/menu_touch.h actions: 0 hover, 1 drag begin, 2 click, 3 release,
 * 4 cancel), and the map screen's pan / pinch (platform/osw_linux.cpp), 0 to 1 across the screen. */
extern void PortMenuPointer(int action, float x, float y);
extern void PortMapGesture(float dx, float dy, float zoom, float cx, float cy);

/* Mission retry/skip (platform/mission_tools.cpp). The failure dialog calls these. */
extern void PortMissionRetry(void);
extern void PortMissionSkip(void);
extern void PortMissionDismissPrompt(void);

/* The cheat panel (src/Game/Control/cheat.cpp): a PC cheat code the game types for you. */
extern void PortCheatRequest(const char *code);

/* The private LAN co-op (platform/coop.cpp): the overlay's status/chat text and
 * a chat line typed in the UI. */
extern void PortCoopChat(const char *text);
extern void PortCoopHud(char *out, int size);

/* The co-op chat dialog has the window focus while the player types; the game
 * keeps running (platform/osw_linux.cpp's focus handler). */
extern void PortWindowLockFocus(int locked);

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeSetPaused(JNIEnv *env, jclass clazz, jboolean paused)
{
    (void)env;
    (void)clazz;
    PortAndroidActivityPaused(paused ? 1 : 0);
}

JNIEXPORT jint JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeFrameRate(JNIEnv *env, jclass clazz)
{
    (void)env;
    (void)clazz;
    return PortFrameRate();
}

/* v1.1.0 (55) P10: the Lua scripts' gtaind.* touch buttons (moonloader.cpp, moon_touch.h), for LuaTouchButtons.java */
extern int PortLuaTouchEvent(int handle, int action, float x, float y);
extern void PortLuaTouchSuspend(unsigned mask);
extern unsigned PortLuaTouchChanges(void);
extern int PortLuaTouchSnapshot(char *out, int cap);

JNIEXPORT jint JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeLuaTouch(JNIEnv *env, jclass clazz, jint handle,
                                                                          jint action, jfloat x, jfloat y)
{
    (void)env;
    (void)clazz;
    return PortLuaTouchEvent(handle, action, x, y);
}

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeLuaTouchSuspend(JNIEnv *env, jclass clazz, jint mask)
{
    (void)env;
    (void)clazz;
    PortLuaTouchSuspend((unsigned)mask);
}

JNIEXPORT jint JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeLuaTouchChanges(JNIEnv *env, jclass clazz)
{
    (void)env;
    (void)clazz;
    return (jint)PortLuaTouchChanges();
}

JNIEXPORT jstring JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeLuaTouchSnapshot(JNIEnv *env, jclass clazz)
{
    (void)clazz;
    static char text[8192];  /* 32 buttons of one line each fit */
    if (PortLuaTouchSnapshot(text, (int)sizeof(text)) < 0)
        text[0] = 0;
    return (*env)->NewStringUTF(env, text);
}

/* v1.1.0 (55) P09: the Performance Monitor's latest snapshot (perf_monitor.h's fields), and a live mode change */
extern int PortPerfMonitorRead(float *out, int n);
extern void PortPerfMonitorConfigure(int mode, int intervalMs);

JNIEXPORT jboolean JNICALL Java_mu_alma_gtasa_port_GameActivity_nativePerfSnapshot(JNIEnv *env, jclass clazz,
                                                                                  jfloatArray out)
{
    (void)clazz;
    float values[32];
    jsize n = out ? (*env)->GetArrayLength(env, out) : 0;
    if (n <= 0 || n > 32 || !PortPerfMonitorRead(values, (int)n))
        return JNI_FALSE;
    (*env)->SetFloatArrayRegion(env, out, 0, n, values);
    return JNI_TRUE;
}

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativePerfConfigure(JNIEnv *env, jclass clazz, jint mode,
                                                                               jint intervalMs)
{
    (void)env;
    (void)clazz;
    PortPerfMonitorConfigure(mode, intervalMs);
}

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeMissionRetry(JNIEnv *env, jclass clazz)
{
    (void)env;
    (void)clazz;
    PortMissionRetry();
}

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeMissionSkip(JNIEnv *env, jclass clazz)
{
    (void)env;
    (void)clazz;
    PortMissionSkip();
}

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeMissionDismiss(JNIEnv *env, jclass clazz)
{
    (void)env;
    (void)clazz;
    PortMissionDismissPrompt();
}

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_TouchControlsView_nativeRadarTap(JNIEnv *env, jclass clazz, jfloat x,
                                                                                jfloat y)
{
    (void)env;
    (void)clazz;
    PortRadarTap((float)x, (float)y);
}

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_TouchControlsView_nativeMapTap(JNIEnv *env, jclass clazz, jfloat x,
                                                                              jfloat y)
{
    (void)env;
    (void)clazz;
    PortMapTap((float)x, (float)y);
}

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_TouchControlsView_nativeMenuPointer(JNIEnv *env, jclass clazz,
                                                                                  jint action, jfloat x, jfloat y)
{
    (void)env;
    (void)clazz;
    PortMenuPointer((int)action, (float)x, (float)y);
}

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_TouchControlsView_nativeMapGesture(JNIEnv *env, jclass clazz,
                                                                                 jfloat dx, jfloat dy, jfloat zoom,
                                                                                 jfloat cx, jfloat cy)
{
    (void)env;
    (void)clazz;
    PortMapGesture((float)dx, (float)dy, (float)zoom, (float)cx, (float)cy);
}

JNIEXPORT jint JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeIsMapScreen(JNIEnv *env, jclass clazz)
{
    (void)env;
    (void)clazz;
    return PortIsMapScreenNow();
}

JNIEXPORT jint JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeIsCutscene(JNIEnv *env, jclass clazz)
{
    (void)env;
    (void)clazz;
    return PortIsCutscene();
}

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_TouchControlsView_nativePadAxis(JNIEnv *env, jclass clazz, jint axis,
                                                                               jint value)
{
    (void)env;
    (void)clazz;
    PortVirtualPadAxis((int)axis, (int)value);
}

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_TouchControlsView_nativePadButton(JNIEnv *env, jclass clazz, jint button,
                                                                                 jboolean down)
{
    (void)env;
    (void)clazz;
    PortVirtualPadButton((int)button, down ? 1 : 0);
}

/* The overlay's shoulder buttons straight into the pad state the scripts read (src/Game/Core/Pad.cpp),
   by the scripts' numbers: 4 L1, 5 L2, 6 R1, 7 R2; -1 lets every one go */
extern void PortScriptPadSet(int button, int down);
extern void PortScriptPadReleaseAll(void);

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_TouchControlsView_nativeScriptPad(JNIEnv *env, jclass clazz, jint button,
                                                                                 jboolean down)
{
    (void)env;
    (void)clazz;
    if (button < 0)
        PortScriptPadReleaseAll();
    else
        PortScriptPadSet((int)button, down ? 1 : 0);
}

/* v1.1.0 (56) P06: the scripts' pad buttons by source (port/linux/platform/pad_owner.h: 0 overlay, 1 keyboard,
   2 sniper toggle, 3 gamepad, 4 shortcut, 5 Lua); button -1 lets the source's buttons go, owner -1 everyone's */
extern void PortScriptPadSetOwner(int owner, int button, int down);
extern void PortScriptPadReleaseOwner(int owner);

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_TouchControlsView_nativeScriptPadOwner(JNIEnv *env, jclass clazz,
                                                                                      jint owner, jint button,
                                                                                      jboolean down)
{
    (void)env;
    (void)clazz;
    if (button < 0)
        PortScriptPadReleaseOwner((int)owner);
    else
        PortScriptPadSetOwner((int)owner, (int)button, down ? 1 : 0);
}

/* v1.1.0 (56) P06/P07: a contextual action held (native_actions.h); action -1 lets every one go */
extern void PortNativeActionSet(int action, int down);
extern void PortNativeActionsReleaseAll(void);

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_TouchControlsView_nativeAction(JNIEnv *env, jclass clazz, jint action,
                                                                              jboolean down)
{
    (void)env;
    (void)clazz;
    if (action < 0)
        PortNativeActionsReleaseAll();
    else
        PortNativeActionSet((int)action, down ? 1 : 0);
}

/* v1.1.0 (56) P06: the frame's state snapshot (native_state.h): version, seq, legacy, caps, category, model. The four
   values come from one frame (a sequence lock); false before the first frame or while it kept changing */
extern int PortNativeStateRead(int *out, int count);

JNIEXPORT jboolean JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeStateSnapshot(JNIEnv *env, jclass clazz,
                                                                                   jintArray out)
{
    jint fields[6];
    int values[6];
    int i;

    (void)clazz;
    if (!out || (*env)->GetArrayLength(env, out) < 6)
        return JNI_FALSE;
    if (!PortNativeStateRead(values, 6))
        return JNI_FALSE;
    for (i = 0; i < 6; i++)
        fields[i] = (jint)values[i];
    (*env)->SetIntArrayRegion(env, out, 0, 6, fields);
    return JNI_TRUE;
}

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_TouchControlsView_nativeCheat(JNIEnv *env, jclass clazz, jstring code)
{
    const char *text;

    (void)clazz;
    if (!code)
        return;
    text = (*env)->GetStringUTFChars(env, code, NULL);
    if (text) {
        PortCheatRequest(text);
        (*env)->ReleaseStringUTFChars(env, code, text);
    }
}

/* v1.0.1 (platform/cleo_input.cpp): a letter or digit of the QWERTY toolbar, into PC's cheat string */
extern void PortCleoQueueCheatChar(int c);

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeQueueCheatChar(JNIEnv *env, jclass clazz, jint c)
{
    (void)env;
    (void)clazz;
    PortCleoQueueCheatChar((int)c);
}

JNIEXPORT jstring JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeCoopHud(JNIEnv *env, jclass clazz)
{
    char text[1400];

    (void)clazz;
    PortCoopHud(text, sizeof(text));
    return (*env)->NewStringUTF(env, text);
}

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeCoopChat(JNIEnv *env, jclass clazz, jstring text)
{
    const char *chars;

    (void)clazz;
    if (!text)
        return;
    chars = (*env)->GetStringUTFChars(env, text, NULL);
    if (chars) {
        PortCoopChat(chars);
        (*env)->ReleaseStringUTFChars(env, text, chars);
    }
}

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeCoopTyping(JNIEnv *env, jclass clazz,
                                                                             jboolean typing)
{
    (void)env;
    (void)clazz;
    PortWindowLockFocus(typing ? 1 : 0);
}

/* v1.0.0 (platform/osw_linux.cpp, platform/cleo.cpp): the display cutout's safe insets (fractions of the surface), the
 * in-game settings' LAYAR LEBAR and Auto Aim, and Madara's high jump (salto.cs, off at each start). */
extern void PortJniSetSafeInsets(float left, float right, float top, float bottom);
extern void PortJniRequestWidescreen(int on);
extern void PortJniSetAutoAim(int on);
extern int PortJniAutoAim(void);
extern int PortMadaraJumpEnabled(void);
/* v1.1.0 (56) P10: the cacmods adapter's in-game commands (cacmods_native.cpp; queued for the game thread) */
extern void PortAdapterCommand(int command);
extern int PortAdapterActive(void);
extern void PortSetMadaraJumpEnabled(int on);

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeSetSafeInsets(JNIEnv *env, jclass clazz, jfloat left,
                                                                               jfloat right, jfloat top, jfloat bottom)
{
    (void)env;
    (void)clazz;
    PortJniSetSafeInsets(left, right, top, bottom);
}

// One mailbox per option, UI writes and the game thread alone touches RW and game state.
static int gameOptions[5];
JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeGameOption(JNIEnv *env, jclass clazz, jint item, jint value)
{
    (void)env;
    (void)clazz;
    if ((unsigned)item < 5u && (unsigned)value < 1440u)
        __atomic_store_n(&gameOptions[item], value+1, __ATOMIC_RELEASE);
}
int PortTakeGameOption(int item)
{
    return __atomic_exchange_n(&gameOptions[item], 0, __ATOMIC_ACQUIRE)-1;
}

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeSetWidescreen(JNIEnv *env, jclass clazz, jboolean on)
{
    (void)env;
    (void)clazz;
    PortJniRequestWidescreen(on ? 1 : 0);
}

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeSetAutoAim(JNIEnv *env, jclass clazz, jboolean on)
{
    (void)env;
    (void)clazz;
    PortJniSetAutoAim(on ? 1 : 0);
}

JNIEXPORT jboolean JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeGetAutoAim(JNIEnv *env, jclass clazz)
{
    (void)env;
    (void)clazz;
    return PortJniAutoAim() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeSetMadaraJump(JNIEnv *env, jclass clazz, jboolean on)
{
    (void)env;
    (void)clazz;
    PortSetMadaraJumpEnabled(on ? 1 : 0);
}

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeAdapterCommand(JNIEnv *env, jclass clazz, jint command)
{
    (void)env;
    (void)clazz;
    PortAdapterCommand((int)command);
}

JNIEXPORT jboolean JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeAdapterActive(JNIEnv *env, jclass clazz)
{
    (void)env;
    (void)clazz;
    return PortAdapterActive() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeGetMadaraJump(JNIEnv *env, jclass clazz)
{
    (void)env;
    (void)clazz;
    return PortMadaraJumpEnabled() ? JNI_TRUE : JNI_FALSE;
}

/* v1.0.0 (v43): the in-game PENGATURAN LAUNCHER's Bayangan, Lalu Lintas and Gaya HUD, live (no restart):
 * platform/shadow_quality.cpp, platform/perf_tuning.cpp (taken by the game's thread in osw_linux.cpp) and
 * platform/gtaind_mods.cpp */
extern void PortSetShadowQuality(int quality);
extern int PortRequestedShadowQuality(void);

JNIEXPORT jint JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeRequestedShadowQuality(JNIEnv *env, jclass clazz)
{
    (void)env;
    (void)clazz;
    return PortRequestedShadowQuality();
}
extern void PortSetLowTraffic(int low);
extern void PortSetHudAndroidStyle(int android);

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeSetShadowQuality(JNIEnv *env, jclass clazz,
                                                                                  jint quality)
{
    (void)env;
    (void)clazz;
    PortSetShadowQuality((int)quality); /* 0 off, 1 low, 2 high */
}

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeSetLowTraffic(JNIEnv *env, jclass clazz, jboolean low)
{
    (void)env;
    (void)clazz;
    PortSetLowTraffic(low ? 1 : 0);
}

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeSetHudStyle(JNIEnv *env, jclass clazz,
                                                                             jboolean androidHud)
{
    (void)env;
    (void)clazz;
    PortSetHudAndroidStyle(androidHud ? 1 : 0);
}

/* v1.0.3: Ukuran Peta, live from the in-game PENGATURAN LAUNCHER (gtaind_mods.cpp, clamped to 0.70 - 1.85) */
extern void PortSetRadarScale(float scale);

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeSetRadarScale(JNIEnv *env, jclass clazz,
                                                                               jfloat scale)
{
    (void)env;
    (void)clazz;
    PortSetRadarScale((float)scale);
}

/* Windows virtual keys for CLEO's 0AB0 (platform/cleo_input.cpp): held, tapped for some
 * frames, or text typed key by key. */
extern void PortCleoSetVirtualKey(int vk, int down);
extern void PortCleoPulseVirtualKey(int vk, int frames);
extern void PortCleoTypeVirtualText(const char *text);
extern void PortCleoPulseKeys(const int *keys, int count, int frames);
/* v1.0.3: a floating shortcut's sequence (STM): the keys one after another, 2 frames down and 1 up each */
extern void PortCleoTypeVirtualKeys(const int *keys, int count);

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeTypeVirtualKeys(JNIEnv *env, jclass clazz,
                                                                                  jintArray vks)
{
    jint keys[32];
    jsize count;

    (void)clazz;
    if (!vks)
        return;
    count = (*env)->GetArrayLength(env, vks);
    if (count > 32)
        count = 32;
    (*env)->GetIntArrayRegion(env, vks, 0, count, keys);
    PortCleoTypeVirtualKeys((const int *)keys, (int)count);
}
/* The mission pack that is running, 0 for the game itself (platform/cleo.cpp). */
extern int PortMissionPackId(void);

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativePulseKeyCombo(JNIEnv *env, jclass clazz,
                                                                                jintArray vks, jint frames)
{
    jint keys[8];
    jsize count;

    (void)clazz;
    if (!vks)
        return;
    count = (*env)->GetArrayLength(env, vks);
    if (count > 8)
        count = 8;
    (*env)->GetIntArrayRegion(env, vks, 0, count, keys);
    PortCleoPulseKeys((const int *)keys, (int)count, (int)frames);
}

JNIEXPORT jint JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeMissionPackId(JNIEnv *env, jclass clazz)
{
    (void)env;
    (void)clazz;
    return PortMissionPackId();
}

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeSetVirtualKey(JNIEnv *env, jclass clazz, jint vk,
                                                                                jboolean down)
{
    (void)env;
    (void)clazz;
    PortCleoSetVirtualKey((int)vk, down ? 1 : 0);
}

/* v1.1.0 (56) P01: a held key for one source (key_state.h; pad_owner.h's numbers); vk -1 lets the source's keys go */
extern void PortCleoSetVirtualKeyOwner(int owner, int vk, int down);
extern void PortCleoReleaseVirtualKeyOwner(int owner);

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeSetVirtualKeyOwner(JNIEnv *env, jclass clazz,
                                                                                     jint owner, jint vk,
                                                                                     jboolean down)
{
    (void)env;
    (void)clazz;
    if (vk < 0)
        PortCleoReleaseVirtualKeyOwner((int)owner);
    else
        PortCleoSetVirtualKeyOwner((int)owner, (int)vk, down ? 1 : 0);
}

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativePulseVirtualKey(JNIEnv *env, jclass clazz, jint vk,
                                                                                  jint frames)
{
    (void)env;
    (void)clazz;
    PortCleoPulseVirtualKey((int)vk, (int)frames);
}

JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeTypeVirtualText(JNIEnv *env, jclass clazz,
                                                                                  jstring text)
{
    const char *chars;

    (void)clazz;
    if (!text)
        return;
    chars = (*env)->GetStringUTFChars(env, text, NULL);
    if (chars) {
        PortCleoTypeVirtualText(chars);
        (*env)->ReleaseStringUTFChars(env, text, chars);
    }
}

/* ---- the game's stdout/stderr into logcat and a file --------------------- */

/* The same output, in the player's game folder: the launcher's Copy log action
 * reads it, so a freeze or a silent game can be diagnosed without adb. */
static FILE *port_log;

/* v1.1.0 (55) P01: this library's GNU build-id, from its own PT_NOTE (dl_iterate_phdr finds the module that holds
 * this function) */
#ifndef GTAIND_VERSION_NAME
#define GTAIND_VERSION_NAME "?"
#define GTAIND_VERSION_CODE 0
#endif
#if defined(__aarch64__)
#define GTAIND_ABI "arm64-v8a"
#elif defined(__arm__)
#define GTAIND_ABI "armeabi-v7a"
#elif defined(__x86_64__)
#define GTAIND_ABI "x86_64"
#else
#define GTAIND_ABI "x86"
#endif

struct build_id_search {
    const unsigned char *id;
    size_t length;
};

static int build_id_of_module(struct dl_phdr_info *info, size_t size, void *data)
{
    struct build_id_search *search = (struct build_id_search *)data;
    uintptr_t self = (uintptr_t)&build_id_of_module;
    int i, mine = 0;
    (void)size;
    for (i = 0; i < info->dlpi_phnum; ++i) {
        const ElfW(Phdr) *ph = &info->dlpi_phdr[i];
        uintptr_t start = info->dlpi_addr + ph->p_vaddr;
        if (ph->p_type == PT_LOAD && self >= start && self < start + ph->p_memsz)
            mine = 1;
    }
    if (!mine)
        return 0;
    for (i = 0; i < info->dlpi_phnum; ++i) {
        const ElfW(Phdr) *ph = &info->dlpi_phdr[i];
        if (ph->p_type == PT_NOTE) {
            search->length = GtaIndFindBuildId((const unsigned char *)(info->dlpi_addr + ph->p_vaddr),
                                               (size_t)ph->p_memsz, &search->id);
            if (search->length)
                break;
        }
    }
    return 1;
}

static void port_log_open(const char *dir)
{
    char path[1024];
    time_t now;
    struct tm when;
    char stamp[64];

    if (port_log)
        return;
    snprintf(path, sizeof(path), "%s/port.log", dir);
    port_log = fopen(path, "a");
    if (!port_log)
        return;  /* no storage access, or a folder that is not there: logcat only */
    now = time(NULL);
    localtime_r(&now, &when);
    strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", &when);
    fprintf(port_log, "\n==== GTA SA Port %s, %s ====\n", PORT_VERSION, stamp);
    {
        /* v1.1.0 (55) P01: which build wrote this session (REG-103) */
        struct build_id_search search = {NULL, 0};
        char line[256];
        dl_iterate_phdr(build_id_of_module, &search);
        GtaIndFormatSession(line, sizeof(line), GTAIND_VERSION_NAME, GTAIND_VERSION_CODE, GTAIND_ABI, search.id,
                            search.length);
        fprintf(port_log, "%s, pid %d\n", line, (int)getpid());
        {
            /* v1.1.0 (55) P05: the build, for runtime_status.json (plugin_runtime.cpp) */
            char hex[129], code[16];
            size_t i, n = search.length > 64 ? 64 : search.length;
            for (i = 0; i < n; i++)
                snprintf(hex + i * 2, 3, "%02x", (unsigned)search.id[i]);
            hex[n * 2] = 0;
            setenv("GTASA_PORT_BUILD_ID", hex, 1);
            snprintf(code, sizeof(code), "%d", GTAIND_VERSION_CODE);
            setenv("GTASA_PORT_VERSION_CODE", code, 1);
        }
    }
    fprintf(port_log, "game folder: %s\n", dir);
    fflush(port_log);
}

/* Written straight to port.log from a signal handler (osw_linux.cpp's CrashHandler):
 * the reader thread below dies with the process, so a line sent through the pipe at
 * crash time can be lost. Async-signal-safe: write and fsync only, no stdio. */
void PortLogDirect(const char *text, int length)
{
    if (port_log) {
        if (write(fileno(port_log), text, (size_t)length) < 0) {
        }
        fsync(fileno(port_log));
    }
    /* not stderr: its pipe's reader writes port.log too, which doubled every line there */
    __android_log_write(ANDROID_LOG_ERROR, LOG_TAG, text);
}

/* A line of the port's own logs (port_log.h), written by the calling thread: it is in the file before the caller goes
 * on, where a line in the pipe dies with a crashing process. No fsync: the kernel keeps what was written. */
void PortLogLine(const char *text, int length)
{
    __android_log_write(ANDROID_LOG_INFO, LOG_TAG, text);
    if (port_log) {
        if (write(fileno(port_log), text, (size_t)length) < 0) {
        }
    }
}

/* v1.0.2 (v49): GameActivity's one-line inset diagnostic (SafeInsetMath.diagnostic), sent only when it changed:
 * straight into port.log, one line (line ends become spaces, at most 511 bytes). JNI_FALSE while port.log is not open
 * yet: the activity keeps the line and sends it again (SafeInsetSender.Lines). */
JNIEXPORT jboolean JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeLogLine(JNIEnv *env, jclass clazz, jstring text)
{
    char line[512];
    const char *chars;
    size_t n, i;

    (void)clazz;
    if (!text || !port_log)
        return JNI_FALSE;
    chars = (*env)->GetStringUTFChars(env, text, NULL);
    if (!chars)
        return JNI_FALSE;
    n = strlen(chars);
    if (n > sizeof(line) - 2)
        n = sizeof(line) - 2;
    for (i = 0; i < n; i++)
        line[i] = chars[i] == '\n' || chars[i] == '\r' ? ' ' : chars[i];
    (*env)->ReleaseStringUTFChars(env, text, chars);
    line[n++] = '\n';
    line[n] = 0;
    PortLogLine(line, (int)n);
    return JNI_TRUE;
}

static void *logcat_reader(void *arg)
{
    int fd = (int)(intptr_t)arg;
    char buffer[1024];

    for (;;) {
        ssize_t n = read(fd, buffer, sizeof(buffer) - 1);
        if (n <= 0)
            break;
        buffer[n] = 0;
        __android_log_write(ANDROID_LOG_INFO, LOG_TAG, buffer);
        if (port_log) {
            fwrite(buffer, 1, (size_t)n, port_log);
            fflush(port_log);
        }
    }
    return NULL;
}

static void logcat_start(void)
{
    int fds[2];
    pthread_t thread;

    if (pipe(fds) != 0)
        return;
    dup2(fds[1], STDOUT_FILENO);
    dup2(fds[1], STDERR_FILENO);
    close(fds[1]);
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
    if (pthread_create(&thread, NULL, logcat_reader, (void *)(intptr_t)fds[0]) == 0)
        pthread_detach(thread);
}

/* ---- the folders --------------------------------------------------------- */

/* v1.0.1: dir/name with name matched without case (as the game opens its files, win32.cpp's ResolvePath), written
 * into out; 0 when nothing of that name is there */
static int child_any_case(const char *dir, const char *name, char *out, size_t size)
{
    DIR *folder;
    struct dirent *entry;
    int found = 0;

    snprintf(out, size, "%s/%s", dir, name);
    if (access(out, F_OK) == 0)
        return 1;
    folder = opendir(dir);
    if (!folder)
        return 0;
    while ((entry = readdir(folder)) != NULL) {
        if (strcasecmp(entry->d_name, name) == 0) {
            snprintf(out, size, "%s/%s", dir, entry->d_name);
            found = 1;
            break;
        }
    }
    closedir(folder);
    return found;
}

/* models/gta3.img and data/gta.dat, in any case: a stock PC or clean folder copied from Windows may have
 * MODELS/GTA3.IMG and DATA/GTA.DAT (GateActivity.gameFilesPresent decides the same way) */
static int game_file_at(const char *dir, const char *folder, const char *name)
{
    char sub[1024];
    char path[1024];

    return child_any_case(dir, folder, sub, sizeof(sub)) && child_any_case(sub, name, path, sizeof(path)) &&
           access(path, R_OK) == 0;
}

static int game_files_at(const char *dir)
{
    return game_file_at(dir, "models", "gta3.img") && game_file_at(dir, "data", "gta.dat");
}

/* Copies a file when the destination is missing: the saves and settings made while the port
 * kept the user folder in the app's private storage. */
static void copy_if_missing(const char *from, const char *to)
{
    FILE *in;
    FILE *out;
    char buffer[16384];
    size_t count;

    if (access(to, F_OK) == 0 || access(from, R_OK) != 0)
        return;
    in = fopen(from, "rb");
    if (!in)
        return;
    out = fopen(to, "wb");
    if (!out) {
        fclose(in);
        return;
    }
    while ((count = fread(buffer, 1, sizeof(buffer), in)) > 0)
        fwrite(buffer, 1, count, out);
    fclose(out);
    fclose(in);
}

/* One-time move of the saves and settings from the old private user folder to the new visible one. */
static void copy_old_user_files(const char *old_dir, const char *new_dir)
{
    static const char *names[] = {"GTASAsf1.b", "GTASAsf2.b", "GTASAsf3.b", "GTASAsf4.b",
                                  "GTASAsf5.b", "GTASAsf6.b", "GTASAsf7.b", "GTASAsf8.b",
                                  "gta_sa.set", "settings.ini", NULL};
    char from[1200];
    char to[1200];
    char marker[1200];
    FILE *done;
    int i;

    snprintf(marker, sizeof(marker), "%s/.migrated", new_dir);
    if (access(marker, F_OK) == 0)
        return;
    for (i = 0; names[i]; i++) {
        snprintf(from, sizeof(from), "%s/%s", old_dir, names[i]);
        snprintf(to, sizeof(to), "%s/%s", new_dir, names[i]);
        copy_if_missing(from, to);
    }
    done = fopen(marker, "wb");
    if (done)
        fclose(done);
}

/* The user's files (saves, gta_sa.set, settings, gallery) live in <game folder>/user, so a downloaded
 * GTASAsf1.b can be dropped in with a file manager, the way modloader folders used to be dropped into
 * the game folder. If that folder cannot be written (the all-files access was not granted), the app's
 * own private user folder is kept instead. */
static void choose_user_folder(const char *game_dir, const char *internal, char *user, unsigned size)
{
    char candidate[1024];

    snprintf(candidate, sizeof(candidate), "%s/user", game_dir);
    mkdir(candidate, 0770);
    if (access(candidate, W_OK) == 0) {
        if (internal && *internal) {
            char old[1024];
            snprintf(old, sizeof(old), "%s/user", internal);
            copy_old_user_files(old, candidate);
        }
        snprintf(user, size, "%s", candidate);
        return;
    }
    if (internal && *internal)
        snprintf(user, size, "%s/user", internal);
    else
        snprintf(user, size, "/data/data/mu.alma.gtasa.gtaind/files/user");
}

/* The launcher's settings (GateActivity writes launcher.conf into the app's files
 * folder): the game folder, the video mode and fullscreen. The native port reads
 * these as the environment variables it already knows. */
static void read_launcher_conf(const char *internal, char *game_dir, size_t game_size)
{
    /* A later launch may omit the option or select a different installation. */
    unsetenv("GTASA_PORT_ASI_PROFILES");
    char path[1024];
    char line[2048];
    FILE *file;

    /* the process outlives the game (SDL unloads libmain.so, then starts it again for
     * the next session), so a setting the launcher no longer wants must not linger */
    unsetenv("GTASA_PORT_VIDEOMODE");
    unsetenv("GTASA_PORT_WINDOWED");
    unsetenv("GTASA_RENDERER");
    unsetenv("GTASA_PORT_AUDIO");
    unsetenv("GTASA_PORT_SHADOWS");
    unsetenv("GTASA_PORT_COOP");
    unsetenv("GTASA_PORT_COOP_NAME");
    unsetenv("GTASA_PORT_COOP_ADDR");
    unsetenv("GTASA_PORT_COOP_PORT");
    unsetenv("GTASA_PORT_COOP_ONLINE");
    unsetenv("GTASA_PORT_COOP_ROOM");
    unsetenv("GTASA_PORT_IMFX");
    unsetenv("GTASA_PORT_RADARRECT");
    unsetenv("GTASA_PORT_DRIVERVIEW");
    unsetenv("GTASA_PORT_WIDESCREEN");
    unsetenv("GTASA_PORT_WORLD_WIDTH");
    unsetenv("GTASA_PORT_CAR_FILL");
    unsetenv("GTASA_PORT_MISSION_RETRY");
    unsetenv("GTASA_PORT_DEVICE_TIER_MB");
    unsetenv("GTASA_PORT_LOW_RAM");  /* v1.0.2 (v49): Android Go, from the launcher */
    /* Phase 7D: the GRAPHICS performance knobs (port/linux/platform/perf_tuning.cpp) */
    unsetenv("GTASA_PORT_GFX_PRESET");
    unsetenv("GTASA_PORT_POSTFX");
    unsetenv("GTASA_PORT_PLANTS");
    unsetenv("GTASA_PORT_REFLECTIONS");
    unsetenv("GTASA_PORT_DRAW_DIST");
    unsetenv("GTASA_PORT_TRAFFIC");
    unsetenv("GTASA_PORT_TEX_CAP");
    unsetenv("GTASA_PORT_ATC");
    unsetenv("GTASA_PORT_FADE_RESYNC");
    /* Phase 7E: the streaming budget when limit_adjuster.ini can't be written (limits.cpp), the HUD style (gtaind_mods.cpp)
       and the cheap colour filter with Post-FX off (perf_tuning.cpp) */
    unsetenv("GTASA_PORT_STREAMING_MB");
    unsetenv("GTASA_PORT_STREAMING_OVERRIDE");
    unsetenv("GTASA_PORT_HUD_STYLE");
    unsetenv("GTASA_PORT_RADAR_SCALE");  /* v1.0.3: Ukuran Peta (gtaind_mods.cpp PortRadarScale) */
    unsetenv("GTASA_PORT_COLORFILTER");
    unsetenv("GTASA_PORT_BRIGHTNESS");  /* v1.1.0 (56) P11B: KECERAHAN, once (osw_linux.cpp) */
    /* Phase 7H: SpeedFX, off unless speedfx=1 (perf_tuning.cpp) */
    unsetenv("GTASA_PORT_SPEEDFX");
    /* v1.1.0 (55) P04/P05: this launch's ids and Safe Mode (plugin_runtime.cpp) */
    unsetenv("GTASA_PORT_SESSION");
    unsetenv("GTASA_PORT_INSTALLATION");
    unsetenv("GTASA_PORT_UPSCALE");
    unsetenv("GTASA_PORT_SAFE_MODE");
    unsetenv("GTASA_PORT_OCCLUSION");
    /* v1.0.0: Auto Aim, on unless auto_aim=0 (osw_linux.cpp's PortAutoAimEnabled) */
    unsetenv("GTASA_PORT_AUTO_AIM");

    snprintf(path, sizeof(path), "%s/launcher.conf", internal);
    file = fopen(path, "r");
    if (!file)
        return;
    while (fgets(line, sizeof(line), file)) {
        char *newline = strchr(line, '\n');
        char *equals;
        char *key;
        char *value;
        size_t length;

        if (newline)
            *newline = 0;
        equals = strchr(line, '=');
        if (!equals)
            continue;
        *equals = 0;
        key = line;
        value = equals + 1;
        length = strlen(value);
        while (length > 0 && (value[length - 1] == '\r' || value[length - 1] == ' '))
            value[--length] = 0;

        if (!strcmp(key, "datadir") && *value)
            snprintf(game_dir, game_size, "%s", value);
        else if (!strcmp(key, "upscale") && *value)
            setenv("GTASA_PORT_UPSCALE", value, 1);
        else if (!strcmp(key, "resolution") && *value)
            setenv("GTASA_PORT_VIDEOMODE", value, 1);
        else if (!strcmp(key, "fullscreen") && strcmp(value, "0") == 0)
            setenv("GTASA_PORT_WINDOWED", "1", 1);
        else if (!strcmp(key, "renderer") && *value)
            setenv("GTASA_RENDERER", value, 1);
        else if (!strcmp(key, "audio") && !strcmp(value, "off"))
            setenv("GTASA_PORT_AUDIO", "off", 1);
        else if (!strcmp(key, "shadows") && *value) {
            setenv("GTASA_PORT_SHADOWS", value, 1);
            /* The launcher selection also wins over a cached default if native startup queried it early. */
            PortSetShadowQuality(!strcmp(value, "off") ? 0 : !strcmp(value, "high") ? 2 : 1);
        }
        else if (!strcmp(key, "coop"))
            setenv("GTASA_PORT_COOP", value, 1);
        else if (!strcmp(key, "coop_name"))
            setenv("GTASA_PORT_COOP_NAME", value, 1);
        else if (!strcmp(key, "coop_addr"))
            setenv("GTASA_PORT_COOP_ADDR", value, 1);
        else if (!strcmp(key, "coop_port") && *value)
            setenv("GTASA_PORT_COOP_PORT", value, 1);
        else if (!strcmp(key, "coop_online") && *value)
            setenv("GTASA_PORT_COOP_ONLINE", value, 1);
        else if (!strcmp(key, "coop_room") && *value)
            setenv("GTASA_PORT_COOP_ROOM", value, 1);
        else if (!strcmp(key, "imfx"))
            setenv("GTASA_PORT_IMFX", value, 1);
        else if (!strcmp(key, "radarrect"))
            setenv("GTASA_PORT_RADARRECT", value, 1);
        else if (!strcmp(key, "driverview"))
            setenv("GTASA_PORT_DRIVERVIEW", value, 1);
        else if (!strcmp(key, "widescreen"))
            setenv("GTASA_PORT_WIDESCREEN", value, 1);
        else if (!strcmp(key, "world_width"))
            setenv("GTASA_PORT_WORLD_WIDTH", value, 1);
        else if (!strcmp(key, "car_fill"))
            setenv("GTASA_PORT_CAR_FILL", value, 1);
        else if (!strcmp(key, "mission_retry"))
            setenv("GTASA_PORT_MISSION_RETRY", value, 1);
        else if (!strcmp(key, "device_tier"))
            setenv("GTASA_PORT_DEVICE_TIER_MB", value, 1);
        else if (!strcmp(key, "low_ram") && *value)
            setenv("GTASA_PORT_LOW_RAM", value, 1);
        else if (!strcmp(key, "gfx_preset") && *value)
            setenv("GTASA_PORT_GFX_PRESET", value, 1);
        else if (!strcmp(key, "adaptive_quality") && *value)  /* v1.1.0 (55): experimental, perf_tuning.cpp */
            setenv("GTASA_PORT_ADAPTIVE", value, 1);
        else if (!strcmp(key, "lua_imgui") && *value)  /* v1.1.0 (55) P10: the EXPERIMENTAL Lua ImGui subset, off */
            setenv("GTASA_PORT_LUA_IMGUI", value, 1);
        else if (!strncmp(key, "cacmods", 7) && *value) {
            /* v1.1.0 (56) P10: cacmods=, cacmods_weather= ... -> GTASA_PORT_CACMODS, GTASA_PORT_CACMODS_WEATHER ... */
            static const char *const known[] = {"cacmods", "cacmods_weather", "cacmods_hour", "cacmods_minute",
                                                "cacmods_lock", "cacmods_thermal", "cacmods_damage",
                                                "cacmods_damage_ms", "cacmods_fps"};
            size_t k;
            for (k = 0; k < sizeof(known) / sizeof(known[0]); k++) {
                if (!strcmp(key, known[k])) {
                    char name[48];
                    size_t i;
                    snprintf(name, sizeof(name), "GTASA_PORT_%s", key);
                    for (i = 0; name[i]; i++)
                        if (name[i] >= 'a' && name[i] <= 'z')
                            name[i] = (char)(name[i] - 'a' + 'A');
                    setenv(name, value, 1);
                    break;
                }
            }
        }
        else if (!strcmp(key, "asi_poc") && *value)  /* v1.1.0 (55) P11: the EXPERIMENTAL PoC plugin, off */
            setenv("GTASA_PORT_ASI_POC", value, 1);
        else if (!strcmp(key, "asi_bullet_time") && *value)
            setenv("GTASA_PORT_ASI_BULLET_TIME", value, 1);
        else if (!strcmp(key, "asi_visuals") && *value)
            setenv("GTASA_PORT_ASI_VISUALS", value, 1);
        else if (!strcmp(key, "asi_profiles") && *value)
            setenv("GTASA_PORT_ASI_PROFILES", value, 1);
        else if (!strcmp(key, "input_trace") && *value)  /* v1.1.0 (56) P04: input_trace.h, OFF unless set */
            setenv("GTASA_PORT_INPUT_TRACE", value, 1);
        else if (!strcmp(key, "brightness") && *value)  /* v1.1.0 (56) P11B: graphics_parity.h, 0..384 */
            setenv("GTASA_PORT_BRIGHTNESS", value, 1);
        else if (!strcmp(key, "radarshape") && *value)  /* v1.1.0 (56) P08: radar_shape.h, auto/round/square */
            setenv("GTASA_PORT_RADARSHAPE", value, 1);
        else if (!strcmp(key, "install_id") && *value)  /* v1.1.0 (56) P08: the [radar] line's installation */
            setenv("GTASA_PORT_INSTALL_ID", value, 1);
        else if (!strcmp(key, "aerial_trace") && *value)  /* v1.1.0 (56) P05: aerial_policy.h's [aerial], OFF */
            setenv("GTASA_PORT_AERIAL_TRACE", value, 1);
        else if (!strcmp(key, "perf_monitor") && *value)  /* v1.1.0 (55) P09: perf_monitor.h, OFF unless set */
            setenv("GTASA_PORT_PERF_MONITOR", value, 1);
        else if (!strcmp(key, "perf_interval") && *value)
            setenv("GTASA_PORT_PERF_INTERVAL", value, 1);
        else if (!strcmp(key, "session_id") && *value)  /* v1.1.0 (55) P05: runtime_status.json */
            setenv("GTASA_PORT_SESSION", value, 1);
        else if (!strcmp(key, "installation_id") && *value)
            setenv("GTASA_PORT_INSTALLATION", value, 1);
        else if (!strcmp(key, "safe_mode") && *value)
            setenv("GTASA_PORT_SAFE_MODE", value, 1);
        else if (!strcmp(key, "postfx") && *value)
            setenv("GTASA_PORT_POSTFX", value, 1);
        else if (!strcmp(key, "plants") && *value)
            setenv("GTASA_PORT_PLANTS", value, 1);
        else if (!strcmp(key, "reflections") && *value)
            setenv("GTASA_PORT_REFLECTIONS", value, 1);
        else if (!strcmp(key, "draw_dist") && *value)
            setenv("GTASA_PORT_DRAW_DIST", value, 1);
        else if (!strcmp(key, "speedfx") && *value)
            setenv("GTASA_PORT_SPEEDFX", value, 1);
        else if (!strcmp(key, "occlusion") && *value)
            setenv("GTASA_PORT_OCCLUSION", value, 1);
        else if (!strcmp(key, "traffic") && *value)
            setenv("GTASA_PORT_TRAFFIC", value, 1);
        else if (!strcmp(key, "tex_cap") && *value)
            setenv("GTASA_PORT_TEX_CAP", value, 1);
        else if (!strcmp(key, "atc") && *value)
            setenv("GTASA_PORT_ATC", value, 1);
        else if (!strcmp(key, "fade_resync") && *value)
            setenv("GTASA_PORT_FADE_RESYNC", value, 1);
        else if (!strcmp(key, "streaming_mb") && *value)
            setenv("GTASA_PORT_STREAMING_MB", value, 1);
        else if (!strcmp(key, "streaming_override") && *value)
            setenv("GTASA_PORT_STREAMING_OVERRIDE", value, 1);
        else if (!strcmp(key, "hud_style") && *value)
            setenv("GTASA_PORT_HUD_STYLE", value, 1);
        else if (!strcmp(key, "radar_scale") && *value)
            setenv("GTASA_PORT_RADAR_SCALE", value, 1);
        else if (!strcmp(key, "colorfilter") && *value)
            setenv("GTASA_PORT_COLORFILTER", value, 1);
        else if (!strcmp(key, "auto_aim") && *value)
            setenv("GTASA_PORT_AUTO_AIM", value, 1);
    }
    fclose(file);

    /* Phase 7H: the launcher writes launcher.conf afresh at every PLAY, so the two debug switches it has no control
       for are also read from port_debug.conf in the game folder (speedfx=1, occlusion=0), which the player writes */
    if (game_dir[0]) {
        snprintf(path, sizeof(path), "%s/port_debug.conf", game_dir);
        file = fopen(path, "r");
        if (file) {
            while (fgets(line, sizeof(line), file)) {
                char *equals = strchr(line, '=');
                char *value;
                size_t length;
                if (!equals)
                    continue;
                *equals = 0;
                value = equals + 1;
                length = strlen(value);
                while (length > 0 && (value[length - 1] == '\n' || value[length - 1] == '\r' ||
                                      value[length - 1] == ' '))
                    value[--length] = 0;
                if (!strcmp(line, "speedfx") && *value)
                    setenv("GTASA_PORT_SPEEDFX", value, 1);
                else if (!strcmp(line, "occlusion") && *value)
                    setenv("GTASA_PORT_OCCLUSION", value, 1);
            }
            fclose(file);
        }
    }
}

int main(int argc, char **argv)
{
    static char game[1024];
    static char fallback[1024];
    static char user[1024];
    const char *dir;
    const char *external, *internal;
    char *args[2];
    int result;

    (void)argc;
    (void)argv;

    /* v1.1.0 (55) P12: port.log opens once the launcher's folder is known (below), so each installation of the Game
     * Library keeps its own log (reading launcher.conf is all that happens before it: its lines reach logcat only) */
    logcat_start();
    __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "GTA SA Port %s", PORT_VERSION);

    /* the launcher's settings, then the folders the game expects */
    internal = SDL_AndroidGetInternalStoragePath();
    game[0] = 0;
    if (internal) {
        read_launcher_conf(internal, game, sizeof(game));
        snprintf(user, sizeof(user), "%s/user", internal);
    } else {
        snprintf(user, sizeof(user), "/data/data/mu.alma.gtasa.gtaind/files/user");
    }
    mkdir(user, 0770);

    dir = game[0] ? game : GAME_DIR;
    port_log_open(dir);  /* the active installation's folder */
    port_log_open(GAME_DIR);  /* that folder cannot be written: the default one, as before (no-op once open) */

    /* the player's folder, else the app's own external/internal folders (kept apart from
     * the launcher's path, which a fallback must not overwrite) */
    if (!game_files_at(dir)) {
        external = SDL_AndroidGetExternalStoragePath();
        if (external) {
            snprintf(fallback, sizeof(fallback), "%s/game", external);
            if (game_files_at(fallback)) {
                dir = fallback;
                __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "no game files at %s, using %s", game[0] ? game : GAME_DIR,
                                    dir);
            }
        }
    }
    if (!game_files_at(dir)) {
        internal = SDL_AndroidGetInternalStoragePath();
        if (internal) {
            snprintf(fallback, sizeof(fallback), "%s/game", internal);
            if (game_files_at(fallback)) {
                dir = fallback;
                __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "no game files at %s, using %s", game[0] ? game : GAME_DIR,
                                    dir);
            }
        }
    }

    setenv("GTASA_DATA", dir, 1);
    /* the user's files where a file manager can reach them: <game folder>/user */
    choose_user_folder(dir, internal, user, sizeof(user));
    mkdir(user, 0770);
    setenv("GTASA_USER_DIR", user, 1);

    __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "game data %s", dir);
    __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "user files %s", user);
    __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "video mode %s%s",
                        getenv("GTASA_PORT_VIDEOMODE") ? getenv("GTASA_PORT_VIDEOMODE") : "native",
                        getenv("GTASA_PORT_WINDOWED") ? " (windowed)" : " (fullscreen)");
    fprintf(stderr, "GTA SA Port %s, audio %s\n", PORT_VERSION,
            getenv("GTASA_PORT_AUDIO") ? getenv("GTASA_PORT_AUDIO") : "on");

    if (chdir(dir) != 0)
        __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, "chdir %s failed", dir);

    /* the game reads argc/argv for --data and friends; the folders are set above */
    args[0] = (char *)"gta_sa";
    args[1] = NULL;
    result = gtasa_main(1, args);

    __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "gtasa_main returned %d", result);
    return result;
}

extern void PortTrimMemory(int level);
JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeTrimMemory(JNIEnv *env, jclass cls, jint level)
{
    (void)env;
    (void)cls;
    PortTrimMemory(level);
}

extern void PortReleaseExternalMouse(void);
JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeReleaseExternalMouse(JNIEnv *env, jclass cls)
{
    (void)env;
    (void)cls;
    PortReleaseExternalMouse();
}

extern void PortSwimLook(int dx, int dy);
JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeSwimLook(JNIEnv *env, jclass cls, jint dx, jint dy)
{
    (void)env;
    (void)cls;
    PortSwimLook(dx, dy);
}

extern void PortExternalMouseMotion(int dx, int dy);
JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeExternalMouseMotion(JNIEnv *env, jclass cls, jint dx, jint dy)
{
    (void)env;
    (void)cls;
    PortExternalMouseMotion(dx, dy);
}

extern void PortExternalMouseButton(int mask);
JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeExternalMouseButton(JNIEnv *env, jclass cls, jint mask)
{
    (void)env;
    (void)cls;
    PortExternalMouseButton(mask);
}

extern void PortExternalMouseWheel(int wheel);
JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativeExternalMouseWheel(JNIEnv *env, jclass cls, jint wheel)
{
    (void)env;
    (void)cls;
    PortExternalMouseWheel(wheel);
}

extern void PortPhysicalLook(int percent, int flags);
JNIEXPORT void JNICALL Java_mu_alma_gtasa_port_GameActivity_nativePhysicalLook(JNIEnv *env, jclass cls, jint percent, jint flags)
{
    (void)env;
    (void)cls;
    PortPhysicalLook(percent, flags);
}
