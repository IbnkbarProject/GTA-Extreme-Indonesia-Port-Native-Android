// v1.1.0 (55) P10 (REG-187, REG-188): the Lua scripts' gtaind.* buttons (moon_touch.h): placement clamped to the
// screen, one press and one release seen each, toggles, a hidden or removed button never held, suspension (pause,
// DYOM typing, the overlay's reasons) releasing everything once, ownership, the snapshot the overlay draws; plus the
// exports moonloader.cpp gives main.c (GTAIND_PLATFORM_SRC).
#include "harness.h"
#include "moon_touch.h"

#include <stdio.h>
#include <stdlib.h>

#include <string>

using namespace moon_touch;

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
    size_t at = src.find(head);
    if (at == std::string::npos)
        return "";
    size_t end = src.find("\n}\n", at);
    return src.substr(at, end == std::string::npos ? std::string::npos : end - at);
}

static Registry gReg;

int main()
{
    CASE("add: clamped to the screen, 16 per script, 32 in all, label one printable line", "REG-187");
    {
        Registry &r = gReg;
        r.Clear();
        int h = r.Add(1, 0.95f, -1, 0.1f, 0.001f, "NI\tTRO\n", false, false);
        CHECK(h != 0);
        char snap[4096];
        CHECK(r.Snapshot(snap, sizeof(snap)) > 0);
        char want[128];
        sprintf(want, "%d\t0.9000\t0.0000\t0.1000\t0.0200\t0.80\t0\t0\t0\tNI TRO \n", h);
        CHECK(strstr(snap, want) != NULL);
        int made = 1;
        for (int i = 0; i < 20; ++i)
            made += r.Add(1, 0, 0, 0.1f, 0.1f, "B", false, false) != 0;
        CHECK_EQ(made, MAX_PER_OWNER);
        for (int o = 2; o <= 4; ++o)
            for (int i = 0; i < 16; ++i)
                r.Add(o, 0, 0, 0.1f, 0.1f, "B", false, false);
        CHECK_EQ(r.Live(), MAX_BUTTONS);
        CHECK_EQ(r.Add(5, 0, 0, 0.1f, 0.1f, "B", false, false), 0);
        CHECK_EQ(r.Add(0, 0, 0, 0.1f, 0.1f, "B", false, false), 0);
        char longLabel[64];
        memset(longLabel, 'L', sizeof(longLabel) - 1);
        longLabel[sizeof(longLabel) - 1] = 0;
        r.Clear();
        float nan = 0.0f;
        nan = nan / nan;
        int l = r.Add(1, nan, 0.5f, 2, 0.1f, longLabel, false, false);
        CHECK(l != 0);
        CHECK(r.SetOpacity(1, l, 5) && r.SetSize(1, l, 0.2f, 0.2f) && r.SetPosition(1, l, 0.5f, 0.5f));
        r.Snapshot(snap, sizeof(snap));
        sprintf(want, "%d\t0.5000\t0.5000\t0.2000\t0.2000\t1.00\t0\t0\t0\t", l);
        CHECK(strstr(snap, want) != NULL);
        CHECK(strlen(strrchr(snap, '\t') + 1) == (size_t)LABEL);  // 23 characters and the newline
        CHECK_EQ(r.Snapshot(snap, 8), -1);  // too small: refused, not cut
    }

    CASE("press and release: each seen once; a toggle flips on press; the finger's place", "REG-187");
    {
        Registry &r = gReg;
        r.Clear();
        int b = r.Add(1, 0.5f, 0.5f, 0.1f, 0.1f, "GAS", false, false);
        int t = r.Add(1, 0.1f, 0.5f, 0.1f, 0.1f, "LAMPU", true, false);
        unsigned c0 = r.Changes();
        CHECK(r.Press(b, 0.25f, 2));
        CHECK(!r.Press(b, 0.5f, 0.5f));  // already held: a second finger is not a second press
        CHECK(r.Held(1, b));
        float x, y;
        CHECK(r.Touch(1, b, &x, &y) && x == 0.25f && y == 1.0f);
        CHECK(r.Move(b, -3, 0.5f) && r.Touch(1, b, &x, &y) && x == 0.0f);
        CHECK(r.TakePress(1, b));
        CHECK(!r.TakePress(1, b));
        CHECK(!r.TakeRelease(1, b));
        CHECK(r.Release(b));
        CHECK(!r.Release(b));
        CHECK(!r.Move(b, 0.5f, 0.5f));
        CHECK(!r.Held(1, b) && !r.Touch(1, b, &x, &y));
        CHECK(r.TakeRelease(1, b));
        CHECK(!r.TakeRelease(1, b));
        CHECK_EQ(r.Changes(), c0);  // presses do not change what is drawn
        CHECK(r.Press(t, 0.5f, 0.5f) && r.On(1, t));
        CHECK(r.Changes() != c0);  // a toggle's state is drawn
        r.Release(t);
        CHECK(r.On(1, t));
        r.Press(t, 0.5f, 0.5f);
        CHECK(!r.On(1, t));
        CHECK(!r.SetToggle(1, b, true));  // not a toggle
        CHECK(r.SetToggle(1, t, true) && r.On(1, t));
    }

    CASE("hidden, removed, another script's, stale: never pressed or answered", "REG-188");
    {
        Registry &r = gReg;
        r.Clear();
        int b = r.Add(1, 0.5f, 0.5f, 0.1f, 0.1f, "B", false, false);
        int c = r.Add(2, 0.1f, 0.1f, 0.1f, 0.1f, "C", false, false);
        CHECK(r.Press(b, 0.5f, 0.5f));
        CHECK(r.SetVisible(1, b, false));
        CHECK(!r.Held(1, b) && r.TakeRelease(1, b));  // hiding releases
        CHECK(!r.Press(b, 0.5f, 0.5f));
        char snap[1024];
        r.Snapshot(snap, sizeof(snap));
        char want[32];
        sprintf(want, "\n%d\t", b);
        CHECK(strstr(snap, want) == NULL);  // a hidden button is not drawn
        CHECK(r.SetVisible(1, b, true) && r.Press(b, 0.5f, 0.5f));
        CHECK(!r.SetLabel(2, b, "X") && !r.Remove(2, b) && !r.Held(2, b) && !r.Exists(2, b));
        CHECK(r.Remove(1, b));
        CHECK(!r.Exists(1, b) && !r.Held(1, b) && !r.Press(b, 0, 0) && !r.Release(b));
        CHECK_EQ(r.HeldCount(), 0);
        int again = r.Add(1, 0.5f, 0.5f, 0.1f, 0.1f, "B2", false, false);
        CHECK(again != 0 && again != b);
        CHECK(!r.Press(b, 0, 0) && !r.Exists(1, b));  // the old handle stays refused on the reused slot
        CHECK(r.Press(c, 0, 0));
        CHECK_EQ(r.RemoveOwner(2), 1);
        CHECK_EQ(r.HeldCount(), 0);
        CHECK_EQ(r.Live(), 1);
    }

    CASE("suspension: everything released once and hidden; refused while set; back when cleared", "REG-188");
    {
        Registry &r = gReg;
        r.Clear();
        int a = r.Add(1, 0.1f, 0.1f, 0.1f, 0.1f, "A", false, false);
        int b = r.Add(2, 0.5f, 0.1f, 0.1f, 0.1f, "B", false, false);
        r.Press(a, 0, 0);
        r.Press(b, 0, 0);
        unsigned c0 = r.Changes();
        r.Suspend(2);  // DYOM typing
        CHECK_EQ(r.HeldCount(), 0);
        CHECK(r.TakeRelease(1, a) && r.TakeRelease(2, b));
        CHECK(r.Changes() != c0);
        char snap[1024];
        int n = r.Snapshot(snap, sizeof(snap));
        CHECK(n > 0 && strchr(snap, '\n') == snap + n - 1);  // only the change count
        CHECK(!r.Press(a, 0, 0));
        unsigned c1 = r.Changes();
        r.Suspend(2);
        CHECK_EQ(r.Changes(), c1);  // the same mask: no change
        r.Suspend(2 | 32);
        CHECK_EQ(r.Suspended(), 2u | 32u);
        r.Suspend(0);
        CHECK(r.Press(a, 0, 0));
        CHECK_EQ(r.ReleaseAll(), 1);
        CHECK_EQ(r.ReleaseAll(), 0);  // once
        CHECK(r.TakeRelease(1, a) && !r.TakeRelease(1, a));
    }

    CASE("wiring: the exports for main.c, the pause and DYOM bits kept native's, locked", "REG-188");
    {
        std::string ml = Source("moonloader.cpp");
        CHECK(!ml.empty());
        std::string ev = Body(ml, "extern \"C\" int PortLuaTouchEvent(int handle, int action, float x, float y)");
        CHECK(ev.find("TouchLock lock;") != std::string::npos);
        CHECK(ev.find("case 0: return gTouch.Press(handle, x, y) ? 1 : 0;") != std::string::npos);
        CHECK(ev.find("case 2: return gTouch.Release(handle) ? 1 : 0;") != std::string::npos);
        std::string sus = Body(ml, "extern \"C\" void PortLuaTouchSuspend(unsigned mask)");
        CHECK(sus.find("TouchLock lock;") != std::string::npos);
        CHECK(sus.find("gTouchMask = mask & ~(unsigned)(SUSPEND_PAUSE | SUSPEND_DYOM);") != std::string::npos);
        std::string tick = Body(ml, "void PortMoonLoaderTick()");
        CHECK(tick.find("gTouch.Suspend(gTouchMask | SUSPEND_PAUSE);") != std::string::npos);
        CHECK(tick.find("gTouch.Suspend(gTouchMask | (dyomTyping ? SUSPEND_DYOM : 0));") != std::string::npos);
        CHECK(ml.find("extern \"C\" int PortLuaTouchSnapshot(char *out, int cap)") != std::string::npos);
        CHECK(ml.find("extern \"C\" unsigned PortLuaTouchChanges()") != std::string::npos);
    }

    return gtaind_test::Finish("moon_touch");
}
