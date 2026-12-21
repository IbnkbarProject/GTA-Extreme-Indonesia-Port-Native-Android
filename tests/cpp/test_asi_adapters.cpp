// v1.1.0 (56) P09/P10 (REG-268..272): asi_adapters.h (Layer C), cacmods_policy.h (the cacmods adapter),
// d2d_subset.h (Layer E) and their guarded call sites.
#include "harness.h"
#include "asi_adapters.h"
#include "asi_visuals.h"
#include "cacmods_policy.h"
#include "d2d_subset.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

namespace
{

std::string Text(const std::string &path)
{
    std::string raw, out;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return out;
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        raw.append(buf, n);
    fclose(f);
    for (size_t i = 0; i < raw.size(); i++)
        if (raw[i] != '\r')
            out += raw[i];
    return out;
}

std::string Repo(const char *rel)
{
    std::string here = __FILE__;
    for (size_t i = 0; i < here.size(); i++)
        if (here[i] == '\\')
            here[i] = '/';
    size_t at = here.find("/tests/cpp/");
    return Text(here.substr(0, at) + "/" + rel);
}

std::string Platform(const char *name)
{
    const char *root = getenv("GTAIND_PLATFORM_SRC");
    return Text(std::string(root ? root : ".") + "/" + name);
}

std::string Game(const char *rel)
{
    const char *root = getenv("GTAIND_GAME_SRC");
    return Text(std::string(root ? root : "../../src") + "/" + rel);
}

bool Has(const std::string &t, const char *what)
{
    return t.find(what) != std::string::npos;
}

asi_adapters::Input In(int format, const asi_adapters::Adapter *adapter, bool enabled, bool safe, bool error)
{
    asi_adapters::Input in;
    in.format = format;
    in.hasEntry = true;
    in.missingLibs = false;
    in.adapter = adapter;
    in.enabled = enabled;
    in.safeMode = safe;
    in.runtimeError = error;
    return in;
}

const char *kSha = "cd4bed33f67a8cbc8bb12b8743aa224cf7d39d14493f6b06edd714e2f790023a";

}  // namespace

