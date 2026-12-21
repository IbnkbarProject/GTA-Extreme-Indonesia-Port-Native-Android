// v1.1.0 (55) P07: the engine reads the profiles the launcher writes (REG-144), and modloader.img is packed again
// exactly when a profile switch changes what goes into it (REG-149).
// Production headers: mod_formats.h (ParseModloaderIni, the engine's reader), modloader_policy.h (PackSignature).
// The fixtures are tests/fixtures/modloader: ModProfilesTest checks that ModProfiles writes each golden byte for
// byte, and both suites check expect.tsv against it.
#include "harness.h"
#include "mod_formats.h"
#include "modloader_policy.h"

#include <stdio.h>

#include <string>
#include <vector>

using modformats::Settings;
using port_modloader_policy::PackedFile;
using port_modloader_policy::PackSignature;

static std::string Here()
{
    std::string h = __FILE__;
    size_t slash = h.find_last_of("/\\");
    return h.substr(0, slash);
}

static bool ReadText(const std::string &path, std::string &out)
{
    out.clear();
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return false;
    char buffer[4096];
    size_t n;
    while ((n = fread(buffer, 1, sizeof(buffer), f)) > 0)
        out.append(buffer, n);
    fclose(f);
    return true;
}

static std::string Fixture(const std::string &name)
{
    return Here() + "/../fixtures/modloader/" + name;
}

static std::vector<std::string> Split(const std::string &text, char sep)
{
    std::vector<std::string> out;
    std::string cur;
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] == sep) {
            out.push_back(cur);
            cur.clear();
        } else if (text[i] != '\r') {
            cur += text[i];
        }
    }
    if (!cur.empty())
        out.push_back(cur);
    return out;
}

static PackedFile File(const char *name, const char *path, unsigned long long size, unsigned long long mtime)
{
    PackedFile f;
    f.name = name;
    f.path = path;
    f.size = size;
    f.mtime = mtime;
    return f;
}

// v54's signature, as modloader.cpp computed it inline before P07: an image stamped by v54 stays valid
static unsigned long long V54Signature(const char *policy, const std::vector<PackedFile> &files)
{
    unsigned long long h = 1469598103934665603ULL;
    std::vector<std::string> texts;
    texts.push_back("gtasa-port-modloader-2");
    texts.push_back(policy);
    for (size_t t = 0; t < texts.size(); t++) {
        for (size_t i = 0; i < texts[t].size(); i++) {
            h ^= (unsigned char)texts[t][i];
            h *= 1099511628211ULL;
        }
        h ^= (unsigned char)'\n';
        h *= 1099511628211ULL;
    }
    for (size_t f = 0; f < files.size(); f++) {
        const std::string *parts[2] = {&files[f].name, &files[f].path};
        for (int p = 0; p < 2; p++) {
            for (size_t i = 0; i < parts[p]->size(); i++) {
                h ^= (unsigned char)(*parts[p])[i];
                h *= 1099511628211ULL;
            }
            h ^= (unsigned char)'\n';
            h *= 1099511628211ULL;
        }
        unsigned long long values[2] = {files[f].size, files[f].mtime};
        for (int v = 0; v < 2; v++)
            for (int i = 0; i < 8; i++) {
                h ^= (values[v] >> (i * 8)) & 0xff;
                h *= 1099511628211ULL;
            }
    }
    return h;
}

// what a profile packs, as modloader.cpp's scan settles it for this small world: two packs ship infernus.dff, the
// higher priority (the later) wins; a disabled pack ships nothing
static std::vector<PackedFile> Packed(const Settings &s)
{
    std::vector<PackedFile> out;
    bool mobil = s.Enabled("mobil"), mobil2 = s.Enabled("mobil 2"), peta = s.Enabled("peta");
    if (mobil || mobil2) {
        // a tie goes by path: "Mobil 2/" sorts before "Mobil/" (' ' < '/'), so Mobil is the later
        bool second = mobil2 && (!mobil || s.PriorityOf("mobil 2") > s.PriorityOf("mobil"));
        out.push_back(second ? File("infernus.dff", "/g/modloader/Mobil 2/infernus.dff", 2000, 20)
                             : File("infernus.dff", "/g/modloader/Mobil/infernus.dff", 1000, 10));
    }
    if (peta)
        out.push_back(File("lae2_roads.dff", "/g/modloader/Peta/lae2_roads.dff", 3000, 30));
    return out;
}

