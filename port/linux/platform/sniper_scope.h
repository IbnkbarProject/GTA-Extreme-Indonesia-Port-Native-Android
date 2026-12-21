// v1.0.4 (v54): the sniper scope's one layout, for Main.cpp's black borders and hud.cpp's four scope quadrants.
// Standard C++98 only, no game header: host-tested.
//
// PC sized both from the same 640x448 mapping. On Android the scope's quadrants are drawn inside the HUD
// (PortHudBegin), where the widescreen fix maps a HUD unit by the screen's height, and the borders before it with
// width / 640: on 1600x720 the borders' opening reached 525 px either side of the centre and the scope 315 px, and
// the world showed in the strips between (the v53 screenshot). Here both come from one multiplier pair: the scope's
// texture spans [cx - hw, cx + hw] x [cy - hh, cy + hh] (hud.cpp's quadrants are centred hw / 2 from the centre with a
// half size of hw / 2), and four opaque black rectangles cover everything outside it. Each border reaches 1 px under
// the texture's outer edge: the borders are drawn first and the scope over them, so the overlap is under the scope's
// own black frame and no pixel column between the two is left to the world.
#pragma once

#include <math.h>

struct PortScopeRect
{
    float x0, y0, x1, y1;  // left, top, right, bottom in pixels (CRect's order)
};

struct PortScopeQuad
{
    float x, y;    // the quadrant's centre
    float hx, hy;  // its half size
    bool flipX, flipY;
};

struct PortSniperScope
{
    float cx, cy;   // the viewport's centre
    float hw, hh;   // the texture's half width and half height
    PortScopeRect bounds;  // the texture
    PortScopeQuad quad[4]; // hud.cpp's four RenderOneXLUSprite calls, in their order
    PortScopeRect mask[4]; // left, right, top, bottom borders (only numMask of them, empty ones dropped)
    int numMask;
};

#define PORT_SCOPE_MASK_OVERLAP 1.0f

inline float PortScopeClamp(float v, float lo, float hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

// w x h: the viewport; multX, multY: the HUD's units in pixels (the scope's own); size: HUD_SNIPER_SCOPE_SIZE
inline void PortSniperScopeCompute(float w, float h, float multX, float multY, float size, PortSniperScope *s)
{
    s->cx = w * 0.5f;
    s->cy = h * 0.5f;
    s->hw = size * multX;
    s->hh = size * multY;
    s->bounds.x0 = s->cx - s->hw;
    s->bounds.y0 = s->cy - s->hh;
    s->bounds.x1 = s->cx + s->hw;
    s->bounds.y1 = s->cy + s->hh;

    const float qx = s->hw * 0.5f, qy = s->hh * 0.5f;
    for (int i = 0; i < 4; i++)
    {
        const bool right = (i & 1) != 0, bottom = (i & 2) != 0;
        s->quad[i].x = right ? s->cx + qx : s->cx - qx;
        s->quad[i].y = bottom ? s->cy + qy : s->cy - qy;
        s->quad[i].hx = qx;
        s->quad[i].hy = qy;
        s->quad[i].flipX = right;
        s->quad[i].flipY = bottom;
    }

    // the borders: whole pixels, each 1 px under the texture's edge, clamped to the viewport
    const float leftEdge = PortScopeClamp((float)floor(s->bounds.x0) + PORT_SCOPE_MASK_OVERLAP, 0.0f, w);
    const float rightEdge = PortScopeClamp((float)ceil(s->bounds.x1) - PORT_SCOPE_MASK_OVERLAP, 0.0f, w);
    const float topEdge = PortScopeClamp((float)floor(s->bounds.y0) + PORT_SCOPE_MASK_OVERLAP, 0.0f, h);
    const float bottomEdge = PortScopeClamp((float)ceil(s->bounds.y1) - PORT_SCOPE_MASK_OVERLAP, 0.0f, h);
    PortScopeRect all[4];
    all[0].x0 = 0.0f;       all[0].y0 = 0.0f;       all[0].x1 = leftEdge; all[0].y1 = h;
    all[1].x0 = rightEdge;  all[1].y0 = 0.0f;       all[1].x1 = w;        all[1].y1 = h;
    all[2].x0 = 0.0f;       all[2].y0 = 0.0f;       all[2].x1 = w;        all[2].y1 = topEdge;
    all[3].x0 = 0.0f;       all[3].y0 = bottomEdge; all[3].x1 = w;        all[3].y1 = h;
    s->numMask = 0;
    for (int i = 0; i < 4; i++)
        if (all[i].x1 > all[i].x0 && all[i].y1 > all[i].y0)
            s->mask[s->numMask++] = all[i];
}

// a pixel (its centre) is covered by the texture or a border: the host test's "no gap" check
inline bool PortSniperScopeCovers(const PortSniperScope &s, float px, float py)
{
    if (px >= s.bounds.x0 && px < s.bounds.x1 && py >= s.bounds.y0 && py < s.bounds.y1)
        return true;
    for (int i = 0; i < s.numMask; i++)
        if (px >= s.mask[i].x0 && px < s.mask[i].x1 && py >= s.mask[i].y0 && py < s.mask[i].y1)
            return true;
    return false;
}
