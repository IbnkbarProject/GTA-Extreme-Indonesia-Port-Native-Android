// The address side of the PC 1.0 bridge: see pc_compat_bridge.h. No game
// headers here; pc_compat_game.cpp registers what the game has.
#include "pc_compat_bridge.h"
#include "port_log.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <map>
#include <set>
#include <string>
#include <vector>

namespace {

const uint32_t kGap = 16;  // bytes left unmapped after each block, so an overrun is caught
const int kMaxKinds = 32;
const int kMaxLinesPerSite = 16;
const int kHandleCount = (int)((PCB_HANDLE_END - PCB_HANDLE_BASE) / PCB_HANDLE_WINDOW);

struct Block
{
    uint32_t size;
    uint8_t *host;
    std::vector<uint8_t> data;  // the heap's own bytes
    bool writable;
    PcbOwner owner;
    PcbRegionCheck valid;
};

typedef std::map<uint32_t, Block> BlockMap;

struct Handle
{
    int kind;
    void *host;
    const void *owner;
    bool used;
};

struct HandleKey
{
    int kind;
    void *host;
    const void *owner;
    bool operator<(const HandleKey &other) const
    {
        if (kind != other.kind)
            return kind < other.kind;
        if (host != other.host)
            return host < other.host;
        return owner < other.owner;
    }
};

struct Native
{
    bool method;
    uint32_t thisAddress;
    int count;
    PcbNative function;
    const char *name;
    bool calleePops;  // v1.1.0 (56) P02: __stdcall (the Win32 API): the function pops its arguments
};

PcbLogFunction gLog;
const PcbKind *gKinds[kMaxKinds];
int gKindCount;
const PcbPool *gPools[PCB_NUM_POOLS];
std::vector<PcbGlobal> gGlobals;  // sorted by address
std::map<uint32_t, Native> gNatives;
uint8_t *gScriptSpace;
uint32_t gScriptSpaceSize;

BlockMap gHeap;
BlockMap gRegions;
uint32_t gHeapUsed;

std::vector<Handle> gHandles;
std::map<HandleKey, int> gHandleIndex;
int gHandleCursor;

char gSiteScript[48] = "?";
uint32_t gSiteOffset;
std::set<std::string> gLogged;
std::map<std::string, int> gLinesPerSite;

void Line(const char *format, ...)
{
    char line[512];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    if (gLog)
        gLog(line);
    else
        PortLogf("", "%s", line);
}

// once per what, address and site, and at most kMaxLinesPerSite lines a site
void Report(const char *what, uint32_t address, int size)
{
    char key[160];
    snprintf(key, sizeof(key), "%s|%08X|%d|%s|%X", what, (unsigned)address, size, gSiteScript, (unsigned)gSiteOffset);
    if (!gLogged.insert(key).second)
        return;
    char site[96];
    snprintf(site, sizeof(site), "%s|%X", gSiteScript, (unsigned)gSiteOffset);
    int &lines = gLinesPerSite[site];
    lines++;
    if (lines > kMaxLinesPerSite)
        return;
    if (lines == kMaxLinesPerSite)
    {
        Line("[pcbridge] %s+0x%X: more addresses at this site, not shown", gSiteScript, (unsigned)gSiteOffset);
        return;
    }
    Line("[pcbridge] %s 0x%08X size=%d script=%s+0x%X", what, (unsigned)address, size, gSiteScript,
         (unsigned)gSiteOffset);
}

uint32_t Align16(uint64_t value)
{
    return (uint32_t)((value + 15) & ~(uint64_t)15);
}

// first fit between the blocks, each followed by kGap unmapped bytes
uint32_t Place(const BlockMap &blocks, uint32_t base, uint32_t end, uint32_t size)
{
    uint64_t need = Align16(size ? size : 1);
    uint64_t at = base;
    for (BlockMap::const_iterator it = blocks.begin(); it != blocks.end(); ++it)
    {
        if (at + need + kGap <= it->first)
            return (uint32_t)at;
        at = Align16((uint64_t)it->first + it->second.size) + kGap;
    }
    if (at + need <= end)
        return (uint32_t)at;
    return 0;
}

Block *Find(BlockMap &blocks, uint32_t address, uint32_t *start)
{
    BlockMap::iterator it = blocks.upper_bound(address);
    if (it == blocks.begin())
        return NULL;
    --it;
    if (address - it->first >= it->second.size)
        return NULL;
    *start = it->first;
    return &it->second;
}

const PcbGlobal *FindGlobal(uint32_t address)
{
    size_t low = 0, high = gGlobals.size();
    while (low < high)
    {
        size_t mid = (low + high) / 2;
        if (gGlobals[mid].address + gGlobals[mid].size <= address)
            low = mid + 1;
        else
            high = mid;
    }
    if (low < gGlobals.size() && gGlobals[low].address <= address &&
        address < gGlobals[low].address + gGlobals[low].size)
        return &gGlobals[low];
    return NULL;
}

enum Fault
{
    FAULT_NONE,
    FAULT_UNMAPPED,
    FAULT_BOUNDS,
    FAULT_STALE,
    FAULT_READ_ONLY
};

// plain memory: the heap, ScriptSpace and the mapped regions
uint8_t *Plain(uint32_t address, uint32_t *length, bool write, Fault *fault)
{
    *fault = FAULT_NONE;
    uint32_t start = 0;
    Block *block = NULL;
    uint8_t *base = NULL;
    uint32_t size = 0;
    bool writable = true;
    if (address >= PCB_HEAP_BASE && address < PCB_HEAP_END)
    {
        block = Find(gHeap, address, &start);
    }
    else if (address >= PCB_SCRIPT_SPACE && address < PCB_SCRIPT_SPACE_END)
    {
        if (gScriptSpace && address - PCB_SCRIPT_SPACE < gScriptSpaceSize)
        {
            start = PCB_SCRIPT_SPACE;
            base = gScriptSpace;
            size = gScriptSpaceSize;
        }
    }
    else if (address >= PCB_REGION_BASE && address < PCB_REGION_END)
    {
        block = Find(gRegions, address, &start);
        if (block && block->valid && !block->valid(block->host, block->size))
        {
            *fault = FAULT_STALE;
            return NULL;
        }
    }
    else
    {
        return NULL;
    }
    if (block)
    {
        base = block->host;
        size = block->size;
        writable = block->writable;
    }
    if (!base)
    {
        *fault = FAULT_UNMAPPED;
        return NULL;
    }
    if (write && !writable)
    {
        *fault = FAULT_READ_ONLY;
        return NULL;
    }
    uint32_t offset = address - start;
    uint32_t left = size - offset;
    if (*length > left)
        *length = left;
    return base + offset;
}

// a pool slot or a proxy: the kind, the object and the offset in it
bool Proxy(uint32_t address, const PcbKind **kind, void **host, const void **owner, uint32_t *offset, Fault *fault)
{
    *fault = FAULT_UNMAPPED;
    if (address >= PCB_POOL_BASE && address < PCB_POOL_BASE + PCB_NUM_POOLS * PCB_POOL_WINDOW)
    {
        int pool = (int)((address - PCB_POOL_BASE) / PCB_POOL_WINDOW);
        const PcbPool *ops = gPools[pool];
        if (!ops || ops->pcStride == 0)
            return false;
        uint32_t within = (address - PCB_POOL_BASE) % PCB_POOL_WINDOW;
        int slot = (int)(within / ops->pcStride);
        if (slot >= ops->count())
            return false;
        void *object = ops->at(slot);
        if (!object)
        {
            *fault = FAULT_STALE;
            return false;
        }
        if (ops->kind < 0 || ops->kind >= gKindCount)
            return false;
        *kind = gKinds[ops->kind];
        *host = object;
        *owner = NULL;
        *offset = within % ops->pcStride;
        return true;
    }
    if (address >= PCB_HANDLE_BASE && address < PCB_HANDLE_END)
    {
        int index = (int)((address - PCB_HANDLE_BASE) / PCB_HANDLE_WINDOW);
        if (index >= (int)gHandles.size() || !gHandles[index].used)
            return false;
        const Handle &handle = gHandles[index];
        const PcbKind *k = gKinds[handle.kind];
        if (k->valid && !k->valid(handle.host, handle.owner))
        {
            *fault = FAULT_STALE;
            return false;
        }
        *kind = k;
        *host = handle.host;
        *owner = handle.owner;
        *offset = (address - PCB_HANDLE_BASE) % PCB_HANDLE_WINDOW;
        return true;
    }
    return false;
}

void ReportFault(Fault fault, const char *access, uint32_t address, int size)
{
    char what[48];
    const char *kind = fault == FAULT_BOUNDS      ? "out of bounds"
                       : fault == FAULT_STALE     ? "stale"
                       : fault == FAULT_READ_ONLY ? "refused"
                                                  : "unmapped";
    snprintf(what, sizeof(what), "%s %s", kind, access);
    Report(what, address, size);
}

uint32_t LoadLittle(const uint8_t *bytes, int size)
{
    uint32_t value = 0;
    for (int i = size - 1; i >= 0; i--)
        value = (value << 8) | bytes[i];
    return value;
}

void StoreLittle(uint8_t *bytes, int size, uint32_t value)
{
    for (int i = 0; i < size; i++)
        bytes[i] = (uint8_t)(value >> (8 * i));
}

bool ValidSize(int size)
{
    return size == 1 || size == 2 || size == 4;
}

void DropHandle(int index)
{
    Handle &handle = gHandles[index];
    if (!handle.used)
        return;
    HandleKey key = {handle.kind, handle.host, handle.owner};
    gHandleIndex.erase(key);
    handle.used = false;
}

}  // namespace

