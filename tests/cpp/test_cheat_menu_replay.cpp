// v1.1.0 (56) P04 (REG-240..242): Cheat Indonesia's weather and time menus, replayed against key_state.h.
//
// The bytes (modloader/Cheat Menu/cleo/Cheat Indonesia.cs, read-only, 69036 bytes, sha256 654cac4b...64cb):
//   time menu CH245 (+0xC1DB = 49627): the loop is "49645: 0001 wait 0 ... 49661: 0AB0 RIGHT (hour + 1) ...
//     49739: 0AB0 LEFT ... 49817: 0AB0 UP (minute + 1) ... 49895: 0AB0 DOWN ... 50017: 0002 goto 49645": every key is
//     tested once a frame and steps the clock each time it reads down
//   weather menu CHT20 (+0x18BD = 6333): "6356: wait 0, 6364: 0AB0 RIGHT, wait 0, 6395: 0AB0 LEFT, wait 0, 6426:
//     00E1 CROSS, wait 0, 6454: 00E1 TRIANGLE, 6460: 004D back to 6356": RIGHT once in four frames
// Up to P03 a tap (key_pulse.h: 5-8 frames, >= 110 ms) stepped the time 5-8 hours and the weather 1 or 2 (2 in 3 of 4
// taps at 60 FPS). IsDownAt reads a tap once at each 0AB0: one step, at 15-120 FPS, from a floating shortcut or a
// quick touch of the keyboard panel; a held touch still repeats, a physical key and a gamepad are as before.
#include "harness.h"
#include "key_state.h"

#include <stdio.h>
#include <string>
#include <vector>

namespace
{

const char *const kGame = "C:/Program Files (x86)/GTAind Naufal/GTA Extreme Indonesia v7.1/";
const int VK_LEFT = 0x25, VK_UP = 0x26, VK_RIGHT = 0x27, VK_DOWN = 0x28;
// the sites cleo.cpp passes: the operand's offset + 1 (the opcode's two bytes after the instruction's start)
const unsigned kTimeRight = 49661 + 2 + 1, kTimeLeft = 49739 + 2 + 1;
const unsigned kWeatherRight = 6364 + 2 + 1, kWeatherLeft = 6395 + 2 + 1;

enum Source
{
    SHORTCUT,  // a floating shortcut / CLEO menu row: the pulse alone
    PANEL,     // the keyboard panel: the pulse and the finger's hold (ModToolbar), owner 1
    PHYSICAL,  // a hardware keyboard
    GAMEPAD    // a gamepad's mirrored key, owner 3
};

// key_state::Keys is a few hundred KB (production has one, global): the test's on the heap
struct Fresh
{
    key_state::Keys *keys;
    Fresh() : keys(new key_state::Keys) {}
    ~Fresh() { delete keys; }

private:
    Fresh(const Fresh &);
    Fresh &operator=(const Fresh &);
};

struct Replay
{
    double fps;
    int cycle;        // frames a loop (time 1, weather 4)
    int phase;        // the frame of the cycle the tap lands before
    double sub;       // and how far into that frame (0..1)
    int source;
    double holdMs;    // the finger's / key's hold
    int taps;         // taps, gapMs apart
    double gapMs;
    bool sites;       // IsDownAt (false: P03's IsDownFor)
    int vk;

    Replay()
        : fps(60), cycle(1), phase(0), sub(0), source(SHORTCUT), holdMs(0), taps(1), gapMs(300), sites(true),
          vk(VK_RIGHT)
    {
    }

