// v1.1.0 (56) P04 (REG-237..239): port/linux/platform/cleo_discovery.h: what the CLEO scan passed over, and why.
// User correction V56 #5: a script missing from port.log's list was not found or not loaded; it is not proof that the
// file is not installed. The scan now says which: passed over (near_miss / archive / too_deep / disabled_pack /
// game_root), refused by policy (plugin_runtime.cpp's lines), or started and then ended (runtime_status "ended").
#include "harness.h"
#include "cleo_discovery.h"

#include <stdio.h>
#include <stdlib.h>
#include <string>

namespace
{

std::string Source(const char *name)
{
    const char *root = getenv("GTAIND_PLATFORM_SRC");
    std::string path = std::string(root ? root : ".") + "/" + name, text;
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

}  // namespace

int main()
{
    using namespace cleo_discovery;

    CASE("script names: the five extensions in any case; near misses and archives told apart", "REG-237");
    CHECK(IsScriptName("neon_by_DK22.cs"));
    CHECK(IsScriptName("NEON.CS"));
    CHECK(IsScriptName("a.cs3") && IsScriptName("a.CS4") && IsScriptName("a.csa") && IsScriptName("a.csi"));
    CHECK(!IsScriptName("a.cs.txt"));
    CHECK(!IsScriptName("a.csx"));
    CHECK(NearMissReason("neon_by_DK22.cs") == NULL);
    CHECK(NearMissReason("neon_by_DK22.cs.txt") != NULL);
    CHECK(NearMissReason("Neon.CS.bak") != NULL);
    CHECK(NearMissReason("x.cs.disabled") != NULL);
    CHECK(NearMissReason("x.cs_") != NULL);
    CHECK(NearMissReason("x.cs~") != NULL);
    CHECK(NearMissReason("x.cs (1)") != NULL);
    CHECK(NearMissReason("x.cs ") != NULL);
    CHECK(NearMissReason("x.cs.") != NULL);
    CHECK(NearMissReason("x.csa.old") != NULL);
    CHECK(NearMissReason("readme.txt") == NULL);
    CHECK(NearMissReason("turn_indicators2.1.txt") == NULL);  // cleo_text's file, not a near miss
    CHECK(NearMissReason("physics.csv") == NULL);
    CHECK(NearMissReason("cs") == NULL);
    CHECK(NearMissReason(".cs.txt") == NULL);  // nothing before the extension
    CHECK(NearMissReason("a.cs3x") == NULL);
    CHECK(IsArchiveName("Neon.RAR") && IsArchiveName("x.zip") && IsArchiveName("x.7z"));
    CHECK(!IsArchiveName("x.cs"));

    CASE("the report: each kind counted, 16 listed a kind, the summary says what a missing script means",
         "REG-238");
    {
        Report r;
        CHECK(!r.NoteFile("/g/CLEO/readme.txt", "readme.txt"));
        CHECK(r.NoteFile("/g/CLEO/neon.cs.txt", "neon.cs.txt"));
        CHECK(r.NoteFile("/g/CLEO/Neon.rar", "Neon.rar"));
        r.Note(TOO_DEEP, "/g/modloader/a/b/c/d/e/f/g/h/i", "deep");
        r.Note(DISABLED_PACK, "/g/modloader/Neon", "off");
        r.Note(GAME_ROOT, "neon.cs", "root");
        r.Note(DUPLICATE, "/g/CLEO/x/a.cs", "dup");
        CHECK_EQ(r.Count(NEAR_MISS), 1);
        CHECK_EQ(r.Count(ARCHIVE), 1);
        CHECK_EQ(r.Count(TOO_DEEP), 1);
        CHECK_EQ(r.Count(DISABLED_PACK), 1);
        CHECK_EQ(r.Count(GAME_ROOT), 1);
        CHECK_EQ(r.Count(DUPLICATE), 1);
        CHECK_EQ(r.Total(), 5);  // a duplicate is started: not passed over
        CHECK_EQ(r.Count(-1), 0);
        CHECK_EQ(r.Count(KIND_COUNT), 0);
        r.Note(KIND_COUNT, "x", "ignored");
        CHECK_EQ(r.Total(), 5);
        std::vector<std::string> lines = r.Lines(42);
        CHECK_EQ((int)lines.size(), 7);
        CHECK(lines[0] == "not started (near_miss): /g/CLEO/neon.cs.txt - "
                          "another extension after the script's (renamed or switched off)");
        CHECK(Has(lines[1], "not started (archive): /g/CLEO/Neon.rar"));
        CHECK(Has(lines[3], "(disabled_pack): /g/modloader/Neon - off"));
        CHECK(lines[6] == "discovery: 42 scripts found, 5 files passed over; a script in neither list was not found "
                          "in CLEO/, cleo/ or modloader/");
        Report one;
        CHECK(one.Lines(1).back() == "discovery: 1 script found, 0 files passed over; a script in neither list was "
                                     "not found in CLEO/, cleo/ or modloader/");
        // bounded
        Report many;
        for (int i = 0; i < 40; ++i)
            many.Note(NEAR_MISS, "x", "y");
        CHECK_EQ(many.Count(NEAR_MISS), 40);
        CHECK_EQ((int)many.Listed().size(), kMaxListed);
        std::vector<std::string> ml = many.Lines(0);
        CHECK_EQ((int)ml.size(), kMaxListed + 2);
        CHECK(ml[kMaxListed] == "not started (near_miss): 24 more");
        many.Reset();
        CHECK_EQ(many.Total(), 0);
        CHECK(many.Listed().empty());
    }

    CASE("wiring: the scan notes what it passes over and logs the report; ended scripts are noted", "REG-239");
    {
        std::string cleo = Source("cleo.cpp");
        CHECK(!cleo.empty());
        std::string scan = Between(cleo, "void ScanFolder(", "void ScanGameRoot()");
        CHECK(Has(scan, "if (depth > cleo_discovery::kMaxDepth)"));
        CHECK(Has(scan, "gDiscovery.Note(cleo_discovery::TOO_DEEP, folder"));
        CHECK(Has(scan, "gDiscovery.Note(cleo_discovery::DISABLED_PACK, path"));
        CHECK(Has(scan, "if (ScriptExtension(entry->d_name))\n                AddScriptFile(path);\n            else\n"
                        "                gDiscovery.NoteFile(path, entry->d_name);"));
        std::string root = Between(cleo, "void ScanGameRoot()", "void Scan()");
        CHECK(Has(root, "opendir(\".\")"));
        CHECK(Has(root, "gDiscovery.Note(cleo_discovery::GAME_ROOT"));
        std::string body = Between(cleo, "void Scan()", "Thread *ThreadFor(");
        CHECK(Has(body, "ScanGameRoot();"));
        CHECK(Has(body, "gDiscovery.Note(cleo_discovery::DUPLICATE"));
        CHECK(Has(body, "gDiscovery.Lines((int)gScripts.size())"));
        CHECK(Has(cleo, "PortRuntimeNote(\"cleo\", ctx.thread->path, \"ended\", \"0A93\");"));
        CHECK(Has(cleo, "PortRuntimeNote(\"cleo\", thread.path, \"ended\", \"ran past the end of its code\");"));
        // the five extensions here are cleo.cpp's
        std::string ext = Between(cleo, "bool ScriptExtension(", "void AddScriptFile(");
        CHECK(Has(ext, "\".cs\"") && Has(ext, "\".cs3\"") && Has(ext, "\".cs4\"") && Has(ext, "\".csa\"") &&
              Has(ext, "\".csi\""));
        // the policy refusals stay logged by plugin_runtime.cpp
        std::string runtime = Source("plugin_runtime.cpp");
        CHECK(Has(runtime, "fprintf(stderr, \"plugins: %s %s not run: %s\\n\""));
    }
    return gtaind_test::Finish("cleo_discovery");
}