// ---- set-up ----------------------------------------------------------------

void PcBridgeSetLog(PcbLogFunction log)
{
    gLog = log;
}

void PcBridgeLog(const char *line)
{
    Line("%s", line);
}

int PcBridgeAddKind(const PcbKind *kind)
{
    if (gKindCount >= kMaxKinds)
        return -1;
    gKinds[gKindCount] = kind;
    return gKindCount++;
}

void PcBridgeSetPool(int pool, const PcbPool *ops)
{
    if (pool >= 0 && pool < PCB_NUM_POOLS)
        gPools[pool] = ops;
}

void PcBridgeAddGlobal(const PcbGlobal *global)
{
    std::vector<PcbGlobal>::iterator at = gGlobals.begin();
    while (at != gGlobals.end() && at->address < global->address)
        ++at;
    gGlobals.insert(at, *global);
}

void PcBridgeAddNative(uint32_t address, bool method, uint32_t thisAddress, int count, PcbNative function,
                       const char *name)
{
    Native native = {method, thisAddress, count, function, name, false};
    gNatives[address] = native;
}

void PcBridgeAddStdcallNative(uint32_t address, int count, PcbNative function, const char *name)
{
    Native native = {false, 0, count, function, name, true};
    gNatives[address] = native;
}

void PcBridgeMapScriptSpace(uint8_t *base, uint32_t size)
{
    gScriptSpace = base;
    gScriptSpaceSize = size < PCB_SCRIPT_SPACE_END - PCB_SCRIPT_SPACE ? size : PCB_SCRIPT_SPACE_END - PCB_SCRIPT_SPACE;
}

