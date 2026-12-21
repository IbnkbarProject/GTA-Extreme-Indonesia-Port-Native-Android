// The PC 1.0 memory and call bridge for CLEO scripts (0A8C, 0A8D, 0A96-0A98,
// 0A9F, 0AA5-0AA8, 0AC6-0AC9, 0ADE and the string commands that take a
// pointer). A script on the PC holds 32-bit addresses; here it holds synthetic
// ones (SVAs) that this module maps to host memory, checking the bounds of
// every access:
//
//   0x00400000-0x00FFFFFF  the PC image: only the verified globals in
//                          pc_compat_game.cpp's table
//   0x50000000-0x5FFFFFFF  0AC8's allocations
//   0x60000000-0x63FFFFFF  CTheScripts::ScriptSpace, byte for byte
//   0x64000000-0x6FFFFFFF  other script memory and text, mapped on demand
//                          (a .cs script's code and locals, the mission
//                          locals, the loaded GXT text)
//   0x71000000-0x73FFFFFF  the ped, vehicle and object pools' slots at the
//                          PC's strides, so a script's pointer arithmetic
//                          works
//   0x74000000-0x7FFFFFFF  proxies for other objects (a script, a pool, a
//                          clump, an animation hierarchy, a matrix array)
//
// The address arithmetic, the bounds and the logging are here, with no game
// headers, so they can be tested on their own; pc_compat_game.cpp registers
// what the game has (fields, globals, functions).
#pragma once

#include <stddef.h>
#include <stdint.h>

#define PCB_IMAGE_BASE 0x00400000u
#define PCB_IMAGE_END 0x01000000u
#define PCB_HEAP_BASE 0x50000000u
#define PCB_HEAP_END 0x60000000u
#define PCB_SCRIPT_SPACE 0x60000000u
#define PCB_SCRIPT_SPACE_END 0x64000000u
#define PCB_REGION_BASE 0x64000000u
#define PCB_REGION_END 0x70000000u
#define PCB_POOL_BASE 0x71000000u
#define PCB_POOL_WINDOW 0x01000000u
#define PCB_HANDLE_BASE 0x74000000u
#define PCB_HANDLE_WINDOW 0x00010000u
#define PCB_HANDLE_END 0x80000000u

#define PCB_MAX_ALLOCATION (4u * 1024u * 1024u)
#define PCB_MAX_HEAP (32u * 1024u * 1024u)

// who owns an allocation or a mapping: a script (its CRunningScript), whose
// end frees them; NULL for the game's own memory, kept until the reset
typedef const void *PcbOwner;

enum
{
    PCB_POOL_PED,
    PCB_POOL_VEHICLE,
    PCB_POOL_OBJECT,
    PCB_NUM_POOLS
};

// A kind of proxied object. Offsets are the PC struct's; the functions see the
// host object and say false for an offset that is not one of the verified
// fields (the access is then logged as unmapped).
struct PcbKind
{
    const char *name;
    uint32_t pcSize;  // offsets at or past it are refused (0: no limit, the read function checks)
    // still the object that was handed out (owner: what it was reached from)
    bool (*valid)(void *host, const void *owner);
    bool (*read)(void *host, const void *owner, uint32_t offset, int size, uint32_t *value);
    bool (*write)(void *host, const void *owner, uint32_t offset, int size, uint32_t value);
    // host bytes for [offset, offset + *length): *length is cut to what the
    // field range holds; NULL if the offset is not in a plain byte range
    void *(*resolve)(void *host, const void *owner, uint32_t offset, uint32_t *length, bool write);
};

// a pool: its slots at the PC's stride, read through a kind
struct PcbPool
{
    const char *name;
    uint32_t pcStride;
    int kind;                          // from PcBridgeAddKind
    int (*count)();                    // the host pool's size
    void *(*at)(int slot);             // NULL when the slot is free
    int (*slotOf)(const void *host);   // -1 when not in the pool
};

// A verified PC global: [address, address + size). Offsets are from address.
struct PcbGlobal
{
    uint32_t address;
    uint32_t size;
    const char *name;
    bool (*read)(uint32_t offset, int size, uint32_t *value);
    bool (*write)(uint32_t offset, int size, uint32_t value);  // NULL: read-only
};

