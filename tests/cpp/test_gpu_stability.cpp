// EOL 73 P08: Host verification of GPU, FSR/upscaling bounds, and rwmbr_gl / upscale_gl safety contracts.
#include "harness.h"
#include "world_scale.h"

#include <stdio.h>
#include <stdlib.h>
#include <string>

namespace
{

std::string ReadRendererFile(const char *rel)
{
    const char *base = getenv("GTAIND_RENDERER_SRC");
    std::string path = (base && base[0]) ? std::string(base) + "/" + rel
                                         : std::string("port/linux/renderer/") + rel;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return std::string();
    std::string out;
    char buf[4096];
    size_t n = 0;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        out.append(buf, n);
    fclose(f);
    return out;
}

}  // namespace

int main()
{
    CASE("world_scale bounds prevent zero/negative/overflow dimensions under dynamic scaling", "GPU-P08-01");
    {
        world_scale::Config cfg = world_scale::parse("3,85,50,1,60,1");
        CHECK_EQ(cfg.mode, 3);
        CHECK_EQ(cfg.ceiling, 85);
        CHECK_EQ(cfg.hud, 1);
        CHECK_EQ(cfg.dynamic, 1);
        CHECK(world_scale::scaled(50, 100, 1920) >= 2);
        CHECK(world_scale::scaled(50, 100, 1080) >= 2);
        CHECK(world_scale::scaled(100, 100, 2400) == 2400);
        // Dynamic budget stays strictly bounded within [40, ceiling] across extreme frame times
        world_scale::Control ctl;
        ctl.reset(cfg.ceiling);
        double t = 0.0;
        for (int i = 0; i < 100; ++i)
        {
            t += 0.050;  // 20 FPS slow frame
            ctl.tick(cfg, t);
            CHECK(ctl.scale >= 40 && ctl.scale <= cfg.ceiling);
        }
        for (int i = 0; i < 100; ++i)
        {
            t += 0.010;  // 100 FPS fast frame
            ctl.tick(cfg, t);
            CHECK(ctl.scale >= 40 && ctl.scale <= cfg.ceiling);
        }
    }

    CASE("upscale_gl.inc & rwmbr_gl.cpp enforce GL error drain, FBO completeness, OOM cleanup & gradual FSR fallback", "GPU-P08-02");
    {
        const std::string up = ReadRendererFile("glue/upscale_gl.inc");
        const std::string gl = ReadRendererFile("glue/rwmbr_gl.cpp");

        CHECK(up.find("GL_MAX_TEXTURE_SIZE") != std::string::npos);
        CHECK(up.find("while (glGetError() != GL_NO_ERROR)") != std::string::npos);
        CHECK(up.find("up.intermediate.destroy()") != std::string::npos);
        CHECK(up.find("up.intermediate.w!=backWidth || up.intermediate.h!=backHeight") != std::string::npos);
        CHECK(up.find("right > x ? (unsigned)(right - x) : 0u") != std::string::npos);

        CHECK(gl.find("if (!vertex || !fragment)") != std::string::npos);
        CHECK(gl.find("glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE") != std::string::npos);
        CHECK(gl.find("if (windowWidth <= 0 || windowHeight <= 0 || backWidth <= 0 || backHeight <= 0)") != std::string::npos);
        CHECK(gl.find("if (!pixels)") != std::string::npos);
        CHECK(gl.find("glDeleteRenderbuffers(1, &backColour)") != std::string::npos);
    }

    return gtaind_test::Finish("gpu_stability");
}
