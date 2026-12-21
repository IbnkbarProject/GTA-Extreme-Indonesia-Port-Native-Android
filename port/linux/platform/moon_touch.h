// v1.1.0 (55) P10: the gtaind.* touch buttons of the Lua scripts (C++98, no game headers, host-tested). A script adds
// a button (or an invisible touch area, the widgets' backend); the Android overlay (LuaTouchButtons.java, TouchControlsView) draws the
// visible ones from Snapshot and sends presses, moves and releases back by handle. The registry is not locked itself:
// moonloader.cpp holds one mutex around every call (UI thread events, game thread Lua).
//
// Never a stuck press: a lost pointer (ACTION_CANCEL), a pause or lost focus, a suspension (DYOM typing, HUD editor,
// sniper scope, cutscene, menus), a hidden or removed button and a stopped script all release what is held, and a
// release always counts once.
#pragma once
#include <string.h>
#include <stdio.h>

namespace moon_touch {

enum
{
    MAX_BUTTONS = 32,
    MAX_PER_OWNER = 16,
    LABEL = 24
};

struct Button
{
    bool used;
    int owner;
    unsigned generation;
    float x, y, w, h;  // 0..1 of the screen
    float opacity;     // 0.1..1
    bool visible, toggle, on, area;
    char label[LABEL];
    bool held;
    unsigned presses, releases, takenPresses, takenReleases;
    float touchX, touchY;  // the finger, 0..1 of the button, while held
};

inline float Clamp(float v, float lo, float hi)
{
    if (!(v == v))
        return lo;
    return v < lo ? lo : v > hi ? hi : v;
}

class Registry
{
public:
    Registry()
    {
        Clear();
    }

    void Clear()
    {
        memset(buttons_, 0, sizeof(buttons_));
        changes_ = 1;
        suspended_ = 0;
    }

    // a button (area: invisible, for widgets); 0 when the script has 16 or the table is full
    int Add(int owner, float x, float y, float w, float h, const char *label, bool toggle, bool area)
    {
        if (owner <= 0)
            return 0;
        int mine = 0, freeAt = -1;
        for (int i = 0; i < MAX_BUTTONS; ++i)
        {
            if (buttons_[i].used && buttons_[i].owner == owner)
                ++mine;
            else if (!buttons_[i].used && freeAt < 0)
                freeAt = i;
        }
        if (mine >= MAX_PER_OWNER || freeAt < 0)
            return 0;
        Button &b = buttons_[freeAt];
        unsigned generation = (b.generation + 1) & 0xFFFFFF;
        memset(&b, 0, sizeof(b));
        b.used = true;
        b.owner = owner;
        b.generation = generation;
        b.opacity = 0.8f;
        b.visible = true;
        b.toggle = toggle;
        b.area = area;
        Place(b, x, y, w, h);
        SetText(b, label);
        Changed();
        return Handle(freeAt, generation);
    }

    bool SetPosition(int owner, int handle, float x, float y)
    {
        Button *b = Mine(owner, handle);
        if (!b)
            return false;
        Place(*b, x, y, b->w, b->h);
        Changed();
        return true;
    }

    bool SetSize(int owner, int handle, float w, float h)
    {
        Button *b = Mine(owner, handle);
        if (!b)
            return false;
        Place(*b, b->x, b->y, w, h);
        Changed();
        return true;
    }

    bool SetOpacity(int owner, int handle, float opacity)
    {
        Button *b = Mine(owner, handle);
        if (!b)
            return false;
        b->opacity = Clamp(opacity, 0.1f, 1.0f);
        Changed();
        return true;
    }

    bool SetLabel(int owner, int handle, const char *label)
    {
        Button *b = Mine(owner, handle);
        if (!b)
            return false;
        SetText(*b, label);
        Changed();
        return true;
    }

    // hidden: no longer drawn or pressable, and what it held is released
    bool SetVisible(int owner, int handle, bool visible)
    {
        Button *b = Mine(owner, handle);
        if (!b)
            return false;
        if (!visible)
            Lift(*b);
        b->visible = visible;
        Changed();
        return true;
    }

    bool SetToggle(int owner, int handle, bool on)
    {
        Button *b = Mine(owner, handle);
        if (!b || !b->toggle)
            return false;
        b->on = on;
        Changed();
        return true;
    }

    bool Remove(int owner, int handle)
    {
        Button *b = Mine(owner, handle);
        if (!b)
            return false;
        b->used = false;
        b->held = false;
        Changed();
        return true;
    }

    // a stopped script: every button of it goes
    int RemoveOwner(int owner)
    {
        int n = 0;
        for (int i = 0; i < MAX_BUTTONS; ++i)
            if (buttons_[i].used && buttons_[i].owner == owner)
            {
                buttons_[i].used = false;
                buttons_[i].held = false;
                ++n;
            }
        if (n)
            Changed();
        return n;
    }

    // ---- from the overlay (UI thread) ----
    // a press on a button of the last snapshot; refused when it is gone, hidden or everything is suspended
    bool Press(int handle, float x, float y)
    {
        Button *b = Any(handle);
        if (!b || !b->visible || suspended_ || b->held)
            return false;
        b->held = true;
        b->presses++;
        b->touchX = Clamp(x, 0, 1);
        b->touchY = Clamp(y, 0, 1);
        if (b->toggle)
        {
            b->on = !b->on;
            Changed();
        }
        return true;
    }

    bool Move(int handle, float x, float y)
    {
        Button *b = Any(handle);
        if (!b || !b->held)
            return false;
        b->touchX = Clamp(x, 0, 1);
        b->touchY = Clamp(y, 0, 1);
        return true;
    }

