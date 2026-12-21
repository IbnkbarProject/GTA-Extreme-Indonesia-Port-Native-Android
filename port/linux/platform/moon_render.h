// v1.1.0 (55) P10: the MoonLoader scripts' drawing, kept apart from the engine (C++98, no game headers) so the host
// tests run the same code. Lua queues commands during its tick (game thread); Commit hands the frame to the HUD pass
// (CHud::Draw, the same thread), which draws the ready frame with CFont / CSprite2d. Nothing here touches GL or the
// disk: textures are loaded by the caller in the Lua tick and only their engine pointers are kept.
//
// Handles: index + 1 in the low 8 bits, a generation above, so a released handle never names a newer resource, and
// every lookup checks the owner (a script cannot draw or free another script's font or texture).
#pragma once
#include <string.h>
#include <stddef.h>

namespace moon_render {

enum
{
    MAX_OWNERS = 64,              // Script ids are 1..32 (moonloader.cpp), with room to spare
    MAX_COMMANDS = 512,           // per frame, every script together
    MAX_COMMANDS_PER_OWNER = 256,
    TEXT_POOL = 32768,            // bytes of text per frame
    MAX_TEXT = 255,               // one text command
    MAX_FONTS = 64,
    MAX_FONTS_PER_OWNER = 8,
    MAX_TEXTURES = 64,
    MAX_TEXTURES_PER_OWNER = 16
};

// texture memory: per script and in all (width * height * 4)
static const size_t TEXTURE_BYTES_PER_OWNER = 8u * 1024u * 1024u;
static const size_t TEXTURE_BYTES_TOTAL = 32u * 1024u * 1024u;

enum Kind
{
    CMD_TEXT,
    CMD_RECT,
    CMD_LINE,
    CMD_IMAGE
};

enum Align
{
    ALIGN_LEFT,
    ALIGN_CENTRE,
    ALIGN_RIGHT
};

struct Command
{
    int kind;
    int owner;
    float x, y, w, h;  // CMD_LINE: x, y to w, h (the second point)
    float extra;       // CMD_LINE: width; CMD_IMAGE: rotation (degrees)
    unsigned color;    // ARGB, as MoonLoader takes it
    int resource;      // font or texture handle
    int textAt, textLen;
    int align;
};

struct Font
{
    bool used;
    int owner;
    unsigned generation;
    int style;     // CFont style 0..3
    float size;    // pixels
    int flags;
};

struct Texture
{
    bool used;
    int owner;
    unsigned generation;
    int width, height;
    size_t bytes;
    void *native;  // RwTexture *, owned here until released
};

inline void Argb(unsigned c, unsigned char *r, unsigned char *g, unsigned char *b, unsigned char *a)
{
    *a = (unsigned char)(c >> 24);
    *r = (unsigned char)(c >> 16);
    *g = (unsigned char)(c >> 8);
    *b = (unsigned char)c;
}

inline bool Finite(float v)
{
    return v == v && v < 1e30f && v > -1e30f;
}

// MoonLoader's font names are Windows faces: the game's own four styles stand in for them
inline int FontStyleFromName(const char *name)
{
    if (!name)
        return 1;
    char lower[64];
    size_t n = 0;
    for (; name[n] && n < sizeof(lower) - 1; ++n)
        lower[n] = (char)(name[n] >= 'A' && name[n] <= 'Z' ? name[n] - 'A' + 'a' : name[n]);
    lower[n] = 0;
    if (strstr(lower, "pricedown"))
        return 3;
    if (strstr(lower, "gothic") || strstr(lower, "bank"))
        return 0;
    if (strstr(lower, "menu") || strstr(lower, "beckett"))
        return 2;
    return 1;  // Arial, Tahoma, Verdana, Segoe UI...: the game's sans serif
}

// CFont's line is 18 * ScaleY pixels high (font.h GetHeight: half a 32 px glyph + 2 spacing); its glyphs are about half
// as wide as high, as the HUD sets them
inline float FontScaleY(float sizePx)
{
    return sizePx / 18.0f;
}

inline float FontScaleX(float sizePx)
{
    return sizePx / 36.0f;
}

// the game's 640 x 448 script space and the screen's pixels
inline void GameToScreen(float gx, float gy, float screenW, float screenH, float *x, float *y)
{
    *x = gx * screenW / 640.0f;
    *y = gy * screenH / 448.0f;
}

inline void ScreenToGame(float x, float y, float screenW, float screenH, float *gx, float *gy)
{
    *gx = screenW > 0 ? x * 640.0f / screenW : 0;
    *gy = screenH > 0 ? y * 448.0f / screenH : 0;
}

class Queue
{
public:
    Queue()
    {
        Clear();
    }

