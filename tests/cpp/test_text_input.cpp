// REG-011 Keyboard typing, REG-020 Input isolation CLEO/Lua, REG-077 Cheat sequence input integrity, REG-058/079 NEONON
// as typed text. Production headers: cheat_char.h, cleo_cheat.h, dyom_typing.h.
#include "harness.h"
#include "cheat_char.h"
#include "cleo_cheat.h"
#include "dyom_typing.h"

namespace {

// the game's cheat string: newest character first (CCheat::m_CheatString)
void Type(char *buffer, int size, const char *text)
{
    for (const char *p = text; *p; p++)
    {
        char c = PortCheatCharFor(*p, 0);
        if (!c)
            continue;
        for (int i = size - 2; i > 0; i--)
            buffer[i] = buffer[i - 1];
        buffer[0] = c;
        buffer[size - 1] = 0;
    }
}

}  // namespace

int main()
{
    CASE("cheat characters: letters upper-cased, digits kept, others dropped", "REG-077");
    {
        CHECK_EQ(PortCheatCharFor('a', 0), 'A');
        CHECK_EQ(PortCheatCharFor('Z', 0), 'Z');
        CHECK_EQ(PortCheatCharFor('7', 0), '7');
        CHECK_EQ(PortCheatCharFor(' ', 0), 0);
        CHECK_EQ(PortCheatCharFor('+', 0), 0);
        CHECK_EQ(PortCheatCharFor('a', 1), 0);  // DYOM typing: never a cheat
    }

    CASE("NEONON with repeated N and O answers exactly once (0ADC)", "REG-077,REG-058,REG-079");
    {
        char typed[32];
        memset(typed, 0, sizeof(typed));
        Type(typed, sizeof(typed), "NEONON");
        CHECK(CleoTestCheat(typed, "NEONON"));
        CHECK(!CleoTestCheat(typed, "NEONON"));  // the string was emptied: one typing, one answer
    }

    CASE("a missing or doubled character does not match", "REG-077");
    {
        char typed[32];
        memset(typed, 0, sizeof(typed));
        Type(typed, sizeof(typed), "NEONNON");
        CHECK(!CleoTestCheat(typed, "NEONON"));
        memset(typed, 0, sizeof(typed));
        Type(typed, sizeof(typed), "NEOON");
        CHECK(!CleoTestCheat(typed, "NEONON"));
    }

    CASE("case-insensitive, word is the newest suffix (DBALL after other keys)", "REG-077");
    {
        char typed[32];
        memset(typed, 0, sizeof(typed));
        Type(typed, sizeof(typed), "xyzdball");
        CHECK(CleoTestCheat(typed, "DBALL"));
        CHECK(!CleoTestCheat(0, "DBALL"));
        char empty[4] = {0, 0, 0, 0};
        CHECK(!CleoTestCheat(empty, ""));
    }

    CASE("DYOM typing detector latches on the text loop's key pattern", "REG-011,REG-020");
    {
        PortDyomTypingDetector d;
        const int keys[6] = {'A', 'B', 'C', 'D', 'E', 'F'};
        for (int i = 0; i < 5; i++)
            d.Poll(100, keys[i], false);
        CHECK(!d.Active(100));
        d.Poll(100, keys[5], false);
        CHECK(d.Active(100));
        CHECK(d.Active(100 + PortDyomTypingDetector::kLatchFrames));
        CHECK(!d.Active(101 + PortDyomTypingDetector::kLatchFrames));
    }

    CASE("Backspace plus a letter in one frame is the typing loop", "REG-011");
    {
        PortDyomTypingDetector d;
        d.Poll(7, 0x08, false);
        CHECK(!d.Active(7));
        d.Poll(7, 'Q', false);
        CHECK(d.Active(7));
    }

    CASE("non-text keys and a new frame do not latch", "REG-011,REG-020");
    {
        PortDyomTypingDetector d;
        for (int i = 0; i < 10; i++)
            d.Poll(1, 0x70 + i, false);  // F1..F10
        CHECK(!d.Active(1));
        d.Poll(2, 'A', false);
        d.Poll(3, 'B', false);
        d.Poll(4, 'C', false);
        CHECK(!d.Active(4));
    }

    CASE("latch survives the frame counter wrap and resets cleanly", "REG-011");
    {
        PortDyomTypingDetector d;
        d.Latch(0xFFFFFFF0u);
        CHECK(d.Active(0xFFFFFFF0u));
        CHECK(d.Active(0x00000002u));
        d.Reset();
        CHECK(!d.Active(0x00000002u));
    }

    CASE(".cs scripts see no key and no cheat while DYOM types; DYOM's own script does", "REG-020");
    {
        CHECK(!PortDyomKeyAnswer(true, true, true));
        CHECK(PortDyomKeyAnswer(false, true, true));
        CHECK(PortDyomKeyAnswer(true, false, true));
        CHECK(PortDyomCheatHeld(true, true));
        CHECK(!PortDyomCheatHeld(false, true));
    }

    return gtaind_test::Finish("text_input");
}