void PcBridgeSetSite(const char *script, uint32_t offset)
{
    snprintf(gSiteScript, sizeof(gSiteScript), "%s", script ? script : "?");
    gSiteOffset = offset;
}

// ---- 0AC8 / 0AC9 -----------------------------------------------------------

uint32_t PcBridgeAlloc(uint32_t size, PcbOwner owner)
{
    if (size == 0 || size > PCB_MAX_ALLOCATION || gHeapUsed + size > PCB_MAX_HEAP)
    {
        Report("refused ALLOC", size, (int)size);
        return 0;
    }
    uint32_t address = Place(gHeap, PCB_HEAP_BASE, PCB_HEAP_END, size);
    if (!address)
    {
        Report("refused ALLOC", size, (int)size);
        return 0;
    }
    Block &block = gHeap[address];
    block.size = size;
    block.data.assign(size, 0);
    block.host = &block.data[0];
    block.writable = true;
    block.owner = owner;
    block.valid = NULL;
    gHeapUsed += size;
    return address;
}

void *PcBridgeLocalArray(PcbOwner owner, const void *locals, uint32_t base, int32_t index, unsigned width)
{
    if (!owner || !locals || (width != 1 && width != 2 && width != 4)) return NULL;
    // RZL calculates (allocation - address_of_local_0) / 4. Keep the signed index
    // intact, and never form a host pointer from it or allow address wraparound.
    for (BlockMap::iterator it = gRegions.begin(); it != gRegions.end(); ++it)
    {
        const Block &mapping = it->second;
        if (mapping.owner != owner || mapping.host != locals || !mapping.writable) continue;
        const int64_t target = (int64_t)it->first + 4 * ((int64_t)base + (int64_t)index * width);
        if (target < PCB_HEAP_BASE || target >= PCB_HEAP_END) return NULL;
        uint32_t start = 0;
        Block *block = Find(gHeap, (uint32_t)target, &start);
        if (!block || block->owner != owner || !block->writable) return NULL;
        uint32_t offset = (uint32_t)target - start;
        if ((offset & 3u) || block->size - offset < 4u * width) return NULL;
        return block->host + offset;
    }
    return NULL;
}

