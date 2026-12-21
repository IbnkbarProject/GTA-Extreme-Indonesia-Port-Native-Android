// v1.1.0 (56) P11 (REG-277..279): the per-frame cost of v56's features.
// REG-277: host benchmark of the idle / OFF paths that run every frame (numbers printed; generous ceilings, -O0).
// REG-278: the per-frame functions allocate nothing, open no file, read no environment and log nothing.
// REG-279: what is read once is cached; the logs are once or rate-limited; scans are bounded.
// REG-280: docs/REGRESSION_MATRIX.md stays consistent: row IDs unique, every ID the A-G / XF-49+ sections cite exists,
// every suite a v56 row names is in tests/.
#include "harness.h"
#include "aerial_policy.h"
#include "animation_timing.h"
#include "cacmods_policy.h"
#include "d2d_subset.h"
#include "key_state.h"
#include "native_state.h"
#include "radar_shape.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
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

std::string Platform(const char *name)
{
    const char *root = getenv("GTAIND_PLATFORM_SRC");
    return Text(std::string(root ? root : ".") + "/" + name);
}

// the body of the function whose definition starts with this text (brace matched), or ""
std::string Body(const std::string &src, const char *signature)
{
    size_t at = src.find(signature);
    if (at == std::string::npos)
        return "";
    size_t open = src.find('{', at);
    if (open == std::string::npos)
        return "";
    int depth = 0;
    for (size_t i = open; i < src.size(); i++)
    {
        if (src[i] == '{')
            depth++;
        else if (src[i] == '}' && --depth == 0)
            return src.substr(open, i - open + 1);
    }
    return "";
}

std::string Repo(const char *rel)
{
    std::string here = __FILE__;
    for (size_t i = 0; i < here.size(); i++)
        if (here[i] == '\\')
            here[i] = '/';
    return Text(here.substr(0, here.find("/tests/cpp/")) + "/" + rel);
}

bool Exists(const std::string &rel)
{
    std::string here = __FILE__;
    for (size_t i = 0; i < here.size(); i++)
        if (here[i] == '\\')
            here[i] = '/';
    FILE *f = fopen((here.substr(0, here.find("/tests/cpp/")) + "/" + rel).c_str(), "rb");
    if (f)
        fclose(f);
    return f != NULL;
}

int IdAt(const std::string &t, size_t at)  // "REG-123" at 'at' -> 123, else -1
{
    if (t.compare(at, 4, "REG-") != 0)
        return -1;
    int n = 0, digits = 0;
    for (size_t i = at + 4; i < t.size() && t[i] >= '0' && t[i] <= '9' && digits < 4; i++, digits++)
        n = n * 10 + (t[i] - '0');
    return digits == 3 ? n : -1;
}

bool Has(const std::string &t, const char *what)
{
    return t.find(what) != std::string::npos;
}

const char *const kBanned[] = {"malloc(", "calloc(", "realloc(", "new ", "std::string", "std::vector", "fopen(",
                               "getenv(", "fprintf(", "printf(", "PortSvcLog(", "SDL_Log("};

int Banned(const std::string &body, std::string *which)
{
    int n = 0;
    for (size_t i = 0; i < sizeof(kBanned) / sizeof(kBanned[0]); i++)
        if (Has(body, kBanned[i]))
        {
            n++;
            *which += kBanned[i];
            *which += ' ';
        }
    return n;
}

volatile unsigned gSink;

double NsPer(clock_t start, long count)
{
    return (double)(clock() - start) * 1e9 / CLOCKS_PER_SEC / (double)count;
}

}  // namespace

