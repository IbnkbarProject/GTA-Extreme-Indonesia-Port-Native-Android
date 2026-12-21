// P02 (REG-109): the save scan's and the load's port.log lines (game source, read as text). The slot line comes only
// when a slot's state changes, and no line per loaded block, in the PLATFORM_LINUX branch; the GTA_PORT line stays
// as it was in the #elif (the PC view is unchanged: guard_audit.py).
#include "harness.h"

#include <stdio.h>
#include <stdlib.h>
#include <string>

namespace
{

std::string ReadAll(const std::string &path)
{
    std::string out;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return out;
    char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        out.append(buf, n);
    fclose(f);
    std::string clean;
    for (size_t i = 0; i < out.size(); ++i)
        if (out[i] != '\r')
            clean += out[i];
    return clean;
}

// the text from `from` to the first `to` after it
std::string Between(const std::string &s, const std::string &from, const std::string &to)
{
    size_t a = s.find(from);
    if (a == std::string::npos)
        return std::string();
    size_t b = s.find(to, a + from.size());
    return s.substr(a, b == std::string::npos ? std::string::npos : b - a);
}

}  // namespace

int main()
{
    const char *root = getenv("GTAIND_GAME_SRC");
    std::string base = root ? root : "src";
    std::string pcsave = ReadAll(base + "/Game/SaveLoad/PCSave.cpp");
    std::string storage = ReadAll(base + "/Game/SaveLoad/GenericGameStorage_overlap.cpp");
    CASE("the sources are there", "REG-109");
    CHECK(!pcsave.empty());
    CHECK(!storage.empty());

    CASE("slot lines: once per change in the Linux branch, the original in #elif GTA_PORT", "REG-109");
    {
        std::string linuxPart = Between(pcsave, "#if defined(PLATFORM_LINUX)\n        // v1.1.0 (55) P02", "#elif");
        CHECK(!linuxPart.empty());
        size_t test = linuxPart.find("if (lastSlotState[SlotIndex] != slotState)");
        size_t store = linuxPart.find("lastSlotState[SlotIndex] = slotState;");
        size_t print = linuxPart.find("fprintf(stderr, \"slot %d");
        CHECK(test != std::string::npos && store != std::string::npos && print != std::string::npos);
        CHECK(test < store && store < print);
        CHECK(linuxPart.find("static signed char lastSlotState[NUM_SAVE_SLOTS]") != std::string::npos);
        std::string pcPart = Between(pcsave, "#elif defined(GTA_PORT)\n        fprintf(stderr, \"slot", "#endif");
        CHECK(!pcPart.empty());
    }
    CASE("load: no line per block on Linux, failures still named", "REG-109");
    {
        std::string loop = Between(storage, "for (int32 block = 0; block < BLOCK_NUMBLOCKS; block++)", "ms_bLoading = false;\n\n");
        CHECK(!loop.empty());
        std::string linuxPart = Between(loop, "#if defined(PLATFORM_LINUX)", "#elif defined(GTA_PORT)");
        CHECK(!linuxPart.empty());
        CHECK(linuxPart.find("fprintf") == std::string::npos);
        CHECK(loop.find("\"save: block %d tag read failed\\n\"") != std::string::npos);
        CHECK(loop.find("\"save: block %d failed\\n\"") != std::string::npos);
        CHECK(storage.find("\"save: all %d blocks loaded\\n\"") != std::string::npos);
    }
    return gtaind_test::Finish("save_log_rate");
}