    // a lifted or lost finger (ACTION_UP, ACTION_POINTER_UP, ACTION_CANCEL)
    bool Release(int handle)
    {
        Button *b = Any(handle);
        if (!b || !b->held)
            return false;
        Lift(*b);
        return true;
    }

    // pause, lost focus, the overlay hidden: every held button is released once
    int ReleaseAll()
    {
        int n = 0;
        for (int i = 0; i < MAX_BUTTONS; ++i)
            if (buttons_[i].used && buttons_[i].held)
            {
                Lift(buttons_[i]);
                ++n;
            }
        return n;
    }

    // DYOM typing, the HUD editor, the sniper scope, a cutscene, a menu (a mask of reasons): nothing is shown or
    // pressable while any is set, and what was held is released at once
    void Suspend(unsigned mask)
    {
        if (mask && !suspended_)
            ReleaseAll();
        if (mask != suspended_)
        {
            suspended_ = mask;
            Changed();
        }
    }

    unsigned Suspended() const
    {
        return suspended_;
    }

    // ---- for the script (game thread) ----
    bool Held(int owner, int handle) const
    {
        const Button *b = MineConst(owner, handle);
        return b && b->held && !suspended_;
    }

    // a press since the script last asked (each press is seen once)
    bool TakePress(int owner, int handle)
    {
        Button *b = Mine(owner, handle);
        if (!b || b->takenPresses == b->presses)
            return false;
        b->takenPresses++;
        return true;
    }

    bool TakeRelease(int owner, int handle)
    {
        Button *b = Mine(owner, handle);
        if (!b || b->takenReleases == b->releases)
            return false;
        b->takenReleases++;
        return true;
    }

    bool On(int owner, int handle) const
    {
        const Button *b = MineConst(owner, handle);
        return b && b->on;
    }

    // the finger in the button (0..1) while held
    bool Touch(int owner, int handle, float *x, float *y) const
    {
        const Button *b = MineConst(owner, handle);
        if (!b || !b->held || suspended_)
            return false;
        *x = b->touchX;
        *y = b->touchY;
        return true;
    }

    bool Exists(int owner, int handle) const
    {
        return MineConst(owner, handle) != NULL;
    }

    // ---- the overlay's view ----
    unsigned Changes() const
    {
        return changes_;
    }

    // "<changes>\n" then per shown button "handle\tx\ty\tw\th\topacity\ttoggle\ton\tarea\tlabel\n"; nothing but the
    // first line while suspended. Returns the length, or -1 when cap is too small.
    int Snapshot(char *out, int cap) const
    {
        int n = snprintf(out, cap, "%u\n", changes_);
        if (n < 0 || n >= cap)
            return -1;
        if (suspended_)
            return n;
        for (int i = 0; i < MAX_BUTTONS; ++i)
        {
            const Button &b = buttons_[i];
            if (!b.used || !b.visible)
                continue;
            int m = snprintf(out + n, cap - n, "%d\t%.4f\t%.4f\t%.4f\t%.4f\t%.2f\t%d\t%d\t%d\t%s\n",
                             Handle(i, b.generation), b.x, b.y, b.w, b.h, b.opacity, b.toggle ? 1 : 0, b.on ? 1 : 0,
                             b.area ? 1 : 0, b.label);
            if (m < 0 || m >= cap - n)
                return -1;
            n += m;
        }
        return n;
    }

    int Live() const
    {
        int n = 0;
        for (int i = 0; i < MAX_BUTTONS; ++i)
            n += buttons_[i].used;
        return n;
    }

    int HeldCount() const
    {
        int n = 0;
        for (int i = 0; i < MAX_BUTTONS; ++i)
            n += buttons_[i].used && buttons_[i].held;
        return n;
    }

private:
    static int Handle(int index, unsigned generation)
    {
        return (int)(((generation & 0xFFFFFF) << 8) | (unsigned)(index + 1));
    }

    Button *Any(int handle)
    {
        int i = (int)((unsigned)handle & 0xFF) - 1;
        if (i < 0 || i >= MAX_BUTTONS || !buttons_[i].used || buttons_[i].generation != (((unsigned)handle >> 8) & 0xFFFFFF))
            return NULL;
        return &buttons_[i];
    }

    Button *Mine(int owner, int handle)
    {
        Button *b = Any(handle);
        return b && b->owner == owner ? b : NULL;
    }

    const Button *MineConst(int owner, int handle) const
    {
        return const_cast<Registry *>(this)->Mine(owner, handle);
    }

    static void Place(Button &b, float x, float y, float w, float h)
    {
        b.w = Clamp(w, 0.02f, 1.0f);
        b.h = Clamp(h, 0.02f, 1.0f);
        b.x = Clamp(x, 0.0f, 1.0f - b.w);
        b.y = Clamp(y, 0.0f, 1.0f - b.h);
    }

    static void SetText(Button &b, const char *label)
    {
        size_t n = 0;
        // one line of printable text: the snapshot is tab and newline separated
        for (; label && label[n] && n < LABEL - 1; ++n)
            b.label[n] = (unsigned char)label[n] < 32 ? ' ' : label[n];
        b.label[n] = 0;
    }

    void Lift(Button &b)
    {
        if (b.held)
        {
            b.held = false;
            b.releases++;
        }
    }

    void Changed()
    {
        if (++changes_ == 0)
            changes_ = 1;
    }

    Button buttons_[MAX_BUTTONS];
    unsigned changes_;
    unsigned suspended_;
};

}  // namespace moon_touch
