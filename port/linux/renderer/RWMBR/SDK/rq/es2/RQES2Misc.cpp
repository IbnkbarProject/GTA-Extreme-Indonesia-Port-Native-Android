#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "RQES2.h"
#include "../../../../OSWrapper/OS_BASE/OS/OSSystem.h"

extern "C" void PortPerfSetGpuCompressedDxt(bool has);  // port/linux/platform/perf_tuning.cpp

const char *rqVendor;
const char *rqRenderer;

void RQ_Command_rqInit(char *&qData)
{
    glGetError();
    glFrontFace(GL_CCW);

    const char *glVendor = (const char *)glGetString(GL_VENDOR);
    rqVendor = strdup(glVendor);

    const char *glRenderer = (const char *)glGetString(GL_RENDERER);
    rqRenderer = strdup(glRenderer);

    const char *extensions = (const char *)glGetString(GL_EXTENSIONS);

    // PC: a desktop GPU's caps (docs/linux-port.md's Android differences, item 9): none of Android's Adreno 320,
    // Mali, slow-GPU or low-memory branches, and the 24-bit depth, packed depth-stencil and RGBA8 render targets that
    // GL ES 3.0 has in its core (the port's back buffer needs 3.0's glBlitFramebuffer anyway), as D3D9's PC device
    // has a D24S8 depth buffer and 32-bit render targets. The extensions are still read for the texture formats
    RQCaps[RQC_Depth24] = true;
    RQCaps[RQC_PackedDepthStencil] = true;

    if (strstr(extensions, "GL_NV_depth_nonlinear"))
        RQCaps[RQC_NonLinearZ] = true;

    if (strstr(extensions, "GL_EXT_texture_compression_dxt1") || strstr(extensions, "GL_EXT_texture_compression_s3tc"))
        RQCaps[RQC_DXT] = true;

    if (strstr(extensions, "GL_AMD_compressed_ATC_texture"))
        RQCaps[RQC_ATC] = true;

    // Phase 7D: GTASA_PORT_ATC=0 takes the DXT textures through the CPU's decode to RGBA (wrapped_glCompressedTexImage2D)
    // instead of the DXT-to-ATC conversion, Adreno's only texture path that MuMu and desktop GPUs don't run: an A/B for
    // the phone's see-through cars (more memory and a slower load; RGBA is what the GPU then samples)
    {
        const char *atc = getenv("GTASA_PORT_ATC");
        if (atc && strcmp(atc, "0") == 0 && !RQCaps[RQC_DXT])
            RQCaps[RQC_ATC] = false;
    }
    fputs(RQCaps[RQC_DXT] ? "[render] textures: DXT uploaded as they are\n"
                : RQCaps[RQC_ATC] ? "[render] textures: DXT converted to ATC (GTASA_PORT_ATC=0 decodes them instead)\n"
                                  : "[render] textures: DXT decoded on the CPU to 16-bit 565 / 5551 / 4444 (DXT1 / "
                                    "DXT1 with alpha / DXT3 and DXT5)\n", stderr);
    // Phase 7E: balanced's automatic 512 cap on such a GPU (Mali, PowerVR; perf_tuning.cpp)
    PortPerfSetGpuCompressedDxt(RQCaps[RQC_DXT] || RQCaps[RQC_ATC]);

    if (strstr(extensions, "GL_IMG_texture_compression_pvrtc"))
        RQCaps[RQC_PVR] = true;

    RQCaps[RQC_RenderRGBA8] = true;

    if (strstr(extensions, "GL_EXT_texture_filter_anisotropic"))
        RQCaps[RQC_Aniso] = true;

    RQCaps[RQC_VertexState] = false;

    GLint maxUniforms = 128;
    glGetIntegerv(GL_MAX_VERTEX_UNIFORM_VECTORS, &maxUniforms);
    // PC: 48 vectors kept for the rest (Android's 32): the shaders have up to 7 directional lights (#4602)
    RQMaxBones = (maxUniforms - 48) / 3;
    if (RQMaxBones > 128)
        RQMaxBones = 128;

    glPolygonOffset(-0.15625f, -0.015625f);

    ES2InitTextures();
}

void RQ_Command_rqShutdown(char *&qData)
{
    free((void *)rqVendor);
    free((void *)rqRenderer);
}

const char *RQGetVendor()
{
    return rqVendor;
}

const char *RQGetRenderer()
{
    return rqRenderer;
}

void RQ_Command_rqReadPixels(char *&qData)
{
    unsigned int x = RQ_PopFromQueue<unsigned int>(qData);
    unsigned int y = RQ_PopFromQueue<unsigned int>(qData);
    unsigned int width = RQ_PopFromQueue<unsigned int>(qData);
    unsigned int height = RQ_PopFromQueue<unsigned int>(qData);
    void *dst = RQ_PopFromQueue<void *>(qData);
    // PC: through the glue (glue/rwmbr_gl.cpp), which reads a multisampled back buffer resolved (PC's Antialiasing)
    void PortRendererReadPixels(int x, int y, int width, int height, void *pixels);
    PortRendererReadPixels(x, y, width, height, dst);
}

void RQ_Command_rqSwapBuffers(char *&qData)
{
    OS_ScreenSwapBuffers();
}

void RQ_Command_rqDebugMarker(char *&qData)
{
    glHint(GL_GENERATE_MIPMAP_HINT, GL_DONT_CARE);
}
