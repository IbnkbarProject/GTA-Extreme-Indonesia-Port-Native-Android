// v1.1.0 (55) P09 (REG-163..REG-165): the Performance Monitor's measurements (perf_monitor.h): nothing is done while
// it is OFF, the statistics of known frame times, the snapshot handed through the sequence lock, and where the engine
// calls it (read from the platform sources the suite was built from, GTAIND_PLATFORM_SRC).
#include "harness.h"
#include "perf_monitor.h"

#include <stdio.h>
#include <stdlib.h>

#include <string>

using namespace perf_monitor;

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

static bool Near(float a, float b, float eps)
{
    return a > b - eps && a < b + eps;
}

static Monitor gMonitor;  // large: not on the stack

int main()
{
    const size_t npos = std::string::npos;
    const unsigned long long MS = 1000000ull;
    CASE("OFF does nothing: no measurement, no snapshot", "REG-163");
    {
        CHECK(ParseMode("0") == OFF && ParseMode("3") == DETAILED && ParseMode("4") == OFF && ParseMode("") == OFF
              && ParseMode(NULL) == OFF && ParseMode("12") == OFF);
        CHECK(ParseInterval("500") == 500 && ParseInterval("100") == 1000 && ParseInterval("x") == 1000
              && ParseInterval("9999999") == 1000 && ParseInterval(NULL) == 1000);
        gMonitor.Configure(OFF, 1000);
        CHECK(!gMonitor.Enabled());
        for (int i = 0; i < 1000; i++)
            CHECK(!gMonitor.Frame(i * 16 * MS));
        CHECK(gMonitor.Work() == 0);
        float snap[F_COUNT];
        CHECK(gMonitor.Read(snap, F_COUNT) && snap[F_SEQUENCE] == 0 && snap[F_FPS] == -1);
    }
    CASE("frame times: fps, mean, P95, P99 and worst from known frames", "REG-164");
    {
        gMonitor.Configure(COMPACT, 1000);
        CHECK(gMonitor.Enabled() && gMonitor.Mode() == COMPACT);
        // 100 frames: 94 of 10 ms, 5 of 40 ms, 1 of 100 ms (1.24 s)
        unsigned long long t = 1000 * MS;
        bool due = gMonitor.Frame(t);
        CHECK(!due);
        float times[100];
        for (int i = 0; i < 100; i++)
            times[i] = i < 94 ? 10.0f : i < 99 ? 40.0f : 100.0f;
        int dueAt = -1;
        for (int i = 0; i < 100; i++) {
            t += (unsigned long long)(times[i] * MS);
            if (gMonitor.Frame(t) && dueAt < 0)
                dueAt = i;
        }
        CHECK(dueAt >= 0);  // the interval passed inside these frames
        Engine e;
        e.rssMb = 812;
        e.streamMb = 140;
        e.streamCapMb = 256;
        e.streamPending = 3;
        e.peds = 12;
        e.pedsMax = 140;
        e.cleoNs = 100 * MS;  // running totals: only their differences count
        e.luaNs = 40 * MS;
        gMonitor.Publish(t, e);
        float s[F_COUNT];
        CHECK(gMonitor.Read(s, F_COUNT));
        CHECK(s[F_SEQUENCE] == 1);
        CHECK(Near(s[F_P95_MS], 40.0f, 0.01f));   // rank 95 of 100: the first 40 ms frame
        CHECK(Near(s[F_P99_MS], 40.0f, 0.01f));   // rank 99
        CHECK(Near(s[F_WORST_MS], 100.0f, 0.01f));
        CHECK(Near(s[F_FRAME_MS], 12.4f, 0.01f)); // (94*10 + 5*40 + 100) / 100
        CHECK(s[F_FPS] > 80 && s[F_FPS] < 81);    // 100 frames in the 1.24 s since the first
        CHECK(s[F_RSS_MB] == 812 && s[F_STREAM_CAP_MB] == 256 && s[F_STREAM_PENDING] == 3 && s[F_PEDS] == 12);
        CHECK(s[F_CLEO_MS] == -1 && s[F_LUA_MS] == -1);  // the first totals: no difference yet
        CHECK(s[F_CARS] == -1);  // what the engine could not say stays N/A
        // next interval: 60 frames of 16 ms, CLEO 60 ms and Lua 12 ms over them
        for (int i = 0; i < 60; i++) {
            t += 16 * MS;
            gMonitor.Frame(t);
        }
        e.cleoNs = 160 * MS;
        e.luaNs = 52 * MS;
        gMonitor.Publish(t, e);
        CHECK(gMonitor.Read(s, F_COUNT) && s[F_SEQUENCE] == 2);
        CHECK(Near(s[F_FRAME_MS], 16.0f, 0.01f) && Near(s[F_CLEO_MS], 1.0f, 0.001f) && Near(s[F_LUA_MS], 0.2f, 0.001f));
        CHECK(Near(s[F_WORST_MS], 100.0f, 0.01f));  // still in the ring
        CHECK(gMonitor.Work() == 161);
        // the ring keeps RING frames: 700 more of 16 ms push the slow ones out
        for (int i = 0; i < 700; i++) {
            t += 16 * MS;
            gMonitor.Frame(t);
        }
        gMonitor.Publish(t, e);
        CHECK(gMonitor.Read(s, F_COUNT) && Near(s[F_WORST_MS], 16.0f, 0.01f) && Near(s[F_P99_MS], 16.0f, 0.01f));
        // a smaller read is allowed; a configuration change starts over
        float two[2];
        CHECK(gMonitor.Read(two, 2) && Near(two[F_FRAME_MS], 16.0f, 0.01f));
        gMonitor.Configure(FPS_ONLY, 250);
        CHECK(gMonitor.Read(s, F_COUNT) && s[F_SEQUENCE] == 0 && gMonitor.Work() == 0);
        CHECK(Percentile(NULL, 0, 99) == -1);
        const float ten[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
        CHECK(Percentile(ten, 10, 95) == 10 && Percentile(ten, 10, 99) == 10 && Percentile(ten, 10, 50) == 5
              && Percentile(ten, 10, 91) == 10 && Percentile(ten, 10, 90) == 9 && Percentile(ten, 10, 1) == 1);
        // the sequence lock: a write under way (odd) or one during the read (changed) means read again
        CHECK(Stable(4, 4) && !Stable(3, 3) && !Stable(4, 6) && !Stable(5, 6));
    }
    CASE("the engine measures only while the monitor is on, and hands the snapshot over without a lock", "REG-165");
    {
        std::string osw = Source("osw_linux.cpp"), cleo = Source("cleo.cpp"), main = Source("../../android/app/src/main/cpp/main.c");
        CHECK(!osw.empty() && !cleo.empty());
        size_t tick = osw.find("static void PerfMonitorTick()");
        size_t on = osw.find("if (PerfMonitor().Enabled() && PerfMonitor().Frame(PortNanoseconds()))", tick);
        size_t end = osw.find("\n}\n", tick);
        CHECK(tick != npos && on != npos && on < end && osw.find("PerfMonitor().Publish(", on) < end);
        // the counters (a file read for RSS) only inside the check: nothing of them while OFF
        CHECK(osw.find("ResidentMb()", tick) > on && osw.find("PortCleoMonitorTotals(", tick) > on);
        CHECK(osw.find("SampleFrameRate();\n            LodWatchTick();\n            PerfMonitorTick();") != npos);
        CHECK(osw.find("extern \"C\" int PortPerfMonitorRead(float *out, int n)") != npos);
        CHECK(osw.find("perf_monitor::ParseMode(getenv(\"GTASA_PORT_PERF_MONITOR\"))") != npos);
        CHECK(cleo.find("gMonitorLuaNs += PortNanoseconds() - luaStarted;") != npos);
        if (!main.empty()) {
            CHECK(main.find("\"perf_monitor\"") != npos && main.find("GTASA_PORT_PERF_MONITOR") != npos);
            CHECK(main.find("PortPerfMonitorRead(") != npos);
        }
    }
    return gtaind_test::Finish("perf_monitor");
}