int main()
{
    CASE("animation pass timing, gaps and reset", "REG-277");
    {
        PortAnimationWindow w;
        w.Record(0, 10);
        w.Record(20, 19);
        CHECK(w.samples == 0);
        w.Record(10, 17);
        w.Record(50, 55);
        CHECK(w.samples == 2 && w.total == 12 && w.peak == 7 && w.gap == 40);
        w.Reset(99);
        CHECK(!w.samples && !w.gap && !w.total && !w.peak && w.cleoBase == 99);
    }
    CASE("host benchmark: the idle and OFF paths every frame", "REG-277");
    {
        const long N = 2000000;
        // 1. the keyboard state with nothing held (cleo_input's PortCleoInputAdvance, every frame)
        static key_state::Keys keys;
        keys.Reset();
        clock_t t = clock();
        for (long i = 0; i < N / 20; i++)
            keys.Advance((unsigned long long)i * 16);
        double keysNs = NsPer(t, N / 20);
        // 2. the aerial policy on the ground (one Begin a frame; no Decide while inactive)
        aerial_policy::Policy aerial;
        aerial_policy::Frame f;
        f.camX = 10.0f;
        f.camY = 20.0f;
        t = clock();
        for (long i = 0; i < N; i++)
        {
            f.nowMs = (unsigned long long)i * 16;
            gSink += aerial.Begin(f) ? 1u : 0u;
            gSink += aerial.Active() ? 1u : 0u;
        }
        double aerialNs = NsPer(t, N);
        CHECK(!aerial.Active() && aerial.Enters() == 0);
        // 3. the state snapshot unchanged (nothing published, nothing posted)
        native_state::Publisher pub;
        native_state::Snapshot s;
        s.legacy = 5;
        s.caps = 0x30;
        pub.Publish(s);
        int changes = 0;
        t = clock();
        for (long i = 0; i < N; i++)
        {
            native_state::Change c = pub.Publish(s);
            changes += c.legacy || c.extra;
        }
        double publishNs = NsPer(t, N);
        CHECK_EQ(changes, 0);
        // 4. the radar shape test (touch only, but cheap anyway)
        t = clock();
        for (long i = 0; i < N; i++)
            gSink += radar_shape::OnRadar((float)(i % 200) / 100.0f - 1.0f, 0.5f, radar_shape::SHAPE_ROUND) ? 1u : 0u;
        double radarNs = NsPer(t, N);
        // 5. the cacmods policy once applied (adapter ON, nothing to do) and its damage lines with none
        cacmods::Adapter ad;
        ad.Configure(cacmods::Parse("1", "8", "12", "0", "0", NULL, "1", NULL, NULL));
        ad.Frame(0, -1, 0, 0, false);
        char lines[cacmods::HISTORY][48];
        int work = 0;
        t = clock();
        for (long i = 0; i < N; i++)
        {
            cacmods::Actions a = ad.Frame((unsigned)i, 8, 12, 0, false);
            work += a.forceWeather >= 0 || a.setHour >= 0 || a.infrared >= 0 || a.releaseWeather;
            work += ad.DamageLines((unsigned)i, lines, cacmods::HISTORY);
        }
        double cacmodsNs = NsPer(t, N);
        CHECK_EQ(work, 0);
        // 6. the 2D list reset with nothing drawn
        static d2d::List list;
        t = clock();
        for (long i = 0; i < N; i++)
        {
            list.Begin();
            gSink += (unsigned)list.count();
        }
        double d2dNs = NsPer(t, N);
        printf("    host -O0 ns/frame: keys idle %.1f, aerial ground %.1f, snapshot unchanged %.1f, radar test %.1f, "
               "cacmods applied %.1f, 2D reset %.1f\n",
               keysNs, aerialNs, publishNs, radarNs, cacmodsNs, d2dNs);
        // generous ceilings (unoptimised, any host): a frame at 60 FPS is 16.7 ms = 16,700,000 ns
        CHECK(keysNs < 50000.0);
        CHECK(aerialNs < 2000.0);
        CHECK(publishNs < 2000.0);
        CHECK(radarNs < 2000.0);
        CHECK(cacmodsNs < 5000.0);
        CHECK(d2dNs < 2000.0);
    }

    CASE("per-frame functions: no allocation, file, environment or log", "REG-278");
    {
        struct Fn
        {
            const char *file;
            const char *signature;
        };
        const Fn fns[] = {
            {"cacmods_native.cpp", "void PortAdapterFrame(bool inPlay, bool paused)"},
            {"cacmods_native.cpp", "void PortAdapterDamage(float amount, float victimHealth, bool killed)"},
            {"cacmods_native.cpp", "extern \"C\" int PortAdapterActive()"},
            {"cacmods_native.cpp", "extern \"C\" void PortAdapterCommand(int command)"},
            {"gtaind_mods.cpp", "bool PortRadarRectEnabled()"},
            {"gtaind_mods.cpp", "int PortRadarBorderKind()"},
            {"gtaind_mods.cpp", "bool PortRadarOnRadar(float x, float y)"},
            {"gtaind_mods.cpp", "float PortRadarWidth(float screenHeight, float width, float height)"},
            {"native_input.cpp", "extern \"C\" int PortNativeStatePublish(unsigned legacy, unsigned caps, int category, int model)"},
            {"native_input.cpp", "extern \"C\" int PortNativeStateRead(int *out, int count)"},
            {"cleo_input.cpp", "extern \"C\" void PortCleoInputAdvance()"},
            {"moonloader.cpp", "extern \"C\" int PortMoonAdapterText("},
            {"moonloader.cpp", "extern \"C\" int PortMoonAdapterRect("},
            {"moonloader.cpp", "extern \"C\" int PortMoonAdapterLine("},
            {"adapter_services.cpp", "void PortSvcDraw(const d2d::List &list)"},
        };
        for (size_t i = 0; i < sizeof(fns) / sizeof(fns[0]); i++)
        {
            std::string body = Body(Platform(fns[i].file), fns[i].signature);
            std::string which;
            if (body.empty())
                printf("    missing %s: %s\n", fns[i].file, fns[i].signature);
            CHECK(!body.empty());
            int n = Banned(body, &which);
            if (n)
                printf("    %s: %s\n", fns[i].signature, which.c_str());
            CHECK_EQ(n, 0);
        }
    }

    CASE("read once, logged once or rate-limited, bounded scans", "REG-279");
    {
        std::string cac = Platform("cacmods_native.cpp");
        std::string on = Body(cac, "bool On()");
        CHECK(Has(on, "    if (gState == 0)\n    {"));  // the environment and the log: the first call only
        CHECK(Has(cac, "    if (!On())\n        return;\n    if (!inPlay || paused)\n        return;"));
        std::string mods = Platform("gtaind_mods.cpp");
        std::string resolve = Body(mods, "void ResolveRadarShape()");
        CHECK(Has(resolve, "    if (radarShapeState)\n        return;\n    radarShapeState = 1;"));
        std::string note = Body(mods, "void PortRadarShapeNote(int width, int height)");
        CHECK(Has(note, "    static bool noted;\n    if (noted)\n        return;\n    noted = true;"));  // once a session
        std::string osw = Platform("osw_linux.cpp");
        CHECK(Has(osw, "else if (native_state::NearScanDue(nowMs, nearAt, nearEver, onFoot != nearOnFoot)) {"));
        CHECK(native_state::NearScanDue(1000, 0, false, false));
        CHECK(!native_state::NearScanDue(1001, 1000, true, false));  // not the next frame
        CHECK(native_state::NearScanDue(1001, 1000, true, true));    // a state change: at once
        // the menu's moon text font is made once per size, not per frame
        std::string moon = Body(Platform("moonloader.cpp"), "extern \"C\" int PortMoonAdapterText(");
        CHECK(Has(moon, "if (!gRender.FindFont(owner, font) || size != sizePx) {"));
        // bounded: the command queue, the damage history, the 2D list
        CHECK(Has(cac, "int gQueue[8];"));
        CHECK_EQ((int)cacmods::HISTORY, 4);
        CHECK_EQ((int)d2d::MAX_COMMANDS, 64);
        CHECK(aerial_policy::kBudgetPerFrame > 0 && aerial_policy::kBudgetPerFrame <= 64);
    }
    CASE("the regression matrix is consistent", "REG-280");
    {
        std::string m = Repo("docs/REGRESSION_MATRIX.md");
        CHECK(!m.empty());
        static int rows[1000];
        memset(rows, 0, sizeof(rows));
        int maxRow = 0;
        // the table rows: "| REG-nnn |" at a line start
        for (size_t at = m.find("\n| REG-"); at != std::string::npos; at = m.find("\n| REG-", at + 1))
        {
            int id = IdAt(m, at + 3);
            if (id < 0 || m.compare(at + 10, 2, " |") != 0)
                continue;  // a status note ("| REG-058 Device FAIL ...")
            std::string line = m.substr(at + 1, m.find('\n', at + 1) - at - 1);
            int cells = 0;
            for (size_t i = 0; i < line.size(); i++)
                cells += line[i] == '|';
            if (cells < 7)
                continue;  // a two-column status update ("| REG-084 | Root cause ... |")
            rows[id]++;
            if (id > maxRow)
                maxRow = id;
        }
        int dup = 0, gaps = 0;
        for (int i = 1; i <= maxRow; i++)
        {
            if (rows[i] > 1)
            {
                printf("    duplicate row REG-%03d\n", i);
                dup++;
            }
            if (rows[i] == 0)
                gaps++;
        }
        CHECK_EQ(dup, 0);
        CHECK(maxRow >= 280);
        printf("    matrix: REG-001..REG-%03d, %d ids without their own row (older status sections)\n", maxRow, gaps);
        // every ID cited from the v56 sections exists as a row
        size_t from = m.find("## Perlindungan historis v1.1.0 (56)");
        CHECK(from != std::string::npos);
        int cited = 0, missing = 0;
        for (size_t at = m.find("REG-", from); at != std::string::npos && from != std::string::npos;
             at = m.find("REG-", at + 1))
        {
            int id = IdAt(m, at);
            if (id < 0)
                continue;
            cited++;
            if (id >= 1000 || rows[id] == 0)
            {
                printf("    cited but not defined: REG-%03d\n", id);
                missing++;
            }
        }
        CHECK(cited > 150);
        CHECK_EQ(missing, 0);
        for (int x = 49; x <= 64; x++)
        {
            char id[16];
            snprintf(id, sizeof(id), "| XF-%d ", x);
            CHECK(Has(m, id));
        }
        // the suites v56 rows name exist
        int named = 0, absent = 0;
        for (size_t at = m.find("\n| REG-2"); at != std::string::npos; at = m.find("\n| REG-", at + 1))
        {
            int id = IdAt(m, at + 3);
            if (id < 201)
                continue;
            std::string row = m.substr(at + 1, m.find('\n', at + 1) - at - 1);
            for (size_t t = row.find("test_"); t != std::string::npos; t = row.find("test_", t + 1))
            {
                size_t e = t + 5;
                while (e < row.size() && ((row[e] >= 'a' && row[e] <= 'z') || (row[e] >= '0' && row[e] <= '9') ||
                                          row[e] == '_'))
                    e++;
                std::string name = row.substr(t, e - t);
                named++;
                if (!Exists("tests/cpp/" + name + ".cpp"))
                {
                    printf("    REG-%03d names %s: not in tests/cpp\n", id, name.c_str());
                    absent++;
                }
            }
            for (size_t t = row.find("Test"); t != std::string::npos; t = row.find("Test", t + 1))
            {
                size_t b = t;
                while (b > 0 && ((row[b - 1] >= 'a' && row[b - 1] <= 'z') || (row[b - 1] >= 'A' && row[b - 1] <= 'Z')))
                    b--;
                if (b == t || row[b] < 'A' || row[b] > 'Z' || (t + 4 < row.size() && row[t + 4] >= 'a' && row[t + 4] <= 'z'))
                    continue;
                std::string name = row.substr(b, t + 4 - b);
                named++;
                if (!Exists("tests/java/mu/alma/gtasa/port/" + name + ".java"))
                {
                    printf("    REG-%03d names %s: not in tests/java\n", id, name.c_str());
                    absent++;
                }
            }
        }
        CHECK(named > 60);
        CHECK_EQ(absent, 0);
    }
    return gtaind_test::Finish("v56_perf");
}
