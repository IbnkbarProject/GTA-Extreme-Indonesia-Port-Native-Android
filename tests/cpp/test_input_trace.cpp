// v1.1.0 (56) P04 (REG-243..245): port/linux/platform/input_trace.h, the opt-in input trace (launcher.conf
// input_trace=1): OFF by default, bounded, never typed text; and its wiring from the launcher to port.log.
#include "harness.h"
#include "input_trace.h"

#include <stdlib.h>
#include <string>

namespace
{

std::string Read(const std::string &path)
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
    return Read(std::string(root ? root : ".") + "/" + name);
}

// the repository this test was compiled from (__FILE__): main.c and the Java sources, never a mutation's copy
std::string Port(const char *rel)  // relative to port/
{
    std::string self = __FILE__;
    for (size_t i = 0; i < self.size(); i++)
        if (self[i] == '\\')
            self[i] = '/';
    size_t at = self.rfind("/tests/cpp/");
    if (at == std::string::npos)
        return "";
    return Read(self.substr(0, at) + "/port/" + rel);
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

// key_state::Keys-sized objects stay off the stack
struct Fresh
{
    input_trace::Trace *t;
    Fresh() : t(new input_trace::Trace) {}
    ~Fresh() { delete t; }

private:
    Fresh(const Fresh &);
    Fresh &operator=(const Fresh &);
};

}  // namespace

