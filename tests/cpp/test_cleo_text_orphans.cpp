// P01 FIX 2 (REG-105): port/linux/platform/cleo_text_orphans.h: a cleo_text/<x>.txt with no <x> script is reported.
#include "harness.h"
#include "cleo_text_orphans.h"

int main()
{
    using namespace cleo_text;
    CASE("the stem of a cleo_text .txt, any case and slash", "REG-105");
    CHECK(TextStem("/storage/emulated/0/gtaind/CLEO/cleo_text/turn_indicators2.1.txt") == "turn_indicators2.1");
    CHECK(TextStem("C:\\GTA\\cleo\\CLEO_TEXT\\Neon.TXT") == "neon");
    CHECK(TextStem("/g/modloader/sein/cleo/cleo_text/x.txt") == "x");
    CHECK(TextStem("/g/CLEO/turn_indicators2.1.cs").empty());
    CHECK(TextStem("/g/CLEO/readme.txt").empty());  // not in cleo_text
    CHECK(TextStem("/g/CLEO/cleo_text/.txt").empty());
    CHECK(TextStem("x.txt").empty());

    CASE("V2507's install: the text alone is reported", "REG-105,REG-078");
    {
        // what "Lampu sen.rar" extracted to on this PC: cleo/cleo_text/turn_indicators2.1.txt, no .cs
        std::vector<std::string> texts;
        texts.push_back("/storage/emulated/0/gtaind/CLEO/cleo_text/turn_indicators2.1.txt");
        std::set<std::string> scripts;
        scripts.insert("neon_by_dk22");
        std::vector<std::string> o = Orphans(texts, scripts);
        CHECK_EQ(o.size(), (size_t)1);
        scripts.insert("turn_indicators2.1");
        CHECK(Orphans(texts, scripts).empty());
    }
    CASE("other files and complete mods give nothing", "REG-105");
    {
        std::vector<std::string> texts;
        texts.push_back("/g/CLEO/cleo_text/a.txt");
        texts.push_back("/g/CLEO/cleo_text/b.ini");
        texts.push_back("/g/CLEO/notes.txt");
        std::set<std::string> scripts;
        scripts.insert("a");
        CHECK(Orphans(texts, scripts).empty());
    }
    return gtaind_test::Finish("cleo_text_orphans");
}
