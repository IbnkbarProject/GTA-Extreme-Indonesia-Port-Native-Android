// v1.1.0 (56) P11B: GTA EI graphics parity & brightness (docs/GRAPHICS_PARITY.md, graphics_parity.h).
// REG-282: PC's brightness ramp for all 256 inputs (CGamma::setGamma's formula, golden values from PC's maths), min /
//          default / max, monotone, no clipping, never the identity, the 8-bit rounding the present pass uses.
// REG-283: the gamma ramp is applied exactly once: one present pass (ramp or FXAA+ramp, exclusive), no sRGB, no
//          second reader of the table, the game's own setGamma unchanged from PC's.
// REG-284: the present path and its fallback reason; a failed shader isn't built again each frame; a new GL context
//          invalidates the ramp's objects and table; the [graphics-parity] present line only on a change.
// REG-285: gta_sa.set's brightness (the launcher's KECERAHAN = the menu's Display Setup value): layout checked against
//          PC's own file (read-only), every check the game makes, the launcher's one-time value (brightness=).
// REG-286: timecyc.dat: GTA EI v7.1's file (read-only) has 184 lines of 52 values (no short-line fix-up), its SHA-256
//          is the one the start line compares, TimeCycle.cpp is PC's unchanged, the brightness's ambient scale.
// REG-287: the colour filter without the copy (Post-FX off, SEIMBANG) is PC's (1 + c1a1 + c2a2) exactly; KENTANG draws
//          no grade (logged as such); the [graphics-parity] start line's fields; the cacmods Brightness text is honest.
#include "harness.h"
#include "graphics_parity.h"
#include "gtaind_formats.h"
#include "display_tuning.h"
#include "sha256.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

namespace
{

std::string Text(const std::string &path)
{
    std::string raw, out;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return out;
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        raw.append(buf, n);
    fclose(f);
    for (size_t i = 0; i < raw.size(); i++)
        if (raw[i] != '\r')
            out += raw[i];
    return out;
}

// a binary file as it is (Text drops '\r' bytes)
std::string Bytes(const char *path)
{
    std::string raw;
    FILE *f = fopen(path, "rb");
    if (!f)
        return raw;
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        raw.append(buf, n);
    fclose(f);
    return raw;
}

std::string RepoRoot()
{
    std::string here = __FILE__;
    for (size_t i = 0; i < here.size(); i++)
        if (here[i] == '\\')
            here[i] = '/';
    return here.substr(0, here.find("/tests/cpp/"));
}

std::string Repo(const char *rel) { return Text(RepoRoot() + "/" + rel); }

std::string Platform(const char *name)
{
    const char *root = getenv("GTAIND_PLATFORM_SRC");
    return Text(std::string(root ? root : (RepoRoot() + "/port/linux/platform").c_str()) + "/" + name);
}

// the renderer's glue (mutate.py's "renderer" kind gives a mutated copy of the folder)
std::string Glue(const char *name)
{
    const char *root = getenv("GTAIND_RENDERER_SRC");
    return Text(std::string(root ? root : (RepoRoot() + "/port/linux/renderer").c_str()) + "/glue/" + name);
}

std::string GameSrc(const char *rel)
{
    const char *root = getenv("GTAIND_GAME_SRC");
    return Text(std::string(root ? root : (RepoRoot() + "/src").c_str()) + "/" + rel);
}

std::string Body(const std::string &src, const char *signature)
{
    size_t at = src.find(signature);
    if (at == std::string::npos)
        return "";
    size_t open = src.find('{', at);
    if (open == std::string::npos)
        return "";
    int depth = 0;
    for (size_t i = open; i < src.size(); i++) {
        if (src[i] == '{')
            depth++;
        else if (src[i] == '}' && --depth == 0)
            return src.substr(open, i - open + 1);
    }
    return "";
}

bool Has(const std::string &s, const char *what) { return s.find(what) != std::string::npos; }

int Count(const std::string &s, const char *what)
{
    int n = 0;
    for (size_t at = s.find(what); at != std::string::npos; at = s.find(what, at + 1))
        n++;
    return n;
}

// a synthetic gta_sa.set the game would load: version 6, the 4 x 59 control records, the brightness, the checks
std::string MakeSet(int brightness)
{
    std::string d(graphics_parity::kSetLength, '\0');
    d[0] = 6;
    unsigned at = 4;
    for (unsigned way = 0; way < 4; way++)
        for (unsigned action = 0; action < 59; action++, at += 12)
            d[at] = (char)action;
    unsigned b = (unsigned)brightness;
    d[2848] = (char)(b & 0xff);
    d[2849] = (char)((b >> 8) & 0xff);
    d[2850] = (char)((b >> 16) & 0xff);
    d[2851] = (char)((b >> 24) & 0xff);
    d[2862] = 0x54;
    d[2883] = 0x1d;
    d[2899] = 0x5f;
    return d;
}

int SetValue(const std::string &d)
{
    return graphics_parity::SetFileBrightness((const unsigned char *)d.data(), (unsigned long)d.size());
}

// the reference: PC's float maths written out again (osw.cpp CGamma::setGamma), not graphics_parity's
unsigned short Reference(int i, int brightness)
{
    float fGamma = (float)brightness / 512.0f;
    fGamma *= 0.7f;
    float exponent = 1.0f - fGamma + 0.2f;
    return (unsigned short)(pow((i + 1) * (1.0f / 256.0f), exponent) * 65535.0);
}

}  // namespace

