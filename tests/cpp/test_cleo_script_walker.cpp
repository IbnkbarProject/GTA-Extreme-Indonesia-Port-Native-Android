// P05b (REG-126, REG-127): the CLEO dependency scanner's walker. Shared cases with the launcher's Java copy
// (tests/fixtures/cleo_walker_cases.txt), the 7 READ_FILE (0A9D) sites of MPACK5/MPACK9 and the reference scripts of
// this PC, read only when they are there (never copied).
#include "harness.h"

#include "cleo_script_walker.h"

#include <stdio.h>
#include <stdlib.h>

#include <string>
#include <vector>

namespace
{

std::string FixturePath(const char *name)
{
    std::string here = __FILE__;
    size_t slash = here.find_last_of("/\\");
    return (slash == std::string::npos ? std::string(".") : here.substr(0, slash)) + "/../fixtures/" + name;
}

bool ReadFile(const std::string &path, std::vector<unsigned char> &out)
{
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return false;
    out.clear();
    unsigned char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        out.insert(out.end(), buf, buf + n);
    fclose(f);
    return true;
}

std::vector<unsigned char> Hex(const std::string &text)
{
    std::vector<unsigned char> out;
    for (size_t i = 0; i + 1 < text.size();)
    {
        if (text[i] == ' ')
        {
            i++;
            continue;
        }
        out.push_back((unsigned char)strtol(text.substr(i, 2).c_str(), NULL, 16));
        i += 2;
    }
    return out;
}

// the answer in the fixture's words
std::string Describe(const cleo_walker::Result &r)
{
    char buf[64];
    if (!r.complete)
    {
        snprintf(buf, sizeof(buf), "incomplete %s@%d", r.reason.c_str(), r.offset);
        return buf;
    }
    std::string s = "complete uses=";
    for (size_t i = 0; i < r.uses.size(); i++)
    {
        snprintf(buf, sizeof(buf), "%s%04X:%d", i ? "," : "", r.uses[i].id, r.uses[i].count);
        s += buf;
    }
    if (r.decrypted)
        s += " decrypted";
    return s;
}

const char *kUser = "C:/Users/Administrator/Documents/GTA San Andreas User Files/";
const char *kGame = "C:/Program Files (x86)/GTAind Naufal/GTA Extreme Indonesia v7.1/";

}  // namespace