int main()
{
    CASE("the engine reads every golden the launcher writes as expect.tsv says", "REG-144");
    {
        std::string table;
        CHECK(ReadText(Fixture("expect.tsv"), table));
        std::vector<std::string> rows = Split(table, '\n');
        int checked = 0;
        for (size_t i = 0; i < rows.size(); i++) {
            if (rows[i].empty() || rows[i][0] == '#')
                continue;
            std::vector<std::string> col = Split(rows[i], '\t');
            CHECK(col.size() == 4);
            if (col.size() != 4)
                continue;
            std::string ini;
            CHECK(ReadText(Fixture(col[0]), ini));
            Settings s = modformats::ParseModloaderIni(ini);
            bool enabled = col[2] == "1";
            int priority = atoi(col[3].c_str());
            if (s.Enabled(col[1]) != enabled || s.PriorityOf(col[1]) != priority)
                fprintf(stderr, "  %s %s: enabled %d priority %d\n", col[0].c_str(), col[1].c_str(),
                        (int)s.Enabled(col[1]), s.PriorityOf(col[1]));
            CHECK(s.Enabled(col[1]) == enabled);
            CHECK(s.PriorityOf(col[1]) == priority);
            checked++;
        }
        CHECK(checked >= 30);
    }

    CASE("profile names, switching, IgnoreFiles as the launcher writes them", "REG-144");
    {
        std::string ini;
        CHECK(ReadText(Fixture("base.ini"), ini));
        Settings s = modformats::ParseModloaderIni(ini);
        CHECK(s.profile == "balap");
        CHECK(s.FileIgnored("models/x.col") && !s.FileIgnored("models/x.dff"));
        CHECK(ReadText(Fixture("after_switch.ini"), ini));
        s = modformats::ParseModloaderIni(ini);
        CHECK(s.profile == "default" && !s.FileIgnored("models/x.col"));
        CHECK(ReadText(Fixture("after_rename.ini"), ini));
        s = modformats::ParseModloaderIni(ini);
        CHECK(s.profile == "cepat" && s.FileIgnored("a.col") && !s.Enabled("senjata"));
        std::vector<std::string> lines = modformats::SplitLines(ini);
        CHECK(modformats::ModloaderProfileName(lines) == "Cepat");
    }

    CASE("in-game pack switch writes into the profile the launcher made active", "REG-144");
    {
        std::string ini;
        CHECK(ReadText(Fixture("after_create.ini"), ini));
        std::vector<std::string> packs;
        packs.push_back("Mobil");
        packs.push_back("Peta");
        packs.push_back("Senjata");
        packs.push_back("HUD");
        std::string off = modformats::SetModEnabled(ini, packs, "HUD", false);
        Settings s = modformats::ParseModloaderIni(off);
        CHECK(!s.Enabled("hud") && s.Enabled("mobil") && !s.Enabled("senjata"));
        CHECK(off.find("[Profiles.Balap.IgnoreMods]") != std::string::npos);
        CHECK(off.find("[Profiles.Santai.") != std::string::npos);
        CHECK(off.find("\r\n") != std::string::npos);
    }

    CASE("PackSignature is v54's formula: stamps written before P07 stay valid", "REG-149");
    {
        std::vector<PackedFile> files;
        files.push_back(File("a.dff", "/g/modloader/A/a.dff", 1, 2));
        files.push_back(File("b.txd", "/g/modloader/B/models/b.txd", 300000, 1734567890ULL));
        CHECK(PackSignature(port_modloader_policy::kPackPolicyVersion, files) ==
              V54Signature(port_modloader_policy::kPackPolicyVersion, files));
        std::vector<PackedFile> none;
        CHECK(PackSignature("x", none) == V54Signature("x", none));
    }

    CASE("profile A -> B -> A: B packs again, back to A reuses A's image; the rule version counts", "REG-149");
    {
        const char *a = "[Folder.Config]\r\nProfile = A\r\n[Profiles.A.Priority]\r\nMobil 2 = 10\r\n"
                        "[Profiles.B.Priority]\r\nMobil 2 = 90\r\n[Profiles.B.IgnoreMods]\r\nPeta\r\n";
        std::string textA = a;
        std::string textB = textA;
        textB.replace(textB.find("Profile = A"), 11, "Profile = B");
        const char *v = port_modloader_policy::kPackPolicyVersion;
        unsigned long long sa = PackSignature(v, Packed(modformats::ParseModloaderIni(textA)));
        unsigned long long sb = PackSignature(v, Packed(modformats::ParseModloaderIni(textB)));
        unsigned long long sa2 = PackSignature(v, Packed(modformats::ParseModloaderIni(textA)));
        CHECK(sa != sb);
        CHECK(sa == sa2);
        CHECK(Packed(modformats::ParseModloaderIni(textB)).size() == 1);
        CHECK(Packed(modformats::ParseModloaderIni(textB))[0].path.find("Mobil 2") != std::string::npos);
        CHECK(PackSignature("pack-policy-next", Packed(modformats::ParseModloaderIni(textA))) != sa);

        // a profile packing the same files is the same image: no needless repack
        std::string textC = textA + "[Profiles.C.Priority]\r\nMobil 2 = 10\r\n";
        textC.replace(textC.find("Profile = A"), 11, "Profile = C");
        CHECK(PackSignature(v, Packed(modformats::ParseModloaderIni(textC))) == sa);

        // a file changed on disk (size or time) packs again
        std::vector<PackedFile> files = Packed(modformats::ParseModloaderIni(textA));
        files[0].mtime++;
        CHECK(PackSignature(v, files) != sa);
        files[0].mtime--;
        files[0].size++;
        CHECK(PackSignature(v, files) != sa);
    }

    return gtaind_test::Finish("mod_profiles");
}