bool PcBridgeFree(uint32_t address)
{
    BlockMap::iterator it = gHeap.find(address);
    if (it == gHeap.end())
    {
        Report("bad FREE", address, 0);
        return false;
    }
    gHeapUsed -= it->second.size;
    gHeap.erase(it);
    return true;
}

// ---- host memory -----------------------------------------------------------

uint32_t PcBridgeMap(void *host, uint32_t size, bool writable, PcbOwner owner, PcbRegionCheck valid)
{
    if (!host || size == 0)
        return 0;
    for (BlockMap::iterator it = gRegions.begin(); it != gRegions.end(); ++it)
    {
        Block &block = it->second;
        if (block.host == host && block.size == size && block.owner == owner)
        {
            block.writable = writable;
            block.valid = valid;
            return it->first;
        }
    }
    uint32_t address = Place(gRegions, PCB_REGION_BASE, PCB_REGION_END, size);
    if (!address)
    {
        Report("refused MAP", 0, (int)size);
        return 0;
    }
    Block &block = gRegions[address];
    block.size = size;
    block.host = (uint8_t *)host;
    block.writable = writable;
    block.owner = owner;
    block.valid = valid;
    return address;
}

uint32_t PcBridgeHostToAddress(const void *host)
{
    const uint8_t *at = (const uint8_t *)host;
    if (!at)
        return 0;
    if (gScriptSpace && at >= gScriptSpace && at < gScriptSpace + gScriptSpaceSize)
        return PCB_SCRIPT_SPACE + (uint32_t)(at - gScriptSpace);
    for (BlockMap::iterator it = gHeap.begin(); it != gHeap.end(); ++it)
        if (at >= it->second.host && at < it->second.host + it->second.size)
            return it->first + (uint32_t)(at - it->second.host);
    for (BlockMap::iterator it = gRegions.begin(); it != gRegions.end(); ++it)
        if (at >= it->second.host && at < it->second.host + it->second.size &&
            (!it->second.valid || it->second.valid(it->second.host, it->second.size)))
            return it->first + (uint32_t)(at - it->second.host);
    return 0;
}