int main()
{
    CASE("the shared walker cases: every one gives the fixture's answer", "REG-126");
    {
        FILE *f = fopen(FixturePath("cleo_walker_cases.txt").c_str(), "rb");
        CHECK(f != NULL);
        int cases = 0;
        if (f)
        {
            char line[4096];
            std::string name, hex;
            while (fgets(line, sizeof(line), f))
            {
                std::string s(line);
                while (!s.empty() && (s[s.size() - 1] == '\n' || s[s.size() - 1] == '\r'))
                    s.erase(s.size() - 1);
                if (s.compare(0, 5, "case ") == 0)
                    name = s.substr(5);
                else if (s.compare(0, 3, "hex") == 0)
                    hex = s.size() > 4 ? s.substr(4) : "";
                else if (s.compare(0, 7, "expect ") == 0)
                {
                    std::vector<unsigned char> bytes = Hex(hex);
                    cleo_walker::Result r = cleo_walker::Walk(bytes.empty() ? NULL : &bytes[0], bytes.size());
                    std::string got = Describe(r);
                    if (got != s.substr(7))
                        printf("  case %s: got \"%s\", expected \"%s\"\n", name.c_str(), got.c_str(), s.c_str() + 7);
                    CHECK_EQ(got, s.substr(7));
                    cases++;
                }
            }
            fclose(f);
        }
        CHECK(cases >= 21);
    }

    CASE("the table: sorted by ID, every variadic list and label inside the operand count", "REG-126");
    {
        int n = 0;
        const cleo_walker::OpDef *t = cleo_walker::Table(&n);
        CHECK(n == 3738);
        bool sorted = true, inside = true;
        for (int i = 0; i < n; i++)
        {
            if (i && t[i].id < t[i - 1].id)
                sorted = false;
            if (t[i].argsAt >= t[i].operands || (t[i].operands < 32 && (t[i].labels >> t[i].operands) != 0))
                inside = false;
        }
        CHECK(sorted);
        CHECK(inside);
        int k = 0;
        const cleo_walker::OpDef *d = cleo_walker::Defs(0x0AB1, &k);
        CHECK(k == 1 && d && d->operands == 3 && d->argsAt == 2 && d->labels == 1);
        d = cleo_walker::Defs(0x0B21, &k);
        CHECK(k == 3);  // CLEO+, SAMPFUNCS, clipboard: two layouts, so the walker refuses it
        d = cleo_walker::Defs(0x0D52, &k);
        CHECK(k == 1 && d && d->operands == 12 && d->ext == cleo_walker::EXT_NEWOPCODES);
        CHECK(cleo_walker::Defs(0x7FFF, &k) == NULL && k == 0);
        CHECK_EQ(std::string(cleo_walker::ExtName(cleo_walker::EXT_CLEOPLUS)), std::string("CLEO+"));
    }

    CASE("the walker never reads past the end: every prefix of a real command list stops cleanly", "REG-126");
    {
        const unsigned char code[] = {0xB1, 0x0A, 0x01, 0xEF, 0xFF, 0xFF, 0xFF, 0x04, 0x01, 0x04, 0x07, 0x03,
                                      0x00, 0x00, 0x00, 0x93, 0x0A, 0xB2, 0x0A, 0x04, 0x01, 0x04, 0x09, 0x00};
        int incomplete = 0;
        for (size_t len = 1; len < sizeof(code); len++)
        {
            std::vector<unsigned char> part(code, code + len);  // its own allocation: a sanitizer sees an overread
            cleo_walker::Result r = cleo_walker::Walk(&part[0], part.size());
            if (!r.complete)
                incomplete++;
        }
        CHECK(incomplete == (int)sizeof(code) - 1);
        cleo_walker::Result whole = cleo_walker::Walk(code, sizeof(code));
        CHECK(whole.complete);
    }

    CASE("a mission pack's READ_FILE (0A9D): 3 operands, 11 bytes, handle and size from globals, buffer 0xC45C",
         "REG-127");
    {
        const unsigned char kSite[] = {0x9D, 0x0A, 0x02, 0x8C, 0x9A, 0x05, 0x90, 0x01, 0x02, 0x5C, 0xC4};
        cleo_walker::Instruction in;
        const char *why = "";
        CHECK(cleo_walker::DecodeOne(kSite, sizeof(kSite), 0, in, &why));
        CHECK(in.id == 0x0A9D && in.length == 11 && in.targets.empty());
        CHECK(kSite[2] == 0x02 && (kSite[3] | (kSite[4] << 8)) == 0x9A8C);   // handle: global 0x9A8C
        CHECK(kSite[5] == 0x05 && (kSite[6] | (kSite[7] << 8)) == 400);      // size: int16 400
        CHECK(kSite[8] == 0x02 && (kSite[9] | (kSite[10] << 8)) == 0xC45C);  // buffer: global 0xC45C
        int k = 0;
        const cleo_walker::OpDef *d = cleo_walker::Defs(0x0A9D, &k);
        CHECK(k == 1 && d->ext == cleo_walker::EXT_CLEO && d->operands == 3);

        struct Site
        {
            const char *pack;
            unsigned int offset;
        } kSites[] = {{"MPACK/MPACK5/scr.scm", 0x19726}, {"MPACK/MPACK5/scr.scm", 0x19BD4},
                      {"MPACK/MPACK5/scr.scm", 0x1A084}, {"MPACK/MPACK5/scr.scm", 0x1A528},
                      {"MPACK/MPACK5/scr.scm", 0x1AA5A}, {"MPACK/MPACK5/scr.scm", 0x1AFA2},
                      {"MPACK/MPACK9/scr.scm", 0x1A7D8}};
        std::vector<unsigned char> data;
        std::string loaded;
        int seen = 0;
        for (size_t i = 0; i < sizeof(kSites) / sizeof(kSites[0]); i++)
        {
            if (loaded != kSites[i].pack)
            {
                loaded = kSites[i].pack;
                if (!ReadFile(std::string(kUser) + kSites[i].pack, data))
                    data.clear();
            }
            if (data.size() < kSites[i].offset + sizeof(kSite))
            {
                printf("SKIP %s 0x%X: not on this PC\n", kSites[i].pack, kSites[i].offset);
                continue;
            }
            CHECK(memcmp(&data[kSites[i].offset], kSite, sizeof(kSite)) == 0);
            cleo_walker::Instruction real;
            CHECK(cleo_walker::DecodeOne(&data[0], data.size(), kSites[i].offset, real, &why));
            CHECK(real.id == 0x0A9D && real.length == 11);
            seen++;
        }
        printf("  0A9D sites read: %d of 7\n", seen);
    }

    CASE("P01a and P05b together: MPACK5/9's model loop is the game's own (below 0A8C), READ_FILE is cleo.cpp's",
         "REG-127,REG-095");
    {
        struct Loop
        {
            const char *pack;
            unsigned int at, back;
        } kLoops[] = {{"MPACK/MPACK5/scr.scm", 0x13D94, 0x13D9B}, {"MPACK/MPACK9/scr.scm", 0x13FD3, 0x13FDA}};
        const int kIds[5] = {0x0247, 0x038B, 0x0001, 0x0248, 0x004D};
        for (size_t k = 0; k < 2; k++)
        {
            std::vector<unsigned char> data;
            if (!ReadFile(std::string(kUser) + kLoops[k].pack, data) || data.size() < kLoops[k].at + 64)
            {
                printf("SKIP %s loop: not on this PC\n", kLoops[k].pack);
                continue;
            }
            size_t pc = kLoops[k].at;
            const char *why = "";
            for (int i = 0; i < 5; i++)
            {
                cleo_walker::Instruction in;
                CHECK(cleo_walker::DecodeOne(&data[0], data.size(), pc, in, &why));
                CHECK(in.id == kIds[i] && in.id < 0x0A8C);  // never through PortCleoProcessOpcode
                if (i == 4)
                    CHECK(in.targets.size() == 1 && in.targets[0] == (long)kLoops[k].back);
                pc += in.length;
            }
        }
        int k = 0;
        const cleo_walker::OpDef *d = cleo_walker::Defs(0x0A9D, &k);
        CHECK(d && d->id >= 0x0A8C);  // the one that does go to cleo.cpp, where its own case runs it
    }

    CASE("turn_indicators2.1.cs (reference, read only): walked through, no CLEO+ or NewOpcodes command", "REG-127");
    {
        std::vector<unsigned char> data;
        if (!ReadFile(std::string(kGame) + "CLEO/turn_indicators2.1.cs", data))
            printf("SKIP turn_indicators2.1.cs: not on this PC\n");
        else
        {
            CHECK(data.size() == 2998);
            cleo_walker::Result r = cleo_walker::Walk(&data[0], data.size());
            printf("  turn_indicators2.1.cs: %s\n", Describe(r).c_str());
            CHECK(r.complete);
            bool extension = false;
            for (size_t i = 0; i < r.uses.size(); i++)
                if (r.uses[i].id >= 0x0B20 && r.uses[i].id <= 0x0F17)
                    extension = true;
            CHECK(!extension);  // the turn signals are not tied to NewOpcodes: P01's diagnosis stands
        }
    }

    return gtaind_test::Finish("cleo_script_walker");
}
