// P05 (REG-121..123): sha256.h, plugin_policy.h and runtime_status.h: what runs before dlopen / a script start, and
// what the session's runtime_status.json says. The policy cases are tests/fixtures/plugin_policy_cases.txt, which
// the Java side (PluginManagerTest) reads too.
#include "harness.h"
#include "plugin_policy.h"
#include "runtime_status.h"
#include "sha256.h"

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

static std::string Hex(const std::string &bytes)
{
    gtaind_sha256::Hasher h;
    h.Update(bytes.data(), bytes.size());
    char out[65];
    h.FinishHex(out);
    return out;
}

static std::string Fixture()
{
    std::string path = __FILE__;
    size_t slash = path.find_last_of("/\\");
    path = (slash == std::string::npos ? std::string(".") : path.substr(0, slash)) +
           "/../fixtures/plugin_policy_cases.txt";
    FILE *f = fopen(path.c_str(), "rb");
    std::string text;
    if (!f)
        return text;
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        text.append(buf, n);
    fclose(f);
    return text;
}

static std::vector<std::string> Lines(const std::string &text)
{
    std::vector<std::string> out;
    size_t start = 0;
    for (size_t i = 0; i <= text.size(); i++) {
        if (i < text.size() && text[i] != '\n')
            continue;
        std::string line = text.substr(start, i - start);
        if (!line.empty() && line[line.size() - 1] == '\r')
            line.erase(line.size() - 1);
        out.push_back(line);
        start = i + 1;
    }
    return out;
}

