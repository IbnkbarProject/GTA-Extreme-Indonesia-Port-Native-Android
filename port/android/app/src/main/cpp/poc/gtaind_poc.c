/*
 * v1.1.0 (55) P11: GTA Extreme Indonesia's proof-of-concept native plugin (EXPERIMENTAL, original code).
 * libgtaind_poc.so ships in the APK; asi_loader.cpp loads it only when the launcher's switch ASI PoC is on, never in
 * Safe Mode. It uses the plugin API alone (pc_plugin_api.h): a HUD line with the frame rate, a colour pulse, and the
 * settings of <game>/plugins/gtaind_poc.ini:
 *     text=GTA IND PoC     (the label, up to 40 bytes)
 *     x=2  y=30            (percent of the screen, from the top left)
 *     size=20              (pixels)
 *     pulse=1              (0: a steady colour)
 */
#include "../../../../../../linux/platform/pc_plugin_api.h"

#include <stdio.h>

#define POC_EXPORT __attribute__((visibility("default")))

static const GtaIndPluginApi *gApi;
static char gLabel[41] = "GTA IND PoC";
static float gX = 0.02f, gY = 0.30f, gSize = 20.0f;
static int gPulse = 1, gPaused;
static unsigned gLastShown;

static float Percent(int value, int lo, int hi)
{
    if (value < lo) value = lo;
    if (value > hi) value = hi;
    return (float)value / 100.0f;
}

static void Frame(void *user)
{
    char line[GTAIND_PLUGIN_HUD_TEXT + 1];
    unsigned now = gApi->game_time_ms();
    unsigned phase, green;
    (void)user;
    if (now - gLastShown < 100u && gLastShown != 0u)
        return; /* ten updates a second are plenty for a counter */
    gLastShown = now ? now : 1u;
    phase = (now / 8u) % 512u; /* a 4 s triangle wave */
    green = gPulse ? (phase < 256u ? phase : 511u - phase) : 255u;
    snprintf(line, sizeof(line), "%s  FPS %d", gLabel, gApi->fps());
    gApi->hud_text(0, gX, gY, 0xFF000000u | (0x40u << 16) | (green << 8) | 0x40u, gSize, line);
}

static void Pause(int paused, void *user)
{
    (void)user;
    gPaused = paused;
    if (!paused)
        gLastShown = 0u; /* show the count again at once */
}

POC_EXPORT unsigned GtaIndPluginGetApiVersion(void)
{
    return GTAIND_PLUGIN_API_VERSION;
}

POC_EXPORT int GtaIndPluginInit(const GtaIndPluginApi *api)
{
    int size;
    if (!api || api->size < sizeof(GtaIndPluginApi) || (api->version >> 16) != GTAIND_PLUGIN_API_MAJOR)
        return 1;
    gApi = api;
    gLastShown = 0u;
    gPaused = 0;
    if (api->config_text("text", gLabel, (int)sizeof(gLabel)) <= 0)  /* missing or empty: the default */
        snprintf(gLabel, sizeof(gLabel), "GTA IND PoC");
    gX = Percent(api->config_int("x", 2), 0, 95);
    gY = Percent(api->config_int("y", 30), 0, 95);
    size = api->config_int("size", 20);
    gSize = (float)(size < 8 ? 8 : size > 96 ? 96 : size);
    gPulse = api->config_int("pulse", 1) != 0;
    api->on_frame(Frame, NULL);
    api->on_pause(Pause, NULL);
    api->log("PoC plugin ready (HUD line + FPS)");
    return 0;
}