    // everything gone (a new session); the caller destroys the natives TakeAllTextures gave it first
    void Clear()
    {
        for (int b = 0; b < 2; ++b)
        {
            count_[b] = 0;
            textUsed_[b] = 0;
        }
        building_ = 0;
        memset(perOwner_, 0, sizeof(perOwner_));
        memset(fonts_, 0, sizeof(fonts_));
        memset(textures_, 0, sizeof(textures_));
        memset(ownerBytes_, 0, sizeof(ownerBytes_));
        totalBytes_ = 0;
        dropped_ = 0;
    }

    // ---- this frame's commands (Lua tick) ----
    bool AddText(int owner, int font, const char *text, float x, float y, unsigned color, int align)
    {
        if (!FindFont(owner, font) || !text || !Finite(x) || !Finite(y))
            return false;
        size_t len = strlen(text);
        if (len > MAX_TEXT)
            len = MAX_TEXT;
        Command *c = Next(owner, (int)len);
        if (!c)
            return false;
        c->kind = CMD_TEXT;
        c->x = x;
        c->y = y;
        c->color = color;
        c->resource = font;
        c->align = align >= ALIGN_LEFT && align <= ALIGN_RIGHT ? align : ALIGN_LEFT;
        memcpy(text_[building_] + c->textAt, text, len);
        text_[building_][c->textAt + len] = 0;
        c->textLen = (int)len;
        return true;
    }

    bool AddRect(int owner, float x, float y, float w, float h, unsigned color)
    {
        if (!Finite(x) || !Finite(y) || !Finite(w) || !Finite(h) || w <= 0 || h <= 0)
            return false;
        Command *c = Next(owner, -1);
        if (!c)
            return false;
        c->kind = CMD_RECT;
        c->x = x;
        c->y = y;
        c->w = w;
        c->h = h;
        c->color = color;
        return true;
    }

    bool AddLine(int owner, float x1, float y1, float x2, float y2, float width, unsigned color)
    {
        if (!Finite(x1) || !Finite(y1) || !Finite(x2) || !Finite(y2) || !Finite(width) || width <= 0 || width > 64)
            return false;
        Command *c = Next(owner, -1);
        if (!c)
            return false;
        c->kind = CMD_LINE;
        c->x = x1;
        c->y = y1;
        c->w = x2;
        c->h = y2;
        c->extra = width;
        c->color = color;
        return true;
    }

    bool AddImage(int owner, int texture, float x, float y, float w, float h, float rotation, unsigned color)
    {
        if (!FindTexture(owner, texture) || !Finite(x) || !Finite(y) || !Finite(w) || !Finite(h) || !Finite(rotation)
            || w <= 0 || h <= 0)
            return false;
        Command *c = Next(owner, -1);
        if (!c)
            return false;
        c->kind = CMD_IMAGE;
        c->x = x;
        c->y = y;
        c->w = w;
        c->h = h;
        c->extra = rotation;
        c->color = color;
        c->resource = texture;
        return true;
    }

    // the end of the Lua tick: this frame is the one drawn, and a new one starts empty
    void Commit()
    {
        building_ ^= 1;
        count_[building_] = 0;
        textUsed_[building_] = 0;
        memset(perOwner_, 0, sizeof(perOwner_));
    }