    // how many times the loop's RIGHT read down: the steps the menu took
    int Steps() const
    {
        Fresh fresh_k1;
        key_state::Keys &k = *fresh_k1.keys;
        const double dt = 1000.0 / fps;
        const int frames = (int)(fps * 4) + 64;
        int steps = 0;
        std::vector<double> starts;
        for (int t = 0; t < taps; t++)
            starts.push_back((64 + phase + sub) * dt + t * gapMs);
        std::vector<bool> began(taps, false), ended(taps, false);
        for (int f = 0; f < frames; f++)
        {
            double now = f * dt;
            unsigned long long ms = (unsigned long long)now;
            for (int t = 0; t < taps; t++)
            {
                if (!began[t] && starts[t] <= now)
                {
                    began[t] = true;
                    if (source == SHORTCUT || source == PANEL)
                        k.Pulse(vk, 0, ms);
                    if (source == PANEL)
                        k.SetHeld(1, vk, true, ms);
                    else if (source == GAMEPAD)
                        k.SetHeld(3, vk, true, ms);
                    else if (source == PHYSICAL)
                        k.SetPhysical(vk, true, ms);
                }
                if (began[t] && !ended[t] && starts[t] + holdMs <= now)
                {
                    ended[t] = true;
                    if (source == PANEL)
                        k.SetHeld(1, vk, false, ms);
                    else if (source == GAMEPAD)
                        k.SetHeld(3, vk, false, ms);
                    else if (source == PHYSICAL)
                        k.SetPhysical(vk, false, ms);
                }
            }
            if (f % cycle == 0)
            {
                unsigned site = cycle == 1 ? kTimeRight : kWeatherRight;
                bool down = sites ? k.IsDownAt(0, vk, site, ms) : k.IsDownFor(0, vk, ms);
                if (down && f >= 64)
                    steps++;
            }
            // the time menu also tests LEFT in the same frame, the weather menu one frame later
            if (cycle == 1)
                k.IsDownAt(0, VK_LEFT, kTimeLeft, ms);
            else if (f % cycle == 1)
                k.IsDownAt(0, VK_LEFT, kWeatherLeft, ms);
            k.Advance(ms);
        }
        return steps;
    }
};

const double kFps[] = {15, 20, 25, 30, 45, 60, 90, 120};
const int kFpsCount = (int)(sizeof(kFps) / sizeof(kFps[0]));

bool ReadFile(const std::string &path, std::vector<unsigned char> &out)
{
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return false;
    unsigned char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        out.insert(out.end(), buf, buf + n);
    fclose(f);
    return true;
}

bool BytesAt(const std::vector<unsigned char> &d, size_t at, const char *hex)
{
    std::string h(hex);
    for (size_t i = 0; i * 2 < h.size(); i++)
    {
        unsigned v = 0;
        sscanf(h.substr(i * 2, 2).c_str(), "%2x", &v);
        if (at + i >= d.size() || d[at + i] != v)
            return false;
    }
    return true;
}

}  // namespace

