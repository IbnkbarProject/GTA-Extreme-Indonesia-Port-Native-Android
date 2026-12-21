// A finger on the game's own menus (the title menu, the pause menu and their screens), as the PC mouse drives them.
// The touch overlay (TouchControlsView) sends what the finger did; the game thread then moves
// FrontEndMenuManager.WinMousePosX/Y and holds the left button the way the PC menu code reads a mouse
// (Frontend_PC.cpp's CMenuManager::UserInput):
//  - an entry is hovered only once the cursor has moved between two frames (oldMousePos != MousePos), and the move
//    shows one frame late, since UserInput copies WinMousePos to MousePos at its end;
//  - an entry is picked on the left button's JustUp while it is hovered;
//  - a slider follows the held button (MouseInBounds ..._UP / ..._DN, set each frame by the draw code).
// So a tap first moves the cursor, waits two frames for the hover, then presses the button for two frames and lets
// it go. A sideways drag moves the cursor, waits the same two frames, then holds the button until the finger lifts.
// Standard C++ only: host-tested.
#pragma once

namespace menutouch {

enum Action
{
    HOVER = 0,       // the finger is down, or moving without a drag: the cursor goes there
    DRAG_BEGIN = 1,  // the finger moved sideways past the slop: hold the button (a slider follows)
    CLICK = 2,       // the finger lifted without a drag: pick what is under it
    RELEASE = 3,     // the finger lifted after a drag: let the button go
    CANCEL = 4       // the menu closed or the touch was lost: let everything go at once
};

const int kQueueSize = 32;
const int kHoverFrames = 2;  // frames between a cursor move and the button, for the hover to register
const int kClickFrames = 2;  // frames the button is held for a tap

enum Phase
{
    IDLE,             // the button is up; the next queued event may run
    WAIT_THEN_PRESS,  // a tap: the cursor moved, the hover registers, then PRESS
    PRESS,            // a tap's button, kClickFrames frames
    AFTER_PRESS,      // one frame up, so the game sees JustUp
    WAIT_THEN_HOLD,   // a drag: the cursor moved, the slider's bounds settle, then HOLD
    HOLD              // a drag's button, until RELEASE
};

struct Event
{
    int action;
    float x, y;  // 0 to 1 across the view
};

struct State
{
    Event queue[kQueueSize];
    int head, count;
    int phase;
    int left;          // frames left in the phase
    bool haveMove;     // a cursor move to apply at the next step
    float moveX, moveY;
    unsigned long frames;  // frames since the last touch, for hiding the cursor sprite
};

// Phase 7G: what a screen change drops: the queued taps, the drag's phase and the move. The frame count since the last
// touch is left alone, so a finger stays the menus' input across screens (7F's Reset here put the PC arrow back on
// every menu change)
inline void ClearQueue(State &s)
{
    s.head = s.count = 0;
    s.phase = IDLE;
    s.left = 0;
    s.haveMove = false;
    s.moveX = s.moveY = 0.0f;
}

inline void Reset(State &s)
{
    ClearQueue(s);
    s.frames = 1000000;
}

// Phase 7G: which pointer last drove the menus. A touch makes it TOUCH until a real mouse moves (osw_linux.cpp's
// PortMenuMouseMoved); clearing the queue never changes it
enum Source
{
    SOURCE_NONE = 0,
    SOURCE_TOUCH = 1,
    SOURCE_MOUSE = 2
};

inline int NextSource(int current, bool touched, bool mouseMoved)
{
    if (mouseMoved)
        return SOURCE_MOUSE;
    if (touched)
        return SOURCE_TOUCH;
    return current;
}

// On Android the OS arrow follows the physical mouse even over a
// translucent View. Relative camera input must never re-enable the PC sprite.
inline int MenuSource(int source, bool touched, bool moved, bool androidPointer)
{
    return androidPointer ? SOURCE_TOUCH : NextSource(source, touched, moved);
}

inline bool RowHit(float x, float y, float top, float bottom, float anchor, float width,
                   float padding, int alignment, float screen)
{
    if (y < top || y >= bottom) return false;
    float half = width * 0.5f;
    if (half < 2 * padding) half = 2 * padding;
    if (half > screen * 0.32f) half = screen * 0.32f;
    float left = alignment < 0 ? anchor : alignment > 0 ? anchor - 2 * half : anchor - half;
    float right = alignment < 0 ? screen - anchor : left + 2 * half;
    if (alignment < 0 && right < anchor + width) right = anchor + width;
    return x >= left - padding && x <= right + padding;
}

// Phase 7H: how far a tap is from a row's text, to pick the nearest of the rows whose bands overlap. The band runs from
// the text's top (the row's y) MENU_OPTION_HOVER_HEIGHT (26) down and the text is about 20 tall, so its middle is 10
// of the band's 26 from the top, not the band's middle (that would put a tap on a pack's name as near the row above)
#define PORT_MENU_TEXT_MIDDLE (10.0f / 26.0f)

inline float RowDistance(float y, float top, float bottom)
{
    float middle = top + (bottom - top) * PORT_MENU_TEXT_MIDDLE;
    return y > middle ? y - middle : middle - y;
}

inline float Clamp01(float v)
{
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

// The finger's place in the game's own resolution: the menu code works in RsGlobal.screenWidth x screenHeight
// pixels, whatever size the Android view is
inline void ToScreen(float fx, float fy, int width, int height, int *x, int *y)
{
    fx = Clamp01(fx);
    fy = Clamp01(fy);
    int px = (int)(fx * (float)width + 0.5f);
    int py = (int)(fy * (float)height + 0.5f);
    if (px > width - 1)
        px = width - 1;
    if (py > height - 1)
        py = height - 1;
    // the PC menu treats 0 as "no mouse yet" (UserInput tests oldMousePosX && oldMousePosY)
    *x = px < 1 ? 1 : px;
    *y = py < 1 ? 1 : py;
}

// From the overlay's thread, under the caller's lock. A hover replaces a waiting hover, so a fast drag never builds
// a backlog; CANCEL lets everything go
inline void Push(State &s, int action, float x, float y)
{
    s.frames = 0;
    if (action == CANCEL)
    {
        s.head = s.count = 0;
        s.haveMove = false;
        s.phase = IDLE;
        s.left = 0;
        return;
    }
    if (action == HOVER)
    {
        if (s.count > 0)
        {
            Event &last = s.queue[(s.head + s.count - 1) % kQueueSize];
            if (last.action == HOVER)
            {
                last.x = x;
                last.y = y;
                return;
            }
        }
        else
        {
            // nothing queued ahead of it: the cursor follows at the next frame (a hover, a slider's drag)
            s.haveMove = true;
            s.moveX = x;
            s.moveY = y;
            return;
        }
    }
    if (s.count == kQueueSize)
    {
        // full (a stalled game thread): the oldest goes
        s.head = (s.head + 1) % kQueueSize;
        s.count--;
    }
    Event &e = s.queue[(s.head + s.count) % kQueueSize];
    e.action = action;
    e.x = x;
    e.y = y;
    s.count++;
}

// Once a frame on the game thread, under the caller's lock. *setPos: move the cursor to *x, *y. Returns the left
// button as the game should read it this frame
inline bool Step(State &s, int width, int height, bool *setPos, int *x, int *y)
{
    *setPos = false;
    if (s.frames < 1000000)
        s.frames++;
    if (s.haveMove)
    {
        ToScreen(s.moveX, s.moveY, width, height, x, y);
        *setPos = true;
        s.haveMove = false;
    }
    switch (s.phase)
    {
    case WAIT_THEN_PRESS:
        if (--s.left <= 0)
        {
            s.phase = PRESS;
            s.left = kClickFrames;
        }
        return false;
    case PRESS:
        if (--s.left <= 0)
            s.phase = AFTER_PRESS;
        return true;
    case AFTER_PRESS:
        s.phase = IDLE;
        return false;
    case WAIT_THEN_HOLD:
        if (--s.left <= 0)
            s.phase = HOLD;
        return false;
    default:
        break;
    }

    // IDLE or HOLD: the next queued event
    if (s.count > 0)
    {
        Event e = s.queue[s.head];
        s.head = (s.head + 1) % kQueueSize;
        s.count--;
        switch (e.action)
        {
        case HOVER:
            ToScreen(e.x, e.y, width, height, x, y);
            *setPos = true;
            break;
        case DRAG_BEGIN:
            ToScreen(e.x, e.y, width, height, x, y);
            *setPos = true;
            s.phase = WAIT_THEN_HOLD;
            s.left = kHoverFrames;
            return false;
        case CLICK:
            ToScreen(e.x, e.y, width, height, x, y);
            *setPos = true;
            s.phase = WAIT_THEN_PRESS;
            s.left = kHoverFrames;
            return false;
        case RELEASE:
            s.phase = IDLE;
            return false;
        }
    }
    return s.phase == HOLD;
}

// The finger touched the menu within the last few frames: the PC mouse pointer is not drawn for a finger
inline bool RecentlyTouched(const State &s)
{
    return s.frames < 1000000;
}

}  // namespace menutouch
