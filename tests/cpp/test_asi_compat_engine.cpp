// EOL (65) P17D: C++98 host unit tests for port/linux/platform/asi_compat_engine.h.
#include "harness.h"
#include "asi_compat_engine.h"

namespace {

struct MockServices : public asi_compat::Services {
    int fps;
    bool keyDown[256];
    bool dyomTyping;
    int forcedWeather;
    int weatherReleases;
    int clockHour;
    bool infrared;
    float timeScale;
    int hudDraws;
    char lastHudText[64];
    unsigned hudRgb[3];
    int hudAlpha;
    int camDist[asi_visuals::COUNT];
    int restores;
    char lastStatusState[32];
    int flushes;

    MockServices() : fps(60), dyomTyping(false), forcedWeather(-1), weatherReleases(0),
                     clockHour(-1), infrared(false), timeScale(1.0f), hudDraws(0),
                     hudAlpha(150), restores(0), flushes(0) {
        memset(keyDown, 0, sizeof(keyDown));
        memset(lastHudText, 0, sizeof(lastHudText));
        memset(hudRgb, 0, sizeof(hudRgb));
        memset(camDist, 0, sizeof(camDist));
        memset(lastStatusState, 0, sizeof(lastStatusState));
    }
    virtual int Fps() { return fps; }
    virtual bool KeyDown(int vk) { return vk > 0 && vk < 256 && keyDown[vk]; }
    virtual bool IsDyomTyping() { return dyomTyping; }
    virtual void ForceWeather(int type) { forcedWeather = type; }
    virtual void ReleaseWeather() { weatherReleases++; forcedWeather = -1; }
    virtual void SetClock(int hour, int) { clockHour = hour; }
    virtual bool Infrared() { return infrared; }
    virtual void SetInfrared(bool on) { infrared = on; }
    virtual float TimeScale() { return timeScale; }
    virtual void SetTimeScale(float scale) { timeScale = scale; }
    virtual void DrawHudText(float, float, unsigned, float, const char *text) {
        hudDraws++;
        asi_compat::CopyBounded(lastHudText, sizeof(lastHudText), text);
    }
    virtual void ApplyHudColor(int slot, unsigned rgb) {
        if (slot >= 0 && slot < 3) hudRgb[slot] = rgb;
    }
    virtual void ApplyHudAlpha(int alpha) { hudAlpha = alpha; }
    virtual void ApplyCameraOffset(int weaponIdx, int dist, int, int) {
        if (weaponIdx >= 0 && weaponIdx < asi_visuals::COUNT) camDist[weaponIdx] = dist;
    }
    virtual void RestoreVisualDefaults() { restores++; }
    virtual void NoteStatus(const char *, const char *state, const char *) {
        asi_compat::CopyBounded(lastStatusState, sizeof(lastStatusState), state);
    }
    virtual void FlushStatus() { flushes++; }
};

void TestSafeModeAndLoadPlugins() {
    CASE("Safe Mode and LoadPlugins=0 disable engine completely", "EOL65-SAFE-MODE");
    const char *wire =
        "profile p1\n"
        "plugin test.asi\n"
        "origin deterministic\n"
        "bind hud.fps.display HUD_FPS_DISPLAY 1\n"
        "end\n";
    asi_compat::Engine e;
    CHECK_EQ(e.LoadBuffer(wire, true, true), 0);
    CHECK(!e.IsEnabled());
    CHECK_EQ(e.LoadBuffer(wire, false, false), 0);
    CHECK(!e.IsEnabled());
    CHECK_EQ(e.LoadBuffer(wire, false, true), 1);
    CHECK(e.IsEnabled());
}

void TestRejectInvalidCapabilities() {
    CASE("Unknown or unimplemented capabilities and out-of-range values are rejected", "EOL65-CAP-VAL");
    const char *bad =
        "profile pbad\n"
        "plugin bad.asi\n"
        "origin ai_assisted\n"
        "bind hack.unknown HUD_FPS_DISPLAY 1\n"
        "bind gfx.directx9.custom_shader NONE 1\n"
        "bind hud.radar.bg_alpha HUD_RADAR_ALPHA 999\n"
        "bind env.weather.force ENV_WEATHER_FORCE 99\n"
        "end\n";
    asi_compat::Engine e;
    CHECK_EQ(e.LoadBuffer(bad, false, true), 0);
    CHECK(!e.IsEnabled());
}

void TestFourGenericFamiliesAndRollback() {
    CASE("All 4 generic families invoke real handlers and roll back cleanly on shutdown", "EOL65-NATIVE-HANDLER");
    const char *wire =
        "profile p_all\n"
        "plugin combo.asi\n"
        "origin deterministic\n"
        "bind hud.radar.health_color HUD_RADAR_COLOR 0:16711744\n"
        "bind hud.radar.bg_alpha HUD_RADAR_ALPHA 200\n"
        "bind camera.shoulder.weapon_offset CAMERA_SHOULDER_OFFSET 9:1670:350:120\n"
        "bind hud.text.overlay HUD_TEXT_OVERLAY FPS_{fps}\n"
        "bind input.key_trigger.slow_motion INPUT_TRIGGER_SLOWMO 119:40\n"
        "bind env.weather.force ENV_WEATHER_FORCE 8\n"
        "bind env.clock.set ENV_CLOCK_SET 14\n"
        "bind gfx.infrared.vision GFX_INFRARED_VISION 1\n"
        "end\n";
    MockServices svc;
    asi_compat::Engine e;
    CHECK_EQ(e.LoadBuffer(wire, false, true), 1);
    e.Activate(svc);
    CHECK_EQ(svc.hudRgb[0], 16711744u);
    CHECK_EQ(svc.hudAlpha, 200);
    CHECK_EQ(svc.camDist[9], 1670);
    CHECK_EQ(svc.forcedWeather, 8);
    CHECK_EQ(svc.clockHour, 14);
    CHECK(svc.infrared);
    CHECK(!strcmp(svc.lastStatusState, "applied"));

    // In-play frame formats FPS text & triggers slow motion on VK 119
    svc.fps = 57;
    svc.keyDown[119] = true;
    e.OnFrame(true, false, svc);
    CHECK_EQ(svc.hudDraws, 1);
    CHECK(!strcmp(svc.lastHudText, "FPS 57"));
    CHECK(svc.timeScale < 0.45f && svc.timeScale > 0.35f);
    CHECK(!strcmp(svc.lastStatusState, "running"));

    // DYOM typing suppresses key trigger; pause clears drawing
    svc.dyomTyping = true;
    e.OnFrame(true, false, svc);
    CHECK(svc.timeScale > 0.99f);
    int prevDraws = svc.hudDraws;
    e.OnFrame(true, true, svc);
    CHECK_EQ(svc.hudDraws, prevDraws);

    // Shutdown rolls back owned effects
    e.Shutdown(svc);
    CHECK_EQ(svc.weatherReleases, 1);
    CHECK(!svc.infrared);
    CHECK_EQ(svc.restores, 1);
    CHECK(!e.IsEnabled());
}

} // namespace

int main() {
    TestSafeModeAndLoadPlugins();
    TestRejectInvalidCapabilities();
    TestFourGenericFamiliesAndRollback();
    return gtaind_test::Finish("test_asi_compat_engine");
}
