// P06 (REG-135, REG-142): the mod installer's archive reader (mod_archive.cpp over libarchive 3.8.11 + liblzma
// 5.8.5, built from the same source list as the APK). Committed fixtures (tests/tools/make_archive_fixtures.py),
// libarchive's own RAR / RAR5 test archives (decoded from the fetched sources at run time) and, read only when
// present, the tester's "Lampu sen.rar".
// BUILD-WITH: mod_archive.cpp
// BUILD-WITH-LIBARCHIVE
#include "harness.h"
#include "mod_archive.h"

#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#if defined(_WIN32)
#include <direct.h>
#define GTAIND_MKDIR(p) _mkdir(p)
#define GTAIND_CHDIR(p) _chdir(p)
#define GTAIND_RMDIR(p) _rmdir(p)
#else
#include <unistd.h>
#define GTAIND_MKDIR(p) mkdir(p, 0700)
#define GTAIND_CHDIR(p) chdir(p)
#define GTAIND_RMDIR(p) rmdir(p)
#endif

#include <string>
#include <vector>

using mod_archive::Entry;
using mod_archive::Result;

static std::string Here()
{
    std::string h = __FILE__;
    size_t slash = h.find_last_of("/\\");
    return h.substr(0, slash);
}

static std::string Fixture(const char *name)
{
    return Here() + "/../fixtures/archives/" + name;
}

static bool ReadAll(const std::string &path, std::vector<unsigned char> &out)
{
    out.clear();
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return false;
    unsigned char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        out.insert(out.end(), buf, buf + n);
    fclose(f);
    return true;
}

static bool Exists(const std::string &path)
{
    struct stat st;
    return stat(path.c_str(), &st) == 0;
}

// libarchive's test archives are uuencoded ("begin 644 name" ... "end")
static bool UuDecode(const std::string &from, const std::string &to)
{
    FILE *in = fopen(from.c_str(), "rb");
    if (!in)
        return false;
    std::vector<unsigned char> out;
    char line[512];
    bool body = false;
    while (fgets(line, sizeof(line), in))
    {
        if (!body)
        {
            body = strncmp(line, "begin ", 6) == 0;
            continue;
        }
        if (strncmp(line, "end", 3) == 0)
            break;
        int count = (line[0] - 32) & 63;
        const char *p = line + 1;
        for (int done = 0; done < count; p += 4)
        {
            unsigned v = 0;
            for (int k = 0; k < 4; k++)
                v = (v << 6) | ((unsigned)(p[k] - 32) & 63);
            for (int k = 2; k >= 0 && done < count; k--, done++)
                out.push_back((unsigned char)(v >> (8 * k)));
        }
    }
    fclose(in);
    FILE *o = fopen(to.c_str(), "wb");
    if (!o)
        return false;
    if (!out.empty())
        fwrite(&out[0], 1, out.size(), o);
    fclose(o);
    return body && !out.empty();
}

static const std::string kRarTests = Here() + "/../../port/android/third_party/libarchive/libarchive/test/";

static std::string RarTest(const char *name)
{
    std::string out = std::string("rar_") + name;
    return UuDecode(kRarTests + name + ".uu", out) ? out : std::string();
}

static mod_archive::Control NoControl()
{
    mod_archive::Control c = {NULL, NULL};
    return c;
}

static Result ListOf(const std::string &path, std::vector<Entry> &entries)
{
    return mod_archive::List(path.c_str(), mod_archive::DefaultLimits(), entries, NoControl());
}

static int Find(const std::vector<Entry> &entries, const char *name)
{
    for (size_t i = 0; i < entries.size(); i++)
        if (entries[i].name == name)
            return (int)i;
    return -1;
}

static Result Read(const std::string &path, int index, std::vector<unsigned char> &out)
{
    mod_archive::MemorySink sink(1 << 24);
    Result r = mod_archive::Extract(path.c_str(), std::vector<int>(1, index), sink, mod_archive::DefaultLimits(),
                                    NoControl());
    out = sink.data;
    return r;
}

static const unsigned char kCs[10] = {0x03, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x93, 0x0A};

/** every file the suite writes goes into a folder of its own next to the executable, removed at the end */
static std::string gWork;