int main()
{
    using namespace input_trace;

    CASE("off by default; on: bounded a second and a session, the last line says so", "REG-243");
    {
        Fresh f;
        Trace &t = *f.t;
        CHECK(!t.On());
        CHECK_EQ(t.Allow(1000), 0);
        CHECK(!t.AnswerChanged(0, 0x27, true));  // off: nothing tracked
        t.Configure(true);
        CHECK(t.On());
        int ok = 0;
        for (int i = 0; i < 100; i++)
            ok += t.Allow(5000) ? 1 : 0;
        CHECK_EQ(ok, kPerSecond);
        CHECK_EQ(t.Allow(6000), 1);  // the next second
        int lines = kPerSecond + 1, last = 0;
        for (unsigned long long s = 7; s < 1000 && !last; s++)
            for (int i = 0; i < kPerSecond; i++)
            {
                int a = t.Allow(s * 1000);
                if (a)
                    lines++;
                if (a == 2)
                {
                    last = 1;
                    break;
                }
            }
        CHECK_EQ(last, 1);
        CHECK_EQ(lines, kSessionLines);
        CHECK_EQ(t.Allow(999999), 0);
        CHECK_EQ(t.Allow(2000000), 0);  // the session is over
        t.Configure(true);
        CHECK_EQ(t.Allow(1), 1);  // a new session
        t.Configure(false);
        CHECK_EQ(t.Allow(2), 0);
    }

    CASE("never typed text: text keys unnamed; why an answer differs from the key; the clock's own tick is quiet",
         "REG-244");
    {
        char buf[16];
        CHECK(std::string(KeyLabel(0x27, buf, sizeof(buf))) == "VK 0x27");  // Right
        CHECK(std::string(KeyLabel(0x70, buf, sizeof(buf))) == "VK 0x70");  // F1
        CHECK(std::string(KeyLabel(0x10, buf, sizeof(buf))) == "VK 0x10");  // Shift
        CHECK(std::string(KeyLabel(0x0D, buf, sizeof(buf))) == "VK 0x0D");  // Enter
        CHECK(std::string(KeyLabel(0x08, buf, sizeof(buf))) == "VK 0x08");  // Backspace
        const int text[] = {'A', 'N', 'Z', '0', '9', 0x20, 0x60, 0x69, 0x6A, 0x6F, 0xBA, 0xBC, 0xC0, 0xDB, 0xDE, 0xE2};
        for (size_t i = 0; i < sizeof(text) / sizeof(text[0]); i++)
        {
            CHECK(IsTextKey(text[i]));
            CHECK(std::string(KeyLabel(text[i], buf, sizeof(buf))) == "a text key");
        }
        CHECK(!IsTextKey(0x25) && !IsTextKey(0x26) && !IsTextKey(0x28) && !IsTextKey(0x1B) && !IsTextKey(0x09));
        CHECK(!IsTextKey(0x2F) && !IsTextKey(0x3A) && !IsTextKey(0x40) && !IsTextKey(0x5B) && !IsTextKey(0x70));
        CHECK_EQ(WhyOf(true, true, false), (int)WHY_SAME);
        CHECK_EQ(WhyOf(false, false, false), (int)WHY_SAME);
        CHECK_EQ(WhyOf(true, false, false), (int)WHY_TAP_READ);
        CHECK_EQ(WhyOf(false, true, false), (int)WHY_LATCHED);
        CHECK_EQ(WhyOf(true, false, true), (int)WHY_DYOM);
        CHECK(std::string(WhyText(WHY_TAP_READ)) == "tap already read at this 0AB0");
        CHECK(std::string(OwnerName(1)) == "keyboard" && std::string(OwnerName(4)) == "shortcut");
        CHECK(std::string(OwnerName(6)) == "?" && std::string(OwnerName(-1)) == "?");
        CHECK_EQ(ClockJump(12, 30, 12, 31), -1);  // its own minute
        CHECK_EQ(ClockJump(12, 30, 12, 30), -1);
        CHECK_EQ(ClockJump(23, 59, 0, 0), -1);    // midnight is a tick
        CHECK_EQ(ClockJump(12, 30, 13, 30), 60);  // a time step
        CHECK_EQ(ClockJump(12, 30, 11, 30), 1380);
        CHECK_EQ(ClockJump(-1, -1, 5, 0), -1);    // the first frame
        CHECK_EQ(ClockJump(12, 60, 5, 0), -1);
        Fresh f;
        Trace &t = *f.t;
        t.Configure(true);
        CHECK(t.AnswerChanged(3, 0x27, true));   // the first down
        CHECK(!t.AnswerChanged(3, 0x27, true));
        CHECK(t.AnswerChanged(3, 0x27, false));
        CHECK(!t.AnswerChanged(3, 0x27, false));
        CHECK(!t.AnswerChanged(4, 0x27, false)); // a first answer of up is not news
        CHECK(!t.AnswerChanged(-1, 0x27, true));
        CHECK(!t.AnswerChanged(kSlots, 0x27, true));
        CHECK(!t.AnswerChanged(3, 0, true));
        CHECK(!t.AnswerChanged(3, kKeys, true));
        CHECK(t.AnswerChanged(3, 0x27, true));
        t.ForgetSlot(3);
        CHECK(t.AnswerChanged(3, 0x27, true));   // a new script in the slot
        t.KeyDown(0x27, 1000);
        CHECK(t.KeyUp(0x27, 1084) == 84ULL);
        CHECK(t.KeyUp(0x27, 1200) == 0ULL);     // its down was not seen
        t.KeyDown(0x27, 0);
        CHECK(t.KeyUp(0x27, 50) == 49ULL);      // a down at 0 ms still counts
        CHECK(t.KeyUp(300, 50) == 0ULL);
    }

    CASE("wiring: launcher switch -> launcher.conf -> main.c env -> cleo_input.cpp; 0AB0 and the frame report; "
         "physical keys untraced",
         "REG-245");
    {
        std::string input = Platform("cleo_input.cpp");
        CHECK(Has(input, "const char *v = getenv(\"GTASA_PORT_INPUT_TRACE\");"));
        CHECK(Has(input, "int on = v && !strcmp(v, \"1\") ? 1 : 0;"));
        std::string on = Between(input, "extern \"C\" int PortInputTraceOn()", "extern \"C\" void PortInputTraceAnswer");
        CHECK(Has(on, "if (state >= 0)\n        return state;"));  // off: no lock
        std::string held = Between(input, "extern \"C\" void PortCleoSetVirtualKeyOwner(", "extern \"C\" void PortCleoReleaseVirtualKeyOwner");
        CHECK(Has(held, "input_trace::KeyLabel(vk, buf, sizeof(buf))"));
        std::string scan = Between(input, "extern \"C\" void PortCleoKeyboardScancode(", "extern \"C\" void PortCleoSetVirtualKey(");
        CHECK(!scan.empty() && !Has(scan, "Trace"));  // a physical keyboard: never traced
        std::string answer = Between(input, "extern \"C\" void PortInputTraceAnswer(", "extern \"C\" void PortInputTraceNote(");
        CHECK(Has(answer, "gTrace.AnswerChanged(slot, vk, answer != 0)"));
        CHECK(Has(answer, "input_trace::KeyLabel(vk, buf, sizeof(buf))"));
        CHECK(Has(Between(input, "void TraceLine(unsigned long long now, const char *format, ...)  //", "\n}\n"),
                  "gTrace.Allow(now)"));
        CHECK(Has(Between(input, "extern \"C\" void PortCleoForgetScript(int slot)", "}"), "gTrace.ForgetSlot(slot);"));
        std::string cleo = Platform("cleo.cpp");
        std::string ab0 = Between(cleo, "case 0x0AB0:  // key pressed", "case 0x0AB1:");
        CHECK(Has(ab0, "if (ctx.thread && PortInputTraceOn())"));
        CHECK(Has(ab0, "SetCondition(script, answer);"));
        std::string frame = Between(cleo, "static void TraceClockAndWeather()", "extern \"C\" void PortCleoFrame()");
        CHECK(Has(frame, "if (!PortInputTraceOn())\n        return;"));
        CHECK(Has(frame, "input_trace::ClockJump(hours, minutes, h, m)"));
        CHECK(Has(frame, "CWeather::NewWeatherType") && Has(frame, "CWeather::ForcedWeatherType"));
        CHECK(Has(Between(cleo, "extern \"C\" void PortCleoFrame()", "CVector position"), "TraceClockAndWeather();"));
        std::string main = Port("android/app/src/main/cpp/main.c");
        CHECK(!main.empty());
        CHECK(Has(main, "else if (!strcmp(key, \"input_trace\") && *value)"));
        CHECK(Has(main, "setenv(\"GTASA_PORT_INPUT_TRACE\", value, 1);"));
        std::string gate = Port("android/app/src/main/java/mu/alma/gtasa/port/GateActivity.java");
        CHECK(Has(gate, "out.append(\"input_trace=\").append(prefs.getBoolean(LauncherSettings.KEY_INPUT_TRACE, false)"));
        CHECK(Has(gate, "Switch trace = ui.toggle(prefs.getBoolean(LauncherSettings.KEY_INPUT_TRACE, false));"));
        std::string settings = Port("android/app/src/main/java/mu/alma/gtasa/port/LauncherSettings.java");
        CHECK(Has(settings, "static final String KEY_INPUT_TRACE = \"input_trace\";"));
    }
    return gtaind_test::Finish("input_trace");
}
