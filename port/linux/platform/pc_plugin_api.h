/*
 * v1.1.0 (55) P11: GTA Extreme Indonesia's native plugin API (EXPERIMENTAL), for arm64-v8a / armeabi-v7a ELF plugins
 * loaded by asi_loader.cpp. C89 and C++98 compatible; nothing here hands a plugin a game pointer or a memory address.
 *
 * A plugin may export, all optional:
 *   unsigned GtaIndPluginGetApiVersion(void);            the GTAIND_PLUGIN_API_VERSION it was built against
 *   int      GtaIndPluginInit(const GtaIndPluginApi *);  0 = ready; anything else = it refused (noted "failed")
 *   void     InitializeASI(void);                        the Ultimate ASI Loader entry, exactly as before v55
 *
 * A plugin with only InitializeASI loads exactly as in v1.0.x. With the API symbols, the loader checks the major
 * version: another major refuses the API path only (InitializeASI, when exported, still runs). The table stays valid
 * for the whole process; a plugin keeps the pointer. Every call is from the game thread.
 */
#ifndef GTAIND_PC_PLUGIN_API_H
#define GTAIND_PC_PLUGIN_API_H

#define GTAIND_PLUGIN_API_MAJOR 1u
#define GTAIND_PLUGIN_API_MINOR 1u
#define GTAIND_PLUGIN_API_VERSION ((GTAIND_PLUGIN_API_MAJOR << 16) | GTAIND_PLUGIN_API_MINOR)

#define GTAIND_PLUGIN_HUD_SLOTS 4    /* text lines per plugin */
#define GTAIND_PLUGIN_HUD_TEXT 63    /* bytes of one line, without the 0 */

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*GtaIndFrameCallback)(void *user);
typedef void (*GtaIndPauseCallback)(int paused, void *user);

typedef struct GtaIndPluginApi
{
    unsigned size;     /* sizeof(GtaIndPluginApi) of the game: fields past a plugin's own size are not there */
    unsigned version;  /* GTAIND_PLUGIN_API_VERSION of the game */

    /* one line to port.log, prefixed with the plugin's file name */
    void (*log)(const char *text);

    /* a HUD text line kept on screen until cleared: slot 0..3, x / y in 0..1 of the screen (top left), ARGB colour,
       size in pixels (8..96); returns 0 when refused (bad slot, empty text, numbers out of range) */
    int (*hud_text)(int slot, float x, float y, unsigned argb, float sizePx, const char *text);
    void (*hud_clear)(int slot);

    /* the frame rate the game measures (frames in the last second) */
    int (*fps)(void);
    /* game time in milliseconds (stops while paused) */
    unsigned (*game_time_ms)(void);

    /* the plugin's own settings: <plugin file without extension>.ini, key=value lines (no sections needed);
       a missing key gives the fallback */
    int (*config_int)(const char *key, int fallback);
    /* copies the value (cut to cap - 1 bytes); returns its length, or -1 when the key is missing */
    int (*config_text)(const char *key, char *out, int cap);

    /* lifecycle: called each frame while in play, and when the game pauses or resumes; one of each per plugin
       (a second call replaces the first; NULL removes it) */
    void (*on_frame)(GtaIndFrameCallback callback, void *user);
    void (*on_pause)(GtaIndPauseCallback callback, void *user);

    /* 1.1: only inside on_frame. Virtual key 1..255. Slow motion is a request
       for this frame only, 0.1..1.0. Mission/engine time changes have priority. */
    int (*key_down)(int vk);
    int (*slow_motion)(float scale);
} GtaIndPluginApi;

typedef unsigned (*GtaIndPluginGetApiVersionFunction)(void);
typedef int (*GtaIndPluginInitFunction)(const GtaIndPluginApi *api);

#ifdef __cplusplus
}
#endif

#endif