uint32_t PcBridgeProxy(int kind, void *host, const void *owner)
{
    if (!host || kind < 0 || kind >= gKindCount)
        return 0;
    if (gHandles.empty())
        gHandles.resize((size_t)kHandleCount);
    HandleKey key = {kind, host, owner};
    std::map<HandleKey, int>::iterator found = gHandleIndex.find(key);
    if (found != gHandleIndex.end())
        return PCB_HANDLE_BASE + (uint32_t)found->second * PCB_HANDLE_WINDOW;

    for (int pass = 0; pass < 2; pass++)
    {
        for (int n = 0; n < kHandleCount; n++)
        {
            int index = (gHandleCursor + n) % kHandleCount;
            if (gHandles[index].used)
                continue;
            Handle &handle = gHandles[index];
            handle.kind = kind;
            handle.host = host;
            handle.owner = owner;
            handle.used = true;
            gHandleIndex[key] = index;
            gHandleCursor = (index + 1) % kHandleCount;
            return PCB_HANDLE_BASE + (uint32_t)index * PCB_HANDLE_WINDOW;
        }
        // full: let go of the ones whose objects are gone
        for (int index = 0; index < kHandleCount; index++)
        {
            const PcbKind *k = gKinds[gHandles[index].kind];
            if (gHandles[index].used && k->valid && !k->valid(gHandles[index].host, gHandles[index].owner))
                DropHandle(index);
        }
    }
    Report("refused PROXY", 0, 0);
    return 0;
}

void *PcBridgeProxyObject(uint32_t address, int kind, const void **owner)
{
    const PcbKind *k = NULL;
    void *host = NULL;
    const void *from = NULL;
    uint32_t offset = 0;
    Fault fault;
    if (!Proxy(address, &k, &host, &from, &offset, &fault) || offset != 0 || kind < 0 || kind >= gKindCount ||
        k != gKinds[kind])
        return NULL;
    if (owner)
        *owner = from;
    return host;
}

uint32_t PcBridgePoolAddress(int pool, const void *host)
{
    if (pool < 0 || pool >= PCB_NUM_POOLS || !gPools[pool] || !host)
        return 0;
    int slot = gPools[pool]->slotOf(host);
    if (slot < 0 || (uint64_t)(slot + 1) * gPools[pool]->pcStride > PCB_POOL_WINDOW)
        return 0;
    return PCB_POOL_BASE + (uint32_t)pool * PCB_POOL_WINDOW + (uint32_t)slot * gPools[pool]->pcStride;
}

// v1.0.1: the object at a pool slot's address (offset 0 of the slot only), NULL for a free slot or anything else
void *PcBridgePoolObject(uint32_t address, int pool)
{
    if (pool < 0 || pool >= PCB_NUM_POOLS || !gPools[pool] || gPools[pool]->pcStride == 0)
        return NULL;
    uint32_t base = PCB_POOL_BASE + (uint32_t)pool * PCB_POOL_WINDOW;
    if (address < base || address >= base + PCB_POOL_WINDOW)
        return NULL;
    uint32_t within = address - base;
    if (within % gPools[pool]->pcStride != 0)
        return NULL;
    int slot = (int)(within / gPools[pool]->pcStride);
    if (slot >= gPools[pool]->count())
        return NULL;
    return gPools[pool]->at(slot);
}

uint32_t PcBridgePoolBase(int pool)
{
    if (pool < 0 || pool >= PCB_NUM_POOLS || !gPools[pool])
        return 0;
    return PCB_POOL_BASE + (uint32_t)pool * PCB_POOL_WINDOW;
}

// ---- what the commands use -------------------------------------------------