    // a script that stopped: its commands leave the frame being built and the ready one
    void DropOwnerCommands(int owner)
    {
        for (int b = 0; b < 2; ++b)
        {
            int kept = 0;
            for (int i = 0; i < count_[b]; ++i)
                if (commands_[b][i].owner != owner)
                    commands_[b][kept++] = commands_[b][i];
            count_[b] = kept;
        }
        if (owner > 0 && owner < MAX_OWNERS)
            perOwner_[owner] = 0;
    }

    // ---- the HUD pass ----
    int ReadyCount() const
    {
        return count_[building_ ^ 1];
    }

    const Command &Ready(int i) const
    {
        return commands_[building_ ^ 1][i];
    }

    const char *ReadyText(const Command &c) const
    {
        return text_[building_ ^ 1] + c.textAt;
    }

    int BuildingCount() const
    {
        return count_[building_];
    }

    unsigned Dropped() const
    {
        return dropped_;
    }

    // ---- fonts ----
    int CreateFont(int owner, int style, float sizePx, int flags)
    {
        if (!ValidOwner(owner) || !Finite(sizePx) || sizePx < 4 || sizePx > 200 || style < 0 || style > 3)
            return 0;
        int mine = 0, freeAt = -1;
        for (int i = 0; i < MAX_FONTS; ++i)
        {
            if (fonts_[i].used && fonts_[i].owner == owner)
                ++mine;
            else if (!fonts_[i].used && freeAt < 0)
                freeAt = i;
        }
        if (mine >= MAX_FONTS_PER_OWNER || freeAt < 0)
            return 0;
        Font &f = fonts_[freeAt];
        f.used = true;
        f.owner = owner;
        f.generation = (f.generation + 1) & 0xFFFFFF;
        f.style = style;
        f.size = sizePx;
        f.flags = flags;
        return Handle(freeAt, f.generation);
    }

    const Font *FindFont(int owner, int handle) const
    {
        int i = Index(handle);
        if (i < 0 || i >= MAX_FONTS || !fonts_[i].used || fonts_[i].owner != owner
            || fonts_[i].generation != Generation(handle))
            return NULL;
        return &fonts_[i];
    }

    // the HUD pass: a font still there, whoever owns it
    const Font *FontForDraw(const Command &c) const
    {
        return FindFont(c.owner, c.resource);
    }

    bool ReleaseFont(int owner, int handle)
    {
        if (!FindFont(owner, handle))
            return false;
        fonts_[Index(handle)].used = false;
        return true;
    }

    // ---- textures ----
    // false when over the script's or the total budget or the tables are full: the caller destroys native then
    int AddTexture(int owner, int width, int height, void *native)
    {
        if (!ValidOwner(owner) || !native || width <= 0 || height <= 0 || width > 4096 || height > 4096)
            return 0;
        size_t bytes = (size_t)width * (size_t)height * 4u;
        if (bytes > TEXTURE_BYTES_PER_OWNER - ownerBytes_[owner] || ownerBytes_[owner] > TEXTURE_BYTES_PER_OWNER
            || bytes > TEXTURE_BYTES_TOTAL - totalBytes_ || totalBytes_ > TEXTURE_BYTES_TOTAL)
            return 0;
        int mine = 0, freeAt = -1;
        for (int i = 0; i < MAX_TEXTURES; ++i)
        {
            if (textures_[i].used && textures_[i].owner == owner)
                ++mine;
            else if (!textures_[i].used && freeAt < 0)
                freeAt = i;
        }
        if (mine >= MAX_TEXTURES_PER_OWNER || freeAt < 0)
            return 0;
        Texture &t = textures_[freeAt];
        t.used = true;
        t.owner = owner;
        t.generation = (t.generation + 1) & 0xFFFFFF;
        t.width = width;
        t.height = height;
        t.bytes = bytes;
        t.native = native;
        ownerBytes_[owner] += bytes;
        totalBytes_ += bytes;
        return Handle(freeAt, t.generation);
    }

