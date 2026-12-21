// v1.1.0 (55) P10 (REG-185, REG-186): the Lua scripts' render queue (moon_render.h): a frame is drawn once and gone,
// the per-script and total limits, fonts and textures owned by one script with stale handles refused, the texture
// budget, and everything a stopped script held given back; plus where moonloader.cpp uses it (GTAIND_PLATFORM_SRC).
#include "harness.h"
#include "moon_render.h"

#include <stdio.h>
#include <stdlib.h>

#include <string>

using namespace moon_render;

static std::string Source(const char *name)
{
    const char *root = getenv("GTAIND_PLATFORM_SRC");
    std::string path = std::string(root ? root : ".") + "/" + name, text;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return text;
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        text.append(buf, n);
    fclose(f);
    std::string out;
    for (size_t i = 0; i < text.size(); i++)
        if (text[i] != '\r')
            out += text[i];
    return out;
}

static std::string Body(const std::string &src, const char *head)
{
    size_t at = src.find(head);
    if (at == std::string::npos)
        return "";
    size_t end = src.find("\n}\n", at);
    return src.substr(at, end == std::string::npos ? std::string::npos : end - at);
}

static void *Tag(int i)
{
    return (void *)(size_t)(0x1000 + i * 16);  // a native texture stand-in: only compared, never used
}

static Queue gQueue;  // large: not on the stack

