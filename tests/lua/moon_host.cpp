// v1.1.0 (55) P10: the host side of moonloader.cpp built with MOON_HOST (tests/lua/run_lua.py). It plays a fixture's
// steps.txt against the real loader: frames, touches, suspensions, resets, file damage, and checks of the log, the
// runtime notes, the drawn frame, the touch snapshot and the leak counters. Prints "FAIL <line>: <why>" per broken
// check and exits 1 when any failed.
#include "moonloader.h"
#include "moon_render.h"
#include "pc_compat_bridge.h"
extern "C" {
#include "lua.h"
#include "lauxlib.h"
}
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <string>
#include <vector>
#include <map>
#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#endif

// ---- what moonloader.cpp needs from the game ----
static unsigned gClock = 1000;
static bool gDyom = false;
static std::vector<std::string> gNotes;  // "rel|state|reason"
static std::string gRoot;
static int gLiveTextures = 0;
static float gScreenW = 1280, gScreenH = 720;

unsigned long long PortNanoseconds()
{
#ifdef _WIN32
    static LARGE_INTEGER freq;
    LARGE_INTEGER now;
    if (!freq.QuadPart) QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    return (unsigned long long)(now.QuadPart * 1000000000.0 / freq.QuadPart);
#else
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned long long)ts.tv_sec * 1000000000ull + ts.tv_nsec;
#endif
}

// v1.1.0 (56) P11: the thread's CPU time (MoonLoader's script budget). Windows: the thread's cycles, scaled by the
// cycles a busy thread runs per QPC nanosecond (the highest of three short samples: a sample cut by preemption is lower)
unsigned long long PortThreadNanoseconds()
{
#ifdef _WIN32
    static double cyclesPerNs;
    ULONG64 cycles = 0;
    if (cyclesPerNs <= 0.0) {
        for (int sample = 0; sample < 3; ++sample) {
            ULONG64 c0 = 0, c1 = 0;
            unsigned long long q0 = PortNanoseconds(), q1;
            QueryThreadCycleTime(GetCurrentThread(), &c0);
            do q1 = PortNanoseconds(); while (q1 - q0 < 2000000ull);
            QueryThreadCycleTime(GetCurrentThread(), &c1);
            double r = (double)(c1 - c0) / (double)(q1 - q0);
            if (r > cyclesPerNs) cyclesPerNs = r;
        }
        if (cyclesPerNs <= 0.0) cyclesPerNs = 1.0;
    }
    QueryThreadCycleTime(GetCurrentThread(), &cycles);
    return (unsigned long long)((double)cycles / cyclesPerNs);
#else
    timespec ts;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
    return (unsigned long long)ts.tv_sec * 1000000000ull + ts.tv_nsec;
#endif
}

// _host_stall(ms): the thread sleeps (off the CPU), as a game thread the system preempted
int HostStall(lua_State *L)
{
    int ms = (int)luaL_checkinteger(L, 1);
    if (ms < 0 || ms > 1000) return luaL_error(L, "stall 0..1000 ms");
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    timespec ts = {ms / 1000, (long)(ms % 1000) * 1000000L};
    nanosleep(&ts, NULL);
#endif
    return 0;
}

unsigned HostClock() { return gClock; }
bool HostDyomTyping() { return gDyom; }
float HostScreenWidth() { return gScreenW; }
float HostScreenHeight() { return gScreenH; }

// Supply one enabled entry from the fixture as the game-side Mod Loader would.
static std::string packEntry;
const char *PortModLoaderLua(int index)
{
    return index == 0 && !packEntry.empty() ? packEntry.c_str() : NULL;
}

bool PortModLoaderLuaFileAllowed(const char *rel)
{
    return std::string(rel) != "moonloader/lib/ignored.lua";
}

void HostNote(const std::string &path, const char *state, const std::string &reason)
{
    std::string rel = path.compare(0, gRoot.size(), gRoot) == 0 ? path.substr(gRoot.size() + 1) : path;
    gNotes.push_back(rel + "|" + state + "|" + reason);
}