bool PcBridgeRead(uint32_t address, int size, uint32_t *value)
{
    *value = 0;
    if (!ValidSize(size))
    {
        Report("unmapped READ", address, size);
        return false;
    }
    Fault fault = FAULT_UNMAPPED;
    uint32_t length = (uint32_t)size;
    uint8_t *bytes = Plain(address, &length, false, &fault);
    if (bytes)
    {
        if (length < (uint32_t)size)
        {
            ReportFault(FAULT_BOUNDS, "READ", address, size);
            return false;
        }
        *value = LoadLittle(bytes, size);
        return true;
    }
    if (fault == FAULT_NONE)
    {
        const PcbKind *kind;
        void *host;
        const void *owner;
        uint32_t offset;
        if (Proxy(address, &kind, &host, &owner, &offset, &fault))
        {
            if (kind->pcSize && offset + (uint32_t)size > kind->pcSize)
                fault = FAULT_BOUNDS;
            else if (kind->read && kind->read(host, owner, offset, size, value))
                return true;
            else
            {
                uint32_t want = (uint32_t)size;
                uint8_t *field = kind->resolve ? (uint8_t *)kind->resolve(host, owner, offset, &want, false) : NULL;
                if (field && want >= (uint32_t)size)
                {
                    *value = LoadLittle(field, size);
                    return true;
                }
                *value = 0;
                fault = FAULT_UNMAPPED;
            }
        }
        else if (address >= PCB_IMAGE_BASE && address < PCB_IMAGE_END)
        {
            const PcbGlobal *global = FindGlobal(address);
            if (global && address + (uint32_t)size <= global->address + global->size && global->read &&
                global->read(address - global->address, size, value))
                return true;
            *value = 0;
            fault = FAULT_UNMAPPED;
        }
    }
    ReportFault(fault, "READ", address, size);
    return false;
}

bool PcBridgeWrite(uint32_t address, int size, uint32_t value)
{
    if (!ValidSize(size))
    {
        Report("unmapped WRITE", address, size);
        return false;
    }
    Fault fault = FAULT_UNMAPPED;
    uint32_t length = (uint32_t)size;
    uint8_t *bytes = Plain(address, &length, true, &fault);
    if (bytes)
    {
        if (length < (uint32_t)size)
        {
            ReportFault(FAULT_BOUNDS, "WRITE", address, size);
            return false;
        }
        StoreLittle(bytes, size, value);
        return true;
    }
    if (fault == FAULT_NONE)
    {
        const PcbKind *kind;
        void *host;
        const void *owner;
        uint32_t offset;
        if (Proxy(address, &kind, &host, &owner, &offset, &fault))
        {
            if (kind->pcSize && offset + (uint32_t)size > kind->pcSize)
                fault = FAULT_BOUNDS;
            else if (kind->write && kind->write(host, owner, offset, size, value))
                return true;
            else
            {
                uint32_t want = (uint32_t)size;
                uint8_t *field = kind->resolve ? (uint8_t *)kind->resolve(host, owner, offset, &want, true) : NULL;
                if (field && want >= (uint32_t)size)
                {
                    StoreLittle(field, size, value);
                    return true;
                }
                fault = FAULT_UNMAPPED;
            }
        }
        else if (address >= PCB_IMAGE_BASE && address < PCB_IMAGE_END)
        {
            const PcbGlobal *global = FindGlobal(address);
            if (global && address + (uint32_t)size <= global->address + global->size)
            {
                if (!global->write)
                    fault = FAULT_READ_ONLY;
                else if (global->write(address - global->address, size, value))
                    return true;
            }
        }
    }
    ReportFault(fault, "WRITE", address, size);
    return false;
}

void *PcBridgeResolve(uint32_t address, uint32_t *length, bool write)
{
    Fault fault = FAULT_UNMAPPED;
    uint32_t wanted = *length;
    uint8_t *bytes = Plain(address, length, write, &fault);
    if (bytes)
        return bytes;
    if (fault == FAULT_NONE)
    {
        const PcbKind *kind;
        void *host;
        const void *owner;
        uint32_t offset;
        if (Proxy(address, &kind, &host, &owner, &offset, &fault) && kind->resolve)
        {
            *length = wanted;
            void *field = kind->resolve(host, owner, offset, length, write);
            if (field)
                return field;
            fault = FAULT_UNMAPPED;
        }
    }
    *length = 0;
    ReportFault(fault, write ? "WRITE" : "READ", address, (int)wanted);
    return NULL;
}

