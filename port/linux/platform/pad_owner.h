// v1.1.0 (56) P06: the scripts' pad buttons (00E1 numbering, Pad.cpp's PortScriptPadSet) held per source.
// Standard C++98 + __atomic builtins (tests/cpp/test_native_actions.cpp runs it as it is).
//
// Up to v55 one bit mask held them for everyone: the overlay's ACTION_DOWN cleared it all (nativeScriptPad(-1)), so
// the keyboard's SPACE -> Cross and the sniper toggle's R1 had to re-assert themselves after every new touch, and a
// source letting a button go let it go for all. Now every source owns its own mask; what CPad::Update sees is their OR.
// Releasing one source (a cancelled gesture, the keyboard closing) leaves the others' buttons held.
#pragma once

namespace pad_owner
{

enum Owner
{
    OWNER_OVERLAY = 0,   // the touch overlay's own buttons, its menus, DYOM's camera pad (nativeScriptPad, as v55)
    OWNER_KEYBOARD = 1,  // EngineKeyHold: SPACE -> Cross, ENTER/F -> Triangle, Y/N -> D-pad
    OWNER_SNIPER = 2,    // Toggle Scope Sniper's R1
    OWNER_GAMEPAD = 3,   // a physical gamepad's Y mirrored for 00E1(0, 15)
    OWNER_SHORTCUT = 4,  // floating shortcuts
    OWNER_LUA = 5,       // MoonLoader touch buttons
    OWNER_COUNT = 6
};

class Owners
{
public:
    Owners()
    {
        for (int i = 0; i < OWNER_COUNT; i++)
            masks_[i] = 0;
    }

    void Set(int owner, int button, bool down)
    {
        if (owner < 0 || owner >= OWNER_COUNT || button < 0 || button > 31)
            return;
        if (down)
            __atomic_fetch_or(&masks_[owner], 1u << button, __ATOMIC_RELAXED);
        else
            __atomic_fetch_and(&masks_[owner], ~(1u << button), __ATOMIC_RELAXED);
    }

    void Release(int owner)
    {
        if (owner >= 0 && owner < OWNER_COUNT)
            __atomic_store_n(&masks_[owner], 0u, __ATOMIC_RELAXED);
    }

    void ReleaseAll()
    {
        for (int i = 0; i < OWNER_COUNT; i++)
            __atomic_store_n(&masks_[i], 0u, __ATOMIC_RELAXED);
    }

    unsigned Held() const
    {
        unsigned held = 0;
        for (int i = 0; i < OWNER_COUNT; i++)
            held |= __atomic_load_n(&masks_[i], __ATOMIC_RELAXED);
        return held;
    }

    unsigned HeldBy(int owner) const
    {
        return owner >= 0 && owner < OWNER_COUNT ? __atomic_load_n(&masks_[owner], __ATOMIC_RELAXED) : 0u;
    }

private:
    unsigned masks_[OWNER_COUNT];
};

}  // namespace pad_owner