int main()
{
    using namespace asi_adapters;

    CASE("Retired snow adapter cannot be activated by a previous installation", "REG-ASI-66");
    CHECK(Find("6273085ac409d17da3e95b43295967091e7b620759280da6f2d17802ac74bc8b") == NULL);

    CASE("visual profiles are atomic and never active in safe mode", "REG-ASI-63");
    {
        asi_visuals::Settings cfg;
        std::string line="3,100,200,300,150";
        for (int n=0;n<17;n++) line+=",1470,390,-100";
        CHECK(asi_visuals::Parse(line.c_str(),false,cfg));
        CHECK(cfg.hud && cfg.aim && cfg.rgb[2]==300 && cfg.lift[16]==-100);
        CHECK(cfg.Firearm(22) && cfg.Firearm(38) && !cfg.Firearm(34) && !cfg.Firearm(39));
        CHECK(!asi_visuals::Parse(line.c_str(),true,cfg) && !cfg.aim && !cfg.hud);
        CHECK(!asi_visuals::Parse((line+",2").c_str(),false,cfg));
        CHECK(!asi_visuals::Parse((line+"0").c_str(),false,cfg));
        CHECK(!asi_visuals::Parse("3,1,2,3,150",false,cfg));
    }
    CASE("the adapter registry: by SHA-256 only, honest feature table", "REG-268");
    {
        const Adapter *a = Find(kSha);
        CHECK(a != NULL && !strcmp(a->id, "cacmods"));
        CHECK(Find("CD4BED33F67A8CBC8BB12B8743AA224CF7D39D14493F6B06EDD714E2F790023A") == a);  // any case
        CHECK(Find("cd4bed33f67a8cbc8bb12b8743aa224cf7d39d14493f6b06edd714e2f790023b") == NULL);
        CHECK(Find("cd4bed33") == NULL);
        CHECK(Find((std::string(kSha) + "0").c_str()) == NULL);  // longer: not a SHA-256
        CHECK(Find("zd4bed33f67a8cbc8bb12b8743aa224cf7d39d14493f6b06edd714e2f790023a") == NULL);
        CHECK(Find(NULL) == NULL);
        CHECK(FindId("cacmods") == a && FindId("nope") == NULL);
        CHECK_EQ(a->count, 12);
        int counts[4] = {0, 0, 0, 0};
        for (int i = 0; i < a->count; i++)
        {
            const Feature &f = a->features[i];
            CHECK(f.support >= SUPPORT_NATIVE && f.support <= SUPPORT_NONE);
            CHECK(strlen(f.how) > 10 && strlen(f.label) > 2);
            for (int j = i + 1; j < a->count; j++)
                CHECK(strcmp(f.id, a->features[j].id) != 0);
            counts[f.support]++;
        }
        CHECK_EQ(counts[SUPPORT_NATIVE], 4);  // weather, time, live FPS, damage informer
        CHECK_EQ(counts[SUPPORT_MAPPED], 4);  // FPS limit, FPS boost, aspect, brightness
        CHECK_EQ(counts[SUPPORT_EXPERIMENTAL], 1);  // thermal
        CHECK_EQ(counts[SUPPORT_NONE], 3);  // fake FPS, Y-axis, auto bike spam
        for (int i = 0; i < a->count; i++)
        {
            const Feature &f = a->features[i];
            if (!strcmp(f.id, "bike_spam") || !strcmp(f.id, "fake_fps") || !strcmp(f.id, "y_axis"))
                CHECK_EQ(f.support, (int)SUPPORT_NONE);
            if (!strcmp(f.id, "thermal"))
                CHECK_EQ(f.support, (int)SUPPORT_EXPERIMENTAL);
            if (!strcmp(f.id, "weather") || !strcmp(f.id, "damage"))
                CHECK_EQ(f.support, (int)SUPPORT_NATIVE);
        }
    }

    CASE("the Plugin Manager's status", "REG-269");
    {
        const Adapter *a = Find(kSha);
        for (int e = 0; e < 2; e++)
            for (int s = 0; s < 2; s++)
                CHECK_EQ(Decide(In(FORMAT_PE, NULL, e != 0, s != 0, false)), (int)STATUS_UNSUPPORTED_PE);
        CHECK_EQ(Decide(In(FORMAT_PE, a, true, true, false)), (int)STATUS_BLOCKED_SAFE_MODE);
        CHECK_EQ(Decide(In(FORMAT_PE, a, false, false, false)), (int)STATUS_DETECTED_ONLY);
        CHECK_EQ(Decide(In(FORMAT_PE, a, true, false, true)), (int)STATUS_RUNTIME_ERROR);
        CHECK_EQ(Decide(In(FORMAT_PE, a, true, false, false)), (int)STATUS_PARTIAL);  // 3 features not given
        CHECK_EQ(Decide(In(FORMAT_ELF_OTHER, NULL, true, false, false)), (int)STATUS_WRONG_ABI);
        CHECK_EQ(Decide(In(FORMAT_OTHER, NULL, true, false, false)), (int)STATUS_UNSUPPORTED_PE);
        Input elf = In(FORMAT_ELF_OK, NULL, true, false, false);
        CHECK_EQ(Decide(elf), (int)STATUS_NATIVE_ANDROID);
        elf.missingLibs = true;
        CHECK_EQ(Decide(elf), (int)STATUS_MISSING_DEPENDENCY);
        elf.missingLibs = false;
        elf.safeMode = true;
        CHECK_EQ(Decide(elf), (int)STATUS_BLOCKED_SAFE_MODE);
        elf.safeMode = false;
        elf.enabled = false;
        CHECK_EQ(Decide(elf), (int)STATUS_DISABLED);
        elf.enabled = true;
        elf.hasEntry = false;
        CHECK_EQ(Decide(elf), (int)STATUS_RUNTIME_ERROR);
        static const Feature allNative[] = {{"a", "A", SUPPORT_NATIVE, "x"}, {"b", "B", SUPPORT_MAPPED, "y"}};
        static const Feature onlyExp[] = {{"a", "A", SUPPORT_EXPERIMENTAL, "x"}, {"b", "B", SUPPORT_NONE, "y"}};
        Adapter n = {"n", "n.asi", kSha, allNative, 2}, x = {"x", "x.asi", kSha, onlyExp, 2};
        CHECK_EQ(AdapterStatus(n), (int)STATUS_NATIVE_ADAPTER);
        CHECK_EQ(AdapterStatus(x), (int)STATUS_EXPERIMENTAL);
        CHECK(!strcmp(StatusName(STATUS_DETECTED_ONLY), "detected_only"));
        CHECK(!strcmp(StatusName(STATUS_RUNTIME_ERROR), "runtime_error"));
        CHECK(!strcmp(StatusName((Status)99), "unknown"));
    }

    CASE("cacmods: settings, weather, clock, thermal, commands, damage informer, FPS", "REG-270");
    {
        using namespace cacmods;
        Config off = Parse(NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
        CHECK(!off.enabled && off.weather == -1 && off.hour == -1 && !off.lockTime && !off.thermal && !off.damage &&
              off.damageMs == DAMAGE_MS_DEFAULT && !off.liveFps);
        Config bad = Parse("yes", "23", "24", "60", "1", "true", "2", "99999", "on");
        CHECK(!bad.enabled && bad.weather == -1 && bad.hour == -1 && bad.minute == 0 && !bad.lockTime && !bad.thermal &&
              !bad.damage && bad.damageMs == DAMAGE_MS_DEFAULT && !bad.liveFps);
        CHECK(Parse("1", "8x", NULL, NULL, NULL, NULL, NULL, NULL, NULL).weather == -1);
        Config c = Parse("1", "8", "22", "30", "1", "1", "1", "2000", "1");
        CHECK(c.enabled && c.weather == 8 && c.hour == 22 && c.minute == 30 && c.lockTime && c.thermal && c.damage &&
              c.damageMs == 2000 && c.liveFps);
        CHECK(!Parse("1", NULL, "-1", NULL, "1", NULL, NULL, NULL, NULL).lockTime);  // no hour: nothing to lock

        cacmods::Adapter ad;
        ad.Configure(c);
        CHECK(ad.Enabled(false) && !ad.Enabled(true));  // never in Safe Mode
        Actions a = ad.Frame(1000, -1, 12, 0, false);
        CHECK(a.forceWeather == 8 && a.setHour == 22 && a.setMinute == 30 && a.infrared == 1);
        a = ad.Frame(1016, 8, 22, 30, true);  // applied: nothing again
        CHECK(a.forceWeather == -1 && a.setHour == -1 && a.infrared == -1 && !a.releaseWeather);
        a = ad.Frame(1032, -1, 22, 30, true);  // a script released the weather: ours again
        CHECK(a.forceWeather == 8);
        a = ad.Frame(1100, 8, 22, 31, true);  // the clock moved, locked, under a second since the last set
        CHECK(a.setHour == -1);
        a = ad.Frame(2100, 8, 22, 31, true);  // a second later: put back once
        CHECK(a.setHour == 22 && a.setMinute == 30);
        a = ad.Frame(2116, 8, 22, 31, true);
        CHECK(a.setHour == -1);
        // unlocked: set once only
        cacmods::Adapter once;
        once.Configure(Parse("1", NULL, "6", NULL, "0", NULL, NULL, NULL, NULL));
        CHECK(once.Frame(0, -1, 3, 0, false).setHour == 6);
        CHECK(once.Frame(5000, -1, 7, 0, false).setHour == -1);
        CHECK(once.Frame(5000, -1, 7, 0, false).forceWeather == -1);  // no weather chosen: never forced
        // thermal: only ours undone; a script's goggles left alone
        cacmods::Adapter th;
        th.Configure(Parse("1", NULL, NULL, NULL, NULL, "1", NULL, NULL, NULL));
        CHECK(th.Frame(0, -1, 0, 0, false).infrared == 1);
        th.Command(CMD_THERMAL_TOGGLE, 0);
        CHECK(th.Frame(10, -1, 0, 0, true).infrared == 0);
        cacmods::Adapter script;
        script.Configure(Parse("1", NULL, NULL, NULL, NULL, "0", NULL, NULL, NULL));
        CHECK(script.Frame(0, -1, 0, 0, true).infrared == -1);  // on by a script: not ours to turn off
        cacmods::Adapter st;
        st.Configure(c);
        st.Frame(0, -1, 0, 0, false);
        Actions stop = st.Stop(true);
        CHECK(stop.releaseWeather && stop.infrared == 0);
        // commands
        cacmods::Adapter cmd;
        cmd.Configure(Parse("1", NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL));
        cmd.Frame(0, -1, 10, 0, false);
        cmd.Command(CMD_WEATHER_NEXT, 10);
        CHECK(cmd.Frame(16, -1, 10, 0, false).forceWeather == 0);
        cmd.Command(CMD_WEATHER_NEXT, 10);
        CHECK(cmd.Frame(32, 0, 10, 0, false).forceWeather == 1);
        cmd.Command(CMD_WEATHER_RELEASE, 10);
        CHECK(cmd.Frame(48, 1, 10, 0, false).releaseWeather);
        CHECK(!cmd.Frame(64, -1, 10, 0, false).releaseWeather);
        cmd.Command(CMD_HOUR_NEXT, 10);
        Actions h = cmd.Frame(80, -1, 10, 0, false);
        CHECK(h.setHour == 11 && h.setMinute == 0);
        for (int i = 0; i < 13; i++)
            cmd.Command(CMD_HOUR_NEXT, 10);
        CHECK_EQ(cmd.config().hour, 0);  // wraps at 24
        cmd.Command(CMD_LOCK_TOGGLE, 0);
        CHECK(cmd.config().lockTime);
        cmd.Command(CMD_FPS_TOGGLE, 0);
        CHECK(cmd.config().liveFps);
        cmd.Command(999, 0);  // unknown: nothing
        for (int i = 0; i < WEATHER_COUNT; i++)
            cmd.Command(CMD_WEATHER_NEXT, 0);
        CHECK(cmd.config().weather >= 0 && cmd.config().weather < WEATHER_COUNT);
        cacmods::Adapter last;
        last.Configure(Parse("1", "22", NULL, NULL, NULL, NULL, NULL, NULL, NULL));
        last.Frame(0, -1, 0, 0, false);
        last.Command(CMD_WEATHER_NEXT, 0);
        CHECK(last.Frame(16, 22, 0, 0, false).forceWeather == 0);  // 22 wraps to the first type
        // damage informer
        cacmods::Adapter dm;
        dm.Configure(Parse("1", NULL, NULL, NULL, NULL, NULL, "1", "1000", NULL));
        char lines[HISTORY][48];
        dm.Damage(25.0f, 75.0f, false, 100);
        dm.Damage(0.0f, 50.0f, false, 100);  // nothing lost: no line
        dm.Damage(sqrtf(-1.0f), 50.0f, false, 100);  // NaN: no line
        CHECK_EQ(dm.DamageLines(200, lines, HISTORY), 1);
        CHECK(!strcmp(lines[0], "DMG 25.0  Health: 75"));
        dm.Damage(100.0f, -5.0f, true, 300);
        CHECK_EQ(dm.DamageLines(400, lines, HISTORY), 2);
        CHECK(!strcmp(lines[0], "DMG 100.0  Health: 0 (mati)"));  // the newest first
        CHECK_EQ(dm.DamageLines(1200, lines, HISTORY), 1);  // the first expired (100 + 1000)
        CHECK_EQ(dm.DamageLines(1400, lines, HISTORY), 0);
        dm.Damage(10.0f, -3.0f, false, 1500);  // not counted as killed yet, health below 0: shown as 0
        CHECK_EQ(dm.DamageLines(1501, lines, HISTORY), 1);
        CHECK(!strcmp(lines[0], "DMG 10.0  Health: 0"));
        for (int i = 0; i < 9; i++)
            dm.Damage(1.0f + i, 10.0f, false, 2000);
        CHECK_EQ(dm.DamageLines(2001, lines, HISTORY), HISTORY);  // bounded
        CHECK(!strcmp(lines[0], "DMG 9.0  Health: 10"));
        dm.Command(CMD_DAMAGE_TOGGLE, 0);
        CHECK_EQ(dm.DamageLines(2001, lines, HISTORY), 0);
        dm.Damage(5.0f, 1.0f, false, 2002);  // off: ignored
        CHECK_EQ(dm.DamageLines(2003, lines, HISTORY), 0);
        char fps[48];
        cacmods::Adapter::FpsLine(59.84f, fps, sizeof(fps));
        CHECK(!strcmp(fps, "Live FPS: (59.8)"));
        cacmods::Adapter::FpsLine(-3.0f, fps, sizeof(fps));
        CHECK(!strcmp(fps, "Live FPS: (0.0)"));
    }

    CASE("Layer E: the 2D subset", "REG-271");
    {
        d2d::List l;
        CHECK(l.Rect(0.1f, 0.1f, 0.2f, 0.2f, 0xFF00FF00u) && l.count() == 1);
        CHECK(!l.Rect(0.1f, 0.1f, -1.0f, 0.2f, 0xFFFFFFFFu));
        CHECK(!l.Rect(sqrtf(-1.0f), 0.1f, 0.2f, 0.2f, 0xFFFFFFFFu));
        l.SetBlend(d2d::BLEND_ADDITIVE);
        CHECK(!l.Rect(0.1f, 0.1f, 0.2f, 0.2f, 0xFFFFFFFFu) && !l.Text(0, 0, 12, 0xFFFFFFFFu, "x"));
        l.SetBlend(d2d::BLEND_ALPHA);
        CHECK(l.Push());
        CHECK(l.SetScissor(0.0f, 0.0f, 0.5f, 0.5f));
        CHECK(l.Rect(0.4f, 0.4f, 0.4f, 0.4f, 0xFFFFFFFFu));
        const d2d::Command &cut = l.at(l.count() - 1);
        CHECK_NEAR(cut.w, 0.1f, 1e-6f);
        CHECK_NEAR(cut.h, 0.1f, 1e-6f);
        int before = l.count();
        CHECK(l.Rect(0.6f, 0.6f, 0.1f, 0.1f, 0xFFFFFFFFu) && l.count() == before);  // wholly outside: not drawn
        CHECK(l.Line(-0.5f, 0.25f, 1.5f, 0.25f, 2.0f, 0xFFFFFFFFu));
        const d2d::Command &ln = l.at(l.count() - 1);
        CHECK_NEAR(ln.x, 0.0f, 1e-6f);
        CHECK_NEAR(ln.w, 0.5f, 1e-6f);
        before = l.count();
        CHECK(l.Line(0.6f, 0.6f, 0.9f, 0.9f, 1.0f, 0xFFFFFFFFu) && l.count() == before);
        CHECK(l.Text(0.9f, 0.9f, 12.0f, 0xFFFFFFFFu, "outside") && l.count() == before);
        CHECK(l.Pop());
        CHECK(!l.state().scissor);  // restored
        CHECK(!l.Pop());            // nothing pushed
        l.SetAlpha(0.5f);
        CHECK(l.Text(0.0f, 0.0f, 12.0f, 0xFF112233u, "a\nb"));
        const d2d::Command &t = l.at(l.count() - 1);
        CHECK_EQ(t.argb, 0x80112233u);
        CHECK(!strcmp(t.text, "a b"));  // a control character is a space
        CHECK(!l.Text(0.0f, 0.0f, 200.0f, 0xFFFFFFFFu, "big"));
        int refusedBefore = l.refused();
        CHECK(!l.Unsupported());
        CHECK_EQ(l.refused(), refusedBefore + 1);
        for (int i = 0; i < d2d::MAX_DEPTH; i++)
            l.Push();
        CHECK(!l.Push());
        l.Begin();
        CHECK(l.count() == 0 && l.depth() == 0 && l.state().alpha == 1.0f && !l.state().scissor);
        for (int i = 0; i < d2d::MAX_COMMANDS; i++)
            l.Rect(0.0f, 0.0f, 0.01f, 0.01f, 0xFFFFFFFFu);
        CHECK(!l.Rect(0.0f, 0.0f, 0.01f, 0.01f, 0xFFFFFFFFu) && l.count() == d2d::MAX_COMMANDS);
        char longText[200];
        memset(longText, 'x', sizeof(longText) - 1);
        longText[sizeof(longText) - 1] = '\0';
        l.Begin();
        CHECK(l.Text(0, 0, 12, 0xFFFFFFFFu, longText) && strlen(l.at(0).text) == (size_t)d2d::MAX_TEXT);
    }

    CASE("wiring: guarded damage hook, the frame call, services, launcher.conf keys, JNI, build", "REG-272");
    {
        std::string events = Game("Game/Event/Events.cpp");
        CHECK(Has(events, "#if defined(PLATFORM_LINUX)\n    // v1.1.0 (56) P10: the cacmods adapter's Damage Informer"));
        CHECK(Has(events, "        PortAdapterDamage(damageResponse.m_fHealthLost + damageResponse.m_fArmourLost, "
                          "pVictim->m_nHealth,\n                          damageResponse.m_bKilled);\n#endif\n"
                          "    if (pVictim == FindPlayerPed())\n        FindPlayerPed()->AnnoyPlayerPed(false);"));
        std::string osw = Platform("osw_linux.cpp");
        CHECK(Has(osw, "            PortPluginApiFrame(gGameState == GS_PLAYING_GAME, CTimer::m_UserPause || "
                       "CTimer::m_CodePause);\n            // v1.1.0 (56) P10: native ASI adapters (cacmods): one check "
                       "a frame while off\n            PortAdapterFrame(gGameState == GS_PLAYING_GAME, "
                       "CTimer::m_UserPause || CTimer::m_CodePause);"));
        std::string svc = Platform("adapter_services.cpp");
        CHECK(Has(svc, "CWeather::ForceWeatherNow((Int16)type);"));
        CHECK(Has(svc, "if (type >= 0 && type <= 22)"));
        CHECK(Has(svc, "CClock::SetGameClock((uint8)hour, (uint8)minute, 0);"));
        CHECK(Has(svc, "return safe && !strcmp(safe, \"1\");"));
        std::string native = Platform("cacmods_native.cpp");
        const char *envs[] = {"GTASA_PORT_CACMODS\"", "GTASA_PORT_CACMODS_WEATHER", "GTASA_PORT_CACMODS_HOUR",
                              "GTASA_PORT_CACMODS_MINUTE", "GTASA_PORT_CACMODS_LOCK", "GTASA_PORT_CACMODS_THERMAL",
                              "GTASA_PORT_CACMODS_DAMAGE\"", "GTASA_PORT_CACMODS_DAMAGE_MS", "GTASA_PORT_CACMODS_FPS"};
        for (int i = 0; i < 9; i++)
            CHECK(Has(native, envs[i]));
        CHECK(Has(native, "ADAPTER_ATOMIC_STORE(&gState, gCacmods.Enabled(safe) ? 2 : 1);"));
        // the UI thread never configures: it only reads the published state
        CHECK(Has(native, "extern \"C\" int PortAdapterActive() { return ADAPTER_ATOMIC_LOAD(&gState) == 2 ? 1 : 0; }"));
        CHECK(Has(native, "    if (!On())\n        return;\n    if (!inPlay || paused)\n        return;"));
        CHECK(Has(native, "    if (gState != 2)\n        return;"));
        std::string main = Repo("port/android/app/src/main/cpp/main.c");
        CHECK(!main.empty());
        CHECK(Has(main, "\"cacmods_damage_ms\", \"cacmods_fps\"};"));
        CHECK(Has(main, "snprintf(name, sizeof(name), \"GTASA_PORT_%s\", key);"));
        CHECK(Has(main, "Java_mu_alma_gtasa_port_GameActivity_nativeAdapterCommand"));
        CHECK(Has(main, "    PortAdapterCommand((int)command);"));
        std::string moon = Platform("moonloader.cpp");
        CHECK(Has(moon, "extern \"C\" int PortMoonAdapterText(") && Has(moon, "const int owner = 48;"));
        std::string cmake = Repo("port/android/game/CMakeLists.txt");
        CHECK(Has(cmake, "${PORT_LINUX}/platform/adapter_services.cpp") && Has(cmake, "${PORT_LINUX}/platform/cacmods_native.cpp"));
    }
    return gtaind_test::Finish("asi_adapters");
}