// a PNG's size from its IHDR (the host has no decoder: the engine's RtPNG does that on Android)
void *HostLoadTexture(const std::string &path, int *width, int *height)
{
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return NULL;
    unsigned char h[24];
    size_t n = fread(h, 1, sizeof(h), f);
    fclose(f);
    static const unsigned char sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    if (n < 24 || memcmp(h, sig, 8) != 0 || memcmp(h + 12, "IHDR", 4) != 0) return NULL;
    *width = (h[16] << 24) | (h[17] << 16) | (h[18] << 8) | h[19];
    *height = (h[20] << 24) | (h[21] << 16) | (h[22] << 8) | h[23];
    if (*width > 1024 || *height > 1024) {  // as LoadTexture: the longest side cut to 1024
        int longest = *width > *height ? *width : *height;
        *width = (int)((long long)*width * 1024 / longest);
        *height = (int)((long long)*height * 1024 / longest);
    }
    gLiveTextures++;
    return malloc(1);
}

void HostDestroyTexture(void *texture)
{
    if (!texture) return;
    gLiveTextures--;
    free(texture);
}

// one mapped PC global for memory.read / memory.write (the bridge's own rules are tested in tests/cpp)
static uint32_t gMoney = 1234;
bool PcBridgeRead(uint32_t address, int size, uint32_t *value)
{
    if (address != 0xB7CE50 || size != 4) return false;
    *value = gMoney;
    return true;
}
bool PcBridgeWrite(uint32_t address, int size, uint32_t value)
{
    if (address != 0xB7CE50 || size != 4) return false;
    gMoney = value;
    return true;
}

extern const moon_render::Queue &HostRenderQueue();
extern int HostLiveResources();
extern int HostHeldButtons();
extern "C" int PortLuaTouchEvent(int handle, int action, float x, float y);
extern "C" void PortLuaTouchSuspend(unsigned mask);
extern "C" int PortLuaTouchSnapshot(char *out, int cap);

// ---- the steps ----
static int gFailures = 0, gChecks = 0, gRemembered = 0;

static void SetEnv(const std::string &kv)
{
    char *copy = (char *)malloc(kv.size() + 1);
    memcpy(copy, kv.c_str(), kv.size() + 1);
#ifdef _WIN32
    _putenv(copy);
#else
    putenv(copy);
#endif
}

static void Fail(int line, const std::string &why)
{
    printf("FAIL %d: %s\n", line, why.c_str());
    gFailures++;
}

static std::string ReadAll(const std::string &path, bool *ok = NULL)
{
    FILE *f = fopen(path.c_str(), "rb");
    if (ok) *ok = f != NULL;
    if (!f) return std::string();
    std::string s;
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) s.append(buf, n);
    fclose(f);
    return s;
}

static std::string Unescape(const std::string &s)
{
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            char c = s[++i];
            out += c == 'n' ? '\n' : c == '0' ? '\0' : c == 't' ? '\t' : c;
        } else
            out += s[i];
    }
    return out;
}

static void MakeDirs(const std::string &rel)
{
    std::string path = gRoot;
    size_t at = 0;
    while ((at = rel.find('/', at)) != std::string::npos) {
#ifdef _WIN32
        _mkdir((gRoot + "/" + rel.substr(0, at)).c_str());
#endif
        ++at;
    }
    (void)path;
}

static void WriteFile(const std::string &rel, const std::string &data)
{
    MakeDirs(rel);
    FILE *f = fopen((gRoot + "/" + rel).c_str(), "wb");
    if (f) {
        fwrite(data.data(), 1, data.size(), f);
        fclose(f);
    }
}

struct Shown {
    int handle;
    float x, y, w, h;
    int toggle, on, area;
    std::string label;
};

static std::vector<Shown> Snapshot()
{
    std::vector<Shown> out;
    char buf[8192];
    if (PortLuaTouchSnapshot(buf, sizeof(buf)) < 0) return out;
    char *line = strchr(buf, '\n');
    while (line && line[1]) {
        Shown s;
        char label[64] = "";
        if (sscanf(line + 1, "%d\t%f\t%f\t%f\t%f\t%*f\t%d\t%d\t%d\t%63[^\n]", &s.handle, &s.x, &s.y, &s.w, &s.h, &s.toggle,
                   &s.on, &s.area, label) >= 8) {
            s.label = label;
            out.push_back(s);
        }
        line = strchr(line + 1, '\n');
    }
    return out;
}