static bool EnterWorkDir(const char *argv0)
{
    std::string exe(argv0 ? argv0 : "");
    size_t slash = exe.find_last_of("/\\");
    gWork = (slash == std::string::npos ? std::string(".") : exe.substr(0, slash)) + "/mod_archive_work";
    GTAIND_MKDIR(gWork.c_str());
    return GTAIND_CHDIR(gWork.c_str()) == 0;
}

static void LeaveWorkDir()
{
    static const char *const kLeft[] = {"x_solid_lzma2.7z.dff", "x_solid_lzma2.7z.cs", "x_lzma_bcj.7z.dff",
        "x_lzma_bcj.7z.cs", "x_ppmd.7z.dff", "x_ppmd.7z.cs", "bomb_out.dff", "exists.cs", "link_out.cs",
        "cancelled.dff", "rar_test_read_format_rar.rar", "rar_test_read_format_rar5_stored.rar",
        "rar_test_read_format_rar4_encrypted.rar", "rar_test_read_format_rar5_encrypted_filenames.rar",
        "rar_test_read_format_rar5_multiarchive.part01.rar", "rar_test_rar_multivolume_single_file.part1.rar"};
    for (size_t i = 0; i < sizeof(kLeft) / sizeof(kLeft[0]); i++)
        remove(kLeft[i]);
    if (GTAIND_CHDIR("..") == 0)
        GTAIND_RMDIR("mod_archive_work");
}

