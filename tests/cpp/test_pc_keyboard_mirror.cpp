// v1.1.0 (56) P02 (REG-223..225): the PC's CPad keyboard states for 0A8D/0A8C (pc_keyboard_mirror.h): the layout
// against src/Game/Core/Pad.h, the field-to-key table, reads that merge the engine's field with the virtual keys
// (key_state.h's "was down" for the old copy), bounded writes, and the registration in pc_compat_game.cpp.
#include "harness.h"

#include "key_state.h"
#include "pc_keyboard_mirror.h"

#include <stdio.h>
#include <stdlib.h>

#include <set>
#include <string>
#include <vector>

namespace
{

using namespace pc_keyboard;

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

std::string EnvFile(const char *env, const char *name)
{
    const char *root = getenv(env);
    return ReadFile(std::string(root ? root : ".") + "/" + name);
}

// the named int16 fields of Pad.h's CKeyboardState after kAscii, in order
std::vector<std::string> PadHFields()
{
    std::vector<std::string> out;
    std::string pad = EnvFile("GTAIND_GAME_SRC", "Game/Core/Pad.h");
    size_t at = pad.find("class CKeyboardState");
    size_t end = at == std::string::npos ? at : pad.find("};", at);
    if (at == std::string::npos || end == std::string::npos)
        return out;
    std::string body = pad.substr(at, end - at);
    size_t ascii = body.find("kAscii[");
    if (ascii == std::string::npos)
        return out;
    size_t line = body.find('\n', ascii);
    while (line != std::string::npos)
    {
        size_t next = body.find('\n', line + 1);
        std::string text = body.substr(line + 1, next == std::string::npos ? std::string::npos : next - line - 1);
        size_t k = text.find("int16 ");
        if (k != std::string::npos)
        {
            size_t s = k + 6, e = text.find(';', s);
            if (e != std::string::npos)
                out.push_back(text.substr(s, e - s));
        }
        line = next;
    }
    return out;
}

struct Fake
{
    std::set<int> down;
};

bool FakeDown(int vk, void *ctx)
{
    return ((Fake *)ctx)->down.count(vk) != 0;
}

int CallsMade;
bool CountingDown(int, void *)
{
    CallsMade++;
    return true;
}

void TestLayout()
{
    CASE("the layout is Pad.h's: 12 + 256 + 44 int16 = 0x270, the commented offsets, the addresses", "REG-223");
    std::vector<std::string> fields = PadHFields();
    CHECK(fields.size() == (size_t)kNamedFields);
    bool same = fields.size() == (size_t)kNamedFields;
    for (size_t i = 0; same && i < fields.size(); i++)
        if (fields[i] != NamedFields()[i].name)
        {
            printf("  field %u: Pad.h %s, table %s\n", (unsigned)i, fields[i].c_str(), NamedFields()[i].name);
            same = false;
        }
    CHECK(same);
    CHECK(kFuncFields + kAsciiFields + kNamedFields == kFields);
    CHECK((uint32_t)kFields * 2 == kSize);
    CHECK(kSize == 0x270u);
    CHECK(kAsciiBase * 2 == 0x18);
    CHECK(kNamedBase * 2 == 0x218);
    CHECK(NamedOffset("kESC") == 0x218);
    CHECK(NamedOffset("kNUMPAD_ENTER") == 0x23C);  // Pad.h's comment
    CHECK(NamedOffset("kBACKSP") == 0x254);
    CHECK(NamedOffset("kENTER") == 0x25A);          // Pad.h's comment
    CHECK(NamedOffset("kWINDOW_RIGHT_CLICK_KEY") == 0x26E);
    CHECK(NamedOffset("kNOPE") == -1);
    std::string padh = EnvFile("GTAIND_GAME_SRC", "Game/Core/Pad.h");
    std::string padcpp = EnvFile("GTAIND_GAME_SRC", "Game/Core/Pad.cpp");
    CHECK(padh.find("0x270 bytes: CPad::OldKeyState is at 0xb72f20 and NewKeyState at 0xb73190") != std::string::npos);
    CHECK(padh.find("kAscii[PAD_NUM_ASCII_KEYS];  // 0x18") != std::string::npos);
    CHECK(kNewAddress == 0xB73190u && kOldAddress == 0xB72F20u && kTempAddress == 0xB72CB0u);
    CHECK(kOldAddress - kTempAddress == kSize && kNewAddress - kOldAddress == kSize);  // three in a row
    CHECK(padcpp.find("TempKeyState") != std::string::npos);
    CHECK(padh.find("#define PAD_BUTTON_DOWN 255") != std::string::npos);
    CHECK(kDown == 255);
}

void TestKeys()
{
    CASE("a field's virtual key: F1..F12, kAscii as MapVirtualKey's characters, the named keys", "REG-223");
    CHECK(VkAtField(0) == 0x70 && VkAtField(11) == 0x7B);
    CHECK(VkAtField(kAsciiBase + 'A') == 'A' && VkAtField(kAsciiBase + 'Z') == 'Z');
    CHECK(VkAtField(kAsciiBase + '0') == '0' && VkAtField(kAsciiBase + '9') == '9');
    CHECK(VkAtField(kAsciiBase + ' ') == 0x20);
    CHECK(VkAtField(kAsciiBase + 'a') == 0);  // the PC never writes lower case
    CHECK(VkAtField(kAsciiBase + 0) == 0 && VkAtField(kAsciiBase + 255) == 0);
    CHECK(AsciiToVk(';') == 0xBA && AsciiToVk('=') == 0xBB && AsciiToVk(',') == 0xBC && AsciiToVk('-') == 0xBD);
    CHECK(AsciiToVk('.') == 0xBE && AsciiToVk('/') == 0xBF && AsciiToVk('`') == 0xC0 && AsciiToVk('[') == 0xDB);
    CHECK(AsciiToVk('\\') == 0xDC && AsciiToVk(']') == 0xDD && AsciiToVk('\'') == 0xDE && AsciiToVk('!') == 0);
    CHECK(VkAtField(NamedOffset("kESC") / 2) == 0x1B);
    CHECK(VkAtField(NamedOffset("kENTER") / 2) == 0x0D);
    CHECK(VkAtField(NamedOffset("kNUMPAD_ENTER") / 2) == 0);  // no key of its own
    CHECK(VkAtField(NamedOffset("k98_SHIFT") / 2) == 0);      // Windows 98's, never set on XP and later
    CHECK(VkAtField(NamedOffset("kLSHIFT") / 2) == 0xA0 && VkAtField(NamedOffset("kRSHIFT") / 2) == 0xA1);
    CHECK(VkAtField(NamedOffset("kUP") / 2) == 0x26 && VkAtField(NamedOffset("kLEFT") / 2) == 0x25);
    CHECK(VkAtField(NamedOffset("kNUMPAD_ZERO") / 2) == 0x60 && VkAtField(NamedOffset("kNUMPAD_NINE") / 2) == 0x69);
    CHECK(VkAtField(NamedOffset("kBACKSP") / 2) == 0x08 && VkAtField(NamedOffset("kTAB") / 2) == 0x09);
    CHECK(VkAtField(-1) == 0 && VkAtField(kFields) == 0);
    // every virtual key once at most (no two fields answer the same key)
    std::set<int> seen;
    bool unique = true;
    for (int f = 0; f < kFields; f++)
    {
        int vk = VkAtField(f);
        if (vk && !seen.insert(vk).second)
            unique = false;
    }
    CHECK(unique);
    CHECK(seen.size() == 12 + 26 + 10 + 12 + 42);  // F, letters, digits, punctuation + space, named with a key
}

void TestRead()
{
    CASE("a read merges the engine's field with the virtual key; any size inside the 0x270 bytes", "REG-224");
    int16_t engine[kFields];
    memset(engine, 0, sizeof(engine));
    Fake fake;
    uint32_t v = 0xDEAD;
    // nothing down
    CHECK(Read(engine, FakeDown, &fake, NamedOffset("kENTER"), 2, &v) && v == 0);
    // the virtual Enter
    fake.down.insert(0x0D);
    CHECK(Read(engine, FakeDown, &fake, NamedOffset("kENTER"), 2, &v) && v == 255);
    CHECK(Read(engine, FakeDown, &fake, NamedOffset("kENTER"), 1, &v) && v == 255);
    CHECK(Read(engine, FakeDown, &fake, NamedOffset("kENTER") + 1, 1, &v) && v == 0);
    CHECK(Read(engine, FakeDown, &fake, NamedOffset("kCAPSLK"), 4, &v) && v == 0x00FF0000u);  // kCAPSLK, kENTER
    // the engine's own value wins (the hardware keyboard's 255, or what a script wrote)
    engine[kAsciiBase + 'W'] = 1;
    CHECK(Read(engine, FakeDown, &fake, (kAsciiBase + 'W') * 2, 2, &v) && v == 1);
    fake.down.insert('W');
    CHECK(Read(engine, FakeDown, &fake, (kAsciiBase + 'W') * 2, 2, &v) && v == 1);
    engine[kAsciiBase + 'W'] = 0;
    CHECK(Read(engine, FakeDown, &fake, (kAsciiBase + 'W') * 2, 2, &v) && v == 255);
    // F12, the first and the last field
    fake.down.insert(0x7B);
    CHECK(Read(engine, FakeDown, &fake, 22, 2, &v) && v == 255);
    CHECK(Read(engine, FakeDown, &fake, 0, 2, &v) && v == 0);
    fake.down.insert(0x5D);
    CHECK(Read(engine, FakeDown, &fake, 0x26E, 2, &v) && v == 255);
    // a field with no key is the engine's alone, however the virtual keys are
    CallsMade = 0;
    CHECK(Read(engine, CountingDown, NULL, NamedOffset("kNUMPAD_ENTER"), 2, &v) && v == 0 && CallsMade == 0);
    engine[NamedOffset("kNUMPAD_ENTER") / 2] = 255;
    CHECK(Read(engine, CountingDown, NULL, NamedOffset("kNUMPAD_ENTER"), 2, &v) && v == 255 && CallsMade == 0);
    // negative engine values keep their bits
    engine[3] = -2;
    CHECK(Read(engine, FakeDown, &fake, 6, 2, &v) && v == 0xFFFEu);
    // bounds and sizes
    v = 77;
    CHECK(!Read(engine, FakeDown, &fake, kSize, 1, &v) && v == 77);
    CHECK(!Read(engine, FakeDown, &fake, kSize - 1, 2, &v));
    CHECK(!Read(engine, FakeDown, &fake, kSize - 3, 4, &v));
    CHECK(Read(engine, FakeDown, &fake, kSize - 4, 4, &v));
    CHECK(Read(engine, FakeDown, &fake, kSize - 1, 1, &v));
    CHECK(!Read(engine, FakeDown, &fake, 0, 3, &v));
    CHECK(!Read(engine, FakeDown, &fake, 0, 8, &v));
    CHECK(!Read(engine, FakeDown, &fake, 0, 0, &v));
    CHECK(!Read(engine, FakeDown, &fake, 0xFFFFFFFFu, 2, &v));
    // no engine copy: the virtual keys alone
    CHECK(Read(NULL, FakeDown, &fake, NamedOffset("kENTER"), 2, &v) && v == 255);
}

void TestWrite()
{
    CASE("a write goes to the engine's fields only, inside the 0x270 bytes", "REG-224");
    int16_t engine[kFields];
    memset(engine, 0, sizeof(engine));
    CHECK(Write(engine, NamedOffset("kENTER"), 2, 255) && engine[NamedOffset("kENTER") / 2] == 255);
    CHECK(Write(engine, NamedOffset("kENTER"), 1, 0) && engine[NamedOffset("kENTER") / 2] == 0);
    CHECK(Write(engine, 1, 1, 0x12) && (uint16_t)engine[0] == 0x1200);
    CHECK(Write(engine, 0, 1, 0x34) && (uint16_t)engine[0] == 0x1234);
    CHECK(Write(engine, 2, 4, 0xAABBCCDDu) && (uint16_t)engine[1] == 0xCCDD && (uint16_t)engine[2] == 0xAABB);
    CHECK(Write(engine, 5, 2, 0x0102) && (uint16_t)engine[2] == 0x02BB && (uint16_t)engine[3] == 0x0001);
    int16_t before[kFields];
    memcpy(before, engine, sizeof(engine));
    CHECK(!Write(engine, kSize, 1, 1));
    CHECK(!Write(engine, kSize - 1, 2, 1));
    CHECK(!Write(engine, kSize - 2, 4, 1));
    CHECK(!Write(engine, 0, 3, 1));
    CHECK(!Write(NULL, 0, 2, 1));
    CHECK(memcmp(before, engine, sizeof(engine)) == 0);
    CHECK(Write(engine, kSize - 2, 2, 7) && engine[kFields - 1] == 7);
    // a write does not let go of a virtual key: the read still merges it
    Fake fake;
    fake.down.insert(0x20);
    CHECK(Write(engine, (kAsciiBase + ' ') * 2, 2, 0));
    uint32_t v = 0;
    CHECK(Read(engine, FakeDown, &fake, (kAsciiBase + ' ') * 2, 2, &v) && v == 255);
}

void TestOldState()
{
    CASE("the old copy is the keys as the last frame's scripts saw them (key_state.h WasDown, JustPressed)",
         "REG-225");
    key_state::Keys keys;
    unsigned long long now = 1000;
    CHECK(!keys.WasDown('Q') && !keys.JustPressed('Q'));
    keys.SetHeld(1, 'Q', true, now);
    CHECK(keys.IsDown('Q') && !keys.WasDown('Q') && keys.JustPressed('Q'));
    keys.Advance(now += 16);
    CHECK(keys.IsDown('Q') && keys.WasDown('Q') && !keys.JustPressed('Q'));
    keys.Advance(now += 16);
    CHECK(keys.WasDown('Q') && !keys.JustPressed('Q'));
    keys.SetHeld(1, 'Q', false, now);
    CHECK(!keys.IsDown('Q') && keys.WasDown('Q') && !keys.JustPressed('Q'));
    keys.Advance(now += 16);
    CHECK(!keys.WasDown('Q'));
    // a tap (key_pulse.h: 5..8 frames) is just pressed in exactly one frame
    keys.Pulse('E', 0, now);
    int just = 0, frames = 0;
    for (int i = 0; i < 20; i++)
    {
        if (keys.JustPressed('E'))
            just++;
        if (keys.IsDown('E'))
            frames++;
        keys.Advance(now += 16);
    }
    CHECK(just == 1);
    CHECK(frames >= 5 && frames <= 8);
    // the side-neutral keys follow their sides
    keys.SetHeld(0, key_state::VK_LSHIFT, true, now);
    CHECK(keys.JustPressed(key_state::VK_SHIFT));
    keys.Advance(now += 16);
    CHECK(keys.WasDown(key_state::VK_SHIFT) && keys.WasDown(key_state::VK_LSHIFT) && !keys.WasDown(key_state::VK_RSHIFT));
    // a release of everything forgets the last frame too (no edge lost after a pause)
    keys.ReleaseAll();
    CHECK(!keys.WasDown(key_state::VK_LSHIFT) && !keys.WasDown(key_state::VK_SHIFT));
    keys.SetHeld(0, key_state::VK_LSHIFT, true, now);
    CHECK(keys.JustPressed(key_state::VK_LSHIFT));
    keys.Reset();
    CHECK(!keys.WasDown(key_state::VK_LSHIFT));
    CHECK(!keys.WasDown(0) && !keys.WasDown(256) && !keys.WasDown(-1) && !keys.JustPressed(0));
    // the physical keyboard too
    keys.SetPhysical('K', true, now);
    CHECK(keys.JustPressed('K'));
    keys.Advance(now += 16);
    CHECK(!keys.JustPressed('K') && keys.WasDown('K'));
}

void TestWiring()
{
    CASE("pc_compat_game.cpp registers the three states (read and write) with the merge; cleo_input.cpp answers",
         "REG-225");
    std::string game = EnvFile("GTAIND_PLATFORM_SRC", "pc_compat_game.cpp");
    std::string input = EnvFile("GTAIND_PLATFORM_SRC", "cleo_input.cpp");
    std::string keyh = EnvFile("GTAIND_PLATFORM_SRC", "key_state.h");
    CHECK(game.find("AddGlobal(pc_keyboard::kTempAddress, pc_keyboard::kSize, \"CPad::TempKeyState\", TempKeysRead, "
                    "TempKeysWrite);") != std::string::npos);
    CHECK(game.find("AddGlobal(pc_keyboard::kOldAddress, pc_keyboard::kSize, \"CPad::OldKeyState\", OldKeysRead, "
                    "OldKeysWrite);") != std::string::npos);
    CHECK(game.find("AddGlobal(pc_keyboard::kNewAddress, pc_keyboard::kSize, \"CPad::NewKeyState\", NewKeysRead, "
                    "NewKeysWrite);") != std::string::npos);
    CHECK(game.find("pc_keyboard::Read(KeyFields(CPad::OldKeyState), VirtualWasDown, NULL") != std::string::npos);
    CHECK(game.find("pc_keyboard::Read(KeyFields(CPad::NewKeyState), VirtualDown, NULL") != std::string::npos);
    CHECK(game.find("pc_keyboard::Read(KeyFields(CPad::TempKeyState), VirtualDown, NULL") != std::string::npos);
    CHECK(game.find("pc_keyboard::Write(KeyFields(CPad::NewKeyState), offset, size, value)") != std::string::npos);
    CHECK(game.find("sizeof(CKeyboardState) == pc_keyboard::kSize ? 1 : -1") != std::string::npos);
    CHECK(game.find("return PortCleoWasVirtualKeyDown(vk) != 0;") != std::string::npos);
    CHECK(input.find("return gKeys.WasDown(vk) ? 1 : 0;") != std::string::npos);
    CHECK(input.find("return gKeys.JustPressed(vk) ? 1 : 0;") != std::string::npos);
    // the snapshot is taken before the frame moves on, from IsDown (the side-neutral keys included)
    size_t advance = keyh.find("void Advance(unsigned long long nowMs)");
    size_t snap = keyh.find("if (IsDown(vk))", advance);
    size_t frame = keyh.find("frame_++;", advance);
    CHECK(advance != std::string::npos && snap != std::string::npos && frame != std::string::npos && snap < frame);
}

}  // namespace

int main()
{
    TestLayout();
    TestKeys();
    TestRead();
    TestWrite();
    TestOldState();
    TestWiring();
    return gtaind_test::Finish("pc_keyboard_mirror");
}