int main()
{
    using namespace plugin_policy;
    CASE("SHA-256: FIPS 180-4 vectors, any split, a file", "REG-121");
    {
        CHECK_EQ(Hex(""), std::string("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
        CHECK_EQ(Hex("abc"), std::string("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
        CHECK_EQ(Hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
                 std::string("248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
        std::string million(1000000, 'a');
        CHECK_EQ(Hex(million), std::string("cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"));
        // 55, 56, 63, 64, 65 bytes: the padding edges
        std::string edge[5] = {std::string(55, 'x'), std::string(56, 'x'), std::string(63, 'x'), std::string(64, 'x'),
                               std::string(65, 'x')};
        for (int e = 0; e < 5; e++) {
            gtaind_sha256::Hasher h;
            for (size_t i = 0; i < edge[e].size(); i++)
                h.Update(&edge[e][i], 1);
            char out[65];
            h.FinishHex(out);
            CHECK_EQ(std::string(out), Hex(edge[e]));
        }
        CHECK(Hex(std::string(64, 'x')) != Hex(std::string(65, 'x')));
        const char *tmp = "plugin_policy_sha.bin";
        FILE *f = fopen(tmp, "wb");
        CHECK(f != NULL);
        if (f) {
            fwrite(million.data(), 1, million.size(), f);
            fclose(f);
            char out[65];
            CHECK(gtaind_sha256::FileHex(tmp, out, 2000000ul));
            CHECK_EQ(std::string(out), Hex(million));
            CHECK(!gtaind_sha256::FileHex(tmp, out, 999999ul));  // past the limit: not hashed
            remove(tmp);
        }
        char none[65];
        CHECK(!gtaind_sha256::FileHex("no_such_plugin_file.so", none, 1000ul));
    }

    CASE("shared fixture: every decision (the Java side reads the same file)", "REG-121,REG-122");
    {
        std::string text = Fixture();
        CHECK(!text.empty());
        std::vector<std::string> lines = Lines(text);
        std::string policy;
        size_t i = 0;
        while (i < lines.size() && lines[i] != "@policy")
            i++;
        for (i++; i < lines.size() && lines[i] != "@cases"; i++)
            policy += lines[i] + "\n";
        Policy p = Parse(policy.data(), policy.size(), true);
        CHECK(p.present && p.valid);
        CHECK_EQ(p.approved.size(), (size_t)4);
        CHECK_EQ(p.disabled.size(), (size_t)2);
        CHECK_EQ(p.ignoredLines, 3);
        int cases = 0;
        for (i++; i < lines.size(); i++) {
            if (lines[i].empty())
                continue;
            size_t a = lines[i].find('|'), b = lines[i].rfind('|');
            std::string path = lines[i].substr(0, a), bytes = lines[i].substr(a + 1, b - a - 1),
                        want = lines[i].substr(b + 1);
            std::string sha = Hex(bytes);
            Decision d = Decide(p, path, bytes == "-" ? NULL : sha.c_str());
            if (std::string(DecisionName(d)) != want)
                printf("  case %s: got %s want %s\n", path.c_str(), DecisionName(d), want.c_str());
            CHECK_EQ(std::string(DecisionName(d)), want);
            cases++;
        }
        CHECK_EQ(cases, 13);
    }

    CASE("no file: v1.0.4; no header: fail closed; Safe Mode: nothing external", "REG-122");
    {
        Policy none = Parse(NULL, 0, false);
        CHECK_EQ((int)Decide(none, "CLEO/x.cs", NULL), (int)LOAD);
        CHECK(!NeedsHash(none));
        const char *noHeader = "approve ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad CLEO/x.cs\n";
        Policy bad = Parse(noHeader, strlen(noHeader), true);
        CHECK(bad.present && !bad.valid);
        CHECK_EQ((int)Decide(bad, "CLEO/x.cs", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"),
                 (int)INVALID_POLICY);
        const char *bom = "\xEF\xBB\xBFgtaind-plugins 1\n";
        CHECK(!Parse(bom, strlen(bom), true).valid);
        const char *crlf = "gtaind-plugins 1\r\ndisable CLEO/x.cs\r\n";
        Policy c = Parse(crlf, strlen(crlf), true);
        CHECK(c.valid);
        CHECK_EQ((int)Decide(c, "cleo/X.CS", "00"), (int)DISABLED);
        Policy safe = c;
        safe.safeMode = true;
        CHECK_EQ((int)Decide(safe, "CLEO/other.cs", NULL), (int)SAFE_MODE);
        none.safeMode = true;
        CHECK_EQ((int)Decide(none, "CLEO/x.cs", NULL), (int)SAFE_MODE);
        CHECK(!NeedsHash(safe));
        CHECK(NeedsHash(c));
        std::string many = "gtaind-plugins 1\n";
        for (int k = 0; k < 5000; k++) {
            char line[64];
            sprintf(line, "disable CLEO/s%d.cs\n", k);
            many += line;
        }
        Policy big = Parse(many.data(), many.size(), true);
        CHECK_EQ(big.disabled.size(), kMaxEntries);
        CHECK_EQ(big.ignoredLines, 5000 - (int)kMaxEntries);
    }

    CASE("paths: normalised, relative to the game folder, never outside it", "REG-122");
    {
        CHECK_EQ(NormalizeRel("./CLEO\\\\Sub//X.CS"), std::string("cleo/sub/x.cs"));
        CHECK_EQ(NormalizeRel("CLEO/../x.cs"), std::string(""));
        CHECK_EQ(NormalizeRel(""), std::string(""));
        CHECK_EQ(RelativeTo("/storage/emulated/0/gtaind", "/storage/emulated/0/gtaind/moonloader/a.lua"),
                 std::string("moonloader/a.lua"));
        CHECK_EQ(RelativeTo("/storage/emulated/0/gtaind/", "/storage/emulated/0/GTAIND/CLEO/a.cs"),
                 std::string("cleo/a.cs"));
        CHECK_EQ(RelativeTo("/storage/emulated/0/gtaind", "/storage/emulated/0/gtaind2/a.cs"), std::string(""));
        CHECK_EQ(RelativeTo("/storage/emulated/0/gtaind", "/storage/emulated/0/gtaind"), std::string(""));
        CHECK_EQ(RelativeTo(".", "./scripts/p.so"), std::string("scripts/p.so"));
        CHECK_EQ(RelativeTo(".", "/elsewhere/p.so"), std::string(""));
        CHECK_EQ(RelativeTo("/g", "CLEO/x.cs"), std::string("cleo/x.cs"));
        std::string longPath(2000, 'a');
        CHECK_EQ(NormalizeRel(longPath), std::string(""));
    }

    CASE("runtime_status.json: session, build, bounded entries, escaped text", "REG-123");
    {
        runtime_status::Collector c;
        c.Note("asi", "scripts/p.so", "allowed", "");
        c.Note("asi", "scripts/p.so", "loaded", "");
        c.Note("cleo", "cleo/a\"b.cs", "runtime_error", "opcode 0D52 not implemented\n");
        CHECK_EQ(c.Size(), (size_t)2);
        CHECK_EQ(c.At(0).state, std::string("loaded"));
        std::string json = c.Json("sess-1", "inst-1", 55, "abcdef", true, "cleo-started", 1234);
        CHECK(json.find("\"sessionId\": \"sess-1\"") != std::string::npos);
        CHECK(json.find("\"installationId\": \"inst-1\"") != std::string::npos);
        CHECK(json.find("\"versionCode\": 55") != std::string::npos);
        CHECK(json.find("\"buildId\": \"abcdef\"") != std::string::npos);
        CHECK(json.find("\"safeMode\": true") != std::string::npos);
        CHECK(json.find("\"stage\": \"cleo-started\"") != std::string::npos);
        CHECK(json.find("cleo/a\\\"b.cs") != std::string::npos);
        CHECK(json.find("implemented\\n") != std::string::npos);
        CHECK(json.find("\"state\": \"loaded\"") != std::string::npos);
        std::string control = runtime_status::Quote(std::string("a\x01" "b", 3));
        CHECK_EQ(control, std::string("\"a\\u0001b\""));
        runtime_status::Collector full;
        for (size_t k = 0; k < runtime_status::kMaxEntries + 10; k++) {
            char path[32];
            sprintf(path, "cleo/s%u.cs", (unsigned)k);
            full.Note("cleo", path, "running", "");
        }
        CHECK_EQ(full.Size(), runtime_status::kMaxEntries);
        CHECK_EQ(full.Dropped(), 10u);
        CHECK(full.Json("", "", 0, "", false, "", 0).find("\"dropped\": 10") != std::string::npos);
        runtime_status::Collector empty;
        CHECK(empty.Json("s", "i", 1, "b", false, "x", 0).find("\"entries\": []") != std::string::npos);
        CHECK_EQ(runtime_status::Quote(std::string(600, 'q')).size(), runtime_status::kMaxText + 2);
    }
    return gtaind_test::Finish("plugin_policy");
}
