// Included by rwmbr_gl.cpp. All state below belongs to the render thread.
// The world occupies the lower left of the back buffer. Camera copies read
// only this rectangle. Offscreen targets (mirrors, shadows) keep their size.
#include "upscale_shaders.h"
namespace {
struct WorldImage {
    GLuint tex, fbo;
    int w,h;
    void destroy() {
        if (fbo) { glDeleteFramebuffers(1,&fbo); fbo=0; }
        if (tex) { glDeleteTextures(1,&tex); tex=0; }
        w=0; h=0;
    }
    bool ensure(int width, int height) {
        if (width < 2 || height < 2) { destroy(); return false; }
        GLint maxTex = 0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTex);
        if (maxTex > 0 && (width > maxTex || height > maxTex)) { destroy(); return false; }
        if (w == width && h == height && tex && fbo) return true;
        // Drain any unrelated prior GL errors so a stale flag does not falsely disable upscaling.
        while (glGetError() != GL_NO_ERROR) {}
        if (!tex) glGenTextures(1,&tex);
        if (!fbo) glGenFramebuffers(1,&fbo);
        if (!tex || !fbo) { destroy(); return false; }
        glBindTexture(GL_TEXTURE_2D,tex);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,NULL);
        if (glGetError() != GL_NO_ERROR) { destroy(); return false; }
        glBindFramebuffer(GL_FRAMEBUFFER,fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,tex,0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE ||
            glGetError()!=GL_NO_ERROR) {
            destroy();
            return false;
        }
        w=width; h=height;
        return true;
    }
};
struct Upscaler {
    WorldImage source, intermediate;
    GLuint sharp, easu, rcas;
    struct Uniforms { GLuint program; GLint scene, size, sharp; } uniforms[3];
    unsigned generation;
    int mode;
    bool disabled;
};
Upscaler up;
world_scale::Config cfg;
world_scale::Control budget;
bool gameplay, scaledWorld;
int worldW,worldH;

void runPass(GLuint program,const WorldImage &src,GLuint dst) {
    glBindFramebuffer(GL_FRAMEBUFFER,dst);
    glViewport(0,0,backWidth,backHeight);
    glUseProgram(program);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,src.tex);
    auto &u = up.uniforms[program == up.sharp ? 0 : program == up.easu ? 1 : 2];
    if (u.program != program) {
        u = {program, glGetUniformLocation(program,"u_scene"), glGetUniformLocation(program,"u_size"),
             glGetUniformLocation(program,"u_sharp")};
    }
    glUniform1i(u.scene,0);
    glUniform2f(u.size,(float)src.w,(float)src.h);
    glUniform1f(u.sharp,cfg.sharp * 0.01f);
    glBindBuffer(GL_ARRAY_BUFFER,rampBuffer);
    glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,0,0);
    glEnableVertexAttribArray(0);
    glDrawArrays(GL_TRIANGLE_STRIP,0,4);
}

void filteredResolve() {
    GLint savedActive, savedTextures[2], savedProgram, savedBuffer;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &savedActive);
    glActiveTexture(GL_TEXTURE1);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &savedTextures[1]);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &savedTextures[0]);
    glGetIntegerv(GL_CURRENT_PROGRAM, &savedProgram);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &savedBuffer);

    GLboolean blend = glIsEnabled(GL_BLEND), depth = glIsEnabled(GL_DEPTH_TEST), cull = glIsEnabled(GL_CULL_FACE),
              stencil = glIsEnabled(GL_STENCIL_TEST), colourMask[4];
    glGetBooleanv(GL_COLOR_WRITEMASK, colourMask);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_STENCIL_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    ScreenQuadState quad;
    quad.save();

    if (up.mode == 3) {
        runPass(up.easu,up.source,up.intermediate.fbo);
        runPass(up.rcas,up.intermediate,backFramebuffer);
    } else runPass(up.sharp,up.source,backFramebuffer);
    // the render queue's state as it was
    quad.restore();
    glBindBuffer(GL_ARRAY_BUFFER, savedBuffer);
    glUseProgram(savedProgram);
    glBindTexture(GL_TEXTURE_2D, savedTextures[0]);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, savedTextures[1]);
    glActiveTexture(savedActive);
    if (blend)
        glEnable(GL_BLEND);
    if (depth)
        glEnable(GL_DEPTH_TEST);
    if (cull)
        glEnable(GL_CULL_FACE);
    if (stencil)
        glEnable(GL_STENCIL_TEST);
    glColorMask(colourMask[0], colourMask[1], colourMask[2], colourMask[3]);
}

