// See limits.h.
#include "limits.h"

#include "platform.h"

#include "Core/Pools.h"
#include "Renderer/Streaming.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>

// the compat header renames these to the port's own; this file is not the game
#undef fopen
#undef fclose
#undef fgets

namespace {

int gPedPool = NUM_PEDS;
int gVehiclePool = NUM_VEHICLES;
const int kObjectFloor = 700;
int gObjectPool = kObjectFloor;
unsigned int gStreamingMemory;  // bytes; 0 keeps the game's value
std::string gStreamingFrom;     // the file whose StreamingMemory line won (the last one read)
std::string gReading;           // the file ReadFile is reading
bool gReadAny;

void Log(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    fputs("[limits] ", stderr);
    vfprintf(stderr, format, args);
    fputc('\n', stderr);
    va_end(args);
}

std::string NormaliseKey(const char *key)
{
    std::string out;
    for (const char *p = key; *p; p++)
    {
        unsigned char c = (unsigned char)*p;
        if (c == ' ' || c == '\t' || c == '_' || c == '-')
            continue;
        out.push_back((char)tolower(c));
    }
    return out;
}

bool ParseInt(const char *text, int *out)
{
    while (*text == ' ' || *text == '\t')
        text++;
    char *end = NULL;
    long value = strtol(text, &end, 0);
    if (end == text)
        return false;
    while (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n')
        end++;
    if (*end && *end != ';' && *end != '#')
        return false;
    *out = (int)value;
    return true;
}

int Clamp(int value, int low, int high)
{
    if (value < low)
        return low;
    if (value > high)
        return high;
    return value;
}

void ApplyKey(const std::string &key, const char *value)
{
    int number = 0;
    if (!ParseInt(value, &number))
    {
        Log("%s: value '%s' is not a number; ignored", key.c_str(), value);
        return;
    }

    if (key == "pedpool" || key == "peds" || key == "maxpeds")
    {
        int wanted = Clamp(number, NUM_PEDS, NUM_PEDS_MAX);
        if (wanted != number)
            Log("PedPool %d is outside %d..%d, using %d", number, NUM_PEDS, NUM_PEDS_MAX, wanted);
        gPedPool = wanted;
    }
    else if (key == "vehiclepool" || key == "vehicles" || key == "maxvehicles")
    {
        int wanted = Clamp(number, NUM_VEHICLES, NUM_VEHICLES_MAX);
        if (wanted != number)
            Log("VehiclePool %d is outside %d..%d, using %d", number, NUM_VEHICLES, NUM_VEHICLES_MAX, wanted);
        gVehiclePool = wanted;
    }
    else if (key == "objectpool" || key == "objects" || key == "maxobjects")
    {
        int wanted = Clamp(number, kObjectFloor, NUM_OBJECTS_MAX);
        if (wanted != number)
            Log("ObjectPool %d is outside %d..%d, using %d", number, kObjectFloor, NUM_OBJECTS_MAX, wanted);
        gObjectPool = wanted;
    }
    else if (key == "streamingmemory" || key == "streamingmemorymb" || key == "memory")
    {
        int wanted = Clamp(number, 24, 512);
        if (wanted != number)
            Log("StreamingMemory %d MB is outside 24..512, using %d", number, wanted);
        gStreamingMemory = (unsigned int)wanted * 1024u * 1024u;
        gStreamingFrom = gReading;
    }
    else if (key == "modelids" || key == "vehicleids" || key == "pedids" || key == "objectids" ||
             key == "idlimit" || key == "imglistsize" || key == "colmodelimit")
    {
        Log("%s is not supported by this experimental subset; ignored", key.c_str());
    }
    else
    {
        Log("unknown key '%s'; ignored", key.c_str());
    }
}

void ReadFile(const char *name)
{
    std::string path = ResolvePath(name);
    FILE *file = fopen(path.c_str(), "r");
    if (!file)
        return;

    Log("reading %s", path.c_str());
    gReadAny = true;
    gReading = path;

    char line[1024];
    bool first = true;
    while (fgets(line, sizeof(line), file))
    {
        // a file saved as UTF-8 with a byte-order mark: the first key is still a key
        char *text = line;
        if (first && (unsigned char)text[0] == 0xEF && (unsigned char)text[1] == 0xBB && (unsigned char)text[2] == 0xBF)
            memmove(text, text + 3, strlen(text + 3) + 1);
        first = false;
        char *comment = strpbrk(line, ";#");
        if (comment)
            *comment = 0;

        char *start = line;
        while (*start == ' ' || *start == '\t')
            start++;
        char *equals = strchr(start, '=');
        if (!equals)
            continue;
        *equals = 0;

        char *end = equals - 1;
        while (end >= start && (*end == ' ' || *end == '\t'))
            *end-- = 0;

        std::string key = NormaliseKey(start);
        if (key.empty())
            continue;

        char *value = equals + 1;
        while (*value == ' ' || *value == '\t')
            value++;
        size_t length = strlen(value);
        while (length > 0 && (value[length - 1] == '\r' || value[length - 1] == '\n'))
            value[--length] = 0;

        ApplyKey(key, value);
    }
    fclose(file);
}

}  // namespace

extern "C" int PortLimitPedPool(void)
{
    return gPedPool;
}

extern "C" int PortLimitVehiclePool(void)
{
    return gVehiclePool;
}

extern "C" int PortLimitObjectPool(void)
{
    return gObjectPool;
}

// v1.0.2 (v49): the memory watch (osw_linux.cpp's MemoryTick) lowers the session's streaming budget under critical
// pressure: the game's cap now, and the ceiling a CLEO script's write (pc_compat_game.cpp's StreamingWrite) is held to.
// Never raises it
extern "C" void PortLimitsLowerStreamingMemory(unsigned int bytes)
{
    if (!bytes || bytes >= CStreaming::ms_memoryAvailable)
        return;
    CStreaming::ms_memoryAvailable = bytes;
    if (!gStreamingMemory || bytes < gStreamingMemory)
        gStreamingMemory = bytes;
}

// v1.0.2 (v49): Android Go (the launcher's low_ram, ActivityManager.isLowRamDevice())
extern "C" int PortLimitsLowRamDevice(void)
{
    const char *lowRam = getenv("GTASA_PORT_LOW_RAM");
    return lowRam && strcmp(lowRam, "1") == 0;
}

extern "C" unsigned int PortLimitStreamingMemory(void)
{
    return gStreamingMemory;
}

extern "C" void PortLimitsApplyStreamingMemory(void)
{
    if (!gStreamingMemory)
        return;
    CStreaming::ms_memoryAvailable = gStreamingMemory;
    Log("streaming %u MB applied during initialization", gStreamingMemory / (1024u * 1024u));
}

// The device's RAM as the kernel counts it (MemTotal), in MB; 0 when /proc/meminfo cannot be read. The launcher's
// tiers (GameFolder.defaultStreamingMemory) use the same figure: v1.0.2 (v49) 192 MB on Android Go, 256 MB up to 4 GiB,
// 384 to 5 GiB, 512 from 5 GiB
unsigned int DeviceRamMb()
{
    FILE *file = fopen("/proc/meminfo", "r");
    if (!file)
        return 0;
    char line[128];
    unsigned long kb = 0;
    while (fgets(line, sizeof(line), file))
    {
        if (strncmp(line, "MemTotal:", 9) == 0)
        {
            kb = strtoul(line + 9, NULL, 10);
            break;
        }
    }
    fclose(file);
    return (unsigned int)(kb / 1024);
}

// Phase 7E: the streaming budget in MB the game runs with, from limit_adjuster.ini's (fileMb, 0 for none) and the
// launcher's (GTASA_PORT_STREAMING_MB, launcherMb, 0 for none). The file wins, as before, unless the launcher could not
// write it (override: Android 10's EACCES), when the file is whatever an old launcher or a copied folder left; with no
// file the launcher's is used instead of the game's stock budget, which drops the world's textures. 0: the game's own
int PortLimitsPickStreamingMb(int fileMb, int launcherMb, bool override)
{
    if (launcherMb > 0)
        launcherMb = Clamp(launcherMb, 24, 512);
    if (launcherMb > 0 && (override || fileMb <= 0))
        return launcherMb;
    return fileMb > 0 ? fileMb : 0;
}

void PortLimitsInitialise()
{
    unsigned int ram = DeviceRamMb();
    const char *tier = getenv("GTASA_PORT_DEVICE_TIER_MB");
    Log("device RAM %u MB (%.1f GiB, /proc/meminfo MemTotal)%s; the launcher's tier for it: %s MB", ram,
        ram / 1024.0, PortLimitsLowRamDevice() ? ", Android Go (low-RAM device)" : "", tier && *tier ? tier : "unknown");
    ReadFile("limit_adjuster.ini");
    ReadFile("modloader/limit_adjuster.ini");

    {
        const char *launcher = getenv("GTASA_PORT_STREAMING_MB");
        const char *override = getenv("GTASA_PORT_STREAMING_OVERRIDE");
        int launcherMb = launcher && *launcher ? atoi(launcher) : 0;
        bool forced = override && strcmp(override, "1") == 0;
        int fileMb = (int)(gStreamingMemory / (1024u * 1024u));
        int mb = PortLimitsPickStreamingMb(fileMb, launcherMb, forced);
        if (mb > 0 && mb != fileMb)
        {
            gStreamingMemory = (unsigned int)mb * 1024u * 1024u;
            gStreamingFrom = forced ? "the launcher (limit_adjuster.ini could not be written)"
                                    : "the launcher (no StreamingMemory in limit_adjuster.ini)";
            gReadAny = true;
        }
    }

    if (gStreamingMemory)
    {
        CStreaming::ms_memoryAvailable = gStreamingMemory;
        Log("StreamingMemory %u MB from %s", gStreamingMemory / (1024u * 1024u), gStreamingFrom.c_str());
    }

    Log("buildings %d, ptr singles %d doubles %d, entries %d, dummies %d, tasks %d events %d, "
        "visible 3000 LOD 3000 invisible 300 superLOD 100 RW %d FX 4 MB coronas 256 shadows 128/128 poly 960",
        NUM_BUILDINGS, NUM_PTRNODE_SINGLES, NUM_PTRNODE_DOUBLES, NUM_ENTRYINFONODES, NUM_DUMMIES,
        NUM_TASKS, NUM_EVENTS, NUM_RW_OBJECT_INSTANCES);
    Log("pools: peds %d, vehicles %d, objects %d; streaming %u MB", gPedPool, gVehiclePool, gObjectPool,
        gStreamingMemory ? gStreamingMemory / (1024u * 1024u) : CStreaming::ms_memoryAvailable / (1024u * 1024u));
}
