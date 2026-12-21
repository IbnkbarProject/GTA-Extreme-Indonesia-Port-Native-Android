// v1.1.0 (56) P01 (REG-214..221): CLEO's virtual keys (key_state.h with key_pulse.h): the PC key map, held keys per
// source, taps at 15-120 FPS, multi-WAIT loops, the per-script latch with its bounds (v56 correction 3) and its
// cleanup, typed text, and the wiring in cleo_input.cpp / cleo.cpp / GameActivity.
#include "harness.h"

#include "key_state.h"

#include <stdio.h>
#include <stdlib.h>

#include <string>

namespace
{

using namespace key_state;

const int VK_A = 'A', VK_Z = 'Z', VK_LEFT = 0x25, VK_SPACE = 0x20;

std::string ReadFile(const std::string &path)
{
    std::string text;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return text;
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        for (size_t i = 0; i < n; i++)
            if (buf[i] != '\r')
                text += buf[i];
    fclose(f);
    return text;
}

std::string Platform(const char *name)
{
    const char *root = getenv("GTAIND_PLATFORM_SRC");
    return ReadFile(std::string(root ? root : ".") + "/" + name);
}

std::string Repo(const char *rel)
{
    std::string self = __FILE__;
    for (size_t i = 0; i < self.size(); i++)
        if (self[i] == '\\')
            self[i] = '/';
    size_t at = self.rfind("/tests/cpp/");
    return at == std::string::npos ? "" : ReadFile(self.substr(0, at) + "/" + rel);
}

bool Has(const std::string &text, const char *what)
{
    return text.find(what) != std::string::npos;
}

std::string Between(const std::string &text, const std::string &from, const std::string &to)
{
    size_t a = text.find(from);
    if (a == std::string::npos)
        return "";
    size_t b = text.find(to, a + from.size());
    return b == std::string::npos ? "" : text.substr(a, b - a);
}

// a game running at fps: frames and their clock
struct Game
{
    Keys *keys;
    double msPerFrame;
    double clock;
    Game(Keys *k, int fps) : keys(k), msPerFrame(1000.0 / fps), clock(1000.0) {}
    unsigned long long Now() const { return (unsigned long long)clock; }
    void Frame()
    {
        keys->Advance(Now());
        clock += msPerFrame;
    }
};

// the frames a script looking every 'every' frames sees the key down after a tap; the tap at frame 'at'
int LooksDown(int fps, int every, int at, int frames, int slot)
{
    static Keys keys;
    keys.Reset();
    Game g(&keys, fps);
    int seen = 0;
    for (int f = 0; f < frames; f++)
    {
        if (f == at)
            keys.Pulse(VK_Z, 0, g.Now());
        if (f % every == 0 && keys.IsDownFor(slot, VK_Z, g.Now()))
            seen++;
        g.Frame();
    }
    return seen;
}

void TestKeyMap()
{
    CASE("the PC keyboard's virtual keys: letters, digits, F1-F24, numpad, navigation, modifiers, mouse", "REG-214");
    CHECK_EQ(ScancodeToKey(4), 'A');
    CHECK_EQ(ScancodeToKey(29), 'Z');
    CHECK_EQ(ScancodeToKey(30), '1');
    CHECK_EQ(ScancodeToKey(39), '0');
    CHECK_EQ(ScancodeToKey(58), 0x70);   // F1
    CHECK_EQ(ScancodeToKey(69), 0x7B);   // F12
    CHECK_EQ(ScancodeToKey(104), 0x7C);  // F13
    CHECK_EQ(ScancodeToKey(115), 0x87);  // F24
    CHECK_EQ(ScancodeToKey(98), 0x60);   // numpad 0
    CHECK_EQ(ScancodeToKey(89), 0x61);   // numpad 1
    CHECK_EQ(ScancodeToKey(97), 0x69);   // numpad 9
    CHECK_EQ(ScancodeToKey(84), 0x6F);   // numpad /
    CHECK_EQ(ScancodeToKey(85), 0x6A);   // *
    CHECK_EQ(ScancodeToKey(86), 0x6D);   // -
    CHECK_EQ(ScancodeToKey(87), 0x6B);   // +
    CHECK_EQ(ScancodeToKey(99), 0x6E);   // .
    CHECK_EQ(ScancodeToKey(88), VK_RETURN);
    CHECK_EQ(ScancodeToKey(80), VK_LEFT);
    CHECK_EQ(ScancodeToKey(82), 0x26);
    CHECK_EQ(ScancodeToKey(73), 0x2D);  // Insert
    CHECK_EQ(ScancodeToKey(76), 0x2E);  // Delete
    CHECK_EQ(ScancodeToKey(41), 0x1B);  // Escape
    CHECK_EQ(ScancodeToKey(43), VK_TAB);
    CHECK_EQ(ScancodeToKey(57), 0x14);  // Caps Lock
    CHECK_EQ(ScancodeToKey(225), VK_LSHIFT);
    CHECK_EQ(ScancodeToKey(229), VK_RSHIFT);
    CHECK_EQ(ScancodeToKey(224), VK_LCONTROL);
    CHECK_EQ(ScancodeToKey(230), VK_RMENU);
    CHECK_EQ(ScancodeToKey(54), 0xBC);  // ,
    CHECK_EQ(ScancodeToKey(56), 0xBF);  // /
    CHECK_EQ(ScancodeToKey(53), 0xC0);  // `
    CHECK_EQ(ScancodeToKey(100), 0xE2);
    CHECK_EQ(ScancodeToKey(0), 0);
    CHECK_EQ(ScancodeToKey(1000), 0);
    CHECK_EQ(MouseButtonToKey(1), VK_LBUTTON);
    CHECK_EQ(MouseButtonToKey(2), VK_MBUTTON);
    CHECK_EQ(MouseButtonToKey(3), VK_RBUTTON);
    CHECK_EQ(MouseButtonToKey(4), VK_XBUTTON1);
    CHECK_EQ(MouseButtonToKey(0), 0);
    CHECK_EQ(MouseButtonToKey(6), 0);
    CHECK_EQ(NeutralOf(VK_RCONTROL), VK_CONTROL);
    CHECK_EQ(NeutralOf(VK_A), 0);
}

void TestOwners()
{
    CASE("a held key per source: one source letting go leaves the key held by another", "REG-215");
    static Keys k;
    k.Reset();
    CHECK(k.TakeMouseButtons() == 0);
    k.SetHeld(1, 1, true, 1);
    k.SetHeld(1, 1, false, 2);
    CHECK(k.TakeMouseButtons() == 1);
    CHECK(k.TakeMouseButtons() == 0);
    k.SetHeld(1, 2, true, 3);
    k.SetHeld(4, 2, true, 4);
    k.SetHeld(4, 1, true, 5);
    CHECK(k.TakeMouseButtons() == 3);
    CHECK(k.TakeMouseButtons() == 3);
    k.ReleaseOwner(4);
    CHECK(k.TakeMouseButtons() == 2);
    k.SetPhysical(2, true, 6);
    k.SetHeld(1, 2, false, 7);
    CHECK(k.IsDown(2) && k.TakeMouseButtons() == 0);
    k.SetHeld(4, 1, true, 8);
    k.ReleaseAll();
    CHECK(!k.IsDown(2) && k.TakeMouseButtons() == 0);
    k.Reset();
    k.SetHeld(0, VK_LEFT, true, 0);  // the overlay's arrow
    k.SetHeld(1, VK_LEFT, true, 0);  // the keyboard panel's arrow
    CHECK(k.IsDown(VK_LEFT));
    k.SetHeld(0, VK_LEFT, false, 0);
    CHECK(k.IsDown(VK_LEFT));  // v55 let it go here
    CHECK(k.HeldBy(1, VK_LEFT));
    k.SetHeld(3, VK_A, true, 0);
    k.ReleaseOwner(1);  // the keyboard closed
    CHECK(!k.IsDown(VK_LEFT));
    CHECK(k.IsDown(VK_A));  // the gamepad's stays
    k.SetHeld(kOwners, VK_Z, true, 0);
    k.SetHeld(-1, VK_Z, true, 0);
    k.SetHeld(0, 0, true, 0);
    k.SetHeld(0, kVkCount, true, 0);
    CHECK(!k.IsDown(VK_Z));
    k.SetHeld(0, VK_LSHIFT, true, 0);
    CHECK(k.IsDown(VK_SHIFT));  // the side-neutral key
    CHECK(!k.IsDown(VK_CONTROL));
    k.SetPhysical(VK_RMENU, true, 0);
    CHECK(k.IsDown(VK_MENU));
    k.ReleaseAll();
    CHECK(!k.IsDown(VK_MENU) && !k.IsDown(VK_A) && !k.IsDown(VK_SHIFT));
}

void TestTapsAcrossFps()
{
    CASE("a tap at 15-120 FPS: a script looking every frame sees it 5-8 frames, never more", "REG-216");
    int rates[] = {15, 24, 30, 45, 60, 90, 120};
    for (size_t i = 0; i < sizeof(rates) / sizeof(rates[0]); i++)
    {
        int seen = LooksDown(rates[i], 1, 3, 60, 0);
        // v1.0.3 (v51)'s floor and cap, by value: 5 frames / 110 ms, at most 8 (not raised globally)
        CHECK(seen >= 5);
        CHECK(seen <= 8);
    }
    CASE("multi-WAIT loops (4x WAIT 0, WAIT 100, WAIT 250) see a tap, and only once after it ended", "REG-216");
    for (size_t i = 0; i < sizeof(rates) / sizeof(rates[0]); i++)
    {
        int fps = rates[i];
        int every4 = LooksDown(fps, 4, 3, 80, 0);  // Cheat Indonesia's selector: one look each 4 frames
        CHECK(every4 >= 1);
        int wait100 = LooksDown(fps, fps / 10 > 0 ? fps / 10 + 1 : 1, 2, 120, 1);
        CHECK(wait100 >= 1);
        int wait250 = LooksDown(fps, fps / 4 + 1, 2, 160, 2);  // over before the next look: the latch
        CHECK(wait250 >= 1);
        CHECK(wait250 <= 2);
    }
}

void TestLatch()
{
    CASE("the latch: a missed press once, within kLatchMs and kLatchFrames; nothing from before the first look",
         "REG-217");
    static Keys k;
    k.Reset();
    Game g(&k, 15);
    CHECK(!k.IsDownFor(5, VK_Z, g.Now()));  // the script asks about Z: it knows the key now
    g.Frame();
    k.Pulse(VK_Z, 0, g.Now());
    for (int i = 0; i < 9; i++)  // ~600 ms at 15 FPS: the tap is over long before
        g.Frame();
    g.clock -= 70;  // back inside kLatchMs (the look 530 ms after the press)
    CHECK(!k.IsDown(VK_Z));
    CHECK(k.IsDownFor(5, VK_Z, g.Now()));   // the press it missed
    CHECK(k.IsDownFor(5, VK_Z, g.Now()));   // the same frame: still down (a script testing the key twice)
    g.Frame();
    CHECK(!k.IsDownFor(5, VK_Z, g.Now()));  // never twice
    CHECK(!k.IsDownFor(6, VK_Z, g.Now()));  // a script that never asked before: nothing from the past

    // too late by time
    k.Reset();
    Game slow(&k, 15);
    k.IsDownFor(5, VK_Z, slow.Now());
    k.Pulse(VK_Z, 0, slow.Now());
    for (int i = 0; i < 12; i++)  // 800 ms
        slow.Frame();
    CHECK(!k.IsDownFor(5, VK_Z, slow.Now()));

    // too late by frames (the clock hardly moving: 1000 FPS)
    k.Reset();
    Game fast(&k, 1000);
    k.IsDownFor(5, VK_Z, fast.Now());
    k.Pulse(VK_Z, 0, fast.Now());
    for (unsigned i = 0; i < kLatchFrames + 2; i++)
        fast.Frame();
    CHECK(!k.IsDownFor(5, VK_Z, fast.Now()));

    // a press the script saw down is never given again after it ends
    k.Reset();
    Game g60(&k, 60);
    k.IsDownFor(5, VK_A, g60.Now());
    k.SetHeld(0, VK_A, true, g60.Now());
    CHECK(k.IsDownFor(5, VK_A, g60.Now()));
    g60.Frame();
    k.SetHeld(0, VK_A, false, g60.Now());
    g60.Frame();
    CHECK(!k.IsDownFor(5, VK_A, g60.Now()));

    // a held key pressed and let go between two looks (inside one frame) is still seen once
    k.IsDownFor(7, VK_SPACE, g60.Now());
    k.SetHeld(0, VK_SPACE, true, g60.Now());
    k.SetHeld(0, VK_SPACE, false, g60.Now());
    g60.Frame();
    CHECK(k.IsDownFor(7, VK_SPACE, g60.Now()));
    CHECK_EQ(k.Presses(VK_SPACE), 1u);

    // two scripts both get it, each once
    k.Reset();
    Game two(&k, 30);
    k.IsDownFor(1, VK_Z, two.Now());
    k.IsDownFor(2, VK_Z, two.Now());
    k.Pulse(VK_Z, 0, two.Now());
    for (int i = 0; i < 10; i++)
        two.Frame();
    CHECK(k.IsDownFor(1, VK_Z, two.Now()));
    CHECK(k.IsDownFor(2, VK_Z, two.Now()));
    two.Frame();
    CHECK(!k.IsDownFor(1, VK_Z, two.Now()));
    CHECK(!k.IsDownFor(2, VK_Z, two.Now()));

    // a slot outside the table (the game's own scripts): the key as it is, no latch
    k.Reset();
    Game own(&k, 30);
    k.IsDownFor(-1, VK_Z, own.Now());
    k.Pulse(VK_Z, 0, own.Now());
    for (int i = 0; i < 10; i++)
        own.Frame();
    CHECK(!k.IsDownFor(-1, VK_Z, own.Now()));
    CHECK(!k.IsDownFor(kSlots, VK_Z, own.Now()));

    // a left/right key's press is the side-neutral key's too
    k.Reset();
    Game sh(&k, 30);
    k.IsDownFor(3, VK_SHIFT, sh.Now());
    k.Pulse(VK_RSHIFT, 0, sh.Now());
    for (int i = 0; i < 10; i++)
        sh.Frame();
    CHECK(k.IsDownFor(3, VK_SHIFT, sh.Now()));
}

void TestCleanup()
{
    CASE("pending presses go on a pause, a script's end, its source letting go (no ghost input)", "REG-218");
    static Keys k;
    k.Reset();
    Game g(&k, 30);
    k.IsDownFor(4, VK_Z, g.Now());
    k.Pulse(VK_Z, 0, g.Now());
    for (int i = 0; i < 10; i++)
        g.Frame();
    k.ReleaseAll();  // the game paused / lost focus
    CHECK(!k.IsDownFor(4, VK_Z, g.Now()));

    k.IsDownFor(4, VK_A, g.Now());
    k.Pulse(VK_A, 0, g.Now());
    for (int i = 0; i < 10; i++)
        g.Frame();
    k.ForgetSlot(4);  // the script ended, another starts in its slot
    CHECK(!k.IsDownFor(4, VK_A, g.Now()));

    k.IsDownFor(4, VK_LEFT, g.Now());
    k.SetHeld(1, VK_LEFT, true, g.Now());
    k.SetHeld(1, VK_LEFT, false, g.Now());
    k.SetHeld(1, VK_LEFT, true, g.Now());
    k.ReleaseOwner(1);  // the keyboard was closed under the finger
    g.Frame();
    CHECK(!k.IsDownFor(4, VK_LEFT, g.Now()));
    k.ForgetSlot(-1);
    k.ForgetSlot(kSlots);  // out of range: nothing
}

void TestDoubleTap()
{
    CASE("two quick taps stay two presses: the up frame between them is seen, the latch does not merge them",
         "REG-219");
    static Keys k;
    k.Reset();
    Game g(&k, 60);
    k.IsDownFor(0, VK_Z, g.Now());
    std::string trace;
    for (int f = 0; f < 30; f++)
    {
        if (f == 1 || f == 4)
            k.Pulse(VK_Z, 0, g.Now());
        trace += k.IsDownFor(0, VK_Z, g.Now()) ? '1' : '0';
        g.Frame();
    }
    int edges = 0;
    for (size_t i = 1; i < trace.size(); i++)
        if (trace[i] == '1' && trace[i - 1] == '0')
            edges++;
    CHECK_EQ(edges, 2);
    CHECK_EQ(k.Presses(VK_Z), 2u);
    // the second tap reads up at once and through the next whole frame (key_pulse.h's blink), latch or not
    CHECK_EQ(trace.substr(0, 7), std::string("0111001"));
}

void TestTyping()
{
    CASE("typed text and sequences as before (3 frames down, 3 up; STM 2 and 1)", "REG-220");
    static Keys k;
    k.Reset();
    Game g(&k, 60);
    k.TypeText("aB");
    CHECK(k.Typing());
    std::string a, shift;
    for (int f = 0; f < 16; f++)
    {
        g.Frame();
        a += k.IsDown(VK_A) ? 'A' : '.';
        shift += k.IsDown(VK_SHIFT) ? 'S' : '.';
    }
    CHECK_EQ(a, std::string("AAA............."));
    CHECK(shift.find('S') == 6);  // B's Shift, after A and its gap
    CHECK(!k.Typing());
    int keys[] = {VK_Z, VK_A};
    k.TypeKeys(keys, 2);
    std::string z;
    for (int f = 0; f < 8; f++)
    {
        g.Frame();
        z += k.IsDown(VK_Z) ? 'Z' : (k.IsDown(VK_A) ? 'A' : '.');
    }
    CHECK_EQ(z, std::string("ZZ.AA..."));
    int key = 0;
    bool sh = false;
    CHECK(KeyForChar(':', key, sh) && key == '6' && sh);  // DYOM's layout
    CHECK(KeyForChar('~', key, sh) && key == 0xC0 && sh);
    CHECK(!KeyForChar('\x01', key, sh));
}

void TestWiring()
{
    CASE("wiring: cleo_input.cpp holds key_state.h, 0AB0 latches per thread, threads forget, Java owners",
         "REG-221");
    std::string input = Platform("cleo_input.cpp");
    CHECK(Has(input, "key_state::Keys gKeys;"));
    CHECK(Has(input, "gKeys.IsDownFor(slot, vk, now)"));
    CHECK(Has(Between(input, "extern \"C\" void PortCleoInputRelease()", "}"), "gKeys.ReleaseAll();"));
    CHECK(Has(Between(input, "extern \"C\" void PortCleoSetVirtualKey(int vk, int down)", "}"),
              "PortCleoSetVirtualKeyOwner(0, vk, down);"));
    std::string cleo = Platform("cleo.cpp");
    std::string ab0 = Between(cleo, "case 0x0AB0:  // key pressed", "case 0x0AB1:");
    // v1.1.0 (56) P04: through IsDownAt (which reads IsDownFor first: the latch stays), at this 0AB0's site
    CHECK(Has(ab0, "PortCleoIsVirtualKeyDownAt((int)(ctx.thread - gThreads), vk, site)"));
    CHECK(Has(ab0, "unsigned site = (unsigned)(script->PCPointer - script->BaseAddressOfThisScript) + 1u;"));
    CHECK(Has(input, "gKeys.IsDownAt(slot, vk, site, now)"));
    CHECK(Has(ab0, ": PortCleoIsVirtualKeyDown(vk) != 0;"));  // the game's own scripts: as it is
    CHECK(Has(Between(cleo, "void StopThread(Thread *thread)", "}"), "PortCleoForgetScript((int)(thread - gThreads));"));
    CHECK(Has(Between(cleo, "bool StartThread(const ScriptFile &file)", "return true;\n}"),
              "PortCleoForgetScript(slot);"));
    // the pause and the reset still let every key go
    CHECK(Has(Between(cleo, "extern \"C\" void PortCleoFrame()", "CVector position"), "PortCleoInputRelease();"));
    std::string mainc = Repo("port/android/app/src/main/cpp/main.c");
    CHECK(Has(mainc, "Java_mu_alma_gtasa_port_GameActivity_nativeSetVirtualKeyOwner"));
    std::string game = Repo("port/android/app/src/main/java/mu/alma/gtasa/port/GameActivity.java");
    CHECK(Has(game, "nativeSetVirtualKeyOwner(InputContract.OWNER_KEYBOARD, vk, down);"));
    CHECK(Has(game, "nativeSetVirtualKeyOwner(InputContract.OWNER_SHORTCUT, vk, down);"));
    const std::string sdlMouse = Platform("window_sdl2.cpp");
    CHECK(Has(sdlMouse, "touchButtons = PortCleoTakeMouseButtons();"));
    CHECK(Has(sdlMouse, "if (touchButtons & 1u) buttons |= SDL_BUTTON_LMASK;"));
    CHECK(Has(sdlMouse, "if (touchButtons & 2u) buttons |= SDL_BUTTON_RMASK;"));
    CHECK(Has(input, "return gKeys.TakeMouseButtons();"));
    CHECK(Has(game, "nativeSetVirtualKeyOwner(InputContract.OWNER_GAMEPAD, vk, true);"));
    std::string release = Between(game, "private void releaseGamepadMirror() {", "\n    }");
    CHECK(Has(release, "gamepadArrows.clear();"));
    CHECK(Has(release, "nativeSetVirtualKeyOwner(InputContract.OWNER_GAMEPAD, -1, false);"));
    CHECK(Has(Between(game, "protected void onPause() {", "super.onPause();"), "releaseGamepadMirror();"));
}

}  // namespace

int main()
{
    TestKeyMap();
    TestOwners();
    TestTapsAcrossFps();
    TestLatch();
    TestCleanup();
    TestDoubleTap();
    TestTyping();
    TestWiring();
    return gtaind_test::Finish("key_state");
}
