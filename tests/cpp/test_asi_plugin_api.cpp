// v1.1.0 (55) P11 (REG-189..194): the EXPERIMENTAL native plugin API (pc_plugin_api.h, plugin_api_state.h): what the
// loader calls after dlopen for a plugin with InitializeASI only, the API only, or both (a v1.0.x plugin loads as
// before; another API major refuses the API path only); the per-plugin HUD lines, settings and callbacks; the
// loader's wiring (the policy and the header check before dlopen, the PoC plugin off by default and never in Safe
// Mode) read from the sources (GTAIND_PLATFORM_SRC); and the PoC plugin itself, run against a fake table.
#include "harness.h"
#include "plugin_api_state.h"
#include "asi_clock.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>

extern "C" {
#include "../../port/android/app/src/main/cpp/poc/gtaind_poc.c"
}

namespace bullet {
#include "../../port/android/app/src/main/cpp/poc/bullet_time.c"
}
#undef EXPORT

using namespace plugin_api;

static std::string Source(const char *name)
{
    const char *root = getenv("GTAIND_PLATFORM_SRC");
    std::string path = std::string(root ? root : ".") + "/" + name, text;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return text;
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        text.append(buf, n);
    fclose(f);
    std::string out;
    for (size_t i = 0; i < text.size(); i++)
        if (text[i] != '\r')
            out += text[i];
    return out;
}

// the files outside port/linux/platform (CMake, main.c) come from this test's own repository, never from a mutated
// platform copy (mutate.py copies only that folder)
static std::string RepoSource(const char *rel)
{
    std::string self = __FILE__;
    for (size_t i = 0; i < self.size(); i++)
        if (self[i] == '\\')
            self[i] = '/';
    size_t cut = self.rfind("/tests/cpp/");
    std::string path = (cut == std::string::npos ? std::string("..") : self.substr(0, cut)) + "/" + rel, text;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return text;
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        text.append(buf, n);
    fclose(f);
    std::string out;
    for (size_t i = 0; i < text.size(); i++)
        if (text[i] != '\r')
            out += text[i];
    return out;
}

static std::string Body(const std::string &src, const char *head)
{
    size_t at = src.find(head);
    if (at == std::string::npos)
        return "";
    size_t end = src.find("\n}\n", at);
    return src.substr(at, end == std::string::npos ? std::string::npos : end - at);
}

static AsiExports Exports(bool initialize, bool version, bool init, unsigned apiVersion)
{
    AsiExports e;
    e.initializeAsi = initialize;
    e.getApiVersion = version;
    e.apiInit = init;
    e.apiVersion = apiVersion;
    return e;
}

// ---- callbacks the state calls ----

struct Recorder
{
    int frames[MAX_PLUGINS];
    int pauses[MAX_PLUGINS];
    int lastPaused[MAX_PLUGINS];
    Recorder()
    {
        memset(frames, 0, sizeof(frames));
        memset(pauses, 0, sizeof(pauses));
        memset(lastPaused, 0, sizeof(lastPaused));
    }
    void Frame(int i, GtaIndFrameCallback cb, void *user)
    {
        ++frames[i];
        cb(user);
    }
    void Pause(int i, GtaIndPauseCallback cb, int paused, void *user)
    {
        ++pauses[i];
        lastPaused[i] = paused;
        cb(paused, user);
    }
};

static int gFrameHits;
static int gPauseHits;
static void CountFrame(void *user)
{
    gFrameHits += user ? *(int *)user : 1;
}
static void CountPause(int, void *)
{
    ++gPauseHits;
}

// ---- a fake table for the PoC ----

static std::string gHud;
static unsigned gHudArgb;
static float gHudX, gHudY, gHudSize;
static int gHudCalls;
static unsigned gNow;
static std::string gIni;
static GtaIndFrameCallback gPocFrame;
static GtaIndPauseCallback gPocPause;
static int gLogs;