int main()
{
    CASE("the menus' bytes in Cheat Indonesia.cs (read-only; skipped when the folder is absent)", "REG-240");
    {
        std::vector<unsigned char> d;
        if (!ReadFile(std::string(kGame) + "modloader/Cheat Menu/cleo/Cheat Indonesia.cs", d))
        {
            printf("    SKIP: Cheat Indonesia.cs is not on this machine\n");
        }
        else
        {
            CHECK_EQ((int)d.size(), 69036);
            CHECK(BytesAt(d, 6333, "e5030943485432"));    // 03E5 "CHT20"
            CHECK(BytesAt(d, 6356, "01000400"));          // wait 0
            CHECK(BytesAt(d, 6364, "b00a0427"));          // 0AB0 RIGHT
            CHECK(BytesAt(d, 6395, "b00a0425"));          // 0AB0 LEFT
            CHECK(BytesAt(d, 6426, "e10004000410"));      // 00E1 0, 16 (CROSS)
            CHECK(BytesAt(d, 6454, "e1000400040f"));      // 00E1 0, 15 (TRIANGLE)
            CHECK(BytesAt(d, 6460, "4d00012ce7ffff"));    // 004D -6356
            CHECK(BytesAt(d, 49627, "5d0106"));           // 015D (time scale) then "CH245"
            CHECK(BytesAt(d, 49645, "01000400"));         // wait 0
            CHECK(BytesAt(d, 49661, "b00a0427"));         // RIGHT
            CHECK(BytesAt(d, 49739, "b00a0425"));         // LEFT
            CHECK(BytesAt(d, 49817, "b00a0426"));         // UP
            CHECK(BytesAt(d, 49895, "b00a0428"));         // DOWN
            CHECK(BytesAt(d, 50017, "020001133effff"));   // 0002 -49645: one frame a cycle
        }
    }

    CASE("time menu (a test a frame): one step a tap at 15-120 FPS; P03's read stepped 5-8", "REG-241");
    for (int i = 0; i < kFpsCount; i++)
        for (int q = 0; q < 4; q++)
        {
            Replay r;
            r.fps = kFps[i];
            r.sub = q * 0.25;
            CHECK_EQ(r.Steps(), 1);  // floating shortcut
            r.sites = false;
            int old = r.Steps();
            CHECK(old >= port_key_pulse::kMinFrames && old <= port_key_pulse::kMaxFrames + 1);
            r.sites = true;
            r.source = PANEL;
            for (int h = 30; h <= 150; h += 40)
            {
                r.holdMs = h;
                CHECK_EQ(r.Steps(), 1);  // a quick touch of the keyboard panel
            }
            r.holdMs = 1000;  // held: repeats, as a held key on PC
            int held = r.Steps();
            CHECK(held >= (int)((1000 - key_state::kTouchTapMs) * kFps[i] / 1000.0) - 1);
            r.source = PHYSICAL;  // a hardware key and a gamepad: as before
            r.holdMs = 80;
            int physicalNew = r.Steps();
            r.sites = false;
            CHECK_EQ(physicalNew, r.Steps());
            r.sites = true;
            r.source = GAMEPAD;
            int padNew = r.Steps();
            r.sites = false;
            CHECK_EQ(padNew, r.Steps());
            // two quick taps: two steps
            r.sites = true;
            r.source = SHORTCUT;
            r.holdMs = 0;
            r.taps = 2;
            r.gapMs = 300;
            CHECK_EQ(r.Steps(), 2);
        }

    CASE("weather menu (a test in four frames): one step a tap whatever the phase; P03's read gave 2 at 60 FPS",
         "REG-242");
    {
        int doubled60 = 0;
        for (int i = 0; i < kFpsCount; i++)
            for (int phase = 0; phase < 4; phase++)
                for (int q = 0; q < 2; q++)
                {
                    Replay r;
                    r.fps = kFps[i];
                    r.cycle = 4;
                    r.phase = phase;
                    r.sub = q * 0.5;
                    CHECK_EQ(r.Steps(), 1);
                    r.source = PANEL;
                    r.holdMs = 90;
                    CHECK_EQ(r.Steps(), 1);
                    r.source = SHORTCUT;
                    r.holdMs = 0;
                    r.sites = false;
                    int old = r.Steps();
                    CHECK(old >= 1 && old <= 2);  // never missed (P01's latch), sometimes twice
                    if (kFps[i] == 60 && old == 2)
                        doubled60++;
                }
        CHECK(doubled60 >= 4);  // the root cause, as the bytes and key_pulse.h give it
    }

    CASE("IsDownAt: the same frame reads twice, another site sees the tap once, sites forgotten with the script",
         "REG-242");
    {
        Fresh fresh_k2;
        key_state::Keys &k = *fresh_k2.keys;
        k.IsDownAt(0, VK_UP, 100, 0);  // the script has asked before
        k.Advance(16);
        k.Pulse(VK_UP, 0, 20);
        CHECK(k.IsDownAt(0, VK_UP, 100, 20));
        CHECK(k.IsDownAt(0, VK_UP, 100, 21));  // the site tested twice in the frame
        CHECK(k.IsDownAt(0, VK_UP, 200, 22));  // another 0AB0
        k.Advance(33);
        CHECK(!k.IsDownAt(0, VK_UP, 100, 34));  // the tap is still down: this site had it
        CHECK(k.IsDownAt(0, VK_UP, 300, 34));   // a "still down?" test after a WAIT, at its own site
        CHECK(k.IsDownFor(0, VK_UP, 34));       // the plain read is as it was
        CHECK(k.IsDown(VK_UP));                 // the game's own scripts and MoonLoader too
        CHECK(k.IsDownAt(-1, VK_UP, 100, 34));  // no slot: as it is
        CHECK(k.IsDownAt(1, VK_UP, 100, 34));   // another script: its own first look
        CHECK(k.IsDownAt(0, VK_UP, 0, 34));     // no site: as IsDownFor
        k.ForgetSlot(0);
        CHECK(k.IsDownAt(0, VK_UP, 100, 34));   // a new script in the slot
        // a modifier by its sides: a tapped left Shift is one press of SHIFT at a site
        Fresh fresh_m3;
        key_state::Keys &m = *fresh_m3.keys;
        m.IsDownAt(0, key_state::VK_SHIFT, 7, 0);
        m.Advance(16);
        m.Pulse(key_state::VK_LSHIFT, 0, 20);
        CHECK(m.IsDownAt(0, key_state::VK_SHIFT, 7, 20));
        m.Advance(33);
        CHECK(!m.IsDownAt(0, key_state::VK_SHIFT, 7, 34));
        m.SetPhysical(key_state::VK_RSHIFT, true, 35);  // a physical side down too: held
        CHECK(m.IsDownAt(0, key_state::VK_SHIFT, 7, 35));
        // the right side held first, then the left tapped: SHIFT is held, read every frame
        Fresh fresh_s;
        key_state::Keys &sh = *fresh_s.keys;
        sh.IsDownAt(0, key_state::VK_SHIFT, 7, 0);
        sh.Advance(16);
        sh.SetPhysical(key_state::VK_RSHIFT, true, 18);
        sh.Pulse(key_state::VK_LSHIFT, 0, 20);
        int shiftDowns = 0;
        for (int f = 0; f < 4; f++)
        {
            shiftDowns += sh.IsDownAt(0, key_state::VK_SHIFT, 7, 20 + f * 16) ? 1 : 0;
            sh.Advance(28 + f * 16);
        }
        CHECK_EQ(shiftDowns, 4);
        // a physical key held while a shortcut taps it: held, read every frame
        Fresh fresh_h;
        key_state::Keys &ph = *fresh_h.keys;
        ph.IsDownAt(0, VK_RIGHT, 5, 0);
        ph.Advance(16);
        ph.SetPhysical(VK_RIGHT, true, 18);
        ph.Pulse(VK_RIGHT, 0, 20);
        int physDowns = 0;
        for (int f = 0; f < 4; f++)
        {
            physDowns += ph.IsDownAt(0, VK_RIGHT, 5, 20 + f * 16) ? 1 : 0;
            ph.Advance(28 + f * 16);
        }
        CHECK_EQ(physDowns, 4);
        // a frame pulse ("hold 3 s" menu row) holds
        Fresh fresh_p4;
        key_state::Keys &p = *fresh_p4.keys;
        p.IsDownAt(0, VK_DOWN, 9, 0);
        p.Advance(16);
        p.Pulse(VK_DOWN, 10, 20);
        int downs = 0;
        for (int f = 0; f < 10; f++)
        {
            downs += p.IsDownAt(0, VK_DOWN, 9, 20 + f * 16) ? 1 : 0;
            p.Advance(28 + f * 16);
        }
        CHECK_EQ(downs, 10);
        // the table: kSites sites a script are remembered; more read as IsDownFor (P03's answer), never less
        for (int extra = 0; extra <= 4; extra += 4)
        {
            Fresh fresh_r5;
            key_state::Keys &r = *fresh_r5.keys;
            unsigned count = (unsigned)key_state::kSites + (unsigned)extra;
            for (unsigned s = 1; s <= count; s++)
                r.IsDownAt(0, VK_RIGHT, s, 0);
            r.Advance(16);
            r.Pulse(VK_RIGHT, 0, 20);
            for (unsigned s = 1; s <= count; s++)
                CHECK(r.IsDownAt(0, VK_RIGHT, s, 20));
            r.Advance(33);
            int again = 0;
            for (unsigned s = 1; s <= count; s++)
                again += r.IsDownAt(0, VK_RIGHT, s, 34) ? 1 : 0;
            CHECK_EQ(again, extra == 0 ? 0 : (int)count);
            CHECK(r.IsDownFor(0, VK_RIGHT, 34));
        }
        Fresh fresh_r6;
        key_state::Keys &r = *fresh_r6.keys;
        r.Pulse(VK_RIGHT, 0, 20);
        // a pause lets go of everything, sites too
        r.ReleaseAll();
        CHECK(!r.IsDownAt(0, VK_RIGHT, 1, 40));
    }
    return gtaind_test::Finish("cheat_menu_replay");
}