// a shown button by label, or "#n" for the n-th touch area
static int FindButton(const std::string &name)
{
    std::vector<Shown> shown = Snapshot();
    if (!name.empty() && name[0] == '#') {
        int want = atoi(name.c_str() + 1), n = 0;
        for (size_t i = 0; i < shown.size(); ++i)
            if (shown[i].area && n++ == want) return shown[i].handle;
        return 0;
    }
    for (size_t i = 0; i < shown.size(); ++i)
        if (shown[i].label == name) return shown[i].handle;
    return 0;
}

static int CountDraw(const std::string &kind, const std::string &text)
{
    const moon_render::Queue &q = HostRenderQueue();
    int want = kind == "text" ? moon_render::CMD_TEXT : kind == "rect" ? moon_render::CMD_RECT
               : kind == "line" ? moon_render::CMD_LINE : moon_render::CMD_IMAGE;
    int n = 0;
    for (int i = 0; i < q.ReadyCount(); ++i) {
        const moon_render::Command &c = q.Ready(i);
        if (c.kind != want) continue;
        if (!text.empty() && (c.kind != moon_render::CMD_TEXT || std::string(q.ReadyText(c)).find(text) == std::string::npos))
            continue;
        n++;
    }
    return n;
}

static void Frames(int n)
{
    for (int i = 0; i < n; ++i) {
        gClock += 16;
        PortMoonLoaderTick();
    }
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: moon_host <game dir> <steps.txt>\n");
        return 2;
    }
    PortThreadNanoseconds();  // v1.1.0 (56) P11: the clock's one-time calibration, before any frame's deadline
    gRoot = argv[1];
    std::string steps = ReadAll(argv[2]);
    SetEnv("GTASA_DATA=" + gRoot);
    int lineNo = 0;
    size_t at = 0;
    while (at < steps.size()) {
        size_t end = steps.find('\n', at);
        if (end == std::string::npos) end = steps.size();
        std::string line = steps.substr(at, end - at);
        at = end + 1;
        ++lineNo;
        if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
        if (line.empty() || line[0] == '#') continue;
        char cmd[64] = "", a[512] = "", b[512] = "";
        sscanf(line.c_str(), "%63s %511s %511s", cmd, a, b);
        std::string rest = line.size() > strlen(cmd) + 1 ? line.substr(strlen(cmd) + 1) : std::string();
        std::string c = cmd;
        if (c == "pack") packEntry = gRoot + "/" + rest;
        else if (c == "reset") PortMoonLoaderReset();
        else if (c == "env") {
            SetEnv(std::string(a) + "=" + b);
        }
        else if (c == "frames") Frames(atoi(a));
        else if (c == "dyom") gDyom = atoi(a) != 0;
        else if (c == "screen") { gScreenW = (float)atof(a); gScreenH = (float)atof(b); }
        else if (c == "write_file") {
            size_t sp = rest.find(' ');
            WriteFile(rest.substr(0, sp), sp == std::string::npos ? std::string() : Unescape(rest.substr(sp + 1)));
        }
        else if (c == "write_png") {
            int w = atoi(b), h = 0;
            sscanf(line.c_str(), "%*s %*s %*d %d", &h);
            unsigned char png[33] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A, 0, 0, 0, 13, 'I', 'H', 'D', 'R'};
            png[16] = (unsigned char)(w >> 24); png[17] = (unsigned char)(w >> 16); png[18] = (unsigned char)(w >> 8); png[19] = (unsigned char)w;
            png[20] = (unsigned char)(h >> 24); png[21] = (unsigned char)(h >> 16); png[22] = (unsigned char)(h >> 8); png[23] = (unsigned char)h;
            png[24] = 8; png[25] = 6;
            WriteFile(a, std::string((const char *)png, sizeof(png)));
        }
        else if (c == "press" || c == "move" || c == "release") {
            int h = FindButton(a);
            float x = 0.5f, y = 0.5f;
            sscanf(line.c_str(), "%*s %*s %f %f", &x, &y);
            int action = c == "press" ? 0 : c == "move" ? 1 : 2;
            if (!h) Fail(lineNo, std::string("no shown button ") + a);
            else PortLuaTouchEvent(h, action, x, y);
        }
        else if (c == "press_stale") {
            // a press for the handle the overlay remembered, after the button went (must be refused)
            gChecks++;
            if (!gRemembered) Fail(lineNo, "nothing remembered");
            else if (PortLuaTouchEvent(gRemembered, 0, 0.5f, 0.5f) != 0) Fail(lineNo, "a stale handle was pressed");
        }
        else if (c == "remember") {
            gRemembered = FindButton(a);
            if (!gRemembered) Fail(lineNo, std::string("no shown button ") + a);
        }
        else if (c == "releaseall") PortLuaTouchEvent(0, 3, 0, 0);
        else if (c == "suspend") PortLuaTouchSuspend((unsigned)atoi(a));
        else if (c == "expect_log" || c == "expect_nolog") {
            std::string log = ReadAll(gRoot + "/moonloader/moonloader.log");
            bool has = log.find(rest.substr(rest.find(' ') == std::string::npos ? 0 : 0)) != std::string::npos;
            gChecks++;
            if (has != (c == "expect_log")) Fail(lineNo, c + " " + rest);
        }
        else if (c == "expect_note") {
            // expect_note <script.lua> <state> [reason part]
            std::string want = (std::string(a).find("modloader/") == 0 ? std::string() : std::string("moonloader/")) + a + "|" + b + "|";
            std::string reason;
            size_t r = rest.find(b);
            if (r != std::string::npos && r + strlen(b) + 1 < rest.size()) reason = rest.substr(r + strlen(b) + 1);
            bool found = false;
            for (size_t i = 0; i < gNotes.size(); ++i)
                if (gNotes[i].compare(0, want.size(), want) == 0 && gNotes[i].find(reason, want.size()) != std::string::npos)
                    found = true;
            gChecks++;
            if (!found) {
                std::string all;
                for (size_t i = 0; i < gNotes.size(); ++i) all += "\n    " + gNotes[i];
                Fail(lineNo, "no note " + want + reason + all);
            }
        }
        else if (c == "expect_draw") {
            gChecks++;
            int n = CountDraw(a, b);
            if (n == 0) Fail(lineNo, std::string("nothing drawn: ") + a + " " + b);
        }
        else if (c == "expect_draw_count") {
            // expect_draw_count <kind> <n>
            gChecks++;
            int n = CountDraw(a, ""), want = atoi(b);
            if (n != want) {
                char why[128];
                snprintf(why, sizeof(why), "%s drawn %d, want %d", a, n, want);
                Fail(lineNo, why);
            }
        }
        else if (c == "expect_live" || c == "expect_held" || c == "expect_buttons" || c == "expect_textures") {
            gChecks++;
            int n = c == "expect_live" ? HostLiveResources() : c == "expect_held" ? HostHeldButtons()
                    : c == "expect_textures" ? gLiveTextures : (int)Snapshot().size();
            if (n != atoi(a)) {
                char why[128];
                snprintf(why, sizeof(why), "%s: %d, want %s", c.c_str(), n, a);
                Fail(lineNo, why);
            }
        }
        else if (c == "expect_toggle") {
            // expect_toggle <label> <0|1> (the snapshot's on flag)
            std::vector<Shown> shown = Snapshot();
            gChecks++;
            bool found = false;
            for (size_t i = 0; i < shown.size(); ++i)
                if (shown[i].label == a) { found = true; if (shown[i].on != atoi(b)) Fail(lineNo, "toggle state"); }
            if (!found) Fail(lineNo, std::string("no shown button ") + a);
        }
        else if (c == "expect_file" || c == "expect_nofile") {
            bool ok = false;
            std::string text = ReadAll(gRoot + "/" + a, &ok);
            std::string part = rest.size() > strlen(a) + 1 ? Unescape(rest.substr(strlen(a) + 1)) : std::string();
            gChecks++;
            if (c == "expect_nofile") { if (ok) Fail(lineNo, std::string("file exists: ") + a); }
            else if (!ok || text.find(part) == std::string::npos) Fail(lineNo, std::string("file ") + a + " lacks " + part);
        }
        else Fail(lineNo, "unknown step " + c);
    }
    PortMoonLoaderReset();  // the session ends: nothing may stay (a fixture's moonloader/ is reloaded, then closed)
    SetEnv("GTASA_DATA=");
    PortMoonLoaderReset();
    gChecks++;
    if (HostLiveResources() != 0 || gLiveTextures != 0) {
        char why[96];
        snprintf(why, sizeof(why), "after the final reset: %d resources, %d textures", HostLiveResources(), gLiveTextures);
        Fail(0, why);
    }
    printf("CHECKS %d FAILURES %d\n", gChecks, gFailures);
    return gFailures ? 1 : 0;
}