void beginWorld() {
    static bool initialized;
    if (!initialized) {
        initialized = true;
        cfg = world_scale::parse(getenv("GTASA_PORT_UPSCALE"));
        budget.reset(cfg.ceiling);
    }
    scaledWorld=false;
    if (!cfg.mode || !backFramebuffer || backSamples>1 || !blitFramebuffer ||
        backWidth<2 || backHeight<2) return;
    gameplay=true;
    if (budget.scale==100) return;
    unsigned generation=PortWindowGLContextGeneration();
    if (up.generation!=generation) {
        memset(&up,0,sizeof(up));
        up.generation=generation;
    }
    if (up.disabled) return;
    worldW=world_scale::scaled(budget.scale,100,backWidth);
    worldH=world_scale::scaled(budget.scale,100,backHeight);
    if (worldW < 2 || worldH < 2) return;
    const bool needResize = (up.source.w!=worldW || up.source.h!=worldH) ||
                            (up.mode==3 && (up.intermediate.w!=backWidth || up.intermediate.h!=backHeight));
    if (needResize) {
        GLint active,bound,fbo;
        glGetIntegerv(GL_ACTIVE_TEXTURE,&active);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&bound);
        glGetIntegerv(GL_FRAMEBUFFER_BINDING,&fbo);
        up.disabled=!up.source.ensure(worldW,worldH);
        if (!up.disabled && up.mode==0) {
            up.mode=1;
            if (cfg.mode>=2) {
                UpdateRampTable();
                if (MakeRampResources()) {
                    if (cfg.mode==2) {
                        up.sharp=MakeRampProgram(sharpShader,"Sharp Bilinear");
                        if (up.sharp) up.mode=2;
                    } else if ((long long)backWidth*backHeight<=4200000) {
                        up.easu=MakeRampProgram(easuShader,"FSR1 EASU");
                        up.rcas=MakeRampProgram(rcasShader,"FSR1 RCAS");
                        if (up.easu && up.rcas) {
                            up.mode=3;
                        } else {
                            // Gradual fallback: try Sharp Bilinear before dropping to plain bilinear.
                            up.sharp=MakeRampProgram(sharpShader,"Sharp Bilinear");
                            if (up.sharp) up.mode=2;
                        }
                    }
                }
            }
        }
        if (up.mode==3 && !up.intermediate.ensure(backWidth,backHeight)) {
            up.intermediate.destroy();
            if (!up.sharp && MakeRampResources())
                up.sharp=MakeRampProgram(sharpShader,"Sharp Bilinear");
            up.mode = up.sharp ? 2 : 1;
        }
        if (up.mode!=3 && (up.intermediate.tex || up.intermediate.fbo))
            up.intermediate.destroy();
        glBindTexture(GL_TEXTURE_2D,bound);
        glActiveTexture(active);
        glBindFramebuffer(GL_FRAMEBUFFER,fbo);
        fprintf(stderr,"[upscale] requested=%d active=%d world=%dx%d output=%dx%d hud=%d dynamic=%d target=%d\n",
                cfg.mode,up.disabled?0:up.mode,worldW,worldH,backWidth,backHeight,cfg.hud,cfg.dynamic,cfg.fps);
    }
    if (!up.disabled) {
        scaledWorld=true;
        glViewport(0,0,worldW,worldH);
    }
}

void resolveWorld() {
    if (!scaledWorld) return;
    scaledWorld=false;
    GLboolean scissor=glIsEnabled(GL_SCISSOR_TEST);
    if (scissor) glDisable(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER,backFramebuffer);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER,up.source.fbo);
    blitFramebuffer(0,0,worldW,worldH,0,0,worldW,worldH,GL_COLOR_BUFFER_BIT,GL_NEAREST);
    if (up.mode>=2) filteredResolve();
    else {
        glBindFramebuffer(GL_READ_FRAMEBUFFER,up.source.fbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,backFramebuffer);
        blitFramebuffer(0,0,worldW,worldH,0,0,backWidth,backHeight,GL_COLOR_BUFFER_BIT,GL_LINEAR);
    }
    glBindFramebuffer(GL_FRAMEBUFFER,backFramebuffer);
    glViewport(0,0,backWidth,backHeight);
    if (scissor) {
        GLint box[4];
        glGetIntegerv(GL_SCISSOR_BOX,box);
        glScissor(world_scale::scaled(box[0],worldW,backWidth),world_scale::scaled(box[1],worldH,backHeight),
                  world_scale::scaled(box[2],worldW,backWidth),world_scale::scaled(box[3],worldH,backHeight));
        glEnable(GL_SCISSOR_TEST);
    }
}
void finishWorld() {
    resolveWorld();
    if (gameplay && cfg.dynamic) {
        struct timespec stamp;
        clock_gettime(CLOCK_MONOTONIC,&stamp);
        budget.tick(cfg,stamp.tv_sec + stamp.tv_nsec*1e-9);
    } else if (cfg.dynamic) budget.reset(budget.scale);
    gameplay=false;
}
} // namespace
void PortWorldPhase(bool hud) {
    if (!hud) beginWorld();
    else if (cfg.hud) resolveWorld();
}
bool PortWorldRect(int &x,int &y,unsigned &w,unsigned &h) {
    if (!scaledWorld || backWidth<=0 || backHeight<=0 || worldW<=0 || worldH<=0) return false;
    int right=world_scale::scaled(x+(int)w,backWidth,worldW);
    int top=world_scale::scaled(y+(int)h,backHeight,worldH);
    x=world_scale::scaled(x,backWidth,worldW);
    y=world_scale::scaled(y,backHeight,worldH);
    w = right > x ? (unsigned)(right - x) : 0u;
    h = top > y ? (unsigned)(top - y) : 0u;
    return true;
}
