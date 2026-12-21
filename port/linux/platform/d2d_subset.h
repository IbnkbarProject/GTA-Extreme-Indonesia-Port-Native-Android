// v1.1.0 (56) P09: ASI compatibility Layer E, a small D3D9-like 2D subset for native adapters (docs/ASI_COMPATIBILITY.md).
// Not "DirectX 9 compatible": the few things an overlay plugin draws (filled rects, lines, text) with the state it
// sets around them (alpha blend, a scissor rect, saved and restored), turned into the HUD's own commands
// (moon_render.h, drawn by CHud's pass with CFont / CSprite2d) by adapter_services.cpp. C++98, no game headers:
// host-tested (tests/cpp/test_asi_adapters.cpp).
//
// What is refused is counted, never drawn approximately: a blend other than straight alpha (D3DBLEND_SRCALPHA /
// INVSRCALPHA), a texture, a primitive outside the subset, NaN, a full list, a push past the stack or a pop of nothing.
#pragma once
#include <string.h>

namespace d2d {

enum
{
    MAX_COMMANDS = 64,  // per frame, per adapter
    MAX_TEXT = 63,
    MAX_DEPTH = 8
};

enum Blend
{
    BLEND_ALPHA,     // SRCALPHA, INVSRCALPHA: what the HUD draws with
    BLEND_ADDITIVE,  // refused
    BLEND_OTHER      // refused
};

enum Kind
{
    RECT,
    LINE,
    TEXT
};

struct Command
{
    int kind;
    float x, y, w, h;  // LINE: x, y to w, h
    float width;       // LINE
    float size;        // TEXT: pixels
    unsigned argb;
    char text[MAX_TEXT + 1];
};

struct State
{
    int blend;
    bool scissor;
    float sx, sy, sw, sh;
    float alpha;  // 0..1, multiplies every colour's alpha (a fade)
};

inline bool Finite(float v)
{
    return v == v && v < 1e30f && v > -1e30f;
}

class List
{
public:
    List() : count_(0), depth_(0), refused_(0)
    {
        state_.blend = BLEND_ALPHA;
        state_.scissor = false;
        state_.sx = state_.sy = state_.sw = state_.sh = 0.0f;
        state_.alpha = 1.0f;
    }

    // a new frame: no commands, the default state (a state left pushed by the last frame is not carried over)
    void Begin()
    {
        count_ = 0;
        depth_ = 0;
        state_.blend = BLEND_ALPHA;
        state_.scissor = false;
        state_.alpha = 1.0f;
    }

    bool Push()
    {
        if (depth_ >= MAX_DEPTH)
        {
            refused_++;
            return false;
        }
        stack_[depth_++] = state_;
        return true;
    }

    bool Pop()
    {
        if (depth_ <= 0)
        {
            refused_++;
            return false;
        }
        state_ = stack_[--depth_];
        return true;
    }

    void SetBlend(int blend) { state_.blend = blend; }

    void SetAlpha(float alpha)
    {
        state_.alpha = Finite(alpha) ? (alpha < 0.0f ? 0.0f : alpha > 1.0f ? 1.0f : alpha) : 1.0f;
    }

    bool SetScissor(float x, float y, float w, float h)
    {
        if (!Finite(x) || !Finite(y) || !Finite(w) || !Finite(h) || w < 0.0f || h < 0.0f)
        {
            refused_++;
            return false;
        }
        state_.scissor = true;
        state_.sx = x;
        state_.sy = y;
        state_.sw = w;
        state_.sh = h;
        return true;
    }

    void ClearScissor() { state_.scissor = false; }

    // a filled rectangle, cut to the scissor
    bool Rect(float x, float y, float w, float h, unsigned argb)
    {
        if (!Usable() || !Finite(x) || !Finite(y) || !Finite(w) || !Finite(h) || w <= 0.0f || h <= 0.0f)
            return Refuse();
        if (state_.scissor)
        {
            float l = x > state_.sx ? x : state_.sx, t = y > state_.sy ? y : state_.sy;
            float r = x + w < state_.sx + state_.sw ? x + w : state_.sx + state_.sw;
            float b = y + h < state_.sy + state_.sh ? y + h : state_.sy + state_.sh;
            if (r <= l || b <= t)
                return true;  // wholly cut away: nothing to draw, nothing wrong
            x = l;
            y = t;
            w = r - l;
            h = b - t;
        }
        Command *c = Next(RECT, argb);
        if (!c)
            return false;
        c->x = x;
        c->y = y;
        c->w = w;
        c->h = h;
        return true;
    }

