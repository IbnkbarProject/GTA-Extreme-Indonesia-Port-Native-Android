// v1.1.0 (55) P08 (REG-159, REG-160): the session stages the engine writes to .gtaind/session.json and the crash marker
// its crash handler writes, in the exact text the launcher's SessionTracker parses (SaveRecoveryTest uses the same
// literals), and where the engine reports them. Production: session_stage.h; the wiring is read from the platform
// sources the suite was built from (GTAIND_PLATFORM_SRC, run_all.py).
#include "harness.h"
#include "session_stage.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>

using namespace session_stage;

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

static std::string Body(const std::string &src, const char *head)
{
    size_t a = src.find(head);
    if (a == std::string::npos)
        return "";
    size_t b = src.find("\n}\n", a);
    return src.substr(a, b == std::string::npos ? std::string::npos : b - a);
}

int main()
{
    const size_t npos = std::string::npos;
    CASE("stage names and the tracker: background on top, EXIT final", "REG-159");
    {
        CHECK(std::string(StageName(NATIVE_INIT)) == "native-init");
        CHECK(std::string(StageName(MENU)) == "menu");
        CHECK(std::string(StageName(IN_GAME)) == "in-game");
        CHECK(std::string(StageName(BACKGROUND)) == "background");
        CHECK(std::string(StageName(EXIT)) == "exit");
        CHECK(std::string(StageName(99)) == "unknown");
        Tracker t;
        CHECK(t.Visible() == NONE);
        CHECK(t.Set(NATIVE_INIT) && t.Visible() == NATIVE_INIT);
        CHECK(!t.Set(NATIVE_INIT));
        CHECK(t.Set(MENU) && t.Set(IN_GAME));
        CHECK(!t.Set(BACKGROUND) && t.Visible() == IN_GAME);  // only Background shows it
        CHECK(t.Background(true) && t.Visible() == BACKGROUND);
        CHECK(!t.Set(MENU) && t.Visible() == BACKGROUND);  // the menu behind the pause: still background
        CHECK(t.Background(false) && t.Visible() == MENU);
        CHECK(t.Set(EXIT) && t.Visible() == EXIT);
        CHECK(!t.Set(IN_GAME) && !t.Background(true) && t.Visible() == EXIT);
        CHECK(!t.Set(-5) && !t.Set(42));
    }
    CASE("session.json and the crash marker, byte for byte as SessionTracker reads them", "REG-159");
    {
        CHECK(SessionJson("s1", "inst-a", IN_GAME, 5)
              == "{\"schema\": 1, \"sessionId\": \"s1\", \"installationId\": \"inst-a\", \"stage\": \"in-game\", "
                 "\"time\": 5}\n");
        CHECK(SessionJson("a\"b\\c\nd", "x", EXIT, 1767225600LL).find("\"sessionId\": \"abcd\"") != npos);
        CHECK(SessionJson("s", "i", MENU, 0).find("\"time\": 0}") != npos);
        CHECK(SafeId(std::string(100, 'a')).size() == 64);
        char prefix[160];
        size_t n = MarkerPrefix(prefix, sizeof(prefix), "s1");
        CHECK(n == strlen(prefix) && std::string(prefix) == "gtaind-crash 1\nsession=s1\n");
        char out[256];
        size_t m = FormatMarker(out, sizeof(out), prefix, IN_GAME, 11);
        CHECK(std::string(out, m) == "gtaind-crash 1\nsession=s1\nstage=in-game\nsignal=11\n");
        m = FormatMarker(out, sizeof(out), prefix, NONE, 6);
        CHECK(std::string(out, m) == "gtaind-crash 1\nsession=s1\nstage=unknown\nsignal=6\n");
        // bounded: a short buffer is filled, never overrun
        char small[20];
        memset(small, 'Z', sizeof(small));
        m = FormatMarker(small, 16, prefix, IN_GAME, 11);
        CHECK(m == 16 && small[16] == 'Z');
        char tiny[4];
        CHECK(MarkerPrefix(tiny, 4, "s1") == 3 && tiny[3] == 0);
    }
    CASE("the engine reports its stages; the crash handler writes the marker first, signal-safe", "REG-160");
    {
        std::string osw = Source("osw_linux.cpp"), rt = Source("plugin_runtime.cpp");
        CHECK(!osw.empty() && !rt.empty());
        std::string crash = Body(osw, "static void CrashHandler(int signal, siginfo_t *info, void *context)");
        size_t marker = crash.find("PortSessionCrashMarker(signal)"), walk = crash.find("_Unwind_Backtrace"),
               first = crash.find("crashThread = pthread_self();");
        CHECK(marker != npos && walk != npos && first != npos && first < marker && marker < walk);
        std::string pause = Body(osw, "extern \"C\" void PortAndroidActivityPaused(int paused)");
        CHECK(pause.find("PortSessionBackground(paused)") != npos);
        size_t exit = osw.rfind("PortSessionStage(session_stage::EXIT)"), ret = osw.find("return 0;", exit);
        CHECK(exit != npos && ret != npos && osw.find("CMemoryMgr::Shutdown();", exit - 200) < exit);
        size_t frame = osw.find("PortSessionStage(gGameState >= GS_INIT_PLAYING_GAME ? session_stage::IN_GAME");
        CHECK(frame != npos && osw.find("switch (gGameState) {", frame) != npos);
        CHECK(osw.find(": gGameState >= GS_INIT_FRONTEND ? session_stage::MENU : session_stage::NATIVE_INIT", frame)
              != npos);
        CHECK(osw.find("PortSessionStage(session_stage::NATIVE_INIT);") != npos);

        std::string writer = Body(rt, "void PortSessionCrashMarker(int signal)");
        CHECK(writer.find("open(gMarkerPath") != npos && writer.find("write(fd") != npos);
        CHECK(writer.find("fopen") == npos && writer.find("std::string") == npos && writer.find("Env(") == npos
              && writer.find("pthread_mutex_lock") == npos && writer.find("snprintf") == npos);
        std::string changed = Body(rt, "void SessionChanged()");
        size_t isExit = changed.find("if (visible == session_stage::EXIT)"),
               sync = changed.find("WriteAtomic(gRoot, \"session.json\", json)", isExit);
        CHECK(isExit != npos && sync != npos && changed.find("return;", sync) != npos);
        std::string stage = Body(rt, "void PortSessionStage(int stage)");
        CHECK(stage.find("__atomic_load_n(&gLastForeground") < stage.find("pthread_mutex_lock"));
        std::string policy = Body(rt, "void LoadPolicy()");
        CHECK(policy.find("MarkerPrefix(gMarkerPrefix") != npos && policy.find("gMarkerReady, 1") != npos);
    }
    return gtaind_test::Finish("session_stage");
}