bool PcBridgeReadString(uint32_t address, char *out, int capacity)
{
    if (capacity <= 0)
        return false;
    out[0] = 0;
    uint32_t length = (uint32_t)capacity - 1;
    const char *text = (const char *)PcBridgeResolve(address, &length, false);
    if (!text)
        return false;
    uint32_t n = 0;
    while (n < length && text[n])
    {
        out[n] = text[n];
        n++;
    }
    out[n] = 0;
    return true;
}

bool PcBridgeCall(uint32_t address, bool method, uint32_t thisAddress, const uint32_t *args, int count, int pop,
                  uint32_t *result)
{
    *result = 0;
    std::map<uint32_t, Native>::iterator it = gNatives.find(address);
    if (it == gNatives.end())
    {
        // v1.0.3 (v52): pure-bitop inline x86 helpers inside a CLEO script's own code buffer
        // (turn_indicators2.1.cs @SHR_0Ah / @AND_3FFh for CLinkAddress region/index unpacking)
        if (method && count == 0 && pop == 0)
        {
            uint32_t avail = 9;
            const uint8_t *code = (const uint8_t *)PcBridgeResolve(address, &avail, false);
            static const uint8_t kShr10[6] = {0xC1, 0xE9, 0x0A, 0x89, 0xC8, 0xC3};
            static const uint8_t kAnd3FF[9] = {0x81, 0xE1, 0xFF, 0x03, 0x00, 0x00, 0x89, 0xC8, 0xC3};
            if (code && avail >= sizeof(kShr10) && memcmp(code, kShr10, sizeof(kShr10)) == 0)
            {
                *result = thisAddress >> 10;
                return true;
            }
            if (code && avail >= sizeof(kAnd3FF) && memcmp(code, kAnd3FF, sizeof(kAnd3FF)) == 0)
            {
                *result = thisAddress & 0x3FFu;
                return true;
            }
        }
        Report("unmapped CALL", address, count);
        return false;
    }
    const Native &native = it->second;
    // the verified shape: cdecl pops its arguments, thiscall and stdcall none
    int wantedPop = native.method || native.calleePops ? 0 : native.count;
    if (native.method != method || native.count != count || pop != wantedPop ||
        (native.method && native.thisAddress != PCB_ANY_THIS && native.thisAddress != thisAddress))
    {
        char what[96];
        snprintf(what, sizeof(what), "unverified CALL %s (this 0x%08X pop %d)", native.name, (unsigned)thisAddress,
                 pop);
        Report(what, address, count);
        return false;
    }
    return native.function(thisAddress, args, count, result);
}

// ---- ending ----------------------------------------------------------------

void PcBridgeResetOwner(PcbOwner owner)
{
    if (!owner)
        return;
    for (BlockMap::iterator it = gHeap.begin(); it != gHeap.end();)
    {
        BlockMap::iterator next = it;
        ++next;
        if (it->second.owner == owner)
        {
            gHeapUsed -= it->second.size;
            gHeap.erase(it);
        }
        it = next;
    }
    for (BlockMap::iterator it = gRegions.begin(); it != gRegions.end();)
    {
        BlockMap::iterator next = it;
        ++next;
        if (it->second.owner == owner)
            gRegions.erase(it);
        it = next;
    }
    for (int index = 0; index < (int)gHandles.size(); index++)
        if (gHandles[index].used && (gHandles[index].owner == owner || gHandles[index].host == owner))
            DropHandle(index);
}

void PcBridgeResetAll()
{
    gHeap.clear();
    gRegions.clear();
    gHeapUsed = 0;
    for (int index = 0; index < (int)gHandles.size(); index++)
        gHandles[index].used = false;
    gHandleIndex.clear();
    gHandleCursor = 0;
}

// ---- for tests and the log -------------------------------------------------

uint32_t PcBridgeHeapUsed()
{
    return gHeapUsed;
}

int PcBridgeAllocationCount()
{
    return (int)gHeap.size();
}

int PcBridgeRegionCount()
{
    return (int)gRegions.size();
}

int PcBridgeProxyCount()
{
    return (int)gHandleIndex.size();
}