int main(int argc, char **argv)
{
    std::vector<Entry> e;
    std::vector<unsigned char> data;

    CASE("the suite writes only into its own work folder", "REG-135");
    CHECK(argc > 0 && EnterWorkDir(argv[0]));

    CASE("ZIP: names, types, declared sizes as stored; deflate and stored data", "REG-135");
    {
        Result r = ListOf(Fixture("cleo_mod.zip"), e);
        CHECK(r.error == mod_archive::OK && r.format == "ZIP 2.0 (deflation)");
        CHECK(e.size() == 5);
        CHECK(Find(e, "Lampu Mod/") == 0 && e[0].type == mod_archive::ENTRY_DIR);
        int cs = Find(e, "Lampu Mod/cleo/sein.cs");
        CHECK(cs == 2 && e[2].type == mod_archive::ENTRY_FILE && e[2].size == 10 && !e[2].encrypted);
        CHECK(Find(e, "Lampu Mod/cleo/cleo_text/sein.txt") == 3 && e[3].size == 14);
        r = Read(Fixture("cleo_mod.zip"), cs, data);
        CHECK(r.error == mod_archive::OK && r.bytes == 10);
        CHECK(data.size() == 10 && memcmp(&data[0], kCs, 10) == 0);
        r = ListOf(Fixture("stored.zip"), e);
        CHECK(r.error == mod_archive::OK && e.size() == 1 && e[0].name == "moonloader/hello.lua");
        r = Read(Fixture("stored.zip"), 0, data);
        CHECK(r.error == mod_archive::OK && std::string(data.begin(), data.end()) == "print('halo')\n");
    }

    CASE("hostile names reach the installer verbatim (it refuses them); links are listed as links, never written",
         "REG-135");
    {
        Result r = ListOf(Fixture("hostile_names.zip"), e);
        CHECK(r.error == mod_archive::OK && e.size() == 5);
        CHECK(Find(e, "../evil.cs") == 0 && Find(e, "/abs.cs") == 1 && Find(e, "C:/drive.cs") == 2);
        CHECK(Find(e, "ok/../../back.cs") == 3);  // libarchive turns the backslashes of a ZIP name into '/'
        r = ListOf(Fixture("symlink.zip"), e);
        CHECK(r.error == mod_archive::OK && e.size() == 2);
        CHECK(e[0].name == "cleo/link.cs" && e[0].type == mod_archive::ENTRY_LINK);
        std::vector<int> one(1, 0);
        std::vector<std::string> to(1, "link_out.cs");
        remove("link_out.cs");
        mod_archive::FileSink sink(one, to);
        r = mod_archive::Extract(Fixture("symlink.zip").c_str(), one, sink, mod_archive::DefaultLimits(), NoControl());
        CHECK(r.error == mod_archive::ERR_BAD_REQUEST && r.index == 0);
        CHECK(!Exists("link_out.cs"));
    }

    CASE("7z: LZMA2 solid, BCJ+LZMA, PPMd; several entries in one pass into new files", "REG-135");
    {
        const char *kinds[3] = {"solid_lzma2.7z", "lzma_bcj.7z", "ppmd.7z"};
        for (int k = 0; k < 3; k++)
        {
            Result r = ListOf(Fixture(kinds[k]), e);
            CHECK(r.error == mod_archive::OK && r.format == "7-Zip" && e.size() == 6);
            int dff = Find(e, "modloader/Mobil Baru/infernus.dff"), cs = Find(e, "cleo/mobil.cs");
            CHECK(dff >= 0 && cs >= 0 && e[dff].size == 16384);
            std::vector<int> idx;
            idx.push_back(dff);
            idx.push_back(cs);
            std::vector<std::string> to;
            to.push_back(std::string("x_") + kinds[k] + ".dff");
            to.push_back(std::string("x_") + kinds[k] + ".cs");
            remove(to[0].c_str());
            remove(to[1].c_str());
            mod_archive::FileSink sink(idx, to);
            volatile long long progress = 0;
            mod_archive::Control c = {NULL, &progress};
            r = mod_archive::Extract(Fixture(kinds[k]).c_str(), idx, sink, mod_archive::DefaultLimits(), c);
            CHECK(r.error == mod_archive::OK && r.bytes == 16384 + 10 && progress == 16384 + 10);
            CHECK(ReadAll(to[0], data) && data.size() == 16384);
            bool pattern = data.size() == 16384;
            for (size_t i = 0; pattern && i < data.size(); i++)
                pattern = data[i] == (unsigned char)(i & 255);
            CHECK(pattern);
            CHECK(ReadAll(to[1], data) && data.size() == 10 && memcmp(&data[0], kCs, 10) == 0);
        }
    }

    CASE("what this build cannot read says why: format, method, password, corrupt", "REG-135");
    {
        CHECK(ListOf(Fixture("not_an_archive.bin"), e).error == mod_archive::ERR_FORMAT);
        CHECK(ListOf(Fixture("no_such_file.zip"), e).error == mod_archive::ERR_OPEN);
        Result r = ListOf(Fixture("bzip2.7z"), e);
        CHECK(r.error == mod_archive::OK);
        CHECK(Read(Fixture("bzip2.7z"), Find(e, "cleo/mobil.cs"), data).error == mod_archive::ERR_METHOD);
        r = ListOf(Fixture("zip_deflate64.zip"), e);
        CHECK(Read(Fixture("zip_deflate64.zip"), Find(e, "modloader/Mobil Baru/infernus.dff"), data).error
              == mod_archive::ERR_METHOD);
        r = ListOf(Fixture("encrypted.7z"), e);
        CHECK(r.error == mod_archive::OK && e[Find(e, "cleo/mobil.cs")].encrypted);
        CHECK(Read(Fixture("encrypted.7z"), Find(e, "cleo/mobil.cs"), data).error == mod_archive::ERR_PASSWORD);
        CHECK(ListOf(Fixture("encrypted_headers.7z"), e).error == mod_archive::ERR_PASSWORD);
        r = ListOf(Fixture("zip_aes.zip"), e);
        CHECK(r.error == mod_archive::OK && e[Find(e, "cleo/mobil.cs")].encrypted);
        CHECK(Read(Fixture("zip_aes.zip"), Find(e, "cleo/mobil.cs"), data).error == mod_archive::ERR_PASSWORD);
        r = ListOf(Fixture("crc_bad.zip"), e);
        CHECK(r.error == mod_archive::OK);
        CHECK(Read(Fixture("crc_bad.zip"), 0, data).error == mod_archive::ERR_CORRUPT);
        r = ListOf(Fixture("truncated.7z"), e);
        CHECK(r.error != mod_archive::OK && r.error != mod_archive::ERR_OPEN);
    }

    CASE("limits hold while decoding: entry size, total, entry count; nothing left behind", "REG-135");
    {
        mod_archive::Limits small = mod_archive::DefaultLimits();
        small.maxEntryBytes = 1024 * 1024;
        std::vector<int> one(1, 0);
        std::vector<std::string> to(1, "bomb_out.dff");
        remove("bomb_out.dff");
        {
            mod_archive::FileSink sink(one, to);
            Result r = mod_archive::Extract(Fixture("bomb.zip").c_str(), one, sink, small, NoControl());
            CHECK(r.error == mod_archive::ERR_TOO_LARGE && r.index == 0);
        }
        CHECK(!Exists("bomb_out.dff"));
        small = mod_archive::DefaultLimits();
        small.maxTotalBytes = 2 * 1024 * 1024;
        {
            mod_archive::FileSink sink(one, to);
            CHECK(mod_archive::Extract(Fixture("bomb.zip").c_str(), one, sink, small, NoControl()).error
                  == mod_archive::ERR_TOO_LARGE);
        }
        CHECK(!Exists("bomb_out.dff"));
        {
            mod_archive::FileSink sink(one, to);
            Result r = mod_archive::Extract(Fixture("bomb.zip").c_str(), one, sink, mod_archive::DefaultLimits(),
                                            NoControl());
            CHECK(r.error == mod_archive::OK && r.bytes == 3 * 1024 * 1024);
        }
        CHECK(ReadAll("bomb_out.dff", data) && data.size() == 3u * 1024 * 1024);
        small = mod_archive::DefaultLimits();
        small.maxEntries = 4;
        CHECK(mod_archive::List(Fixture("cleo_mod.zip").c_str(), small, e, NoControl()).error
              == mod_archive::ERR_TOO_MANY_ENTRIES);
        mod_archive::MemorySink tiny(5);
        CHECK(mod_archive::Extract(Fixture("stored.zip").c_str(), std::vector<int>(1, 0), tiny,
                                   mod_archive::DefaultLimits(), NoControl()).error == mod_archive::ERR_WRITE);
        CHECK(tiny.Overflow());
    }

    CASE("requests: an existing destination is never overwritten; bad indexes; cancel", "REG-135");
    {
        FILE *f = fopen("exists.cs", "wb");
        fputs("milik pengguna", f);
        fclose(f);
        std::vector<int> two(1, 2);
        std::vector<std::string> to(1, "exists.cs");
        {
            mod_archive::FileSink sink(two, to);
            CHECK(mod_archive::Extract(Fixture("cleo_mod.zip").c_str(), two, sink, mod_archive::DefaultLimits(),
                                       NoControl()).error == mod_archive::ERR_WRITE);
        }
        CHECK(ReadAll("exists.cs", data) && std::string(data.begin(), data.end()) == "milik pengguna");
        mod_archive::MemorySink m(1 << 20);
        std::vector<int> dup;
        dup.push_back(2);
        dup.push_back(2);
        CHECK(mod_archive::Extract(Fixture("cleo_mod.zip").c_str(), dup, m, mod_archive::DefaultLimits(),
                                   NoControl()).error == mod_archive::ERR_BAD_REQUEST);
        CHECK(mod_archive::Extract(Fixture("cleo_mod.zip").c_str(), std::vector<int>(1, -1), m,
                                   mod_archive::DefaultLimits(), NoControl()).error == mod_archive::ERR_BAD_REQUEST);
        CHECK(mod_archive::Extract(Fixture("cleo_mod.zip").c_str(), std::vector<int>(1, 9), m,
                                   mod_archive::DefaultLimits(), NoControl()).error == mod_archive::ERR_BAD_REQUEST);
        CHECK(mod_archive::Extract(Fixture("cleo_mod.zip").c_str(), std::vector<int>(1, 0), m,
                                   mod_archive::DefaultLimits(), NoControl()).error == mod_archive::ERR_BAD_REQUEST);
        volatile int cancel = 1;
        mod_archive::Control c = {&cancel, NULL};
        CHECK(mod_archive::List(Fixture("cleo_mod.zip").c_str(), mod_archive::DefaultLimits(), e, c).error
              == mod_archive::ERR_CANCELLED);
        std::vector<std::string> out(1, "cancelled.dff");
        remove("cancelled.dff");
        {
            mod_archive::FileSink sink(std::vector<int>(1, 0), out);
            CHECK(mod_archive::Extract(Fixture("bomb.zip").c_str(), std::vector<int>(1, 0), sink,
                                       mod_archive::DefaultLimits(), c).error == mod_archive::ERR_CANCELLED);
        }
        CHECK(!Exists("cancelled.dff"));
        CHECK(std::string(mod_archive::ErrorName(mod_archive::ERR_PASSWORD)) == "password");
    }

    CASE("RAR and RAR5 (libarchive's own test archives): data, encryption, a split set", "REG-135");
    {
        std::string rar = RarTest("test_read_format_rar.rar");
        if (rar.empty())
            printf("SKIP libarchive RAR test data: sources not fetched\n");
        else
        {
            Result r = ListOf(rar, e);
            CHECK(r.error == mod_archive::OK && r.format == "RAR");
            int t = Find(e, "test.txt");
            CHECK(t >= 0);
            CHECK(Read(rar, t, data).error == mod_archive::OK);
            CHECK(std::string(data.begin(), data.end()) == "test text document\r\n");
            std::string rar5 = RarTest("test_read_format_rar5_stored.rar");
            r = ListOf(rar5, e);
            CHECK(r.error == mod_archive::OK && r.format == "RAR5" && Find(e, "helloworld.txt") == 0);
            CHECK(Read(rar5, 0, data).error == mod_archive::OK && data.size() == (size_t)e[0].size);
            std::string enc = RarTest("test_read_format_rar4_encrypted.rar");
            r = ListOf(enc, e);
            bool any = false;
            int encrypted = -1;
            for (size_t i = 0; i < e.size(); i++)
                if (e[i].type == mod_archive::ENTRY_FILE && e[i].encrypted)
                {
                    any = true;
                    encrypted = (int)i;
                }
            CHECK(r.error == mod_archive::OK && any);
            CHECK(Read(enc, encrypted, data).error == mod_archive::ERR_PASSWORD);
            CHECK(ListOf(RarTest("test_read_format_rar5_encrypted_filenames.rar"), e).error
                  == mod_archive::ERR_PASSWORD);
            std::string part = RarTest("test_read_format_rar5_multiarchive.part01.rar");
            r = ListOf(part, e);
            Result x = r;
            for (size_t i = 0; r.error == mod_archive::OK && i < e.size() && x.error == mod_archive::OK; i++)
                if (e[i].type == mod_archive::ENTRY_FILE)
                    x = Read(part, (int)i, data);
            CHECK(r.error == mod_archive::ERR_MULTIVOLUME && x.error == mod_archive::ERR_MULTIVOLUME);
            std::string rar4part = RarTest("test_rar_multivolume_single_file.part1.rar");
            CHECK(ListOf(rar4part, e).error == mod_archive::ERR_MULTIVOLUME);
            std::vector<unsigned char> head;
            CHECK(ReadAll(rar, head) && !mod_archive::IsRarVolume(&head[0], head.size()));
            CHECK(ReadAll(rar5, head) && !mod_archive::IsRarVolume(&head[0], head.size()));
            CHECK(ReadAll(part, head) && mod_archive::IsRarVolume(&head[0], head.size()));
            CHECK(ReadAll(rar4part, head) && mod_archive::IsRarVolume(&head[0], head.size()));
        }
    }

    CASE("Lampu sen.rar (tester's archive, read only): the .cs is in it, byte for byte the reference", "REG-142");
    {
        std::string path = "C:/Users/Administrator/Downloads/Lampu sen.rar";
        if (!Exists(path))
            printf("SKIP Lampu sen.rar: not on this PC\n");
        else
        {
            Result r = ListOf(path, e);
            CHECK(r.error == mod_archive::OK && (r.format == "RAR" || r.format == "RAR5"));
            CHECK(e.size() == 6);
            int cs = Find(e, "Lampu sen/cleo/turn_indicators2.1.cs");
            int txt = Find(e, "Lampu sen/cleo/cleo_text/turn_indicators2.1.txt");
            CHECK(cs >= 0 && txt >= 0 && e[cs].size == 2998 && e[txt].size == 17557);
            CHECK(Read(path, cs, data).error == mod_archive::OK && data.size() == 2998);
            std::vector<unsigned char> ref;
            if (ReadAll("C:/Program Files (x86)/GTAind Naufal/GTA Extreme Indonesia v7.1/CLEO/turn_indicators2.1.cs",
                        ref))
                CHECK(ref == data);
            else
                printf("SKIP reference turn_indicators2.1.cs: not on this PC\n");
            printf("  Lampu sen.rar: %s, %d entries\n", r.format.c_str(), (int)e.size());
        }
    }

    LeaveWorkDir();
    return gtaind_test::Finish("mod_archive");
}
