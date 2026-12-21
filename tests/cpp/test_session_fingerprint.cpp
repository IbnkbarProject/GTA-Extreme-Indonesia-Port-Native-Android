// P01 (REG-103): port/linux/platform/session_fingerprint.h: port.log's [session] line names the build.
#include "harness.h"
#include "session_fingerprint.h"

#include <string.h>
#include <vector>

namespace
{

void Put32(std::vector<unsigned char> &v, unsigned int x)
{
    v.push_back((unsigned char)x);
    v.push_back((unsigned char)(x >> 8));
    v.push_back((unsigned char)(x >> 16));
    v.push_back((unsigned char)(x >> 24));
}

void Note(std::vector<unsigned char> &v, const char *name, unsigned int nameLength, unsigned int type,
          const unsigned char *desc, unsigned int descLength)
{
    Put32(v, nameLength);
    Put32(v, descLength);
    Put32(v, type);
    for (unsigned int i = 0; i < ((nameLength + 3u) & ~3u); ++i)
        v.push_back(i < nameLength ? (unsigned char)name[i] : 0);
    for (unsigned int i = 0; i < ((descLength + 3u) & ~3u); ++i)
        v.push_back(i < descLength ? desc[i] : 0);
}

}  // namespace

int main()
{
    const unsigned char id[20] = {0xde, 0xad, 0xbe, 0xef, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    CASE("the GNU build-id note is found after another note", "REG-103");
    {
        std::vector<unsigned char> notes;
        const unsigned char android[4] = {1, 0, 0, 0};
        Note(notes, "Android", 8, 1, android, 4);
        Note(notes, "GNU", 4, GTAIND_NT_GNU_BUILD_ID, id, 20);
        const unsigned char *found = 0;
        CHECK_EQ(GtaIndFindBuildId(&notes[0], notes.size(), &found), (size_t)20);
        CHECK(found && memcmp(found, id, 20) == 0);
    }
    CASE("no build-id, a cut note or a wrong owner: 0, never past the end", "REG-103");
    {
        std::vector<unsigned char> notes;
        Note(notes, "GNU", 4, 1, id, 20);  // NT_GNU_ABI_TAG-like: not the id
        const unsigned char *found = 0;
        CHECK_EQ(GtaIndFindBuildId(&notes[0], notes.size(), &found), (size_t)0);
        std::vector<unsigned char> cut;
        Note(cut, "GNU", 4, GTAIND_NT_GNU_BUILD_ID, id, 20);
        CHECK_EQ(GtaIndFindBuildId(&cut[0], cut.size() - 1, &found), (size_t)0);
        std::vector<unsigned char> bogus;
        Put32(bogus, 0xFFFFFFF0u);
        Put32(bogus, 20);
        Put32(bogus, GTAIND_NT_GNU_BUILD_ID);
        CHECK_EQ(GtaIndFindBuildId(&bogus[0], bogus.size(), &found), (size_t)0);
        std::vector<unsigned char> other;
        Note(other, "XYZ", 4, GTAIND_NT_GNU_BUILD_ID, id, 20);
        CHECK_EQ(GtaIndFindBuildId(&other[0], other.size(), &found), (size_t)0);
        CHECK_EQ(GtaIndFindBuildId(&other[0], 0, &found), (size_t)0);
    }
    CASE("the line: version, code, hex id, abi", "REG-103");
    {
        char line[160];
        GtaIndFormatSession(line, sizeof(line), "1.1.0", 55, "arm64-v8a", id, 4);
        CHECK(strcmp(line, "[session] gtaind 1.1.0 (55), build deadbeef, abi arm64-v8a") == 0);
        GtaIndFormatSession(line, sizeof(line), "1.1.0", 55, "armeabi-v7a", 0, 0);
        CHECK(strcmp(line, "[session] gtaind 1.1.0 (55), build unknown, abi armeabi-v7a") == 0);
        char small[16];
        GtaIndFormatSession(small, sizeof(small), "1.1.0", 55, "arm64-v8a", id, 20);
        CHECK_EQ(strlen(small), (size_t)15);
    }
    return gtaind_test::Finish("session_fingerprint");
}