int main()
{
    CASE("a frame: built in the Lua tick, drawn after Commit, gone the frame after", "REG-185");
    {
        Queue &q = gQueue;
        q.Clear();
        int f = q.CreateFont(1, 3, 24, 0);
        CHECK(f != 0);
        CHECK(q.AddRect(1, 10, 10, 100, 40, 0x80000000u));
        CHECK(q.AddLine(1, 0, 0, 50, 50, 2, 0xFFFFFFFFu));
        CHECK(q.AddText(1, f, "HALO", 20, 20, 0xFFFFFFFFu, ALIGN_CENTRE));
        CHECK_EQ(q.ReadyCount(), 0);
        CHECK_EQ(q.BuildingCount(), 3);
        q.Commit();
        CHECK_EQ(q.ReadyCount(), 3);
        CHECK_EQ(q.Ready(0).kind, (int)CMD_RECT);
        CHECK_EQ(q.Ready(1).kind, (int)CMD_LINE);
        CHECK(q.Ready(1).extra == 2.0f && q.Ready(1).w == 50.0f);
        CHECK_EQ(q.Ready(2).kind, (int)CMD_TEXT);
        CHECK(strcmp(q.ReadyText(q.Ready(2)), "HALO") == 0);
        CHECK_EQ(q.Ready(2).align, (int)ALIGN_CENTRE);
        CHECK(q.FontForDraw(q.Ready(2)) != NULL && q.FontForDraw(q.Ready(2))->style == 3);
        q.Commit();
        CHECK_EQ(q.ReadyCount(), 0);
        // both buffers taken in turn: a buffer starts empty each time it is built again
        CHECK(q.AddRect(1, 1, 1, 1, 1, 0));
        q.Commit();
        CHECK_EQ(q.ReadyCount(), 1);
        CHECK(q.AddRect(1, 2, 2, 2, 2, 0) && q.AddRect(1, 3, 3, 3, 3, 0));
        q.Commit();
        CHECK_EQ(q.ReadyCount(), 2);
        CHECK(q.Ready(0).x == 2.0f && q.Ready(1).x == 3.0f);
        q.Commit();
        q.Commit();
        CHECK_EQ(q.ReadyCount(), 0);
        unsigned char r, g, b, a;
        Argb(0x80112233u, &r, &g, &b, &a);
        CHECK(a == 0x80 && r == 0x11 && g == 0x22 && b == 0x33);
    }

    CASE("limits: 256 per script, 512 in all, 255 bytes of text, bad numbers refused, counted as dropped", "REG-185");
    {
        Queue &q = gQueue;
        q.Clear();
        int ok1 = 0, ok2 = 0, ok3 = 0;
        for (int i = 0; i < 300; ++i)
            ok1 += q.AddRect(1, (float)i, 0, 1, 1, 0xFFFFFFFFu);
        for (int i = 0; i < 300; ++i)
            ok2 += q.AddRect(2, (float)i, 0, 1, 1, 0xFFFFFFFFu);
        for (int i = 0; i < 10; ++i)
            ok3 += q.AddRect(3, (float)i, 0, 1, 1, 0xFFFFFFFFu);
        CHECK_EQ(ok1, MAX_COMMANDS_PER_OWNER);
        CHECK_EQ(ok2, MAX_COMMANDS_PER_OWNER);
        CHECK_EQ(ok3, 0);  // 512 in all
        CHECK_EQ(q.Dropped(), 44u + 44u + 10u);
        q.Commit();
        CHECK_EQ(q.ReadyCount(), MAX_COMMANDS);
        CHECK(q.AddRect(1, 0, 0, 1, 1, 0));  // a new frame: room again
        float nan = 0.0f;
        nan = nan / nan;
        CHECK(!q.AddRect(1, nan, 0, 1, 1, 0));
        CHECK(!q.AddRect(1, 0, 0, -5, 1, 0));
        CHECK(!q.AddRect(1, 0, 0, 1, 1e31f, 0));
        CHECK(!q.AddLine(1, 0, 0, 1, 1, 0, 0));
        CHECK(!q.AddLine(1, 0, 0, 1, 1, 65, 0));
        CHECK(!q.AddRect(0, 0, 0, 1, 1, 0));
        CHECK(!q.AddRect(MAX_OWNERS, 0, 0, 1, 1, 0));
        int f = q.CreateFont(1, 1, 16, 0);
        char longText[400];
        memset(longText, 'x', sizeof(longText) - 1);
        longText[sizeof(longText) - 1] = 0;
        CHECK(q.AddText(1, f, longText, 0, 0, 0, 99));
        q.Commit();
        CHECK_EQ(q.Ready(1).textLen, MAX_TEXT);
        CHECK_EQ((int)strlen(q.ReadyText(q.Ready(1))), MAX_TEXT);
        CHECK_EQ(q.Ready(1).align, (int)ALIGN_LEFT);  // an unknown align
        q.Clear();
        int fa = q.CreateFont(1, 1, 16, 0), fb = q.CreateFont(2, 1, 16, 0);
        int texts = 0;
        for (int i = 0; i < 200; ++i)
            texts += q.AddText(1 + (i % 2), i % 2 ? fb : fa, longText, 0, 0, 0, 0) ? 1 : 0;
        CHECK_EQ(texts, TEXT_POOL / (MAX_TEXT + 1));  // the frame's text pool: 128 texts of 255 bytes
    }

    CASE("fonts: 8 per script, sizes 4..200, styles from the Windows names, a handle only for its script", "REG-186");
    {
        Queue &q = gQueue;
        q.Clear();
        int fonts[10];
        int made = 0;
        for (int i = 0; i < 10; ++i)
            if ((fonts[i] = q.CreateFont(1, 1, 16, 0)) != 0)
                ++made;
        CHECK_EQ(made, MAX_FONTS_PER_OWNER);
        CHECK(q.CreateFont(2, 1, 16, 0) != 0);  // another script still can
        CHECK_EQ(q.CreateFont(3, 1, 3.5f, 0), 0);
        CHECK_EQ(q.CreateFont(3, 1, 201, 0), 0);
        CHECK_EQ(q.CreateFont(3, 4, 16, 0), 0);
        CHECK(q.FindFont(1, fonts[0]) != NULL);
        CHECK(q.FindFont(2, fonts[0]) == NULL);  // not another script's
        CHECK(!q.AddText(2, fonts[0], "steal", 0, 0, 0, 0));
        CHECK(q.ReleaseFont(1, fonts[0]));
        CHECK(!q.ReleaseFont(1, fonts[0]));
        int again = q.CreateFont(1, 1, 16, 0);
        CHECK(again != 0 && again != fonts[0]);  // the slot again, a new generation
        CHECK(q.FindFont(1, fonts[0]) == NULL);  // the old handle stays refused
        CHECK(q.FindFont(1, 12345) == NULL && q.FindFont(1, 0) == NULL && q.FindFont(1, -1) == NULL);
        CHECK_EQ(FontStyleFromName("Pricedown"), 3);
        CHECK_EQ(FontStyleFromName("BANK GOTHIC"), 0);
        CHECK_EQ(FontStyleFromName("Beckett"), 2);
        CHECK_EQ(FontStyleFromName("Arial"), 1);
        CHECK_EQ(FontStyleFromName(NULL), 1);
        CHECK_NEAR(FontScaleY(18), 1.0, 1e-6);
        CHECK_NEAR(FontScaleX(36), 1.0, 1e-6);
        float x, y, gx, gy;
        GameToScreen(640, 448, 1280, 720, &x, &y);
        CHECK(x == 1280.0f && y == 720.0f);
        ScreenToGame(640, 360, 1280, 720, &gx, &gy);
        CHECK(gx == 320.0f && gy == 224.0f);
        ScreenToGame(1, 1, 0, 0, &gx, &gy);
        CHECK(gx == 0 && gy == 0);
    }

    CASE("textures: 8 MiB per script, 32 MiB in all, 16 per script, owned, released natives come back", "REG-186");
    {
        Queue &q = gQueue;
        q.Clear();
        int a = q.AddTexture(1, 1024, 1024, Tag(1));
        int b = q.AddTexture(1, 1024, 1024, Tag(2));
        CHECK(a != 0 && b != 0);
        CHECK_EQ(q.OwnerBytes(1), (size_t)8 * 1024 * 1024);
        CHECK_EQ(q.AddTexture(1, 1, 1, Tag(3)), 0);  // the script's budget is full
        CHECK_EQ(q.AddTexture(1, 0, 10, Tag(3)), 0);
        CHECK_EQ(q.AddTexture(1, 4097, 1, Tag(3)), 0);
        CHECK_EQ(q.AddTexture(2, 8, 8, NULL), 0);
        for (int o = 2; o <= 4; ++o)
            CHECK(q.AddTexture(o, 2048, 1024, Tag(o)) != 0);
        CHECK_EQ(q.TotalBytes(), (size_t)32 * 1024 * 1024);
        CHECK_EQ(q.AddTexture(5, 1, 1, Tag(5)), 0);  // the total
        CHECK(q.FindTexture(2, a) == NULL);
        CHECK(!q.AddImage(2, a, 0, 0, 1, 1, 0, 0));
        CHECK(q.ReleaseTexture(2, a) == NULL);
        CHECK(q.ReleaseTexture(1, a) == Tag(1));
        CHECK(q.ReleaseTexture(1, a) == NULL);
        CHECK_EQ(q.OwnerBytes(1), (size_t)4 * 1024 * 1024);
        CHECK(q.AddImage(1, b, 0, 0, 64, 32, 45, 0xFFFFFFFFu));
        q.Commit();
        CHECK(q.TextureForDraw(q.Ready(0)) != NULL && q.Ready(0).extra == 45.0f);
        q.Clear();
        int small = 0;
        for (int i = 0; i < 20; ++i)
            small += q.AddTexture(6, 8, 8, Tag(i)) != 0;
        CHECK_EQ(small, MAX_TEXTURES_PER_OWNER);
    }

    CASE("a stopped script: commands of both frames, fonts and textures go; the leak counter is 0", "REG-186");
    {
        Queue &q = gQueue;
        q.Clear();
        int f = q.CreateFont(1, 1, 16, 0);
        q.CreateFont(2, 1, 16, 0);
        q.AddTexture(1, 16, 16, Tag(7));
        q.AddTexture(1, 16, 16, Tag(8));
        q.AddRect(1, 0, 0, 1, 1, 0);
        q.AddRect(2, 0, 0, 1, 1, 0);
        q.Commit();
        q.AddText(1, f, "x", 0, 0, 0, 0);
        CHECK_EQ(q.LiveResources(), 4);
        void *natives[MAX_TEXTURES];
        int n = q.ReleaseOwner(1, natives, MAX_TEXTURES);
        CHECK_EQ(n, 2);
        CHECK((natives[0] == Tag(7) && natives[1] == Tag(8)));
        CHECK_EQ(q.ReadyCount(), 1);
        CHECK_EQ(q.Ready(0).owner, 2);
        CHECK_EQ(q.BuildingCount(), 0);
        CHECK_EQ(q.OwnerBytes(1), (size_t)0);
        CHECK_EQ(q.LiveResources(), 1);
        CHECK_EQ(q.ReleaseOwner(2, natives, MAX_TEXTURES), 0);
        CHECK_EQ(q.LiveResources(), 0);
        CHECK_EQ(q.TotalBytes(), (size_t)0);
        q.AddTexture(3, 16, 16, Tag(9));
        q.AddTexture(3, 16, 16, Tag(10));
        CHECK_EQ(q.ReleaseOwner(3, natives, 1), 1);  // up to max: the rest stays for the next call
        CHECK_EQ(q.ReleaseOwner(3, natives, 1), 1);
        CHECK_EQ(q.LiveResources(), 0);
    }

    CASE("wiring: moonloader.cpp frees on every end, commits each tick, draws text under the shapes", "REG-186");
    {
        std::string ml = Source("moonloader.cpp");
        CHECK(!ml.empty());
        std::string rel = Body(ml, "void ReleaseResources(Script *s)");
        CHECK(rel.find("gRender.ReleaseOwner(s->id, natives, moon_render::MAX_TEXTURES)") != std::string::npos);
        CHECK(rel.find("DestroyTexture(natives[i])") != std::string::npos);
        CHECK(rel.find("gTouch.RemoveOwner(s->id)") != std::string::npos);
        std::string end = Body(ml, "void EndScript(Script *s, const char *state, const std::string &reason)");
        CHECK(end.find("ReleaseResources(s);") != std::string::npos && end.find("MOON_FLUSH();") != std::string::npos);
        std::string tick = Body(ml, "void PortMoonLoaderTick()");
        CHECK(tick.find("if (jobs.empty()) { gRender.Commit(); return; }") != std::string::npos);
        CHECK(tick.rfind("gRender.Commit();") > tick.find("while (remaining--"));
        std::string draw = Body(ml, "void PortMoonLoaderDraw()");
        CHECK(draw.find("PortHudSuspend()") != std::string::npos && draw.find("PortHudResume(") != std::string::npos);
        CHECK(draw.find("if (text) { CFont::RenderFontBuffer(); text = false; }") != std::string::npos);
        CHECK(draw.find("fopen") == std::string::npos && draw.find("RtPNG") == std::string::npos);  // no I/O there
    }

    return gtaind_test::Finish("moon_render");
}