    const Texture *FindTexture(int owner, int handle) const
    {
        int i = Index(handle);
        if (i < 0 || i >= MAX_TEXTURES || !textures_[i].used || textures_[i].owner != owner
            || textures_[i].generation != Generation(handle))
            return NULL;
        return &textures_[i];
    }

    const Texture *TextureForDraw(const Command &c) const
    {
        return FindTexture(c.owner, c.resource);
    }

    // the native to destroy, or NULL when the handle is not the script's
    void *ReleaseTexture(int owner, int handle)
    {
        if (!FindTexture(owner, handle))
            return NULL;
        Texture &t = textures_[Index(handle)];
        void *native = t.native;
        ownerBytes_[owner] -= t.bytes;
        totalBytes_ -= t.bytes;
        t.used = false;
        t.native = NULL;
        return native;
    }

    // a script that stopped (error, end, reload, reset): its fonts go, and its textures' natives come back to be
    // destroyed (up to max; the rest stay listed for the next call)
    int ReleaseOwner(int owner, void **natives, int max)
    {
        DropOwnerCommands(owner);
        for (int i = 0; i < MAX_FONTS; ++i)
            if (fonts_[i].used && fonts_[i].owner == owner)
                fonts_[i].used = false;
        int n = 0;
        for (int i = 0; i < MAX_TEXTURES && n < max; ++i)
            if (textures_[i].used && textures_[i].owner == owner)
                natives[n++] = ReleaseTexture(owner, Handle(i, textures_[i].generation));
        return n;
    }

    size_t OwnerBytes(int owner) const
    {
        return ValidOwner(owner) ? ownerBytes_[owner] : 0;
    }

    size_t TotalBytes() const
    {
        return totalBytes_;
    }

    // fonts and textures still held: 0 once every script is gone (the host tests' leak counter)
    int LiveResources() const
    {
        int n = 0;
        for (int i = 0; i < MAX_FONTS; ++i)
            n += fonts_[i].used;
        for (int i = 0; i < MAX_TEXTURES; ++i)
            n += textures_[i].used;
        return n;
    }

private:
    static bool ValidOwner(int owner)
    {
        return owner > 0 && owner < MAX_OWNERS;
    }

    static int Handle(int index, unsigned generation)
    {
        return (int)(((generation & 0xFFFFFF) << 8) | (unsigned)(index + 1));
    }

    static int Index(int handle)
    {
        return (int)((unsigned)handle & 0xFF) - 1;
    }

    static unsigned Generation(int handle)
    {
        return ((unsigned)handle >> 8) & 0xFFFFFF;
    }

    // a slot in the frame being built, with text bytes when textLen >= 0
    Command *Next(int owner, int textLen)
    {
        int b = building_;
        if (!ValidOwner(owner) || count_[b] >= MAX_COMMANDS || perOwner_[owner] >= MAX_COMMANDS_PER_OWNER
            || (textLen >= 0 && textUsed_[b] + textLen + 1 > TEXT_POOL))
        {
            ++dropped_;
            return NULL;
        }
        Command *c = &commands_[b][count_[b]++];
        memset(c, 0, sizeof(*c));
        c->owner = owner;
        c->textAt = -1;
        if (textLen >= 0)
        {
            c->textAt = textUsed_[b];
            textUsed_[b] += textLen + 1;
        }
        ++perOwner_[owner];
        return c;
    }

    Command commands_[2][MAX_COMMANDS];
    char text_[2][TEXT_POOL];
    int count_[2], textUsed_[2];
    int building_;
    int perOwner_[MAX_OWNERS];
    Font fonts_[MAX_FONTS];
    Texture textures_[MAX_TEXTURES];
    size_t ownerBytes_[MAX_OWNERS];
    size_t totalBytes_;
    unsigned dropped_;
};

}  // namespace moon_render
