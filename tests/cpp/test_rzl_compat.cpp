// Build 69 (P02 / P03 / P05 / P07): RZL Trainer compatibility suite against production helpers.
// BUILD-WITH: pc_compat_bridge.cpp
#include "harness.h"

#include "cleo_ini.h"
#include "cleo_long_write.h"
#include "key_state.h"
#include "pc_compat_bridge.h"
#include "pc_compat_weapon_info.h"
#include "win32_virtual.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

#ifdef _WIN32
#include <direct.h>
#include <process.h>
#define getpid _getpid
#define make_dir(p) _mkdir(p)
#define remove_dir(p) _rmdir(p)
#else
#include <sys/stat.h>
#include <unistd.h>
#define make_dir(p) mkdir((p), 0775)
#define remove_dir(p) rmdir(p)
#endif

namespace
{

struct MockVec3
{
    float x, y, z;
};

struct MockWeaponInfo
{
    int32_t m_eFireType;
    float m_fTargetRange;
    float m_fWeaponRange;
    int32_t m_modelId;
    int32_t m_modelId2;
    int32_t m_nWeaponSlot;
    int32_t m_nFlags;
    int32_t m_animGroup;
    int16_t m_nAmmo;
    int16_t m_nDamage;
    MockVec3 m_vecFireOffset;
    int32_t m_SkillLevel;
    int32_t m_nReqStatLevel;
    float m_fAccuracy;
    float m_fMoveSpeed;
    float m_animLoopStart;
    float m_animLoopEnd;
    float m_animFireTime;
    float m_anim2LoopStart;
    float m_anim2LoopEnd;
    float m_anim2FireTime;
    float m_animBreakoutTime;
    float m_fSpeed;
    float m_fRadius;
    float m_fLifeSpan;
    float m_fSpread;
    int16_t m_nAimOffsetIndex;
    int8_t m_defaultCombo;
    int8_t m_nCombosAvailable;
};

const void *BridgeRo(void *, uint32_t addr, uint32_t *len)
{
    return PcBridgeResolve(addr, len, false);
}

std::string ReadFileStr(const std::string &path)
{
    std::string out;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return out;
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        out.append(buf, n);
    fclose(f);
    return out;
}

std::string PlatformText(const char *name)
{
    const char *root = getenv("GTAIND_PLATFORM_SRC");
    return ReadFileStr(std::string(root ? root : ".") + "/" + name);
}

}  // namespace