int main()
{
    using namespace graphics_parity;

    CASE("PC's brightness ramp, all 256 inputs", "REG-282");
    {
        // golden 8-bit values (PC's float maths, worked out apart from this code) at min, middle, default and max
        static const int brightness[4] = {0, 128, 256, 384};
        static const int index[7] = {0, 31, 63, 127, 191, 254, 255};
        static const int golden[4][7] = {{0, 21, 48, 111, 181, 254, 255},
                                         {1, 30, 62, 125, 190, 254, 255},
                                         {2, 44, 78, 141, 200, 254, 255},
                                         {6, 63, 100, 160, 210, 254, 255}};
        static const int golden16[4][3] = {{84, 28525, 65535}, {222, 32204, 65535}, {588, 36357, 65535},
                                           {1552, 41046, 65535}};
        for (int b = 0; b < 4; b++) {
            for (int k = 0; k < 7; k++)
                CHECK_EQ((int)To8(RampEntry(index[k], brightness[b])), golden[b][k]);
            CHECK(abs((int)RampEntry(0, brightness[b]) - golden16[b][0]) <= 2);
            CHECK(abs((int)RampEntry(127, brightness[b]) - golden16[b][1]) <= 2);
            CHECK_EQ((int)RampEntry(255, brightness[b]), golden16[b][2]);
        }
        CHECK_NEAR(RampExponent(kBrightnessMin), 1.2, 1e-6);
        CHECK_NEAR(RampExponent(kBrightnessDefault), 0.85, 1e-6);
        CHECK_NEAR(RampExponent(kBrightnessMax), 0.675, 1e-6);
        CHECK_EQ(kBrightnessDefault, 256);
        CHECK_EQ(kBrightnessMax, 384);
        bool same = true, monotone = true, brighter = true, notIdentity = true, ends = true, rounding = true;
        for (int b = kBrightnessMin; b <= kBrightnessMax; b++) {
            unsigned char t[256];
            if (Table8(b, t))
                notIdentity = false;
            for (int i = 0; i < 256; i++) {
                unsigned short v = RampEntry(i, b);
                if (v != Reference(i, b))
                    same = false;
                if (i > 0 && v < RampEntry(i - 1, b))
                    monotone = false;
                if (b > 0 && v < RampEntry(i, b - 1))
                    brighter = false;
                if (t[i] != To8(v))
                    rounding = false;
            }
            if (RampEntry(255, b) != 65535 || RampEntry(0, b) == 0)
                ends = false;
        }
        CHECK(same);         // all 256 entries of every brightness 0..384 are PC's
        CHECK(monotone);     // no inversion along the ramp
        CHECK(brighter);     // a higher brightness never darkens an entry
        CHECK(ends);         // white stays white, black lifts a little ((i + 1) / 256): no clipping either end
        CHECK(notIdentity);  // no brightness gives the identity: PC's ramp always changes the picture
        CHECK(rounding);
        // rwmbr_os.cpp's rounding, the same numbers
        CHECK_EQ((int)To8(0), 0);
        CHECK_EQ((int)To8(65535), 255);
        CHECK_EQ((int)To8(32767), 127);
        CHECK_EQ((int)To8(32768), 128);
        CHECK_EQ(ClampBrightness(-5), 0);
        CHECK_EQ(ClampBrightness(999), 384);
        CHECK_EQ(ClampBrightness(256), 256);
        // the default brightens a mid grey by about a tenth: the picture PC shows (without the ramp, darker)
        CHECK_EQ((int)To8(RampEntry(127, kBrightnessDefault)), 141);
    }

    CASE("the gamma ramp, applied exactly once", "REG-283");
    {
        std::string gl = Glue("rwmbr_gl.cpp"), os = Glue("rwmbr_os.cpp");
        CHECK(!gl.empty() && !os.empty());
        // the table is set in one place (the device's SetGammaRamp) with this rounding, read in one place (the swap)
        CHECK(Has(os, "table[i * 3 + 0] = (unsigned char)((red[i] * 255u + 32767u) / 65535u);"));
        CHECK(Has(os, "if (table[i * 3] != i || table[i * 3 + 1] != i || table[i * 3 + 2] != i)"));
        CHECK_EQ(Count(gl, "PortRendererGetGammaRamp("), 2);  // UpdateRampTable, and the no-back-buffer note
        CHECK_EQ(Count(gl, "texture2D(u_table"), 6);          // 3 channels in each of the two programs
        std::string blit = Body(gl, "bool BlitThroughRamp(");
        CHECK(Has(blit, "glUseProgram(fxaaOn ? fxaaProgram : rampProgram);"));  // one program a frame
        CHECK_EQ(Count(blit, "glDrawArrays"), 1);                              // one draw: no second pass
        // the table's lookup at each texel's centre
        CHECK(Has(gl, "texture2D(u_scene, v_uv).rgb * (255.0 / 256.0) + 0.5 / 256.0"));
        // the swap: the ramp's pass in place of the plain blit, never both
        std::string swap = Body(gl, "void OS_ScreenSwapBuffers()");
        CHECK(Has(swap, "if (!BlitThroughRamp(source, x, y, width, height, filter)) {"));
        // no sRGB framebuffer or decode on the GL ES path: no second transfer curve
        CHECK(!Has(gl, "SRGB") && !Has(os, "SRGB") && !Has(gl, "srgb"));
        CHECK(!Has(Platform("window_sdl2.cpp"), "FRAMEBUFFER_SRGB"));
        // the game's setGamma is PC's (osw.cpp): the formula, the same for the three channels, the skip on no change
        std::string pc = Body(GameSrc("Game/win/osw.cpp"), "void CGamma::setGamma(float fGamma, bool bApply)");
        std::string port = Body(Platform("osw_linux.cpp"), "void CGamma::setGamma(float fGamma, bool bApply)");
        const char *const lines[] = {"fGamma *= 0.7f;", "float exponent = 1.0f - fGamma + 0.2f;",
                                     "WORD value = (WORD)(pow((i + 1) * (1.0f / 256.0f), exponent) * 65535.0);",
                                     "gammaTable.blue[i] = value;", "gammaTable.green[i] = value;",
                                     "gammaTable.red[i] = value;", "else if (!bApply)",
                                     "device->SetGammaRamp(0, D3DSGR_CALIBRATE, &gammaTable);"};
        for (unsigned k = 0; k < sizeof(lines) / sizeof(lines[0]); k++) {
            CHECK(Has(pc, lines[k]));
            CHECK(Has(port, lines[k]));
        }
        // and the menu hands it the brightness / 512 (Frontend.cpp, unchanged)
        CHECK(Has(GameSrc("Game/FrontEnd/Frontend.cpp"), "gamma.setGamma(m_field3c / BRIGHTNESS_GAMMA_SCALE, true);"));
        // osw_linux.cpp's CGamma::init enables it on the GL ES device (render_null.cpp's)
        CHECK(Has(Platform("osw_linux.cpp"), "int count = RwD3D9GetCurrentD3DDevice() != NULL ? 1 : 0;"));
    }

    CASE("present path, fallback, shader latch, context generation", "REG-284");
    {
        CHECK_EQ((int)Decide(false, false, false, true), (int)PRESENT_NO_BACK_BUFFER);
        CHECK_EQ((int)Decide(false, true, true, true), (int)PRESENT_NO_BACK_BUFFER);
        CHECK_EQ((int)Decide(true, true, false, true), (int)PRESENT_DIRECT);
        CHECK_EQ((int)Decide(true, true, false, false), (int)PRESENT_DIRECT);
        CHECK_EQ((int)Decide(true, false, false, true), (int)PRESENT_RAMP);
        CHECK_EQ((int)Decide(true, false, true, true), (int)PRESENT_FXAA_RAMP);
        CHECK_EQ((int)Decide(true, true, true, true), (int)PRESENT_FXAA_RAMP);
        CHECK_EQ((int)Decide(true, false, false, false), (int)PRESENT_FALLBACK);
        CHECK_EQ((int)Decide(true, false, true, false), (int)PRESENT_FALLBACK);
        CHECK(RampApplied(PRESENT_RAMP, false) && RampApplied(PRESENT_FXAA_RAMP, false));
        CHECK(!RampApplied(PRESENT_FALLBACK, false) && !RampApplied(PRESENT_NO_BACK_BUFFER, false));
        CHECK(!RampApplied(PRESENT_DIRECT, false));
        CHECK(strlen(FallbackReason(PRESENT_RAMP, false)) == 0);
        CHECK(Has(FallbackReason(PRESENT_FALLBACK, false), "shader"));
        CHECK(Has(FallbackReason(PRESENT_NO_BACK_BUFFER, false), "GL ES 2.0"));
        CHECK(strlen(FallbackReason(PRESENT_DIRECT, true)) == 0);
        // the ramp's cache across contexts
        RampCache cache;
        CHECK(Invalidate(cache, 1));  // the first context
        CHECK(NeedsUpload(cache, 0));
        cache.tableVersion = 5;
        CHECK(!NeedsUpload(cache, 5));
        CHECK(NeedsUpload(cache, 6));  // a slider step: uploaded again, once
        cache.failed = true;
        CHECK(!NeedsUpload(cache, 7));   // a failed program: nothing more this context
        CHECK(!Invalidate(cache, 1));    // the same context: kept
        CHECK(cache.failed && cache.tableVersion == 5);
        CHECK(Invalidate(cache, 2));     // a new context: the old objects are gone
        CHECK(!cache.failed && cache.tableVersion == ~0u && cache.generation == 2);
        CHECK(NeedsUpload(cache, 5));    // the same version uploaded again into the new context's texture
        // the present line only on a change
        PresentNote note;
        CHECK(Changed(note, PRESENT_RAMP, false, false, 1));
        CHECK(!Changed(note, PRESENT_RAMP, false, false, 1));
        CHECK(Changed(note, PRESENT_FXAA_RAMP, false, true, 1));
        CHECK(Changed(note, PRESENT_FXAA_RAMP, false, true, 2));
        CHECK(Changed(note, PRESENT_FALLBACK, false, true, 2));
        CHECK(!Changed(note, PRESENT_FALLBACK, false, true, 2));
        // the renderer's wiring
        std::string gl = Glue("rwmbr_gl.cpp");
        std::string make = Body(gl, "bool MakeRampResources()");
        CHECK(Has(make, "if (rampCache.failed)\n        return false;"));
        CHECK(Has(make, "rampCache.failed = true;"));
        CHECK(Has(make, "[graphics-parity] error"));
        std::string update = Body(gl, "void UpdateRampTable()");
        CHECK(Has(update, "graphics_parity::Invalidate(rampCache, PortWindowGLContextGeneration())"));
        CHECK(Has(update, "rampProgram = rampBuffer = rampTable = rampScene = rampFramebuffer = 0;"));
        CHECK(Has(update, "rampSceneWidth = rampSceneHeight = 0;"));
        CHECK(Has(update, "if (!graphics_parity::NeedsUpload(rampCache, version))\n        return;"));
        CHECK(Has(update, "rampCache.tableVersion = version;"));
        // the upload comes after the version check: a texture upload only when the ramp changed
        CHECK(update.find("NeedsUpload") < update.find("glTexImage2D"));
        std::string note2 = Body(gl, "void NotePresent(bool backBuffer, bool fxaa)");
        CHECK(Has(note2, "if (!graphics_parity::Changed(presentNote, path, rampIdentity, fxaa, generation))\n"
                         "        return;"));
        CHECK(note2.find("Changed(") < note2.find("fprintf"));
        CHECK(!Has(note2, "malloc") && !Has(note2, "new ") && !Has(note2, "std::string") && !Has(note2, "getenv"));
        std::string swap = Body(gl, "void OS_ScreenSwapBuffers()");
        CHECK(Has(swap, "NotePresent(true, PortRendererFxaa() && !fxaaFailed);"));
        CHECK(Has(swap, "NotePresent(false, false);"));
        CHECK(!Has(swap, "glReadPixels"));
        // each window backend says which context it has
        CHECK(Has(Platform("window_sdl2.cpp"), "unsigned PortWindowGLContextGeneration(void)"));
        CHECK_EQ(Count(Platform("window_sdl2.cpp"), "contextGeneration++;"), 2);  // both places a context is made
        CHECK(Has(Platform("window_null.cpp"), "unsigned PortWindowGLContextGeneration(void) { return 0; }"));
        CHECK(Has(Repo("port/windows/renderer/window_win32.cpp"), "unsigned PortWindowGLContextGeneration(void)"));
    }

    CASE("gta_sa.set's brightness (KECERAHAN)", "REG-285");
    {
        CHECK_EQ(SetValue(MakeSet(256)), 256);
        CHECK_EQ(SetValue(MakeSet(0)), 0);
        CHECK_EQ(SetValue(MakeSet(384)), 384);
        CHECK_EQ(SetValue(MakeSet(385)), -1);
        CHECK_EQ(SetValue(MakeSet(-1)), -1);
        std::string d = MakeSet(200);
        CHECK_EQ(SetValue(d.substr(0, 2899)), -1);
        CHECK_EQ(SetValue(d + '\0'), -1);
        const unsigned checks[3] = {2862, 2883, 2899};
        for (int k = 0; k < 3; k++) {
            std::string bad = d;
            bad[checks[k]] ^= 1;
            CHECK_EQ(SetValue(bad), -1);
        }
        std::string old = d;
        old[0] = 5;
        CHECK_EQ(SetValue(old), -1);  // LoadSettings' version check
        std::string controls = d;
        controls[4 + 12 * 100] = 7;  // a control record out of order: LoadSettings drops the file
        CHECK_EQ(SetValue(controls), -1);
        CHECK_EQ(SetFileBrightness(NULL, 0), -1);
        // PC's own file (read-only): the numbers above are its layout
        std::string user = Bytes("C:/Users/Administrator/Documents/GTA San Andreas User Files/gta_sa.set");
        if (user.size() == kSetLength) {
            int v = SetValue(user);
            printf("  PC gta_sa.set (read-only): brightness %d\n", v);
            CHECK(v >= 0 && v <= kBrightnessMax);
        } else {
            printf("  PC gta_sa.set not here: the synthetic file only\n");
        }
        // the layout from Frontend_PC.cpp's writes: the brightness after the controls, the mouse and the sounds
        std::string save = Body(GameSrc("Game/FrontEnd/Frontend_PC.cpp"), "void CMenuManager::SaveSettings()");
        CHECK(save.find("ControlsManager.SaveSettings(fid);") < save.find("(char *)&m_field3c"));
        CHECK(save.find("(char *)&m_PrefsUseBass") < save.find("(char *)&m_field3c"));
        CHECK(save.find("(char *)&m_field3c") < save.find("(char *)&Check1"));
        CHECK_EQ(kSetBrightness, 4u + 4u * 59u * 12u + 4u + 3u + 5u);
        // the launcher's one-time value
        int v = -1;
        CHECK(ParseBrightness("256", &v) && v == 256);
        CHECK(ParseBrightness("0", &v) && v == 0);
        CHECK(ParseBrightness("384", &v) && v == 384);
        CHECK(!ParseBrightness("385", &v) && !ParseBrightness("-1", &v) && !ParseBrightness("", &v));
        CHECK(!ParseBrightness("12x", &v) && !ParseBrightness(NULL, &v));
        std::string osw = Platform("osw_linux.cpp");
        CHECK(Has(osw, "graphics_parity::ParseBrightness(getenv(\"GTASA_PORT_BRIGHTNESS\"), &launcherBrightness)"));
        // it replaces the menu's value (no multiplier) and the game saves it into its own file
        CHECK(Has(osw, "FrontEndMenuManager.m_field3c = launcherBrightness;"));
        CHECK(Has(osw, "FrontEndMenuManager.m_field3c = launcherBrightness;\n        dialogModeToSave = true;"));
        std::string mainc = Repo("port/android/app/src/main/cpp/main.c");
        CHECK(Has(mainc, "unsetenv(\"GTASA_PORT_BRIGHTNESS\");"));
        CHECK(Has(mainc, "else if (!strcmp(key, \"brightness\") && *value)"));
        // the brightness change line: on a change, capped
        std::string port = Body(osw, "void CGamma::setGamma(float fGamma, bool bApply)");
        CHECK(Has(port, "if (brightness != lastNoted && notes < 64) {"));
    }

    CASE("timecyc.dat: GTA EI's file, PC's parser and interpolation", "REG-286");
    {
        const char *eiPath = "C:/Program Files (x86)/GTAind Naufal/GTA Extreme Indonesia v7.1/data/timecyc.dat";
        std::string ei = Bytes(eiPath);
        if (!ei.empty()) {
            int fewest = 0, most = 0;
            CHECK_EQ(TimecycLines(ei.c_str(), &fewest, &most), 184);
            CHECK_EQ(fewest, 52);  // every line has the directional multiplier: GTA_FIXES' short-line path unused
            CHECK_EQ(most, 52);
            char sha[65] = "";
            CHECK(gtaind_sha256::FileHex(eiPath, sha, 1ul << 20));
            CHECK(strcmp(sha, kEiTimecycSha256) == 0);
            printf("  GTA EI timecyc.dat (read-only): 184 x 52, %.12s\n", sha);
        } else {
            printf("  GTA EI timecyc.dat not here: the synthetic lines only\n");
        }
        int fewest = 0, most = 0;
        CHECK_EQ(TimecycLines("// header\n\n1 2 3\n  4 5\n/ x\n6\t7 8 9\r\n", &fewest, &most), 3);
        CHECK_EQ(fewest, 2);
        CHECK_EQ(most, 4);
        // the parser reads 52 values a line (Init_overlay.cpp CTimeCycle::Initialise) from DATA\TIMECYC.DAT
        std::string init = GameSrc("Game/Core/Init_overlay.cpp");
        std::string ini = Body(init, "void CTimeCycle::Initialise(bool bPalFile)");
        CHECK(Has(ini, "fid = CFileMgr::OpenFile(\"TIMECYC.DAT\", \"rb\");"));
        size_t fmt = ini.find("sscanf(pLine,");
        size_t end = ini.find("&nAmbR", fmt);
        std::string format = ini.substr(fmt, end - fmt);
        CHECK_EQ(Count(format, "%d") + Count(format, "%f"), 52);
        CHECK(Has(ini, "if (nValuesRead <= 52 - 3)"));  // the fix-up only for a broken line (vanilla's 8PM)
        // TimeCycle.cpp's interpolation and lighting are PC's: no port change in the file
        std::string tc = GameSrc("Game/Core/TimeCycle.cpp");
        CHECK(!tc.empty());
        CHECK(!Has(tc, "PLATFORM_LINUX") && !Has(tc, "GTA_PORT") && !Has(tc, "GTA_FIXES"));
        CHECK(Has(tc, "float brightnessSetting = FrontEndMenuManager.m_field3c;"));
        // the brightness's ambient scale (PC's): 1 at the default, so 256 adds nothing beyond the gamma ramp
        CHECK_NEAR(AmbientMult(256), 1.0, 1e-6);
        CHECK_NEAR(AmbientMult(0), 0.2, 1e-6);
        CHECK_NEAR(AmbientMult(128), 0.6, 1e-6);
        CHECK_NEAR(AmbientMult(384), 2.0, 1e-6);
        CHECK(Has(tc, "AmbientMult = Fraction * 0.8f + 0.2f;"));
        CHECK(Has(tc, "AmbientMult = (brightnessSetting - 256.0f) / 128.0f + 1.0f;"));
        // a modloader timecyc.dat wins, as the game's open does (win32.cpp's fopen through PortModLoaderFile)
        std::string osw = Platform("osw_linux.cpp");
        std::string start = Body(osw, "static void GraphicsParityStartLine()");
        CHECK(Has(start, "PortModLoaderFile(\"data\\\\timecyc.dat\")"));
        CHECK(start.find("PortModLoaderFile") < start.find("ResolvePath"));
        CHECK(Has(start, "graphics_parity::kEiTimecycSha256"));
        // read, never written: no fopen for writing, nothing copied into another installation
        CHECK(!Has(start, "\"w") && !Has(start, "rename") && !Has(start, "remove("));
    }

    CASE("colour filter, presets, start line, cacmods text", "REG-287");
    {
        // perf_tuning.cpp's copy-free colour filter: (1 + q1)(1 + q2) = 1 + s exactly (s = c1a1 + c2a2), PC's two
        // additive passes of the frame's copy; checked over the whole range of a timecycle's colours
        double worst = 0.0;
        for (int c1 = 0; c1 <= 255; c1 += 15)
            for (int a1 = 0; a1 <= 255; a1 += 15)
                for (int c2 = 0; c2 <= 255; c2 += 51)
                    for (int a2 = 0; a2 <= 255; a2 += 51) {
                        double s = (c1 * (double)a1 + c2 * (double)a2) / (255.0 * 255.0);
                        double q1 = s > 1.0 ? 1.0 : s;
                        double q2 = (s - q1) / (1.0 + q1);
                        double err = fabs((1.0 + q1) * (1.0 + q2) - (1.0 + s));
                        if (err > worst)
                            worst = err;
                        if (q1 > 1.0 || q2 > 1.0 || q1 < 0.0 || q2 < 0.0)
                            worst = 1.0;  // a vertex colour can't carry it
                    }
        CHECK(worst < 1e-12);
        std::string perf = Platform("perf_tuning.cpp");
        std::string nocopy = Body(perf, "int PortColourFilterNoCopy(");
        CHECK(Has(nocopy, "double s = (c1[i] * (double)c1[3] + c2[i] * (double)c2[3]) / (255.0 * 255.0);"));
        CHECK(Has(nocopy, "double q1 = s > 1.0 ? 1.0 : s;"));
        CHECK(Has(nocopy, "double q2 = (s - q1) / (1.0 + q1);"));
        // the presets: KENTANG no grade, SEIMBANG the copy-free grade, TINGGI PC's own path
        std::string presets = Body(perf, "Settings PresetSettings(int preset)");
        size_t potato = presets.find("case PRESET_POTATO:"), balanced = presets.find("case PRESET_BALANCED:"),
               high = presets.find("default:");
        CHECK(potato < balanced && balanced < high);
        CHECK(Has(presets.substr(potato, balanced - potato), "s.colorFilter = false;"));
        CHECK(Has(presets.substr(balanced, high - balanced), "s.colorFilter = true;"));
        CHECK(Has(presets.substr(high), "s.postFx = true;"));
        // the start line names each of them, the brightness, the renderer, the timecycle and the context, once
        std::string start = Body(Platform("osw_linux.cpp"), "static void GraphicsParityStartLine()");
        const char *const fields[] = {"[graphics-parity] start: preset", "post-fx", "colour filter", "FXAA",
                                      "renderer", "video mode", "gamma ramp", "brightness", "timecycle",
                                      "car specular", "context", "off (KENTANG: no timecycle grade)"};
        for (unsigned k = 0; k < sizeof(fields) / sizeof(fields[0]); k++)
            CHECK(Has(start, fields[k]));
        CHECK(Has(start, "static bool done;\n    if (done)\n        return;"));
        std::string osw = Platform("osw_linux.cpp");
        CHECK(osw.find("gamma.init();\n        GraphicsParityStartLine();") != std::string::npos);
        // cacmods' Brightness Fix: mapped to the game's own brightness, no "fixed because GLES" claim
        std::string reg = Platform("asi_adapters.h");
        size_t at = reg.find("{\"brightness\", \"Brightness Fix\"");
        CHECK(at != std::string::npos);
        std::string row = reg.substr(at, reg.find("},", at) - at);
        CHECK(Has(row, "KECERAHAN"));
        CHECK(Has(row, "tidak terdokumentasi"));
        CHECK(Has(row, "belum diuji"));
        CHECK(!Has(row, "tidak ada di GLES"));
    }

    CASE("v57: world stretch and vehicle light", "REG-287");
    {
        using namespace display_tuning;
        CHECK(Percent(NULL, 80, 135) == 100 && Percent("", 0, 100) == 100);
        CHECK(Percent("-4", 0, 100) == 100 && Percent("90%", 80, 135) == 100);
        CHECK(Percent("80", 80, 135) == 80 && Percent("135", 80, 135) == 135);
        CHECK(Percent("79", 80, 135) == 100 && Percent("136", 80, 135) == 100);
        CHECK(Percent("0", 0, 100) == 0 && Percent("9999999999999", 0, 100) == 100);
        CHECK(Ambient(0) == 0 && Diffuse(0) == 0);
        CHECK(Ambient(100) == 0.75f && Diffuse(100) == 0.25f);
        CHECK(Ambient(50) == 0.375f && Diffuse(50) == 0.125f);
        gtaind::WidescreenConfig cfg;
        const float widths[] = {960, 1280, 1920, 2340, 2400};
        for (int i = 0; i < 6; ++i) {
            if (i == 5) cfg.forceAspect = "4:3";
            float base = gtaind::WsAspect(cfg, widths[i % 5], i == 0 ? 540 : i == 1 ? 720 : 1080);
            CHECK(ProjectionAspect(base, 100) == base);
            for (int pct = 80; pct <= 135; ++pct) {
                float a = ProjectionAspect(base, pct);
                CHECK(fabs(base / a - pct * .01) < .00001);
                double vertical = tan(gtaind::WsHorPlusFov(70, a) * 3.14159265 / 360) / a;
                CHECK(fabs(vertical - tan(70 * 3.14159265 / 360) / gtaind::WS_BASE_ASPECT) < .00001);
            }
        }
        CHECK(Has(Platform("gtaind_mods.cpp"), "ProjectionAspect(gtaind::WsAspect(Config(), width, height)"));
        std::string cars = Repo("port/linux/renderer/pipes/CustomCarEnvMapPipeline.cpp");
        CHECK(Has(cars, "display_tuning::Ambient(fill)") && Has(cars, "display_tuning::Diffuse(fill)"));
        CHECK(Has(cars, "if (!PortPerfReflections())") && Has(cars, "if (bScorched)"));
        std::string mainc = Repo("port/android/app/src/main/cpp/main.c");
        CHECK(Has(mainc, "setenv(\"GTASA_PORT_CAR_FILL\", value, 1)"));
        CHECK(Has(mainc, "setenv(\"GTASA_PORT_WORLD_WIDTH\", value, 1)"));
    }
    return gtaind_test::Finish("graphics_parity");
}