    // a line, cut to the scissor (Liang-Barsky)
    bool Line(float x1, float y1, float x2, float y2, float width, unsigned argb)
    {
        if (!Usable() || !Finite(x1) || !Finite(y1) || !Finite(x2) || !Finite(y2) || !Finite(width) ||
            width <= 0.0f)
            return Refuse();
        if (state_.scissor && !Clip(&x1, &y1, &x2, &y2))
            return true;
        Command *c = Next(LINE, argb);
        if (!c)
            return false;
        c->x = x1;
        c->y = y1;
        c->w = x2;
        c->h = y2;
        c->width = width;
        return true;
    }

    // text from its top-left corner; inside a scissor only when its corner is (a cut glyph is not drawn half)
    bool Text(float x, float y, float sizePx, unsigned argb, const char *text)
    {
        if (!Usable() || !text || !Finite(x) || !Finite(y) || !Finite(sizePx) || sizePx < 6.0f || sizePx > 96.0f)
            return Refuse();
        if (state_.scissor && (x < state_.sx || y < state_.sy || x > state_.sx + state_.sw ||
                               y > state_.sy + state_.sh))
            return true;
        Command *c = Next(TEXT, argb);
        if (!c)
            return false;
        c->x = x;
        c->y = y;
        c->size = sizePx;
        size_t n = 0;
        for (; text[n] && n < (size_t)MAX_TEXT; n++)
            c->text[n] = (unsigned char)text[n] < 0x20 ? ' ' : text[n];
        c->text[n] = '\0';
        return true;
    }

    // a primitive this subset does not draw (a textured quad, a triangle fan, a D3DX sprite ...): refused
    bool Unsupported() { return Refuse(); }

    int count() const { return count_; }
    int refused() const { return refused_; }
    int depth() const { return depth_; }
    const Command &at(int i) const { return commands_[i]; }
    const State &state() const { return state_; }

private:
    bool Usable() const { return state_.blend == BLEND_ALPHA; }

    bool Refuse()
    {
        refused_++;
        return false;
    }

    Command *Next(int kind, unsigned argb)
    {
        if (count_ >= MAX_COMMANDS)
        {
            refused_++;
            return NULL;
        }
        Command *c = &commands_[count_++];
        memset(c, 0, sizeof(*c));
        c->kind = kind;
        unsigned a = (argb >> 24) & 0xFFu;
        a = (unsigned)(a * state_.alpha + 0.5f);
        c->argb = (argb & 0x00FFFFFFu) | (a << 24);
        return c;
    }

    bool Clip(float *x1, float *y1, float *x2, float *y2) const
    {
        float dx = *x2 - *x1, dy = *y2 - *y1, t0 = 0.0f, t1 = 1.0f;
        float p[4] = {-dx, dx, -dy, dy};
        float q[4] = {*x1 - state_.sx, state_.sx + state_.sw - *x1, *y1 - state_.sy, state_.sy + state_.sh - *y1};
        for (int i = 0; i < 4; i++)
        {
            if (p[i] == 0.0f)
            {
                if (q[i] < 0.0f)
                    return false;
                continue;
            }
            float t = q[i] / p[i];
            if (p[i] < 0.0f)
            {
                if (t > t1)
                    return false;
                if (t > t0)
                    t0 = t;
            }
            else
            {
                if (t < t0)
                    return false;
                if (t < t1)
                    t1 = t;
            }
        }
        float ox = *x1, oy = *y1;
        *x1 = ox + t0 * dx;
        *y1 = oy + t0 * dy;
        *x2 = ox + t1 * dx;
        *y2 = oy + t1 * dy;
        return true;
    }

    Command commands_[MAX_COMMANDS];
    State state_, stack_[MAX_DEPTH];
    int count_, depth_, refused_;
};

}  // namespace d2d