static void FakeLog(const char *) { ++gLogs; }
static int FakeHud(int, float x, float y, unsigned argb, float size, const char *text)
{
    ++gHudCalls;
    gHud = text;
    gHudArgb = argb;
    gHudX = x;
    gHudY = y;
    gHudSize = size;
    return 1;
}
static void FakeClear(int) {}
static int FakeFps() { return 57; }
static unsigned FakeTime() { return gNow; }
static PluginApiState gFakeState;
static int FakeInt(const char *key, int fallback) { return gFakeState.ConfigInt(0, key, fallback); }
static int FakeText(const char *key, char *out, int cap) { return gFakeState.ConfigText(0, key, out, cap); }
static void FakeOnFrame(GtaIndFrameCallback cb, void *) { gPocFrame = cb; }
static void FakeOnPause(GtaIndPauseCallback cb, void *) { gPocPause = cb; }
static int gHeld;
static float gSpeed;
static int FakeKey(int vk) { return vk == gHeld; }
static int FakeSlow(float scale) { gSpeed = scale; return 1; }

static GtaIndPluginApi FakeTable()
{
    GtaIndPluginApi t;
    t.size = sizeof(GtaIndPluginApi);
    t.version = GTAIND_PLUGIN_API_VERSION;
    t.log = FakeLog;
    t.hud_text = FakeHud;
    t.hud_clear = FakeClear;
    t.fps = FakeFps;
    t.game_time_ms = FakeTime;
    t.config_int = FakeInt;
    t.config_text = FakeText;
    t.on_frame = FakeOnFrame;
    t.on_pause = FakeOnPause;
    t.key_down = NULL;
    t.slow_motion = NULL;
    return t;
}

