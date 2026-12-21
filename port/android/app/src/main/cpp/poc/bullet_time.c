/* Original native example using only the public 1.1 plugin ABI. */
#include "../../../../../../linux/platform/pc_plugin_api.h"
#define EXPORT __attribute__((visibility("default")))
static const GtaIndPluginApi *game;
static int key;
static float speed;

static void frame(void *user) {
    (void)user;
    if (game->key_down(key)) game->slow_motion(speed);
}

EXPORT unsigned GtaIndPluginGetApiVersion(void) { return GTAIND_PLUGIN_API_VERSION; }
EXPORT int GtaIndPluginInit(const GtaIndPluginApi *api) {
    int percent;
    if (!api || api->size < sizeof(*api) || !api->key_down || !api->slow_motion) return -1;
    game = api;
    key = api->config_int("vk", 0x77); /* F8 */
    percent = api->config_int("percent", 35);
    if (key < 1 || key > 255 || percent < 10 || percent > 100) return -1;
    speed = percent / 100.0f;
    api->on_frame(frame, 0);
    return 0;
}
