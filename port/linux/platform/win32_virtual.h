// v1.1.0 (56) P02: a virtual user32.dll for CLEO scripts that read the keyboard through Windows, the way a PC script
// does it: 0AA2 LOAD_DYNAMIC_LIBRARY "user32.dll", 0AA4 GET_DYNAMIC_LIBRARY_PROCEDURE "GetAsyncKeyState", then
// 0AA7 CALL_FUNCTION_RETURN with pop 0 (the Win32 API is __stdcall: the function pops its arguments).
//
// Three keyboard functions are answered from key_state.h (cleo_input.cpp):
//   GetAsyncKeyState(vk)  SHORT: bit 15 set while the key is down. Bit 0 ("pressed since the last call") is 0, as
//                         Windows documents it as not to be relied on. The SHORT is sign-extended to the 32-bit
//                         result (0xFFFF8000 down), so a test of the high bit, of nonzero and of below 0 all hold
//   GetKeyState(vk)       the same high bit; the toggle bit (bit 0, Caps Lock and the like) is 0: not tracked
//   GetKeyboardState(buf) 256 bytes, 0x80 for a key down, 0 otherwise; TRUE, or FALSE when the buffer is not 256
//                         writable bytes of script memory
// A key is asked with the calling script's latch (key_state.h IsDownFor), as its 0AB0 is.
//
// EOL 67 also exposes the CLEO 4.4 script ABI version query and a monotonic 32-bit millisecond timer.
// These are fixed native callbacks. No plugin file is opened or mapped.
// Any other library is not loaded (cleo.cpp stops the script and says why, as before v56); any other function of
// this one is not found (0AA4 answers 0 and false, as GetProcAddress does). Nothing is faked as loaded.
// The addresses are synthetic ones in a window the PC bridge does not use (pc_compat_bridge.h: the image ends at
// 0x01000000, the heap starts at 0x50000000). Standard C++98 (tests/cpp/test_win32_input.cpp).
#pragma once

#include <stdint.h>
#include <string.h>

namespace win32_virtual
{

const uint32_t kUser32 = 0x4E000000u;  // the module handle 0AA2 gives
const uint32_t kGetAsyncKeyState = 0x4E000010u;
const uint32_t kGetKeyState = 0x4E000020u;
const uint32_t kGetKeyboardState = 0x4E000030u;
const uint32_t kCleo = 0x4E000100u;
const uint32_t kCleoVersion = 0x4E000110u;
const uint32_t kKernel32 = 0x4E000200u;
const uint32_t kTickCount = 0x4E000210u;
const uint32_t kModLoader = 0x4E000300u;
const uint32_t kLoaderVersion = 0x4E000310u;
const uint32_t kMoonLoader = 0x4E000400u;

// Mod Loader 0.2.4 GetLoaderVersion: cdecl, three one-byte output parameters.
// Only bridge-resolved writable bytes are passed here. No partial update.
inline bool LoaderVersion(uint8_t *major, uint8_t *minor, uint8_t *patch)
{
    if (!major || !minor || !patch) return false;
    *major = 0;
    *minor = 2;
    *patch = 4;
    return true;
}
// The compatibility target of the script interface, not a claim that all PC plugins exist.
const uint32_t kScriptAbi = 0x04040000u;
inline uint32_t TickMillis(uint64_t ns) { return (uint32_t)(ns / 1000000u); }
const uint32_t kWindowEnd = 0x4E001000u;
const int kKeyboardStateBytes = 256;
const uint32_t kKeyDown = 0xFFFF8000u;  // (SHORT)0x8000, sign-extended
const uint8_t kKeyboardDown = 0x80;

inline char Lower(char c)
{
    return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
}

inline bool SameNoCase(const char *a, const char *b)
{
    for (; *a && *b; a++, b++)
        if (Lower(*a) != Lower(*b))
            return false;
    return *a == *b;
}

// 0AA2: the handle of a library this build has, 0 for any other. LoadLibrary's name rules: case is ignored, a name
// without an extension gets ".dll", a path's folders do not matter
inline uint32_t LibraryHandle(const char *name)
{
    if (!name)
        return 0;
    const char *base = name;
    for (const char *p = name; *p; p++)
        if (*p == '\\' || *p == '/')
            base = p + 1;
    if (SameNoCase(base, "user32.dll") || SameNoCase(base, "user32"))
        return kUser32;
    if (SameNoCase(base, "modloader.asi")) return kModLoader;
    if (SameNoCase(base, "moonloader.asi")) return kMoonLoader;
    if (SameNoCase(base, "CLEO.asi"))
        return kCleo;
    if (SameNoCase(base, "kernel32.dll") || SameNoCase(base, "kernel32"))
        return kKernel32;
    return 0;
}

// 0AA4: a function of a library this build gave (case matters, as for GetProcAddress); 0 when it has no such one
inline uint32_t ProcAddress(uint32_t library, const char *name)
{
    if (!name)
        return 0;
    if (library == kModLoader)
        return !strcmp(name, "GetLoaderVersion") ? kLoaderVersion : 0;
    if (library == kCleo)
        return (!strcmp(name, "_CLEO_GetVersion@0") || !strcmp(name, "CLEO_GetVersion")) ? kCleoVersion : 0;
    if (library == kKernel32)
        return !strcmp(name, "GetTickCount") ? kTickCount : 0;
    if (library != kUser32)
        return 0;
    if (strcmp(name, "GetAsyncKeyState") == 0)
        return kGetAsyncKeyState;
    if (strcmp(name, "GetKeyState") == 0)
        return kGetKeyState;
    if (strcmp(name, "GetKeyboardState") == 0)
        return kGetKeyboardState;
    return 0;
}

inline bool IsLibrary(uint32_t handle)
{
    return handle == kUser32 || handle == kCleo || handle == kKernel32 || handle == kModLoader || handle == kMoonLoader;
}

inline bool InWindow(uint32_t address)
{
    return address >= kUser32 && address < kWindowEnd;
}

// a virtual key operand as the Win32 functions take it (an int; only its low byte names the key)
inline int KeyOf(uint32_t argument)
{
    return (int)(argument & 0xFF);
}

inline uint32_t KeyState(bool down)
{
    return down ? kKeyDown : 0;
}

typedef bool (*VkDown)(int vk, void *ctx);

// GetKeyboardState's 256 bytes
inline void FillKeyboardState(uint8_t *out, VkDown down, void *ctx)
{
    out[0] = 0;
    for (int vk = 1; vk < kKeyboardStateBytes; vk++)
        out[vk] = down && down(vk, ctx) ? kKeyboardDown : 0;
}

}  // namespace win32_virtual