int main()
{
    const size_t npos = std::string::npos;
    const unsigned current = GTAIND_PLUGIN_API_VERSION;
    const unsigned nextMajor = (GTAIND_PLUGIN_API_MAJOR + 1) << 16;
    CASE("traffic occupants cannot be constructed as players and both seats check player data", "REG-ASI-63");
    {
        std::string pop=RepoSource("src/Game/Peds/Population.cpp");
        size_t valid=pop.find("NewPedType < PEDTYPE_CIVMALE");
        CHECK(valid!=std::string::npos && pop.find("NewPedOccupation = defaultPed;",valid)
              < pop.find("AddPed(NewPedType, NewPedOccupation",valid));
        std::string seat=RepoSource("src/Game/Task/TaskCarAccessories.cpp");
        const char *guard="const bool playerOccupant = pPed->IsPlayer() && pPed->GetPlayerData() != NULL;";
        size_t first=seat.find(guard);
        CHECK(first!=std::string::npos && seat.find(guard,first+1)!=std::string::npos);
    }
    CASE("bundled Bullet Time checks ABI and requests slow motion only while F8 is down", "REG-ASI-62");
    {
        GtaIndPluginApi api = FakeTable();
        CHECK(bullet::GtaIndPluginGetApiVersion() == current);
        CHECK(bullet::GtaIndPluginInit(&api) != 0);
        api.key_down = FakeKey;
        api.slow_motion = FakeSlow;
        api.size -= sizeof(api.slow_motion);
        CHECK(bullet::GtaIndPluginInit(&api) != 0 && !gPocFrame);
        api.size = sizeof(api);
        CHECK(bullet::GtaIndPluginInit(&api) == 0 && gPocFrame);
        if (gPocFrame) {
            gHeld = 0x76;
            gPocFrame(NULL);
            CHECK(gSpeed == 0.0f);
            gHeld = 0x77;
            gPocFrame(NULL);
            CHECK(gSpeed == 0.35f);
            gHeld = 0;
            gSpeed = 0.0f;
            gPocFrame(NULL);
            CHECK(gSpeed == 0.0f);
            gPocFrame = NULL;
        }
    }
    CASE("clock lease restores on release, respects missions and pause", "REG-ASI-62");
    {
        AsiClock lease;
        CHECK(!lease.Request(0.5f));
        CHECK(lease.Begin(1.0f,true)==1.0f);
        CHECK(!lease.Request(0.0f) && !lease.Request(1.1f));
        CHECK(lease.Request(0.35f) && lease.Request(0.6f));
        CHECK(lease.End(1.0f)==0.35f);
        CHECK(lease.Begin(0.35f,true)==1.0f);
        CHECK(lease.End(1.0f)==1.0f);
        CHECK(lease.Begin(0.75f,true)==0.75f && !lease.Request(0.3f));
        CHECK(lease.End(0.75f)==0.75f);
        lease.Begin(1.0f,true);
        CHECK(lease.Request(0.4f) && lease.End(1.0f)==0.4f);
        CHECK(lease.Begin(0.4f,false)==1.0f && !lease.Request(0.5f));
        CHECK(lease.End(1.0f)==1.0f);
        lease.Begin(1.0f,true);
        CHECK(lease.Request(0.2f) && lease.End(1.0f)==0.2f);
        CHECK(lease.Begin(0.7f,true)==0.7f);
        CHECK(lease.End(0.7f)==0.7f);
        CHECK(PlanAsiLoad(Exports(false,true,true,1u<<16)).callApi);
    }

    CASE("backward compatible: InitializeASI only, the API only, both", "REG-189");
    {
        AsiPlan old = PlanAsiLoad(Exports(true, false, false, 0));
        CHECK(old.callInitialize && !old.callApi && !old.failed);
        CHECK_EQ(std::string(old.reason), std::string(""));
        AsiPlan api = PlanAsiLoad(Exports(false, true, true, current));
        CHECK(!api.callInitialize && api.callApi && !api.failed);
        AsiPlan both = PlanAsiLoad(Exports(true, true, true, current));
        CHECK(both.callInitialize && both.callApi && !both.failed);
        // a minor of the same major is this API
        AsiPlan minor = PlanAsiLoad(Exports(false, true, true, current + 7));
        CHECK(minor.callApi && !minor.failed);
        AsiPlan none = PlanAsiLoad(Exports(false, false, false, 0));
        CHECK(none.failed && !none.callApi && !none.callInitialize);
        CHECK_EQ(std::string(none.reason), std::string("no InitializeASI export"));
    }

    CASE("another API major or half the exports: the API path refused, InitializeASI kept", "REG-190");
    {
        AsiPlan both = PlanAsiLoad(Exports(true, true, true, nextMajor));
        CHECK(both.callInitialize && !both.callApi && !both.failed);
        CHECK(strstr(both.reason, "major") != NULL);
        AsiPlan only = PlanAsiLoad(Exports(false, true, true, nextMajor));
        CHECK(only.failed && !only.callApi && !only.callInitialize);
        CHECK(strstr(only.reason, "major") != NULL);
        AsiPlan zero = PlanAsiLoad(Exports(false, true, true, 0));  // major 0 is not 1
        CHECK(zero.failed);
        AsiPlan half = PlanAsiLoad(Exports(true, false, true, 0));
        CHECK(half.callInitialize && !half.callApi && strstr(half.reason, "incomplete") != NULL);
        AsiPlan halfOnly = PlanAsiLoad(Exports(false, true, false, current));
        CHECK(halfOnly.failed && strstr(halfOnly.reason, "incomplete") != NULL);
    }

    CASE("HUD lines and settings: validated, bounded, per plugin", "REG-191");
    {
        PluginApiState s;
        int a = s.Register("a.so", "; comment\n[main]\nspeed = 12\nhex=0x10\nname= jalan raya \nbad=12x\nspeed=13\n"
                                   "big=99999999999\n#x=1\nnovalue\n=nokey\n");
        CHECK_EQ(a, 0);
        CHECK_EQ(s.ConfigInt(a, "speed", -1), 13);  // a later line wins
        CHECK_EQ(s.ConfigInt(a, "hex", -1), 16);
        CHECK_EQ(s.ConfigInt(a, "bad", -1), -1);
        CHECK_EQ(s.ConfigInt(a, "big", -1), -1);
        CHECK_EQ(s.ConfigInt(a, "missing", 5), 5);
        CHECK_EQ(s.ConfigInt(a, "x", 5), 5);
        char out[6];
        CHECK_EQ(s.ConfigText(a, "name", out, (int)sizeof(out)), 10);
        CHECK_EQ(std::string(out), std::string("jalan"));
        CHECK_EQ(s.ConfigText(a, "nope", out, (int)sizeof(out)), -1);
        CHECK_EQ(s.ConfigText(a, "name", NULL, 0), 10);
        CHECK_EQ(s.ConfigInt(a, NULL, 3), 3);

        CHECK(s.SetText(a, 0, 0.5f, 0.5f, 0xFFFFFFFFu, 20, "halo\tdunia"));
        CHECK_EQ(std::string(s.Get(a).slots[0].text), std::string("halo dunia"));
        float nan = 0.0f;
        nan = nan / nan;
        CHECK(!s.SetText(a, 0, nan, 0.5f, 0, 20, "x"));
        CHECK(!s.SetText(a, 0, 1.5f, 0.5f, 0, 20, "x"));
        CHECK(!s.SetText(a, 0, 0.5f, -0.1f, 0, 20, "x"));
        CHECK(!s.SetText(a, 0, 0.5f, 0.5f, 0, 7, "x"));
        CHECK(!s.SetText(a, 0, 0.5f, 0.5f, 0, 97, "x"));
        CHECK(!s.SetText(a, GTAIND_PLUGIN_HUD_SLOTS, 0.5f, 0.5f, 0, 20, "x"));
        CHECK(!s.SetText(a, -1, 0.5f, 0.5f, 0, 20, "x"));
        CHECK(!s.SetText(a, 1, 0.5f, 0.5f, 0, 20, ""));
        CHECK(!s.SetText(a, 1, 0.5f, 0.5f, 0, 20, NULL));
        CHECK(!s.SetText(7, 1, 0.5f, 0.5f, 0, 20, "not registered"));
        std::string longText(200, 'x');
        CHECK(s.SetText(a, 3, 0, 1, 0, 96, longText.c_str()));
        CHECK_EQ(strlen(s.Get(a).slots[3].text), (size_t)GTAIND_PLUGIN_HUD_TEXT);
        s.ClearText(a, 0);
        CHECK(!s.Get(a).slots[0].used);
        CHECK(s.Get(a).slots[3].used);

        // eight tables, then none; a refused plugin's table is free again
        for (int i = 1; i < MAX_PLUGINS; ++i)
            CHECK_EQ(s.Register("p.so", ""), i);
        CHECK_EQ(s.Register("ninth.so", ""), -1);
        CHECK_EQ(s.Count(), MAX_PLUGINS);
        s.Unregister(4);
        CHECK(!s.Valid(4));
        int again = s.Register("again.so", "k=1\n");
        CHECK_EQ(again, 4);
        CHECK_EQ(s.ConfigInt(again, "k", 0), 1);
        CHECK(!s.Get(again).slots[0].used);
        // keys past MAX_CONFIG are not kept
        std::string many;
        for (int i = 0; i < MAX_CONFIG + 10; ++i) {
            char line[32];
            sprintf(line, "k%d=%d\n", i, i);
            many += line;
        }
        PluginApiState t;
        int m = t.Register("many.so", many);
        CHECK_EQ(t.Get(m).configCount, (int)MAX_CONFIG);
        CHECK_EQ(t.ConfigInt(m, "k63", -1), 63);
        CHECK_EQ(t.ConfigInt(m, "k64", -1), -1);
    }

    CASE("callbacks: pause on a change only, frames while playing and not paused, none for a freed table", "REG-192");
    {
        PluginApiState s;
        int a = s.Register("a.so", ""), b = s.Register("b.so", "");
        int two = 2;
        s.SetFrame(a, CountFrame, &two);
        s.SetPause(a, CountPause, NULL);
        s.SetFrame(b, CountFrame, NULL);
        gFrameHits = gPauseHits = 0;
        Recorder r;
        s.Frame(true, false, r);
        CHECK_EQ(gFrameHits, 3);
        CHECK_EQ(r.pauses[a], 0);
        s.Frame(true, true, r);  // paused: one pause callback, no frames
        CHECK_EQ(gFrameHits, 3);
        CHECK_EQ(r.pauses[a], 1);
        CHECK_EQ(r.lastPaused[a], 1);
        s.Frame(true, true, r);
        CHECK_EQ(r.pauses[a], 1);
        s.Frame(true, false, r);
        CHECK_EQ(r.pauses[a], 2);
        CHECK_EQ(r.lastPaused[a], 0);
        CHECK_EQ(gFrameHits, 6);
        s.Frame(false, false, r);  // menus, loading: no frames
        CHECK_EQ(gFrameHits, 6);
        s.SetFrame(a, NULL, &two);  // NULL removes it
        CHECK(s.Get(a).frameUser == NULL);
        s.Frame(true, false, r);
        CHECK_EQ(gFrameHits, 7);
        s.Unregister(b);
        s.Frame(true, false, r);
        CHECK_EQ(gFrameHits, 7);
        CHECK_EQ(r.frames[b], 2 + 1);
        CHECK_EQ(gPauseHits, 2);
    }

    CASE("loader wiring: header and policy before dlopen, the entry plan, the PoC gate, the frame", "REG-193");
    {
        std::string asi = Source("asi_loader.cpp");
        CHECK(!asi.empty());
        std::string start = Body(asi, "bool StartPlugin(void *handle, const std::string &path, bool verbose)");
        size_t plan = start.find("plugin_api::PlanAsiLoad(e)"), failed = start.find("if (plan.failed)");
        size_t api = start.find("apiInit(api)"), init = start.find("initialize();");
        CHECK(plan != npos && failed != npos && api != npos && init != npos);
        CHECK(plan < failed && failed < api && api < init);
        CHECK(start.find("if (plan.callApi)") < api);
        CHECK(start.find("if (plan.callInitialize) {") < init);
        CHECK(start.find("PortPluginApiUnregister(index);") != npos);
        // InitializeASI never waits on the API: only a plugin without it fails when GtaIndPluginInit refuses
        size_t refused = start.find("if (refused) {");
        CHECK(refused != npos && start.find("if (!plan.callInitialize) {", refused) != npos);

        std::string load = Body(asi, "bool LoadPlugin(const std::string &path, bool verbose)");
        size_t header = load.find("PluginError(path)"), policy = load.find("PortPluginAllowed(\"asi\", path)"),
               open = load.find("dlopen(");
        CHECK(header < policy && policy < open && open != npos);

        std::string poc = Body(asi, "void LoadBuiltInPoc(bool verbose)");
        size_t env = poc.find("getenv(\"GTASA_PORT_ASI_POC\")"), safe = poc.find("getenv(\"GTASA_PORT_SAFE_MODE\")"),
               pocOpen = poc.find("dlopen(\"libgtaind_poc.so\", RTLD_NOW | RTLD_LOCAL)");
        CHECK(env != npos && safe != npos && pocOpen != npos);
        CHECK(env < safe && safe < pocOpen);
        CHECK(poc.find("strcmp(on, \"1\") != 0") < safe);  // off unless "1"
        CHECK(poc.find("return;", safe) < pocOpen);
        std::string initialise = Body(asi, "void PortAsiLoaderInitialise()");
        CHECK(initialise.find("LoadBuiltInPoc(settings.debug);") != npos);

        std::string osw = Source("osw_linux.cpp");
        CHECK(osw.find("PortPluginApiFrame(gGameState == GS_PLAYING_GAME, CTimer::m_UserPause || "
                       "CTimer::m_CodePause);") != npos);
        std::string impl = Source("plugin_api.cpp");
        std::string frame = Body(impl, "void PortPluginApiFrame(bool inPlay, bool paused)");
        CHECK(frame.find("if (!gState.Count())") < frame.find("gState.Frame("));
        CHECK(impl.find("Table<0>(), Table<1>(), Table<2>(), Table<3>()") != npos
              && impl.find("Table<4>(), Table<5>(), Table<6>(), Table<7>()") != npos);
        std::string moon = Source("moonloader.cpp");
        CHECK(moon.find("int owner = 40 + plugin;") != npos);  // past the scripts' 1..32
        CHECK(moon.find("if (plugin < 0 || plugin >= 8 || !text) return 0;") != npos);
        std::string game = RepoSource("port/android/game/CMakeLists.txt");
        CHECK(!game.empty() && game.find("${PORT_LINUX}/platform/plugin_api.cpp") != npos);
        std::string app = RepoSource("port/android/app/src/main/cpp/CMakeLists.txt");
        CHECK(app.find("add_library(gtaind_poc SHARED poc/gtaind_poc.c)") != npos);
        CHECK(app.find("target_compile_options(gtaind_poc PRIVATE -fvisibility=hidden") != npos);
        std::string mainc = RepoSource("port/android/app/src/main/cpp/main.c");
        CHECK(mainc.find("!strcmp(key, \"asi_poc\") && *value") != npos
              && mainc.find("setenv(\"GTASA_PORT_ASI_POC\", value, 1);") != npos);
    }

    CASE("the PoC plugin: API version, settings, a HUD line with the frame rate, pause", "REG-194");
    {
        CHECK_EQ(GtaIndPluginGetApiVersion(), current);
        GtaIndPluginApi t = FakeTable();
        GtaIndPluginApi small = t;
        small.size = 8;
        CHECK(GtaIndPluginInit(&small) != 0);  // an older, smaller table: refused
        GtaIndPluginApi wrong = t;
        wrong.version = nextMajor;
        CHECK(GtaIndPluginInit(&wrong) != 0);
        CHECK(GtaIndPluginInit(NULL) != 0);
        CHECK(gPocFrame == NULL);

        gFakeState.Register("gtaind_poc.so", "text=Halo GTA IND\nx=150\ny=10\nsize=200\npulse=0\n");
        CHECK_EQ(GtaIndPluginInit(&t), 0);
        CHECK(gPocFrame != NULL && gPocPause != NULL);
        CHECK_EQ(gLogs, 1);
        gNow = 5000;
        gPocFrame(NULL);
        CHECK_EQ(gHud, std::string("Halo GTA IND  FPS 57"));
        CHECK_NEAR(gHudX, 0.95f, 0.0001f);  // clamped to 95 %
        CHECK_NEAR(gHudY, 0.10f, 0.0001f);
        CHECK_NEAR(gHudSize, 96.0f, 0.0001f);
        CHECK_EQ(gHudArgb, 0xFF40FF40u);  // pulse=0: the steady colour
        int calls = gHudCalls;
        gNow = 5050;  // ten updates a second at most
        gPocFrame(NULL);
        CHECK_EQ(gHudCalls, calls);
        gNow = 5100;
        gPocFrame(NULL);
        CHECK_EQ(gHudCalls, calls + 1);
        gPocPause(1, NULL);
        gPocPause(0, NULL);  // resumed: shown again at once
        gNow = 5101;
        gPocFrame(NULL);
        CHECK_EQ(gHudCalls, calls + 2);

        // defaults: no settings file
        gFakeState.Clear();
        gFakeState.Register("gtaind_poc.so", "");
        CHECK_EQ(GtaIndPluginInit(&t), 0);
        gNow = 9000;
        gPocFrame(NULL);
        CHECK_EQ(gHud, std::string("GTA IND PoC  FPS 57"));
        CHECK_NEAR(gHudX, 0.02f, 0.0001f);
        CHECK_NEAR(gHudY, 0.30f, 0.0001f);
        CHECK_NEAR(gHudSize, 20.0f, 0.0001f);
        CHECK(gHud.size() <= (size_t)GTAIND_PLUGIN_HUD_TEXT);
    }
    return gtaind_test::Finish("asi_plugin_api");
}
