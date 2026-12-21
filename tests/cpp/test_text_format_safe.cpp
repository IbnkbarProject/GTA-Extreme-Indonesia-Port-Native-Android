// Build 69 (P01 / P07): capacity-bounded GXT integer/string/control-key formatting tests.
#include "harness.h"
#include "text_format_safe.h"

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <string>

namespace
{

struct MockKeys
{
    const char *Name(int action) const
    {
        switch (action)
        {
        case 0: return "PED_SPRINT";
        case 1: return "PED_FIREWEAPON";
        case 2: return "LONG_ACTION_NAME";
        default: return "";
        }
    }
    void Format(int action, char *out, int cap) const
    {
        const char *val = action == 0 ? "Space" : (action == 1 ? "LMB" : "VeryLongControlBindingNameForOverflowCheck");
        snprintf(out, (size_t)cap, "%s", val);
    }
};

void CheckZeroOverrun(const char *buf, size_t cap, size_t total, uint8_t canary)
{
    bool nulPresent = false;
    for (size_t i = 0; i < cap; i++)
    {
        if (buf[i] == '\0')
        {
            nulPresent = true;
            break;
        }
    }
    CHECK(nulPresent);
    bool canaryOk = true;
    for (size_t i = cap; i < total; i++)
    {
        if ((uint8_t)buf[i] != canary)
            canaryOk = false;
    }
    CHECK(canaryOk);
}

}  // namespace

int main()
{
    using namespace text_format_safe;

    CASE("extreme and boundary signed 32-bit integers fit without overflow", "P01-INT");
    {
        const int32_t values[] = {
            (-2147483647 - 1),  // INT_MIN (0x80000000) - crashed CMessages in v68
            2147483647,         // INT_MAX
            -2147483647,
            -1000000000,
            1000000000,
            0,
            -1
        };
        const char *expected[] = {
            "-2147483648",
            "2147483647",
            "-2147483647",
            "-1000000000",
            "1000000000",
            "0",
            "-1"
        };
        for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); i++)
        {
            char buf[64];
            memset(buf, 0xAA, sizeof(buf));
            Outcome out;
            size_t len = InsertNumbers6("Val=~1~!", values[i], 0, 0, 0, 0, 0, buf, 32, NULL, &out);
            std::string want = std::string("Val=") + expected[i] + "!";
            CHECK_EQ(std::string(buf), want);
            CHECK_EQ(len, want.size());
            CHECK(!out.truncated);
            CHECK(out.extremeNumber == (i == 0));
            CheckZeroOverrun(buf, 32, sizeof(buf), 0xAA);
        }
    }

    CASE("six parameters and repeated placeholders match PC semantics safely", "P01-PARAMS");
    {
        char buf[128];
        memset(buf, 0x5A, sizeof(buf));
        Outcome out;
        // 7th and 8th placeholders reuse param 6 safely, matching PC's switch fallback without overrun
        InsertNumbers6("~1~,~1~,~1~,~1~,~1~,~1~,~1~", 10, -20, 300, -4000, 50000, (-2147483647 - 1),
                       buf, 96, NULL, &out);
        CHECK_EQ(std::string(buf), std::string("10,-20,300,-4000,50000,-2147483648,-2147483648"));
        CHECK_EQ(out.placeholdersReplaced, 7);
        CHECK(!out.truncated);
        CHECK(out.extremeNumber);
        CheckZeroOverrun(buf, 96, sizeof(buf), 0x5A);
    }

    CASE("small output buffers and long strings always NUL-terminate without memory corruption", "P01-SMALLBUF");
    {
        const size_t caps[] = {1, 2, 5, 10, 11, 12, 16, 400};
        for (size_t c = 0; c < sizeof(caps) / sizeof(caps[0]); c++)
        {
            char buf[512];
            memset(buf, 0xCC, sizeof(buf));
            Outcome out;
            size_t cap = caps[c];
            size_t n = InsertNumbers6("RGB=~1~,~1~,~1~", (-2147483647 - 1), 255, 0, 0, 0, 0, buf, cap, NULL, &out);
            CHECK(n < cap);
            CHECK_EQ(buf[n], '\0');
            CHECK(out.truncated == (cap <= 22));
            CheckZeroOverrun(buf, cap, sizeof(buf), 0xCC);
        }

        // Long source (> 400 chars) bounded into MAX_MESSAGE_LENGTH (400)
        std::string longSrc(600, 'A');
        longSrc += "~1~";
        char dst[420];
        memset(dst, 0xDD, sizeof(dst));
        Outcome out;
        size_t len = InsertNumbers6(longSrc.c_str(), 123, 0, 0, 0, 0, 0, dst, 400, NULL, &out);
        CHECK_EQ(len, (size_t)399);
        CHECK(out.truncated);
        CHECK_EQ(dst[399], '\0');
        CheckZeroOverrun(dst, 400, sizeof(dst), 0xDD);
    }

    CASE("malformed placeholders and NULL inputs do not crash or read past string end", "P01-MALFORMED");
    {
        char buf[64];
        Outcome out;
        InsertNumbers6(NULL, 1, 2, 3, 4, 5, 6, buf, sizeof(buf), NULL, &out);
        CHECK_EQ(std::string(buf), std::string(""));

        InsertNumbers6("Broken ~1 and trailing ~", 42, 0, 0, 0, 0, 0, buf, sizeof(buf), NULL, &out);
        CHECK_EQ(std::string(buf), std::string("Broken ~1 and trailing ~"));
        CHECK(out.malformedPlaceholder);
        CHECK_EQ(out.placeholdersReplaced, 0);

        InsertNumbers6("~1", (-2147483647 - 1), 0, 0, 0, 0, 0, buf, sizeof(buf), NULL, &out);
        CHECK_EQ(std::string(buf), std::string("~1"));
        CHECK(out.malformedPlaceholder);
    }

    CASE("InsertSubstring, InsertControlKeys and CutStringBounded obey buffer bounds", "P01-KEYS");
    {
        char big[32];
        memset(big, 'X', sizeof(big));
        snprintf(big, sizeof(big), "A ~a~ B ~a~");
        Outcome out;
        InsertSubstring(big, 16, "0123456789", &out);
        CHECK(out.truncated);
        CHECK_EQ(big[15], '\0');
        CHECK_EQ(strlen(big), (size_t)15);
        for (size_t i = 16; i < sizeof(big); i++)
            CHECK_EQ((unsigned char)big[i], (unsigned char)'X');

        MockKeys keys;
        char kbuf[48];
        memset(kbuf, 0x7E, sizeof(kbuf));
        snprintf(kbuf, 32, "Press ~k~~PED_SPRINT~ or ~k~");
        InsertControlKeys(kbuf, 32, 3, keys, &out);
        CHECK(kbuf[31] == '\0');
        CHECK(std::string(kbuf).find("Space") != std::string::npos);
        CHECK(out.malformedPlaceholder);
        CheckZeroOverrun(kbuf, 32, sizeof(kbuf), 0x7E);

        char word[32];
        snprintf(word, sizeof(word), "ABCDEFGHIJKLMNOPQRST");
        char *cuts[8];
        int count = CutStringBounded(5, word, cuts, 8);
        CHECK_EQ(count, 4);
    }

    return gtaind_test::Finish("text_format_safe");
}