// A verified PC function. args are in C order (CLEO lists them in push order,
// the last C argument first; PcBridgeCall gets them already reversed).
typedef bool (*PcbNative)(uint32_t thisAddress, const uint32_t *args, int count, uint32_t *result);
// v1.0.1: a method's thisAddress when any object may be this (a CPed's GetBonePosition): the function checks it
#define PCB_ANY_THIS 0xFFFFFFFFu

// ---- set-up ----------------------------------------------------------------

typedef void (*PcbLogFunction)(const char *line);
void PcBridgeSetLog(PcbLogFunction log);  // default: stderr
void PcBridgeLog(const char *line);        // a line to the same place (the game side's notes)
int PcBridgeAddKind(const PcbKind *kind);  // the kind's id; the struct must outlive the bridge
void PcBridgeSetPool(int pool, const PcbPool *ops);
void PcBridgeAddGlobal(const PcbGlobal *global);
void PcBridgeAddNative(uint32_t address, bool method, uint32_t thisAddress, int count, PcbNative function,
                       const char *name);
// v1.1.0 (56) P02: a __stdcall function (win32_virtual.h's): the script's pop is 0, as the function pops
void PcBridgeAddStdcallNative(uint32_t address, int count, PcbNative function, const char *name);
void PcBridgeMapScriptSpace(uint8_t *base, uint32_t size);

// the script and the command offset that logged lines name
void PcBridgeSetSite(const char *script, uint32_t offset);

// ---- 0AC8 / 0AC9 -----------------------------------------------------------

// 0 when the size is 0 or over the caps
uint32_t PcBridgeAlloc(uint32_t size, PcbOwner owner);
// Resolve a CLEO local-array expression relative to a mapped 0AC7 locals base, inside this script's 0AC8 only.
void *PcBridgeLocalArray(PcbOwner owner, const void *locals, uint32_t base, int32_t index, unsigned width);
bool PcBridgeFree(uint32_t address);

// ---- host memory -----------------------------------------------------------

// Maps host bytes to an address in the region window. The same host range for
// the same owner gets its address back. valid, when given, is asked before
// every access (a GXT block that may have been reloaded).
typedef bool (*PcbRegionCheck)(const void *host, uint32_t size);
uint32_t PcBridgeMap(void *host, uint32_t size, bool writable, PcbOwner owner, PcbRegionCheck valid = NULL);
// the address of a host byte in the heap, ScriptSpace or a mapped region; 0 if none
uint32_t PcBridgeHostToAddress(const void *host);

// a proxy's address for an object of a kind (offset 0), reused for the same object; 0 for NULL
uint32_t PcBridgeProxy(int kind, void *host, const void *owner);
// the object behind a proxy's address of that kind, if it's still valid (offset must be 0)
void *PcBridgeProxyObject(uint32_t address, int kind, const void **owner = NULL);
// a pool slot's address, 0 if the object is not in that pool
uint32_t PcBridgePoolAddress(int pool, const void *host);
// v1.0.1: the object at a slot's address (its offset 0), NULL for a free slot or any other address
void *PcBridgePoolObject(uint32_t address, int pool);
uint32_t PcBridgePoolBase(int pool);

// ---- what the commands use -------------------------------------------------

// 1, 2 or 4 bytes, little-endian. False, with *value 0, when nothing is mapped
// there (logged once a site).
bool PcBridgeRead(uint32_t address, int size, uint32_t *value);
bool PcBridgeWrite(uint32_t address, int size, uint32_t value);
// Host bytes for [address, address + *length), *length cut to what the
// mapping holds from address; NULL when nothing plain is mapped there.
void *PcBridgeResolve(uint32_t address, uint32_t *length, bool write);
// Copies a 0-terminated string (cut to capacity - 1); false (and "") when the
// address is not readable memory.
bool PcBridgeReadString(uint32_t address, char *out, int capacity);
// Calls a verified function. False (result 0) when the address is not one, or
// the shape differs from the verified one.
bool PcBridgeCall(uint32_t address, bool method, uint32_t thisAddress, const uint32_t *args, int count, int pop,
                  uint32_t *result);

// ---- ending ----------------------------------------------------------------

void PcBridgeResetOwner(PcbOwner owner);  // a script ended
void PcBridgeResetAll();                  // a new game: every allocation and mapping

// ---- for tests and the log -------------------------------------------------

uint32_t PcBridgeHeapUsed();
int PcBridgeAllocationCount();
int PcBridgeRegionCount();
int PcBridgeProxyCount();