int main()
{
    CASE("0AD8 long write writes full 11,018-byte RZL-Trainer.ini across 4 KiB chunks", "P02-0AD8");
    {
        PcBridgeResetAll();
        std::string ini;
        ini += "[MainButtonVK]\r\nShowMenu=113\r\n";
        while (ini.size() < 10950)
            ini += "PaddingOption=1\r\n";
        ini += "[Settings]\r\nTrainerFontColorA=255\r\n[Version 5.0.1]\r\nVersion 5.0.1=1\r\n";
        CHECK(ini.size() > 10950u);

        std::vector<uint8_t> raw(ini.begin(), ini.end());
        raw.push_back('\0');
        uint32_t addr = PcBridgeMap(&raw[0], (uint32_t)raw.size(), false, NULL);
        CHECK(addr != 0);

        FILE *f = tmpfile();
        CHECK(f != NULL);
        if (f)
        {
            cleo_long_write::Result res =
                cleo_long_write::WriteNullTerminatedSpan(f, BridgeRo, NULL, addr, 4u * 1024u * 1024u);
            CHECK(res.ok);
            CHECK(!res.unmapped);
            CHECK(!res.hitLimit);
            CHECK_EQ(res.bytesWritten, ini.size());

            fflush(f);
            rewind(f);
            std::vector<char> back(ini.size() + 8, '\0');
            size_t got = fread(&back[0], 1, back.size(), f);
            CHECK_EQ(got, ini.size());
            CHECK_EQ(std::string(&back[0], got), ini);
            fclose(f);
        }

        // Unmapped address fails cleanly without writing anything
        FILE *fBad = tmpfile();
        CHECK(fBad != NULL);
        if (fBad)
        {
            cleo_long_write::Result bad =
                cleo_long_write::WriteNullTerminatedSpan(fBad, BridgeRo, NULL, 0x00DEADBEEFu & 0x00FFFFFFu, 65536u);
            CHECK(!bad.ok);
            CHECK(bad.unmapped);
            fclose(fBad);
        }
        PcBridgeResetAll();
    }

    CASE("0AF0 and 0B02 INI upgrade path converts truncated v68 INI to full v5.0.1 INI", "P02-INI");
    {
        char tmpDir[256];
        snprintf(tmpDir, sizeof(tmpDir), "rzl_test_%d", (int)getpid());
        CHECK_EQ(make_dir(tmpDir), 0);

        std::string curIni = std::string(tmpDir) + "/RZL-Trainer.ini";
        std::string oldIni = std::string(tmpDir) + "/RZL-Trainer ;This Config is Not Compatible for Version 5.0.1.ini";

        // Simulate v68's 511-byte truncated INI (missing [Version 5.0.1] and [Settings])
        FILE *fp = fopen(curIni.c_str(), "wb");
        CHECK(fp != NULL);
        if (fp)
        {
            fputs("[MainButtonVK]\r\nUp=104\r\n", fp);
            fclose(fp);
        }

        std::string ver;
        CHECK(!cleoini::Get(curIni, "Version 5.0.1", "Version 5.0.1", ver));
        std::string alpha;
        CHECK(!cleoini::Get(curIni, "Settings", "TrainerFontColorA", alpha));

        CHECK_EQ(rename(curIni.c_str(), oldIni.c_str()), 0);
        CHECK(cleoini::Set(curIni, "Settings", "TrainerFontColorA", "255"));
        CHECK(cleoini::Set(curIni, "Version 5.0.1", "Version 5.0.1", "1"));
        CHECK(cleoini::Get(curIni, "Version 5.0.1", "Version 5.0.1", ver) && ver == "1");
        CHECK(cleoini::Get(curIni, "Settings", "TrainerFontColorA", alpha) && alpha == "255");
        CHECK(!ReadFileStr(oldIni).empty());

        remove(curIni.c_str());
        remove(oldIni.c_str());
        remove_dir(tmpDir);
    }

    CASE("virtual CLEO.asi, kernel32 TickCount and CWeaponInfo PC field mapping", "P03-BRIDGE");
    {
        using namespace win32_virtual;
        CHECK_EQ(LibraryHandle("CLEO.asi"), kCleo);
        CHECK_EQ(ProcAddress(kCleo, "_CLEO_GetVersion@0"), kCleoVersion);
        CHECK_EQ(ProcAddress(kKernel32, "GetTickCount"), kTickCount);
        CHECK_EQ(kScriptAbi, (uint32_t)0x04040000u);
        CHECK(TickMillis(123456000000ULL) < TickMillis(123999000000ULL));

        MockWeaponInfo table[80];
        memset(table, 0, sizeof(table));
        // Slot 58 -> 0x00C8C418; +0x18 (m_nFlags) is 0x00C8C430, +0x20 (m_nAmmo) is 0x00C8C438
        uint32_t flagsWrite = 0x1234u;
        CHECK(pc_weapon_info::AccessEntry(table[58], 0x18, 2, true, &flagsWrite));
        uint32_t flagsRead = 0;
        CHECK(pc_weapon_info::AccessEntry(table[58], 0x18, 4, false, &flagsRead));
        CHECK_EQ(flagsRead, (uint32_t)0x1234u);
        CHECK_EQ(table[58].m_nFlags, (int32_t)0x1234);

        uint32_t ammoWrite = 999u;
        CHECK(pc_weapon_info::AccessEntry(table[58], 0x20, 2, true, &ammoWrite));
        CHECK_EQ(table[58].m_nAmmo, (int16_t)999);

        float acc = 2.5f;
        uint32_t accBits = 0;
        memcpy(&accBits, &acc, 4);
        CHECK(pc_weapon_info::AccessEntry(table[58], 0x38, 4, true, &accBits));
        CHECK(table[58].m_fAccuracy > 2.49f && table[58].m_fAccuracy < 2.51f);

        // NaN floats must be rejected safely
        uint32_t nanBits = 0x7FC00000u;
        CHECK(!pc_weapon_info::AccessEntry(table[58], 0x38, 4, true, &nanBits));
        // Out of struct range
        uint32_t dummy = 0;
        CHECK(!pc_weapon_info::AccessEntry(table[58], 0x70, 4, false, &dummy));
    }

    CASE("pc_compat_game.cpp registers RZL globals cleanly", "P03-WIRING");
    {
        std::string game = PlatformText("pc_compat_game.cpp");
        CHECK(game.find("AddGlobal(0xB7CEE4, 8,") != std::string::npos);
        CHECK(game.find("AddGlobal(0xB610E0, 4,") != std::string::npos);
        CHECK(game.find("AddGlobal(0xBA6818, 1,") != std::string::npos);
        CHECK(game.find("pc_weapon_info::kPcBase") != std::string::npos);
        CHECK(game.find("AddGlobal(0x400088, 1,") != std::string::npos);

        std::string cleo = PlatformText("cleo.cpp");
        CHECK(cleo.find("WriteNullTerminatedSpan") != std::string::npos);
        CHECK(cleo.find("PortCleoInputRelease();") != std::string::npos);
    }

    CASE("F2 / Ctrl+R toggles release cleanly across relog without touching Ctrl+C", "P05-KEYS");
    {
        key_state::Keys keys;
        const int vkF2 = 0x71;
        const int vkCtrl = 0x11;
        const int vkR = 'R';
        const int vkC = 'C';

        keys.SetPhysical(vkF2, true, 100);
        CHECK(keys.IsDownFor(0, vkF2, 100));
        CHECK(!keys.IsDownFor(0, vkC, 100));

        // Relog / PortCleoInputRelease must clear stuck F2 / Ctrl+R latches
        keys.ReleaseAll();
        keys.Advance(200);
        CHECK(!keys.IsDownFor(0, vkF2, 200));
        CHECK(!keys.IsDown(vkF2));

        keys.SetPhysical(vkCtrl, true, 300);
        keys.SetPhysical(vkR, true, 300);
        CHECK(keys.IsDownFor(0, vkCtrl, 300) && keys.IsDownFor(0, vkR, 300));
        CHECK(!keys.IsDownFor(0, vkC, 300));
        keys.ReleaseAll();
        CHECK(!keys.IsDown(vkCtrl) && !keys.IsDown(vkR));
    }

    return gtaind_test::Finish("rzl_compat");
}
