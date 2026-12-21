#include "pool_controls.h"
// CLEO .cs scripts for the port: see cleo.h. The design follows the PS2
// recompiled port's CLEO layer: a script is a private thread, game commands go
// to the game's own handler, CLEO's extra commands run here, and anything not
// implemented stops that one script with a log line.
#include "cleo.h"
#ifdef __ANDROID__
#include "moonloader.h"
#endif

#include "cleo_audio.h"
#include "cleo_budget.h"
#include "cleo_cheat.h"
#include "cleo_cryptor.h"
#include "cleo_diag.h"
#include "cleo_fs.h"
#include "cleo_ini.h"
#include "cleo_input.h"
#include "cleo_long_write.h"
#include "cleo_text_orphans.h"
#include "cleo_discovery.h"  // v1.1.0 (56) P04: what the scan passed over, and why
#include "input_trace.h"     // v1.1.0 (56) P04: ClockJump
#include "cleo_cheat_trace.h"
#include "cleo_sphere_enum.h"  // v1.1.0 (56) P04-Fix1: 0AE1 / 0AE2 / 0AE3
#include "dyom_typing.h"
#include "cleo_path.h"
#include "modloader.h"
#include "plugin_runtime.h"  // v1.1.0 (55) P05: the launcher's policy before a script starts
#include "win32_virtual.h"  // v1.1.0 (56) P02: the virtual user32.dll
#include "cleo_ext_logic.h"  // v1.1.0 (55) P05b: the CLEO+ / NewOpcodes compatible commands, from default: only
#include "pc_compat_game.h"
#include "platform.h"
#include "port_log.h"
#include "scm_return.h"

extern "C" unsigned int PortScriptPadHeld(void);  // src/Game/Core/Pad.cpp: the touch overlay's held shoulders

#include "Control/cheat.h"
#include "Control/commands.h"
#include "Control/script.h"
extern "C" Int32 *PortCleoArray(CRunningScript *, UInt32, Int32, UInt8);
#include "Core/Camera.h"
#include "Core/Clock.h"
#include "Core/Game.h"
#include "Core/Pools.h"
#include "Vehicles/Heli.h"  // the vehicle pool's slot size on 32-bit targets (Pools.h: CPool<CVehicle, CHeli>)
#include "Core/World.h"
#include "Core/Pad.h"
#include "Core/Timer.h"
#include "Core/player.h"
#include "FrontEnd/Frontend.h"
#include "FrontEnd/Radar.h"
#include "FrontEnd/hud.h"
#include "Renderer/weather.h"
#include "ModelInfo/ModelInfo.h"
#include "ModelInfo/VehicleModelInfo.h"
#include "Objects/CutsceneObject.h"
#include "Peds/copped.h"
#include "Peds/Ped.h"
#include "Peds/PedIntelligence.h"
#include "Peds/PlayerPed.h"
#include "Text/messages.h"
#include "Text/text.h"
#include "Vehicles/Vehicle.h"
#include "Vehicles/handlingMgr.h"

#include <dirent.h>
#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

// the compat header renames these to the port's own; this file is not the game
#undef fopen
#undef fclose
#undef fread
#undef fwrite
#undef fseek
#undef ftell
#undef fgets
#undef fputs
#undef feof
#undef access

// v1.1.0 (55) P05b: the game side of the CLEO+ / NewOpcodes commands (cleo_plus.cpp)
cleo_ext::Engine &PortCleoExtEngine();

namespace {

const int kMaxThreads = 128;
const int kMaxOpenFiles = 12;
const int kMaxCalls = 12;
const int kMaxFileBytes = 4 * 1024 * 1024;
// v1.0.3 (v53): 2500 / 60000 cut Saitama's and cannon.cs's pool scans between a handle's test and its use (the v52
// crash logs); the time budget still ends a frame's CLEO work, and cleo_budget.h never cuts inside an AND/OR block
const int kStepsPerThread = 16000;
const int kStepsPerFrame = 96000;
const int kFrameBudgetMs = 8;
// v1.0.3 (v53): what a thread that is running when the 8 ms run out may still take (one hard ceiling)
const int kAtomicGraceMs = 2;
// What a script that draws the HUD may still take once the budget is spent: it runs every frame, so its one-frame
// sprites and text (038D, 033E, ...) do not blink when other scripts use up the 8 ms
const int kHudGraceMs = 3;
// v1.0.3 (v51): burst ceiling for non-FYP self-decrypting scripts before their first WAIT (0A8C into own code)
const int kDecryptBurstSteps = 200000;
const int kDecryptGraceMs = 6;
const int kSharedVariables = 1024;

struct CallFrame {
    Int32 locals[32];
    UInt8 *returnAddress;
    UInt16 stackDepth;
    UInt16 andOrState;
    Bool8 cmpFlag;
    Bool8 notForLatest;
};

// What CLEO keeps for a script: a .cs one (a Thread), or one of the game's own
// (main.scm, a mission pack's) that used a CLEO command.
struct ScriptState {
    std::string folder;      // a .cs script's own; "" for a game script
    std::string currentDir;  // 0A99; "" is the game's folder
    FILE *files[kMaxOpenFiles];
    int callDepth;
    CallFrame calls[kMaxCalls];
    UInt32 lastPed;
    UInt32 lastVehicle;
    UInt32 lastObject;
    std::vector<int> finds;  // open 0AE6 searches
};

struct Thread : ScriptState {
    bool used;
    bool active;
    bool stop;
    bool targetQueryLogged;  // first 0AD2 per script, never once per frame
    bool announced;  // "running <name>" is in the log
    unsigned int perfSteps;  // commands run since the last [perf] line (PortCleoTopScripts)
    bool drawsHud;  // has drawn a sprite, a rectangle or text: never left out of a frame for the budget
    bool hasWaited;      // v1.0.3 (v51): has executed a WAIT / yielded at least once
    bool selfModified;   // v1.0.3 (v51): wrote into its own bytecode via 0A8C before first WAIT
    char name[40];
    std::string path;
    std::vector<UInt8> code;
    CRunningScript script;
};

struct External : ScriptState {
    char name[SCRIPT_TEXT_LABEL_LENGTH + 1];
    bool parked;
    std::set<UInt32> logged;  // the sites already reported
};

// the script a command runs for
struct Context {
    ScriptState *state;
    Thread *thread;  // NULL for one of the game's own scripts
    const char *name;
};

struct FileSearch {
    std::vector<std::string> names;
    size_t next;
};

struct ScriptFile {
    std::string path;
    std::string folder;
    std::string name;
    bool mission;
};

Thread gThreads[kMaxThreads];
std::vector<ScriptFile> gScripts;
cleo_cheat_trace::Trace gCheatTrace;  // v1.1.0 (55) P01 FIX 3: 0ADC tests, once each
std::vector<std::string> gTextFiles;  // v1.1.0 (55): cleo_text/*.txt the scan met (cleo_text_orphans.h)
cleo_discovery::Report gDiscovery;    // v1.1.0 (56) P04: files the scan passed over (cleo_discovery.h)
std::map<std::string, std::string> gByName;
bool gScanned;
bool gStarted;
CPlayerPed *gLastPlayer;
// v1.0.0 (v41): DYOM's text input loop, seen from the keys its script tests (dyom_typing.h); the game's thread only
PortDyomTypingDetector gDyomTyping;
UInt32 gShared[kSharedVariables];
std::map<CRunningScript *, External *> gExternal;
cleo_ext::Lists gExtLists;  // v1.1.0 (55) P05b: CREATE_LIST and friends, owned by the CLEO thread that made them
std::set<std::pair<const void *, int> > gExtLogged;  // the (script, command) an unsupported line was written for
std::map<int, FileSearch> gFinds;
int gNextFind = 1;
std::set<std::string> gMissingAudio;
int gNextThread;  // where the frame's budget ran out

// the last script command begun, for the crash report (PortCleoCrashContext)
CRunningScript *gTraceScript;
UInt8 *gTracePC;  // just after the opcode
int gTraceOpcode;
UInt32 gTraceFrame;

void Log(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    PortLogv("[cleo] ", format, args);
    va_end(args);
}

bool PathLess(const ScriptFile &a, const ScriptFile &b)
{
    return strcasecmp(a.path.c_str(), b.path.c_str()) < 0;
}

bool EndsWithNoCase(const std::string &text, const char *suffix)
{
    size_t n = strlen(suffix);
    return text.size() >= n && strcasecmp(text.c_str() + text.size() - n, suffix) == 0;
}

std::string Lower(const std::string &text)
{
    std::string out(text);
    for (size_t i = 0; i < out.size(); i++)
        if (out[i] >= 'A' && out[i] <= 'Z')
            out[i] = (char)(out[i] - 'A' + 'a');
    return out;
}

std::string BaseName(const std::string &path)
{
    size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

std::string FolderOf(const std::string &path)
{
    size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? std::string(".") : path.substr(0, slash);
}

std::string WithoutExtension(const std::string &name)
{
    size_t dot = name.find_last_of('.');
    return dot == std::string::npos ? name : name.substr(0, dot);
}

bool ScriptExtension(const std::string &name)
{
    return EndsWithNoCase(name, ".cs") || EndsWithNoCase(name, ".cs3") || EndsWithNoCase(name, ".cs4") ||
           EndsWithNoCase(name, ".csa") || EndsWithNoCase(name, ".csi");
}

void AddScriptFile(const std::string &path)
{
    std::string name = BaseName(path);
    if (!ScriptExtension(name))
        return;
    std::string lower = Lower(path);
    for (size_t i = 0; i < gScripts.size(); i++)
        if (Lower(gScripts[i].path) == lower)
            return;
    // v1.1.0 (55) P05: disabled, unapproved, changed or Safe Mode: not listed, so neither started nor found by name
    if (!PortPluginAllowed("cleo", path))
        return;

    ScriptFile file;
    file.path = path;
    file.folder = FolderOf(path);
    file.name = WithoutExtension(name);
    file.mission = EndsWithNoCase(name, ".cm");
    gScripts.push_back(file);

    std::string key = Lower(BaseName(path));
    if (gByName.find(key) == gByName.end())
        gByName[key] = path;
    std::string stem = Lower(file.name);
    if (gByName.find(stem) == gByName.end())
        gByName[stem] = path;
    if (gByName.find(stem + ".cs") == gByName.end())
        gByName[stem + ".cs"] = path;
    if (gByName.find(stem + ".cs3") == gByName.end())
        gByName[stem + ".cs3"] = path;
    if (gByName.find(stem + ".cs4") == gByName.end())
        gByName[stem + ".cs4"] = path;
}

// packs: folder is modloader/, whose entries the player can switch off
void ScanFolder(const std::string &folder, int depth, bool packs = false)
{
    if (depth > cleo_discovery::kMaxDepth)
    {
        gDiscovery.Note(cleo_discovery::TOO_DEEP, folder, "folders nested deeper than 8 are not scanned");
        return;
    }
    DIR *dir = opendir(folder.c_str());
    if (!dir)
        return;

    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL)
    {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;
        std::string path = folder + "/" + entry->d_name;
        struct stat info;
        if (packs)
        {
            // PC modloader's own folders, then modloader.ini's choice; a file at the root is a mod by its name
            if (entry->d_name[0] == '.')
                continue;
            std::string mod = entry->d_name;
            if (stat(path.c_str(), &info) == 0 && S_ISREG(info.st_mode))
                mod = WithoutExtension(mod);
            if (!PortModLoaderIsModEnabled(mod.c_str()))
            {
                gDiscovery.Note(cleo_discovery::DISABLED_PACK, path, "modloader.ini switches this pack off");
                continue;
            }
        }
        if (stat(path.c_str(), &info) != 0)
            continue;
        if (S_ISDIR(info.st_mode))
        {
            if (strcmp(entry->d_name, ".staging") == 0 || strcmp(entry->d_name, ".installed") == 0 ||
                strcmp(entry->d_name, "mods-removed") == 0)
                continue;
            ScanFolder(path, depth + 1);
        }
        else if (S_ISREG(info.st_mode))
        {
            if (ScriptExtension(entry->d_name))
                AddScriptFile(path);
            else
                gDiscovery.NoteFile(path, entry->d_name);  // v1.1.0 (56) P04: "neon.cs.txt", an archive, ...
            if (!cleo_text::TextStem(path).empty())
                gTextFiles.push_back(path);
        }
    }
    closedir(dir);
}

// v1.1.0 (56) P04: scripts left in the game folder itself (not scanned: CLEO/ and modloader/<mod>/ are)
void ScanGameRoot()
{
    DIR *dir = opendir(".");
    if (!dir)
        return;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL)
    {
        struct stat info;
        if (entry->d_name[0] == '.' || stat(entry->d_name, &info) != 0 || !S_ISREG(info.st_mode))
            continue;
        if (ScriptExtension(entry->d_name))
            gDiscovery.Note(cleo_discovery::GAME_ROOT, entry->d_name,
                            "a script in the game folder is not started: move it to CLEO/");
    }
    closedir(dir);
}

void Scan()
{
    if (gScanned)
        return;
    gScanned = true;

    ScanFolder(ResolvePath("modloader"), 0, true);
    std::string cleo = ResolvePath("CLEO");
    ScanFolder(cleo, 0);
    if (strcasecmp(cleo.c_str(), ResolvePath("cleo").c_str()) != 0)
        ScanFolder(ResolvePath("cleo"), 0);

    std::sort(gScripts.begin(), gScripts.end(), PathLess);

    Log("found %d script%s", (int)gScripts.size(), gScripts.size() == 1 ? "" : "s");
    for (size_t i = 0; i < gScripts.size(); i++)
        Log("  %s", gScripts[i].path.c_str());
    // v1.1.0 (56) P04 (user correction V56 #5): what was passed over and why, so a script missing from the list
    // above is told apart: not on disk, passed over (the reason), refused by the launcher's policy (plugins: lines),
    // or started and then ended or stopped (its own line and runtime_status)
    ScanGameRoot();
    std::map<std::string, std::string> names;
    for (size_t i = 0; i < gScripts.size(); i++)
    {
        std::string key = cleo_discovery::Lower(BaseName(gScripts[i].path));
        std::map<std::string, std::string>::iterator it = names.find(key);
        if (it == names.end())
            names[key] = gScripts[i].path;
        else
            gDiscovery.Note(cleo_discovery::DUPLICATE, gScripts[i].path, "the same name as " + it->second +
                                                                         ": both are started");
    }
    std::vector<std::string> lines = gDiscovery.Lines((int)gScripts.size());
    for (size_t i = 0; i < lines.size(); i++)
        Log("%s", lines[i].c_str());
    // v1.1.0 (55) P01 FIX 2: a mod installed by half (its cleo_text without its script) says so
    std::set<std::string> stems;
    for (size_t i = 0; i < gScripts.size(); i++)
        stems.insert(cleo_text::LowerCopy(gScripts[i].name));
    std::vector<std::string> orphans = cleo_text::Orphans(gTextFiles, stems);
    for (size_t i = 0; i < orphans.size() && i < 16; i++)
        Log("text without script: %s has no %s.cs among the scripts found (the mod's .cs is not installed, or is "
            "in a disabled pack)", orphans[i].c_str(), cleo_text::TextStem(orphans[i]).c_str());
}

// ProcessOneCommand asks this for every command of every script, so it is found
// by its address rather than searched for
Thread *ThreadFor(CRunningScript *script)
{
    uintptr_t at = (uintptr_t)script, first = (uintptr_t)&gThreads[0].script;
    if (at < first || (at - first) / sizeof(Thread) >= (uintptr_t)kMaxThreads)
        return NULL;
    Thread *thread = &gThreads[(at - first) / sizeof(Thread)];
    return &thread->script == script && thread->used && thread->active ? thread : NULL;
}

// closes what a script had open and forgets its calls and settings
void ResetState(ScriptState *state)
{
    for (int i = 0; i < kMaxOpenFiles; i++)
    {
        if (state->files[i])
        {
            fclose(state->files[i]);
            state->files[i] = NULL;
        }
    }
    for (size_t i = 0; i < state->finds.size(); i++)
        gFinds.erase(state->finds[i]);
    state->finds.clear();
    state->currentDir.clear();
    state->callDepth = 0;
    state->lastPed = state->lastVehicle = state->lastObject = 0;
}

External *ExternalFor(CRunningScript *script)
{
    std::map<CRunningScript *, External *>::iterator it = gExternal.find(script);
    if (it != gExternal.end())
        return it->second;
    External *external = new External;
    memset(external->files, 0, sizeof(external->files));
    ResetState(external);
    memcpy(external->name, script->ScriptName, SCRIPT_TEXT_LABEL_LENGTH);
    external->name[SCRIPT_TEXT_LABEL_LENGTH] = 0;
    external->parked = false;
    gExternal[script] = external;
    Log("[external] %s: the game's own script uses CLEO commands", external->name);
    return external;
}

void DropExternal(std::map<CRunningScript *, External *>::iterator it)
{
    PcBridgeResetOwner(it->first);
    ResetState(it->second);
    delete it->second;
    gExternal.erase(it);
}

bool ReadWholeFile(const std::string &path, std::vector<UInt8> &out)
{
    FILE *file = fopen(path.c_str(), "rb");
    if (!file)
        return false;
    if (fseek(file, 0, SEEK_END) != 0)
    {
        fclose(file);
        return false;
    }
    long size = ftell(file);
    if (size < 0 || size > kMaxFileBytes)
    {
        fclose(file);
        return false;
    }
    rewind(file);
    out.resize((size_t)size + 512);
    if (size > 0 && fread(&out[0], 1, (size_t)size, file) != (size_t)size)
    {
        fclose(file);
        return false;
    }
    for (int i = 0; i < 512; i++)
        out[(size_t)size + i] = 0;
    fclose(file);
    if (size > 0)
    {
        size_t decBytes = port_cleo_cryptor::TryDecryptFyp(&out[0], (size_t)size);
        if (decBytes > 0)
            Log("fast-decrypted FYP script %s (%lu bytes)", path.c_str(), (unsigned long)decBytes);
    }
    return true;
}

void StopThread(Thread *thread)
{
    PortCleoForgetScript((int)(thread - gThreads));  // v1.1.0 (56) P01: no press is latched for a script gone
    thread->active = false;
    thread->stop = false;
    PcBridgeResetOwner(&thread->script);  // its 0AC8 memory and the addresses of its code and variables
    gExtLists.ReleaseOwner(thread);       // v1.1.0 (55) P05b: and its CLEO+ lists
    thread->code.clear();
    ResetState(thread);
}

bool StartThread(const ScriptFile &file)
{
    int slot = -1;
    for (int i = 0; i < kMaxThreads; i++)
    {
        if (!gThreads[i].used)
        {
            slot = i;
            break;
        }
        if (!gThreads[i].active)
        {
            slot = i;
            break;
        }
    }
    if (slot < 0)
    {
        Log("%s: no free script thread (max %d)", file.name.c_str(), kMaxThreads);
        return false;
    }

    Thread &thread = gThreads[slot];
    if (thread.used)
        StopThread(&thread);

    if (!ReadWholeFile(file.path, thread.code))
    {
        Log("%s: cannot read the script", file.path.c_str());
        return false;
    }

    thread.used = true;
    thread.active = true;
    thread.stop = false;
    thread.targetQueryLogged = false;
    thread.announced = false;
    thread.drawsHud = false;
    thread.hasWaited = false;
    thread.selfModified = false;
    thread.path = file.path;
    thread.folder = file.folder;
    ResetState(&thread);
    PortCleoForgetScript(slot);  // v1.1.0 (56) P01: a new script in the slot starts with no latch

    strncpy(thread.name, file.name.c_str(), sizeof(thread.name) - 1);
    thread.name[sizeof(thread.name) - 1] = 0;

    CRunningScript &script = thread.script;
    script.Init();
    script.BaseAddressOfThisScript = &thread.code[0];
    script.PCPointer = &thread.code[0];
    script.bActive = true;
    script.ActivateTime = 0;
    script.IsThisAMissionScript = false;
    script.ThisMustBeTheOnlyMissionRunning = false;
    strncpy(script.ScriptName, thread.name, SCRIPT_TEXT_LABEL_LENGTH - 1);
    script.ScriptName[SCRIPT_TEXT_LABEL_LENGTH - 1] = 0;
    return true;
}

void StartAll()
{
    Scan();
    int started = 0;
    for (size_t i = 0; i < gScripts.size(); i++)
    {
        if (EndsWithNoCase(gScripts[i].path, ".csi"))
            continue;
        if (StartThread(gScripts[i])) {
            started++;
            PortRuntimeNote("cleo", gScripts[i].path, "running", "");
        } else {
            PortRuntimeNote("cleo", gScripts[i].path, "failed", "not started (no free thread or unreadable)");
        }
    }
    PortRuntimeFlush("cleo-started");
    gStarted = true;
    Log("started %d script%s", started, started == 1 ? "" : "s");
}

void StopAll()
{
    int stopped = 0;
    for (int i = 0; i < kMaxThreads; i++)
    {
        if (gThreads[i].used)
        {
            if (gThreads[i].active)
                stopped++;
            StopThread(&gThreads[i]);
        }
    }
    PortCleoInputRelease();
    if (stopped > 0)
        cleo_diag::GlobalOnce().Note("[cleo-runtime] ", "stop_all",
                                     "stopped %d active CLEO thread(s) and released script input latches", stopped);
    gStarted = false;
}

// ---- script parameters -----------------------------------------------------

Int32 ParamInt(CRunningScript *script)
{
    script->CollectParameters(1);
    return ScriptParams[0];
}

float ParamFloat(CRunningScript *script)
{
    script->CollectParameters(1);
    return *(float *)&ScriptParams[0];
}

void SetResult(CRunningScript *script, Int32 value)
{
    ScriptParams[0] = value;
    script->StoreParameters(1);
}

void SetResultFloat(CRunningScript *script, float value)
{
    *(float *)&ScriptParams[0] = value;
    script->StoreParameters(1);
}

void SetCondition(CRunningScript *script, bool result)
{
    script->UpdateCompareFlag(result ? TRUE : FALSE);
}

// A jump offset in a custom script is relative to that script's own bytes, as
// GTA's negative label offsets are relative to the script's base. The game's
// UpdatePC would use ScriptSpace for positive values, which is main.scm's.
bool ScriptJump(Thread *thread, CRunningScript *script, Int32 offset)
{
    Int64 distance = offset < 0 ? -(Int64)offset : (Int64)offset;
    if (distance < 0 || (size_t)distance >= thread->code.size())
        return false;
    script->PCPointer = script->BaseAddressOfThisScript + (ptrdiff_t)distance;
    return true;
}

// A .cs script jumps within its own bytes; the game's own scripts as the game does
bool Jump(Context &ctx, CRunningScript *script, Int32 offset)
{
    if (ctx.thread)
        return ScriptJump(ctx.thread, script, offset);
    script->UpdatePC(offset);
    return true;
}

bool ResolveFor(Context &ctx, const char *name, bool write, std::string &out)
{
    return PortCleoResolvePath(ctx.state->currentDir, ctx.state->folder, name, write, out);
}

// CLEO 4's rule for a text or buffer operand: a number (operand types 1 to 8)
// is a pointer to the text, anything else the text or its variable
bool IsNumberOperand(CRunningScript *script)
{
    UInt8 type = *script->PCPointer;
    return type >= ARGLIST_VALUE && type <= ARGLIST_LOCAL_ARRAY;
}

// a pointer given as an immediate number, not a variable (0A9D/0A9E's buffer)
bool IsImmediateOperand(CRunningScript *script)
{
    UInt8 type = *script->PCPointer;
    return type == ARGLIST_VALUE || type == ARGLIST_VALUE8 || type == ARGLIST_VALUE16;
}

bool ReadString(CRunningScript *script, char *out, int capacity)
{
    if (capacity <= 0)
        return false;
    out[0] = 0;
    UInt8 type = *script->PCPointer;
    UInt8 *pc = script->PCPointer;

    if (IsNumberOperand(script))
    {
        // a pointer: 0AC8 memory, text CText::Get gave, a script's own bytes
        script->CollectParameters(1);
        PcBridgeReadString((uint32_t)ScriptParams[0], out, capacity);
        return true;
    }

    switch (type)
    {
    case ARGLIST_TEXT_LABEL:
        pc++;
        for (int i = 0; i < SCRIPT_TEXT_LABEL_LENGTH; i++)
            if (i < capacity - 1)
                out[i] = (char)pc[i];
        out[std::min(capacity - 1, SCRIPT_TEXT_LABEL_LENGTH)] = 0;
        pc += SCRIPT_TEXT_LABEL_LENGTH;
        break;
    case ARGLIST_TEXT_LABEL16:
        pc++;
        for (int i = 0; i < SCRIPT_TEXT_LABEL16_LENGTH; i++)
            if (i < capacity - 1)
                out[i] = (char)pc[i];
        out[std::min(capacity - 1, SCRIPT_TEXT_LABEL16_LENGTH)] = 0;
        pc += SCRIPT_TEXT_LABEL16_LENGTH;
        break;
    case ARGLIST_LONG_TEXT_LABEL:
    {
        pc++;
        int length = *pc++;
        int copy = length < capacity - 1 ? length : capacity - 1;
        memcpy(out, pc, (size_t)copy);
        out[copy] = 0;
        pc += length;
        break;
    }
    case ARGLIST_GLOBAL_TEXT_LABEL_VARIABLE:
    case ARGLIST_GLOBAL_TEXT_LABEL16_VARIABLE:
    {
        pc++;
        UInt16 index = (UInt16)(pc[0] | (pc[1] << 8));
        pc += 2;
        const char *source = (const char *)&CTheScripts::ScriptSpace[index];
        int limit = type == ARGLIST_GLOBAL_TEXT_LABEL_VARIABLE ? SCRIPT_TEXT_LABEL_LENGTH : SCRIPT_TEXT_LABEL16_LENGTH;
        int n = std::min(limit, capacity - 1);
        memcpy(out, source, (size_t)n);
        out[n] = 0;
        break;
    }
    case ARGLIST_LOCAL_TEXT_LABEL_VARIABLE:
    case ARGLIST_LOCAL_TEXT_LABEL16_VARIABLE:
    {
        pc++;
        UInt16 index = (UInt16)(pc[0] | (pc[1] << 8));
        pc += 2;
        const char *source = (const char *)script->GetPointerToLocalVariable(index);
        int limit = type == ARGLIST_LOCAL_TEXT_LABEL_VARIABLE ? SCRIPT_TEXT_LABEL_LENGTH : SCRIPT_TEXT_LABEL16_LENGTH;
        int n = std::min(limit, capacity - 1);
        memcpy(out, source, (size_t)n);
        out[n] = 0;
        break;
    }
    case ARGLIST_GLOBAL_TEXT_LABEL_ARRAY:
    case ARGLIST_GLOBAL_TEXT_LABEL16_ARRAY:
    case ARGLIST_LOCAL_TEXT_LABEL_ARRAY:
    case ARGLIST_LOCAL_TEXT_LABEL16_ARRAY:
    {
        bool global = type == ARGLIST_GLOBAL_TEXT_LABEL_ARRAY || type == ARGLIST_GLOBAL_TEXT_LABEL16_ARRAY;
        bool wide = type == ARGLIST_GLOBAL_TEXT_LABEL16_ARRAY || type == ARGLIST_LOCAL_TEXT_LABEL16_ARRAY;
        pc++;
        UInt16 base = (UInt16)(pc[0] | (pc[1] << 8));
        UInt16 varIndex = (UInt16)(pc[2] | (pc[3] << 8));
        UInt16 arrayInfo = (UInt16)(pc[4] | (pc[5] << 8));
        pc += 6;
        Int32 index;
        if (arrayInfo & ARRAY_INDEX_IS_GLOBAL)
            index = *(Int32 *)&CTheScripts::ScriptSpace[varIndex];
        else
            index = *script->GetPointerToLocalVariable(varIndex);
        const char *source;
        if (global)
            source = (const char *)&CTheScripts::ScriptSpace[base + (wide ? 16 : 8) * index];
        else
            source = (const char *)PortCleoArray(script, base, index, wide ? 4 : 2);
        int limit = wide ? SCRIPT_TEXT_LABEL16_LENGTH : SCRIPT_TEXT_LABEL_LENGTH;
        int n = std::min(limit, capacity - 1);
        memcpy(out, source, (size_t)n);
        out[n] = 0;
        break;
    }
    default:
        return false;
    }

    script->PCPointer = pc;
    return true;
}

bool ReadStringOrMode(CRunningScript *script, char *out, int capacity)
{
    UInt8 type = *script->PCPointer;
    if (type >= ARGLIST_VALUE && type <= ARGLIST_LOCAL_ARRAY)
    {
        script->CollectParameters(1);
        out[0] = (char)(ScriptParams[0] & 0xff);
        out[1] = (char)((ScriptParams[0] >> 8) & 0xff);
        out[2] = (char)((ScriptParams[0] >> 16) & 0xff);
        out[3] = (char)((ScriptParams[0] >> 24) & 0xff);
        out[4] = 0;
        return true;
    }
    return ReadString(script, out, capacity);
}

// Skips one operand. Text operands have to go through ReadString:
// CollectParameters has no case for them and would not advance.
void SkipOperand(CRunningScript *script)
{
    UInt8 type = *script->PCPointer;
    if (type >= ARGLIST_TEXT_LABEL && type <= ARGLIST_LOCAL_TEXT_LABEL16_ARRAY)
    {
        char ignored[64];
        if (!ReadString(script, ignored, sizeof(ignored)))
            script->PCPointer++;
    }
    else if (type >= ARGLIST_VALUE && type <= ARGLIST_LOCAL_ARRAY)
    {
        script->CollectParameters(1);
    }
    else
    {
        script->PCPointer++;
    }
}

// Skips the rest of a command's operand list, including its 0 terminator.
void SkipParametersToEnd(CRunningScript *script)
{
    while (*script->PCPointer)
        SkipOperand(script);
    script->PCPointer++;
}

// Writes a text result into the string variable that is the next operand.
void StringResult(CRunningScript *script, const char *text)
{
    UInt8 type = *script->PCPointer;
    int size = 0;
    if (type >= ARGLIST_GLOBAL_TEXT_LABEL_VARIABLE && type <= ARGLIST_LOCAL_TEXT_LABEL_ARRAY)
        size = SCRIPT_TEXT_LABEL_LENGTH;
    else if (type >= ARGLIST_GLOBAL_TEXT_LABEL16_VARIABLE && type <= ARGLIST_LOCAL_TEXT_LABEL16_ARRAY)
        size = SCRIPT_TEXT_LABEL16_LENGTH;
    if (!size)
    {
        // a number: a pointer to the memory that takes the text (CLEO 4)
        if (IsNumberOperand(script))
        {
            script->CollectParameters(1);
            uint32_t length = (uint32_t)strlen(text) + 1;
            uint32_t room = length;
            char *destination = (char *)PcBridgeResolve((uint32_t)ScriptParams[0], &room, true);
            if (destination && room)
            {
                if (room < length)
                    length = room;
                memcpy(destination, text, length - 1);
                destination[length - 1] = 0;
            }
        }
        else
            SkipOperand(script);
        return;
    }
    char *destination = (char *)script->GetPointerToScriptVariable(SCOPE_LOCAL);
    memset(destination, 0, (size_t)size);
    strncpy(destination, text, (size_t)size - 1);
}

// Zeroes the number variable that is the next operand
void ZeroResult(CRunningScript *script)
{
    UInt8 type = *script->PCPointer;
    if (type == ARGLIST_GLOBAL || type == ARGLIST_LOCAL || type == ARGLIST_GLOBAL_ARRAY || type == ARGLIST_LOCAL_ARRAY)
        *script->GetPointerToScriptVariable(SCOPE_LOCAL) = 0;
    else
        SkipOperand(script);
}

// Passes the operand list after 0A92/0A94's file name to the new script's
// locals, like CLEO does. Text arguments are accepted but arrive empty; the
// caller's list always ends in a 0, which this consumes.
void PassArguments(CRunningScript *from, CRunningScript *to)
{
    int slot = 0;
    while (*from->PCPointer)
    {
        UInt8 type = *from->PCPointer;
        if (type >= ARGLIST_TEXT_LABEL && type <= ARGLIST_LOCAL_TEXT_LABEL16_ARRAY)
        {
            char ignored[64];
            if (!ReadString(from, ignored, sizeof(ignored)))
                from->PCPointer++;
        }
        else if (type >= ARGLIST_VALUE && type <= ARGLIST_LOCAL_ARRAY)
        {
            from->CollectParameters(1);
            if (slot < NUM_LOCAL_VARIABLES)
                to->Locals[slot] = ScriptParams[0];
        }
        else
        {
            from->PCPointer++;
        }
        slot++;
    }
    from->PCPointer++;
}

// CMessages keeps the pointer it is given (the game's scripts pass GXT memory), so a CLEO script's text cannot live
// on the handler's stack: it is kept here. The same text reuses its slot, so a message printed every frame fills one
char *KeptText(const char *text)
{
    static char kept[64][512];
    static int next;
    for (int i = 0; i < 64; i++)
        if (strcmp(kept[i], text) == 0)
            return kept[i];
    char *slot = kept[next];
    next = (next + 1) % 64;
    snprintf(slot, sizeof(kept[0]), "%s", text);
    return slot;
}

// The % formatter CLEO scripts use. It reads its arguments from the script in
// the order of the conversions, as CLEO does.
void FormatString(CRunningScript *script, char *out, int capacity, const char *format)
{
    int written = 0;
    while (*format && written < capacity - 1)
    {
        if (*format != '%')
        {
            out[written++] = *format++;
            continue;
        }
        const char *start = format++;
        if (*format == '%')
        {
            out[written++] = '%';
            format++;
            continue;
        }
        char spec[32];
        int specLength = 1;
        spec[0] = '%';
        while (*format && strchr("-+ #0", *format) && specLength < 30)
            spec[specLength++] = *format++;
        while (*format && ((*format >= '0' && *format <= '9') || *format == '.') && specLength < 30)
            spec[specLength++] = *format++;
        char conversion = *format ? *format++ : 0;
        spec[specLength++] = conversion;
        spec[specLength] = 0;
        (void)start;

        char temp[512];
        temp[0] = 0;
        switch (conversion)
        {
        case 'd':
        case 'i':
        case 'u':
        case 'x':
        case 'X':
        case 'o':
            snprintf(temp, sizeof(temp), spec, ParamInt(script));
            break;
        case 'f':
        case 'g':
        case 'e':
        case 'E':
            snprintf(temp, sizeof(temp), spec, (double)ParamFloat(script));
            break;
        case 'c':
            snprintf(temp, sizeof(temp), spec, ParamInt(script));
            break;
        case 's':
        {
            char text[1024];
            if (ReadString(script, text, sizeof(text)))
            {
                spec[specLength - 1] = 's';
                snprintf(temp, sizeof(temp), spec, text);
            }
            break;
        }
        default:
            temp[0] = 0;
            break;
        }
        for (int i = 0; temp[i] && written < capacity - 1; i++)
            out[written++] = temp[i];
    }
    out[written] = 0;
}

std::string FindScriptFile(const std::string &folder, const char *name)
{
    std::string wanted = Lower(BaseName(name));
    if (gByName.find(wanted) != gByName.end())
        return gByName[wanted];

    std::string candidate = folder + "/" + name;
    if (!folder.empty() && access(candidate.c_str(), R_OK) == 0)
        return candidate;
    candidate = ResolvePath(name);
    if (access(candidate.c_str(), R_OK) == 0)
        return candidate;
    // v1.0.1: 0A92/0A94's name as a file name (backslashes, any case): the game's folder, CLEO/, the starting script's
    // folder and its modloader pack's cleo folder (DBALL Z's DBALLZ.cs starts "DBALL\GOKU\GOKU.GOKU", which sits in
    // modloader/DBALL Z/Cleo/DBall/Goku/; AURA/GOKUAA_S.GOKU starts "DBALL\GOKU\SMOKE\GOKUA_S.GOKU" from there).
    // Any extension: a PC pack's sub-scripts are .GOKU, .s, .txt as often as .cs
    bool exists = false;
    if (PortCleoResolvePathEx(std::string(), folder, name, false, candidate, &exists) && exists &&
        access(candidate.c_str(), R_OK) == 0)
    {
        struct stat info;
        if (stat(candidate.c_str(), &info) == 0 && S_ISREG(info.st_mode))
            return candidate;
    }
    return std::string();
}

// ---- commands that need the PC's memory -----------------------------------

// Where a command started: its offset in ScriptSpace for the game's own
// scripts, in the script's file for a .cs one. Called with the PC just after
// the opcode.
UInt32 CommandSite(CRunningScript *script)
{
    UInt8 *start = script->PCPointer - 2;
    UInt8 *space = (UInt8 *)&CTheScripts::ScriptSpace[0];
    return start >= space && start < space + sizeof(CTheScripts::ScriptSpace)
               ? (UInt32)(start - space)
               : (UInt32)(start - script->BaseAddressOfThisScript);
}

// For the game's own scripts only: the commands that load Windows libraries
// (0AA2-0AA4) are read past and answer 0 / false, said once per site. False
// when the command is not one of these.
bool SkipPointerCommand(External *external, CRunningScript *script, int opcode)
{
    UInt32 site = CommandSite(script);
    int condition = 0;  // 1: the command sets the condition
    switch (opcode)
    {
    case 0x0AA2:
        SkipOperand(script);
        ZeroResult(script);
        condition = 1;
        break;
    case 0x0AA3:
        SkipOperand(script);
        break;
    case 0x0AA4:
        SkipOperand(script);
        SkipOperand(script);
        ZeroResult(script);
        condition = 1;
        break;
    default:
        return false;
    }
    if (condition)
        SetCondition(script, false);
    if (external->logged.insert(site).second)
        Log("[external] %s+0x%X: opcode %04X loads a Windows library; skipped", external->name, (unsigned)site,
            (unsigned)opcode);
    return true;
}

// v1.1.0 (56) P02: 0AA2 LOAD_DYNAMIC_LIBRARY name -> handle, 0AA3 FREE_DYNAMIC_LIBRARY handle, 0AA4
// GET_DYNAMIC_LIBRARY_PROCEDURE name handle -> address, for a CLEO script. supported virtual functions
// are listed in win32_virtual.h. An unknown function returns 0 and false, as
// GetProcAddress answers. Any other library, or a handle this build did not give, stops the script as before v56.
bool LibraryCommand(Context &ctx, CRunningScript *script, Int32 opcode)
{
    if (opcode == 0x0AA2)
    {
        char name[260];
        if (!ReadString(script, name, sizeof(name)))
            return false;
        uint32_t handle = win32_virtual::LibraryHandle(name);
        if (!handle)
        {
            Log("%s: library \"%s\" (0AA2) is not available on Android; script stopped", ctx.name, name);
            return false;
        }
        SetResult(script, (Int32)handle);
        SetCondition(script, true);
        Log("%s: virtual library \"%s\" (allowlisted native calls only)", ctx.name, name);
        return true;
    }
    if (opcode == 0x0AA3)
    {
        uint32_t handle = (uint32_t)ParamInt(script);
        if (win32_virtual::IsLibrary(handle))
            return true;
        Log("%s: 0AA3 frees 0x%08X, not a library this build loaded; script stopped", ctx.name, (unsigned)handle);
        return false;
    }
    char name[128];
    if (!ReadString(script, name, sizeof(name)))
        return false;
    uint32_t handle = (uint32_t)ParamInt(script);
    if (!win32_virtual::IsLibrary(handle))
    {
        Log("%s: 0AA4 \"%s\" from 0x%08X, not a library this build loaded; script stopped", ctx.name, name,
            (unsigned)handle);
        return false;
    }
    uint32_t address = win32_virtual::ProcAddress(handle, name);
    SetResult(script, (Int32)address);
    SetCondition(script, address != 0);
    if (!address)
        Log("%s: library %08X has no \"%s\" here (0AA4 answers 0)", ctx.name, (unsigned)handle, name);
    else if (handle == win32_virtual::kCleo)
        Log("%s: virtual CLEO.asi resolved %s (script ABI 4.4)", ctx.name, name);
    return true;
}

// 0AA5-0AA8: address, [this,] argument count, pop, the arguments (in push
// order), [the result variable,] then the list's 0. Text arguments go to
// short-lived 0AC8 memory, as CLEO passes a pointer to them.
bool CallCommand(Context &ctx, CRunningScript *script, Int32 opcode)
{
    bool method = opcode == 0x0AA6 || opcode == 0x0AA8;
    bool returns = opcode == 0x0AA7 || opcode == 0x0AA8;
    uint32_t address = (uint32_t)ParamInt(script);
    uint32_t self = method ? (uint32_t)ParamInt(script) : 0;
    Int32 count = ParamInt(script);
    Int32 pop = ParamInt(script);
    if (count < 0 || count > 32)
    {
        Log("%s: %04X with %d arguments", ctx.name, (unsigned)opcode, (int)count);
        return false;
    }
    uint32_t listed[32];
    uint32_t temporary[32];
    int temporaries = 0;
    for (Int32 i = 0; i < count; i++)
    {
        if (!*script->PCPointer)
        {
            Log("%s: %04X has fewer arguments than its count", ctx.name, (unsigned)opcode);
            return false;
        }
        if (IsNumberOperand(script))
            listed[i] = (uint32_t)ParamInt(script);
        else
        {
            char text[512];
            if (!ReadString(script, text, sizeof(text)))
                return false;
            uint32_t at = PcBridgeAlloc((uint32_t)strlen(text) + 1, script);
            uint32_t room = (uint32_t)strlen(text) + 1;
            char *copy = at ? (char *)PcBridgeResolve(at, &room, true) : NULL;
            if (copy)
                memcpy(copy, text, room);
            listed[i] = at;
            if (at)
                temporary[temporaries++] = at;
        }
    }
    uint32_t arguments[32];
    for (Int32 i = 0; i < count; i++)
        arguments[i] = listed[count - 1 - i];  // the first pushed is the last C argument
    uint32_t result = 0;
    // v1.1.0 (56) P02: the virtual user32.dll asks keys with this script's latch
    PortCleoSetCallerSlot(ctx.thread ? (int)(ctx.thread - gThreads) : -1);
    PcBridgeCall(address, method, self, arguments, (int)count, (int)pop, &result);
    PortCleoSetCallerSlot(-1);
    for (int i = 0; i < temporaries; i++)
        PcBridgeFree(temporary[i]);
    if (returns && *script->PCPointer)
        SetResult(script, (Int32)result);
    SkipParametersToEnd(script);
    return true;
}

// ---- CLEO commands ---------------------------------------------------------

bool StartNamedScript(Context &from, CRunningScript *script, const char *name, bool mission, bool *condition)
{
    std::string path = FindScriptFile(from.state->folder, name);
    if (path.empty() && mission)
        path = FindScriptFile(from.state->folder, (std::string(name) + ".cm").c_str());
    if (path.empty())
    {
        *condition = false;
        Log("%s: 0A92 cannot find %s", from.name, name);
        SkipParametersToEnd(script);
        return false;
    }

    ScriptFile file;
    file.path = path;
    file.folder = FolderOf(path);
    file.name = WithoutExtension(BaseName(path));
    file.mission = mission;

    int slot = -1;
    for (int i = 0; i < kMaxThreads; i++)
        if (!gThreads[i].used || !gThreads[i].active)
        {
            slot = i;
            break;
        }
    if (slot < 0)
    {
        *condition = false;
        Log("%s: 0A92 no free thread for %s", from.name, name);
        SkipParametersToEnd(script);
        return false;
    }

    Thread &target = gThreads[slot];
    if (target.used)
        StopThread(&target);
    if (!ReadWholeFile(file.path, target.code))
    {
        *condition = false;
        Log("%s: cannot read %s", from.name, file.path.c_str());
        SkipParametersToEnd(script);
        return false;
    }

    target.used = true;
    target.active = true;
    target.stop = false;
    target.targetQueryLogged = false;
    target.announced = false;
    target.drawsHud = false;
    target.hasWaited = false;
    target.selfModified = false;
    target.path = file.path;
    target.folder = file.folder;
    ResetState(&target);

    strncpy(target.name, file.name.c_str(), sizeof(target.name) - 1);
    target.name[sizeof(target.name) - 1] = 0;

    target.script.Init();
    target.script.BaseAddressOfThisScript = &target.code[0];
    target.script.PCPointer = &target.code[0];
    target.script.bActive = true;
    target.script.IsThisAMissionScript = false;
    target.script.ThisMustBeTheOnlyMissionRunning = false;
    strncpy(target.script.ScriptName, target.name, SCRIPT_TEXT_LABEL_LENGTH - 1);

    PassArguments(script, &target.script);
    *condition = true;
    Log("%s: started %s", from.name, file.name.c_str());
    return true;
}

FILE *OpenFileBySlot(ScriptState *thread, Int32 handle)
{
    if (handle < 1 || handle > kMaxOpenFiles)
        return NULL;
    return thread->files[handle - 1];
}

Int32 StoreOpenFile(ScriptState *thread, FILE *file)
{
    for (int i = 0; i < kMaxOpenFiles; i++)
    {
        if (!thread->files[i])
        {
            thread->files[i] = file;
            return i + 1;
        }
    }
    return 0;
}

// v1.0.3 (v53): scm_return.h's script, over CRunningScript: its ARGLIST_* numbers are commands.h's
typedef char ScmReturnArgsMatch[(ARGLIST_END == port_scm_return::kArgEnd && ARGLIST_VALUE == port_scm_return::kArgValue
                                  && ARGLIST_GLOBAL == port_scm_return::kArgGlobal
                                  && ARGLIST_LOCAL == port_scm_return::kArgLocal
                                  && ARGLIST_FLOAT == port_scm_return::kArgFloat
                                  && ARGLIST_GLOBAL_ARRAY == port_scm_return::kArgGlobalArray
                                  && ARGLIST_LOCAL_ARRAY == port_scm_return::kArgLocalArray) ? 1 : -1];

struct ScmReturnIO
{
    CRunningScript *script;
    int NextType() { return *script->PCPointer; }
    Int32 CollectOne()
    {
        script->CollectParameters(1);
        return ScriptParams[0];
    }
    void SkipOne() { SkipOperand(script); }
    void StoreOne(Int32 value)
    {
        ScriptParams[0] = value;
        script->StoreParameters(1);
    }
};

// v1.1.0 (56) P04-Fix1: one operand at a time for the header-only command logic (cleo_sphere_enum.h)
class ScriptParamReader
{
public:
    explicit ScriptParamReader(CRunningScript *script) : mScript(script) {}
    int Int() { return ParamInt(mScript); }
    float Float() { return ParamFloat(mScript); }

private:
    CRunningScript *mScript;
};

// the three pools as cleo_sphere::Find sees them
struct SpherePedPool
{
    bool Get(int slot, cleo_sphere::Candidate &c)
    {
        CPed *ped = CPools::GetPedPool().GetSlot(slot);
        if (!ped)
            return false;
        c.present = true;
        c.player = ped->IsPlayer();
        c.fadeOut = ped->m_nPedFlags.bFadeOut;
        c.dead = !ped->IsAlive() || ped->GetHealth() <= 0.0f;
        CVector at = ped->GetPosition();
        c.x = at.x;
        c.y = at.y;
        c.z = at.z;
        return true;
    }
};

struct SphereVehiclePool
{
    bool Get(int slot, cleo_sphere::Candidate &c)
    {
        CVehicle *vehicle = CPools::GetVehiclePool().GetSlot(slot);
        if (!vehicle)
            return false;
        c.present = true;
        c.fadeOut = vehicle->m_nVehicleFlags.bFadeOut;
        c.wrecked = vehicle->GetStatus() == STATUS_WRECKED;
        CVector at = vehicle->GetPosition();
        c.x = at.x;
        c.y = at.y;
        c.z = at.z;
        return true;
    }
};

struct SphereObjectPool
{
    bool Get(int slot, cleo_sphere::Candidate &c)
    {
        CObject *object = CPools::GetObjectPool().GetSlot(slot);
        if (!object)
            return false;
        c.present = true;
        CVector at = object->GetPosition();
        c.x = at.x;
        c.y = at.y;
        c.z = at.z;
        return true;
    }
};

// v1.1.0 (55) P05b: a CLEO+ / NewOpcodes command's operands, read and written the way this file's own commands are
class ScriptExtIo : public cleo_ext::Io
{
public:
    explicit ScriptExtIo(CRunningScript *script) : mScript(script) {}
    int Int() { return ParamInt(mScript); }
    float Float() { return ParamFloat(mScript); }
    void String(char *out, int capacity)
    {
        if (!ReadString(mScript, out, capacity))
        {
            out[0] = 0;
            mScript->PCPointer++;  // as SkipOperand steps over an operand it cannot read
        }
    }
    void ResultInt(int value) { SetResult(mScript, value); }
    void ResultFloat(float value) { SetResultFloat(mScript, value); }
    void ResultString(const char *text) { StringResult(mScript, text); }
    void Condition(bool result) { SetCondition(mScript, result); }

private:
    CRunningScript *mScript;
};

// an unsupported CLEO+ / NewOpcodes command: once per script and command in the log, and the Plugin Manager's status
void NoteExtensionUnsupported(Context &ctx, CRunningScript *script, Int32 opcode, const char *why)
{
    int rows = 0;
    const cleo_ext::Row *row = cleo_ext::Find(opcode, &rows);
    const char *extension = rows == 2 ? "CLEO+/NewOpcodes" : (row && row->extension == cleo_ext::EXT_NEWOPCODES
                                                                   ? "NewOpcodes" : "CLEO+");
    std::pair<const void *, int> key((const void *)ctx.state, (int)opcode);
    if (gExtLogged.size() < 512 && gExtLogged.insert(key).second)
        Log("[cleo-ext] script=%s offset=%u opcode=%04X name=%s extension=%s status=unsupported reason=%s; %s",
            ctx.name, (unsigned)CommandSite(script), (unsigned)opcode, row && row->name ? row->name : "?", extension,
            why, ctx.thread ? "script stopped" : "game script parked");
    if (ctx.thread)
    {
        char text[96];
        snprintf(text, sizeof(text), "opcode %04X %s unsupported (%s)", (unsigned)opcode, extension, why);
        PortRuntimeNote("cleo", ctx.thread->path, "runtime_error", text);
        PortRuntimeFlush("running");
    }
}

bool HandleOpcode(Context &ctx, CRunningScript *script, Int32 opcode)
{
    PcBridgeSetSite(ctx.name, CommandSite(script));
    switch (opcode)
    {
    case COMMAND_GOTO:
    {
        Int32 offset = ParamInt(script);
        if (!Jump(ctx, script, offset))
        {
            Log("%s: jump outside the script", ctx.name);
            return false;
        }
        return true;
    }
    case COMMAND_GOTO_IF_FALSE:
    case COMMAND_GOTO_IF_TRUE:
    {
        Int32 offset = ParamInt(script);
        bool take = opcode == COMMAND_GOTO_IF_TRUE ? (script->CmpFlag != 0) : (script->CmpFlag == 0);
        if (take && !Jump(ctx, script, offset))
        {
            Log("%s: conditional jump outside the script", ctx.name);
            return false;
        }
        return true;
    }
    case COMMAND_GOSUB:
    {
        Int32 offset = ParamInt(script);
        if (script->StackDepth >= MAX_STACK_DEPTH)
        {
            Log("%s: gosub stack overflow", ctx.name);
            return false;
        }
        UInt8 *returnAddress = script->PCPointer;
        if (!Jump(ctx, script, offset))
        {
            Log("%s: gosub outside the script", ctx.name);
            return false;
        }
        script->PCStack[script->StackDepth++] = returnAddress;
        return true;
    }
    case COMMAND_RETURN:
        if (script->StackDepth == 0)
        {
            Log("%s: return without a gosub", ctx.name);
            return false;
        }
        script->PCPointer = script->PCStack[--script->StackDepth];
        return true;

    case 0x0A8C:  // write memory: address, size, value, virtual protect (through the PC bridge)
    {
        uint32_t address = (uint32_t)ParamInt(script);
        Int32 size = ParamInt(script);
        uint32_t value = (uint32_t)ParamInt(script);
        ParamInt(script);
        if (ctx.thread && !ctx.thread->hasWaited && !ctx.thread->selfModified && !ctx.thread->code.empty())
        {
            uint32_t probeLen = size > 0 ? (uint32_t)size : 1u;
            void *dst = PcBridgeResolve(address, &probeLen, true);
            const UInt8 *begin = &ctx.thread->code[0];
            const UInt8 *end = begin + ctx.thread->code.size();
            if (dst && (const UInt8 *)dst >= begin && (const UInt8 *)dst < end)
                ctx.thread->selfModified = true;
        }
        if (size == 1 || size == 2 || size == 4)
            PcBridgeWrite(address, (int)size, value);
        else if (size > 0)
        {
            // CLEO fills other sizes with the value's low byte
            uint32_t length = (uint32_t)size;
            void *bytes = PcBridgeResolve(address, &length, true);
            if (bytes && length == (uint32_t)size)
                memset(bytes, (int)(value & 0xFF), length);
        }
        return true;
    }
    case 0x0A8D:  // read memory: address, size, virtual protect -> value
    {
        uint32_t address = (uint32_t)ParamInt(script);
        Int32 size = ParamInt(script);
        ParamInt(script);
        uint32_t value = 0;
        PcBridgeRead(address, (int)size, &value);
        SetResult(script, (Int32)value);
        return true;
    }

    case 0x0A8E:
        script->CollectParameters(2);
        ScriptParams[0] = ScriptParams[0] + ScriptParams[1];
        script->StoreParameters(1);
        return true;
    case 0x0A8F:
        script->CollectParameters(2);
        ScriptParams[0] = ScriptParams[0] - ScriptParams[1];
        script->StoreParameters(1);
        return true;
    case 0x0A90:
        script->CollectParameters(2);
        ScriptParams[0] = ScriptParams[0] * ScriptParams[1];
        script->StoreParameters(1);
        return true;
    case 0x0A91:
        script->CollectParameters(2);
        ScriptParams[0] = ScriptParams[1] ? ScriptParams[0] / ScriptParams[1] : 0;
        script->StoreParameters(1);
        return true;

    case 0x0A92:
    {
        char name[260];
        if (!ReadString(script, name, sizeof(name)))
            return false;
        bool condition = false;
        StartNamedScript(ctx, script, name, false, &condition);
        SetCondition(script, condition);
        return true;
    }
    case 0x0A93:
    case 0x004E:
        if (!ctx.thread)
            return true;  // CLEO ends only its own scripts this way
        Log("%s: script ended", ctx.name);
        PortRuntimeNote("cleo", ctx.thread->path, "ended", "0A93");  // v1.1.0 (56) P04: started, then ended itself
        return false;
    case 0x0A94:
    {
        char name[260];
        if (*script->PCPointer >= ARGLIST_VALUE && *script->PCPointer <= ARGLIST_LOCAL_ARRAY)
        {
            Int32 number = ParamInt(script);
            snprintf(name, sizeof(name), "%d", (int)number);
        }
        else if (!ReadString(script, name, sizeof(name)))
            return false;
        bool condition = false;
        StartNamedScript(ctx, script, name, true, &condition);
        SetCondition(script, condition);
        return true;
    }
    case 0x0A95:
        return true;  // thread saving: scripts are not part of the save
    case 0x0A96:
    case 0x0A97:
    case 0x0A98:
    {
        // the entity's address in its pool, at the PC's stride (PC bridge)
        Int32 handle = ParamInt(script);
        uint32_t address = opcode == 0x0A96   ? PortPcBridgePedAddress(handle)
                           : opcode == 0x0A97 ? PortPcBridgeVehicleAddress(handle)
                                              : PortPcBridgeObjectAddress(handle);
        SetResult(script, (Int32)address);
        return true;
    }
    case 0x0A99:  // current folder: 0 the game's, 1 the user's, or a path
        if (*script->PCPointer >= ARGLIST_VALUE && *script->PCPointer <= ARGLIST_LOCAL_ARRAY)
            ctx.state->currentDir = PortCleoNumberDir(ParamInt(script));
        else
        {
            char name[260];
            if (!ReadString(script, name, sizeof(name)))
                return false;
            std::string folder;
            if (PortCleoNamedDir(ctx.state->currentDir, name, folder))
                ctx.state->currentDir = folder;
            else
                Log("%s: 0A99 cannot use the folder %s", ctx.name, name);
        }
        return true;

    case 0x0A9A:  // open file
    {
        char name[260], mode[16];
        if (!ReadString(script, name, sizeof(name)))
            return false;
        if (!ReadStringOrMode(script, mode, sizeof(mode)))
            return false;
        std::string path;
        FILE *file = NULL;
        // the PC's "t" would hide a "+" from some C libraries
        char safe[4] = {mode[0], 'b', strchr(mode, '+') ? '+' : 0, 0};
        bool write = mode[0] == 'w' || mode[0] == 'a';
        if ((write || mode[0] == 'r') && ResolveFor(ctx, name, write, path))
        {
            if (write) PortCleoEnsureParents(path);
            file = fopen(path.c_str(), safe);
        }
        Int32 handle = file ? StoreOpenFile(ctx.state, file) : 0;
        if (file && !handle)
            fclose(file);
        SetResult(script, handle);
        SetCondition(script, handle != 0);
        return true;
    }
    case 0x0A9B:  // close file
    {
        Int32 handle = ParamInt(script);
        FILE *file = OpenFileBySlot(ctx.state, handle);
        if (file)
        {
            fclose(file);
            ctx.state->files[handle - 1] = NULL;
        }
        return true;
    }
    case 0x0A9C:  // file size
    {
        Int32 handle = ParamInt(script);
        FILE *file = OpenFileBySlot(ctx.state, handle);
        long size = 0;
        if (file)
        {
            long here = ftell(file);
            fseek(file, 0, SEEK_END);
            size = ftell(file);
            fseek(file, here, SEEK_SET);
        }
        SetResult(script, (Int32)size);
        return true;
    }
    case 0x0A9D:  // read file
    case 0x0A9E:  // write file
    {
        // CLEO 4 reads into (writes from) the variable itself; a number given
        // as is (not a variable) is a pointer, to 0AC8 memory say
        bool write = opcode == 0x0A9E;
        Int32 handle = ParamInt(script);
        Int32 size = ParamInt(script);
        void *buffer;
        uint32_t room = 0;
        if (IsImmediateOperand(script))
        {
            room = size > 0 ? (uint32_t)size : 0;
            buffer = PcBridgeResolve((uint32_t)ParamInt(script), &room, !write);
        }
        else
        {
            buffer = script->GetPointerToScriptVariable(SCOPE_LOCAL);
            room = size > 0 ? (uint32_t)size : 0;
        }
        FILE *file = OpenFileBySlot(ctx.state, handle);
        if (size > kMaxFileBytes)
            size = kMaxFileBytes;
        if ((uint32_t)size > room)
            size = (Int32)room;
        if (file && buffer && size > 0)
        {
            if (write)
            {
                fwrite(buffer, 1, (size_t)size, file);
                fflush(file);
            }
            else
                fread(buffer, 1, (size_t)size, file);
        }
        return true;
    }
    case 0x0A9F:  // this script's struct (PC bridge)
        SetResult(script, (Int32)PortPcBridgeScriptAddress(script));
        return true;

    case 0x0AA0:  // gosub if false
    {
        Int32 offset = ParamInt(script);
        if (!script->CmpFlag)
        {
            if (script->StackDepth >= MAX_STACK_DEPTH)
            {
                Log("%s: 0AA0 gosub stack overflow", ctx.name);
                return false;
            }
            script->PCStack[script->StackDepth++] = script->PCPointer;
            if (!Jump(ctx, script, offset))
            {
                Log("%s: 0AA0 jump outside the script", ctx.name);
                return false;
            }
        }
        return true;
    }
    case 0x0AA1:  // return if false
        if (!script->CmpFlag && script->StackDepth > 0)
            script->PCPointer = script->PCStack[--script->StackDepth];
        return true;
    case 0x0AA2:
    case 0x0AA3:
    case 0x0AA4:
        // v1.1.0 (56) P02: allowlisted functions are virtual (win32_virtual.h)
        return LibraryCommand(ctx, script, opcode);
    case 0x0AA5:
    case 0x0AA6:
    case 0x0AA7:
    case 0x0AA8:
        // a verified PC function through the PC bridge; any other is logged and answers 0
        return CallCommand(ctx, script, opcode);
    case 0x0AA9:
        SetCondition(script, true);
        return true;
    case 0x0AAA:
    {
        char ignored[260];
        ReadString(script, ignored, sizeof(ignored));
        SetResult(script, 0);
        SetCondition(script, false);
        return true;
    }

    case 0x0AAB:  // file exists
    {
        char name[260];
        std::string path;
        // the cached lookup's own answer: Madara's Chibaku Tense asks this every frame for two MP3s that are not
        // there, and access() plus the folder scans cost CLEO about 33 ms a frame on MuMu (log 6)
        bool found = false;
        bool exists = ReadString(script, name, sizeof(name)) &&
                      PortCleoResolvePathEx(ctx.state->currentDir, ctx.state->folder, name, false, path, &found) && found;
        SetCondition(script, exists);
        return true;
    }
    case 0x0AAC:  // load a stream
    case 0x0AC1:  // load a 3D stream
    {
        char name[260];
        if (!ReadString(script, name, sizeof(name)))
            return false;
        std::string path;
        int handle = 0;
        if (ResolveFor(ctx, name, false, path))
            handle = PortCleoAudioLoad(path.c_str(), opcode == 0x0AC1);
        if (!handle && gMissingAudio.size() < 1024 && gMissingAudio.insert(name).second)
            Log("%s: cannot open the audio stream %s", ctx.name, name);
        SetResult(script, handle);
        SetCondition(script, handle != 0);
        return true;
    }
    case 0x0AAD:
    {
        Int32 handle = ParamInt(script);
        Int32 action = ParamInt(script);
        PortCleoAudioSetState(handle, action);
        return true;
    }
    case 0x0AAE:
        PortCleoAudioRemove(ParamInt(script));
        return true;
    case 0x0AAF:
        SetResult(script, PortCleoAudioGetLength(ParamInt(script)));
        return true;
    case 0x0AB9:
        SetResult(script, PortCleoAudioGetState(ParamInt(script)));
        return true;
    case 0x0ABB:
        SetResultFloat(script, PortCleoAudioGetVolume(ParamInt(script)));
        return true;
    case 0x0ABC:
    {
        Int32 handle = ParamInt(script);
        float volume = ParamFloat(script);
        PortCleoAudioSetVolume(handle, volume);
        return true;
    }
    case 0x0AC0:
    {
        Int32 handle = ParamInt(script);
        Int32 looped = ParamInt(script);
        PortCleoAudioSetLooped(handle, looped != 0);
        return true;
    }
    case 0x0AC2:
    {
        Int32 handle = ParamInt(script);
        float x = ParamFloat(script);
        float y = ParamFloat(script);
        float z = ParamFloat(script);
        PortCleoAudioSetPosition(handle, x, y, z);
        return true;
    }
    case 0x0AC3:
    case 0x0AC4:
    case 0x0AC5:
    {
        Int32 handle = ParamInt(script);
        Int32 entity = ParamInt(script);
        PortCleoAudioFollow(handle, opcode == 0x0AC3   ? PORT_CLEO_FOLLOW_OBJECT
                                    : opcode == 0x0AC4 ? PORT_CLEO_FOLLOW_PED
                                                       : PORT_CLEO_FOLLOW_VEHICLE, entity);
        return true;
    }
    case 0x0ABD:  // vehicle siren on
    case 0x0ABE:  // rev_counter.cs gates its needle on engine status
    {
        const Int32 handle = ParamInt(script);
        CVehicle *v = CPools::GetVehiclePool().GetAt(handle);
        SetCondition(script, v && (opcode == 0x0ABE ? v->m_nVehicleFlags.bEngineOn
                                                   : v->m_nVehicleFlags.bSirenOrAlarm));
    }
        return true;
    case 0x0ABF:  // set vehicle engine state
        ParamInt(script);
        ParamInt(script);
        return true;
    case 0x0AB0:  // key pressed
    {
        // v1.1.0 (56) P04: this 0AB0's place in the script (its operand's offset, + 1): a tap is read once here
        unsigned site = (unsigned)(script->PCPointer - script->BaseAddressOfThisScript) + 1u;
        Int32 vk = ParamInt(script);
        // v1.1.0 (56) P01: a custom script also gets a tap it missed between two looks, once (key_state.h's bounded
        // latch); the game's own scripts read the key as it is
        bool down = ctx.thread ? PortCleoIsVirtualKeyDownAt((int)(ctx.thread - gThreads), vk, site) != 0
                               : PortCleoIsVirtualKeyDown(vk) != 0;
        if (!ctx.thread)
        {
            // v1.0.0 (v41): the game's own script (DYOM's scr.scm) always sees every key; its tests tell its text
            // input loop
            if (CGame::bMissionPackGame)
                gDyomTyping.Poll(CTimer::m_FrameCounter, vk, down);
        }
        // a .cs (CLEO/, modloader/*/cleo/) sees no key while DYOM takes a text: Backspace and the letters were Madara
        // Uchia Jutsu Pack's jutsus
        bool answer = PortDyomKeyAnswer(ctx.thread != NULL, ctx.thread && PortIsDyomTyping(), down);
        if (ctx.thread && PortPoolButtonForKey(vk) >= 0 && PortPoolControlsActive())
            answer = false;
        if (ctx.thread && PortInputTraceOn())  // v1.1.0 (56) P04: launcher.conf input_trace=1 only
            PortInputTraceAnswer((int)(ctx.thread - gThreads), ctx.name, vk, site - 1u, answer ? 1 : 0,
                                 PortIsDyomTyping() ? 1 : 0);
        SetCondition(script, answer);
        return true;
    }

    case 0x0AB1:  // CLEO call
    {
        Int32 label = ParamInt(script);
        Int32 count = ParamInt(script);
        if (ctx.state->callDepth >= kMaxCalls)
        {
            Log("%s: 0AB1 calls nested too deep", ctx.name);
            return false;
        }
        CallFrame &frame = ctx.state->calls[ctx.state->callDepth++];
        Int32 *locals = script->GetPointerToLocalVariable(0);
        Int32 arguments[32] = {0};
        memcpy(frame.locals, locals, 32 * sizeof(Int32));
        frame.stackDepth = script->StackDepth;
        frame.andOrState = script->AndOrState;
        frame.cmpFlag = script->CmpFlag;
        frame.notForLatest = script->NotForLatestExpression;
        int keep = count > 32 ? 32 : count;
        for (int i = 0; i < keep; i++)
        {
            if (*script->PCPointer > ARGLIST_LOCAL_ARRAY)
            {
                Log("%s: 0AB1 text arguments are not supported", ctx.name);
                return false;
            }
            script->CollectParameters(1);
            arguments[i] = ScriptParams[0];
        }
        if (count > 32)
            for (Int32 i = 32; i < count; i++)
                script->CollectParameters(1);
        frame.returnAddress = script->PCPointer;
        memcpy(locals, arguments, sizeof(arguments));
        if (!Jump(ctx, script, label))
        {
            Log("%s: 0AB1 call outside the script", ctx.name);
            return false;
        }
        return true;
    }
    case 0x0AB2:  // CLEO return
    {
        Int32 count = ParamInt(script);
        if (ctx.state->callDepth <= 0)
        {
            Log("%s: 0AB2 without a call", ctx.name);
            return false;
        }
        // v1.0.3 (v53): each value into its own slot. CollectParameters(1) writes ScriptParams[0] each time, so
        // the old loop handed the caller (last, junk, junk): DBALL Z's raycast (ret 3 X Y Z) exploded at random
        ScmReturnIO io = {script};
        Int32 results[port_scm_return::kMaxValues];
        int actual = port_scm_return::CollectReturns(io, (int)count, results);
        CallFrame &frame = ctx.state->calls[--ctx.state->callDepth];
        memcpy(script->GetPointerToLocalVariable(0), frame.locals, 32 * sizeof(Int32));
        script->PCPointer = frame.returnAddress;
        script->StackDepth = frame.stackDepth;
        script->AndOrState = frame.andOrState;
        script->CmpFlag = frame.cmpFlag;
        script->NotForLatestExpression = frame.notForLatest;
        // one by one: a caller with fewer variables than values takes its first ones, never reading past its 0
        port_scm_return::StoreReturns(io, results, actual);
        // the call site's return variables are a terminated operand list: after
        // writing the ones the caller has room for, skip the rest and the 0
        SkipParametersToEnd(script);
        return true;
    }
    case 0x0AB3:
    {
        Int32 index = ParamInt(script);
        Int32 value = ParamInt(script);
        if (index >= 0 && index < kSharedVariables)
            gShared[index] = (UInt32)value;
        return true;
    }
    case 0x0AB4:
    {
        Int32 index = ParamInt(script);
        SetResult(script, index >= 0 && index < kSharedVariables ? (Int32)gShared[index] : 0);
        return true;
    }
    case 0x0AB5:  // the nearest car and ped a ped's scanners know
    {
        CPed *ped = CPools::GetPedPool().GetAt(ParamInt(script));
        Int32 vehicleRef = -1, pedRef = -1;
        if (ped && ped->GetPedIntelligence())
        {
            CEntity **vehicles = ped->GetPedIntelligence()->GetNearbyVehicles();
            for (int i = 0; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
            {
                CVehicle *vehicle = (CVehicle *)vehicles[i];
                if (vehicle && vehicle->GetVehicleCreatedBy() != 2 && !vehicle->m_nVehicleFlags.bFadeOut)
                {
                    vehicleRef = CPools::GetVehicleRef(vehicle);
                    break;
                }
            }
            CEntity **peds = ped->GetPedIntelligence()->GetNearbyPeds();
            for (int i = 0; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
            {
                CPed *other = (CPed *)peds[i];
                if (other && other != ped && other->GetCharCreatedBy() == 1 && !other->m_nPedFlags.bFadeOut)
                {
                    pedRef = CPools::GetPedRef(other);
                    break;
                }
            }
        }
        ScriptParams[0] = vehicleRef;
        ScriptParams[1] = pedRef;
        script->StoreParameters(2);
        return true;
    }
    case 0x0AB6:  // the map's waypoint
    {
        Int32 blip = FrontEndMenuManager.m_field2c;
        Int32 index = blip & BLIP_INDEX_MASK;
        bool set = blip && index < NUM_RADAR_TRACES && CRadar::ms_RadarTrace[index].BlipType != BLIPTYPE_UNUSED &&
                   CRadar::ms_RadarTrace[index].ReferenceIndex == (UInt16)((UInt32)blip >> BLIP_REFERENCE_SHIFT) &&
                   CRadar::ms_RadarTrace[index].nBlipDisplayFlag != BLIPDISPLAY_NEITHER;
        if (set)
        {
            CVector position = CRadar::ms_RadarTrace[index].position;
            position.z = CWorld::FindGroundZForCoord(position.x, position.y);
            *(float *)&ScriptParams[0] = position.x;
            *(float *)&ScriptParams[1] = position.y;
            *(float *)&ScriptParams[2] = position.z;
            script->StoreParameters(3);
        }
        else
        {
            for (int i = 0; i < 3; i++)
                SkipOperand(script);
        }
        SetCondition(script, set);
        return true;
    }
    case 0x0ADD:
        Log("%s: opcode %04X is not supported; script stopped", ctx.name, (unsigned)opcode);
        return false;
    case 0x0AB7:
    {
        Int32 handle = ParamInt(script);
        CVehicle *vehicle = CPools::GetVehiclePool().GetAt(handle);
        SetResult(script, vehicle && vehicle->pHandling ? vehicle->pHandling->Transmission.m_nNumberOfGears : 0);
        return true;
    }
    case 0x0AB8:
    {
        Int32 handle = ParamInt(script);
        CVehicle *vehicle = CPools::GetVehiclePool().GetAt(handle);
        SetResult(script, vehicle ? vehicle->m_nCurrentGear : 0);
        return true;
    }
    case 0x0ABA:  // end scripts by name
    {
        char name[260];
        if (!ReadString(script, name, sizeof(name)))
            return false;
        for (int i = 0; i < kMaxThreads; i++)
            if (gThreads[i].used && gThreads[i].active && strcasecmp(gThreads[i].name, name) == 0)
            {
                if (&gThreads[i] == ctx.thread)
                    return false;
                StopThread(&gThreads[i]);
            }
        return true;
    }

    case 0x0AC6:  // a label's address
    {
        Int32 label = ParamInt(script);
        UInt8 *at;
        if (ctx.thread)
        {
            Int64 distance = label < 0 ? -(Int64)label : (Int64)label;
            at = distance < (Int64)ctx.thread->code.size() ? script->BaseAddressOfThisScript + (ptrdiff_t)distance
                                                           : NULL;
        }
        else if (label >= 0)
            at = label < (Int32)sizeof(CTheScripts::ScriptSpace) ? &CTheScripts::ScriptSpace[label] : NULL;
        else
            at = script->BaseAddressOfThisScript + (ptrdiff_t)(-(Int64)label);
        SetResult(script, at ? (Int32)PortPcBridgeCodeAddress(script, at) : 0);
        return true;
    }
    case 0x0AC7:  // a variable's address
    {
        Int32 *variable = script->GetPointerToScriptVariable(SCOPE_LOCAL);
        SetResult(script, variable ? (Int32)PortPcBridgeVariableAddress(script, variable) : 0);
        return true;
    }
    case 0x0AC8:  // allocate memory: freed by 0AC9, when the script ends or on a new game
    {
        Int32 size = ParamInt(script);
        uint32_t address = size > 0 ? PcBridgeAlloc((uint32_t)size, script) : 0;
        SetResult(script, (Int32)address);
        SetCondition(script, address != 0);
        return true;
    }
    case 0x0AC9:
        PcBridgeFree((uint32_t)ParamInt(script));
        return true;

    case 0x0ACA:
    {
        char text[512];
        if (ReadString(script, text, sizeof(text)))
            CHud::SetHelpMessage(text, false, false, false);
        return true;
    }
    case 0x0ACB:
    {
        char text[512];
        if (!ReadString(script, text, sizeof(text)))
            return false;
        UInt32 time = (UInt32)ParamInt(script);
        UInt16 style = (UInt16)ParamInt(script);
        CMessages::AddBigMessage(KeptText(text), time, style > 0 ? style - 1 : 0);
        return true;
    }
    case 0x0ACC:
    {
        char text[512];
        if (!ReadString(script, text, sizeof(text)))
            return false;
        UInt32 time = (UInt32)ParamInt(script);
        CMessages::AddMessage(KeptText(text), time, 0, false);
        return true;
    }
    case 0x0ACD:
    {
        char text[512];
        if (!ReadString(script, text, sizeof(text)))
            return false;
        UInt32 time = (UInt32)ParamInt(script);
        CMessages::AddMessageJumpQ(KeptText(text), time, 0, false);
        return true;
    }
    case 0x0ACE:
    case 0x0ACF:
    case 0x0AD0:
    case 0x0AD1:
    {
        char format[512], text[512];
        if (!ReadString(script, format, sizeof(format)))
            return false;
        UInt32 time = 0;
        UInt16 style = 0;
        if (opcode == 0x0ACF || opcode == 0x0AD0 || opcode == 0x0AD1)
            time = (UInt32)ParamInt(script);
        if (opcode == 0x0ACF)
            style = (UInt16)ParamInt(script);
        FormatString(script, text, sizeof(text), format);
        if (opcode == 0x0ACE)
            CHud::SetHelpMessage(text, false, false, false);
        else if (opcode == 0x0ACF)
            CMessages::AddBigMessage(KeptText(text), time, style > 0 ? style - 1 : 0);
        else if (opcode == 0x0AD0)
            CMessages::AddMessage(KeptText(text), time, 0, false);
        else
            CMessages::AddMessageJumpQ(KeptText(text), time, 0, false);
        SkipParametersToEnd(script);
        return true;
    }
    case 0x0AD2:  // GET_CHAR_PLAYER_IS_TARGETING (also used as a polling condition by RZL)
    {
        const Int32 index = ParamInt(script);
        CPlayerPed *player = index >= 0 && index < WORLD_MAX_PLAYERS ? CWorld::Players[index].pPed : NULL;
        CPed *target = NULL;
        if (player)
        {
            // Same two targeting modes as COMMAND_IS_PLAYER_TARGETTING_CHAR in script6.cpp.
            CEntity *lock = player->GetWeaponLockOnTarget();
            if (lock && lock->GetIsTypePed())
                target = (CPed *)lock;
            else if (TheCamera.m_bUseMouse3rdPerson && player->m_pMouseLockOnRecruitPed)
            {
                CPad *pad = player->GetPadFromPlayer();
                if (pad && pad->GetTarget())
                    target = player->m_pMouseLockOnRecruitPed;
            }
        }
        Int32 ref = target && target != player ? CPools::GetPedRef(target) : -1;
        if (ref != -1 && CPools::GetPedPool().GetAt(ref) != target)
            ref = -1;
        if (ctx.thread && !ctx.thread->targetQueryLogged)
        {
            ctx.thread->targetQueryLogged = true;
            Log("%s: 0AD2 native target query, player=%d ped=%d", ctx.name, (int)index, (int)ref);
        }
        SetResult(script, ref);
        SetCondition(script, ref != -1);
        return true;
    }
    case 0x0AD3:
    {
        // a number is a pointer to the memory that takes the text (DYOM's 0AC8 buffers), as in CLEO 4
        char format[512];
        bool pointer = IsNumberOperand(script);
        uint32_t address = 0;
        Int32 *destination = NULL;
        if (pointer)
            address = (uint32_t)ParamInt(script);
        else
            destination = script->GetPointerToScriptVariable(SCOPE_LOCAL);
        if ((!pointer && !destination) || !ReadString(script, format, sizeof(format)))
            return false;
        if (pointer)
        {
            char text[1024];
            FormatString(script, text, sizeof(text), format);
            uint32_t length = (uint32_t)strlen(text) + 1;
            uint32_t room = length;
            char *target = (char *)PcBridgeResolve(address, &room, true);
            if (target && room)
            {
                if (room < length)
                    length = room;
                memcpy(target, text, length - 1);
                target[length - 1] = 0;
            }
        }
        else
            FormatString(script, (char *)destination, SCRIPT_TEXT_LABEL16_LENGTH, format);
        SkipParametersToEnd(script);
        return true;
    }
    case 0x0AD4:
        Log("%s: opcode 0AD4 (scan string) is not supported; script stopped", ctx.name);
        return false;
    case 0x0AD5:
    {
        Int32 handle = ParamInt(script);
        Int32 offset = ParamInt(script);
        Int32 origin = ParamInt(script);
        FILE *file = OpenFileBySlot(ctx.state, handle);
        SetCondition(script, file && fseek(file, offset, origin) == 0);
        return true;
    }
    case 0x0AD6:
    {
        Int32 handle = ParamInt(script);
        FILE *file = OpenFileBySlot(ctx.state, handle);
        SetCondition(script, file ? (feof(file) != 0) : true);
        return true;
    }
    case 0x0AD7:
    {
        // a number is a pointer to the buffer (DYOM: 0AC8 memory), as in CLEO 4
        Int32 handle = ParamInt(script);
        bool pointer = IsNumberOperand(script);
        uint32_t address = 0;
        Int32 *variable = NULL;
        if (pointer)
            address = (uint32_t)ParamInt(script);
        else
            variable = script->GetPointerToScriptVariable(SCOPE_LOCAL);
        Int32 size = ParamInt(script);
        FILE *file = OpenFileBySlot(ctx.state, handle);
        if (size > kMaxFileBytes)
            size = kMaxFileBytes;
        char *buffer = (char *)variable;
        if (pointer && size > 0)
        {
            uint32_t room = (uint32_t)size;
            buffer = (char *)PcBridgeResolve(address, &room, true);
            if ((uint32_t)size > room)
                size = (Int32)room;
        }
        SetCondition(script, file && buffer && size > 1 && fgets(buffer, (int)size, file) != NULL);
        return true;
    }
    case 0x0AD8:
    {
        Int32 handle = ParamInt(script);
        FILE *file = OpenFileBySlot(ctx.state, handle);
        bool ok = false;
        if (IsNumberOperand(script))
        {
            uint32_t address = (uint32_t)ParamInt(script);
            if (file)
            {
                struct BridgeRo
                {
                    static const void *Resolve(void *, uint32_t addr, uint32_t *len)
                    {
                        return PcBridgeResolve(addr, len, false);
                    }
                };
                cleo_long_write::Result res =
                    cleo_long_write::WriteNullTerminatedSpan(file, BridgeRo::Resolve, NULL, address,
                                                             (size_t)kMaxFileBytes);
                ok = res.ok;
                if (!ok)
                {
                    cleo_diag::GlobalOnce().Note(
                        "[cleo-runtime] ", ctx.name,
                        "%s +0x%X: 0AD8 long write failed (addr=%08X unmapped=%d limit=%d written=%u)", ctx.name,
                        (unsigned)CommandSite(script), (unsigned)address, res.unmapped ? 1 : 0, res.hitLimit ? 1 : 0,
                        (unsigned)res.bytesWritten);
                }
            }
        }
        else
        {
            char text[512];
            bool readOk = ReadString(script, text, sizeof(text));
            ok = file && readOk && fputs(text, file) >= 0;
        }
        if (file)
            fflush(file);
        SetCondition(script, ok);
        return true;
    }
    case 0x0AD9:
    {
        Int32 handle = ParamInt(script);
        char format[512], text[1024];
        if (!ReadString(script, format, sizeof(format)))
            return false;
        FormatString(script, text, sizeof(text), format);
        FILE *file = OpenFileBySlot(ctx.state, handle);
        if (file)
        {
            fputs(text, file);
            fflush(file);
        }
        SkipParametersToEnd(script);
        return true;
    }
    case 0x0ADA:
        Log("%s: opcode 0ADA (scan file) is not supported; script stopped", ctx.name);
        return false;
    case 0x0ADB:
    {
        Int32 model = ParamInt(script);
        Int32 *destination = script->GetPointerToScriptVariable(SCOPE_LOCAL);
        CBaseModelInfo *info = model >= 0 && model < NUM_MODEL_INFOS ? CModelInfo::GetModelInfo(model) : NULL;
        CVehicleModelInfo *vehicle = info && info->GetModelType() == MI_TYPE_VEHICLE ? (CVehicleModelInfo *)info : NULL;
        if (destination)
        {
            memset(destination, 0, SCRIPT_TEXT_LABEL16_LENGTH);
            if (vehicle && vehicle->GetGameName())
                strncpy((char *)destination, vehicle->GetGameName(), SCRIPT_TEXT_LABEL16_LENGTH - 1);
        }
        return true;
    }
    case 0x0ADC:
    {
        char cheat[260];
        ReadString(script, cheat, sizeof(cheat));
        if (PortDyomCheatHeld(ctx.thread != NULL, ctx.thread && PortIsDyomTyping()))
        {
            // v1.0.0 (v41): a word in DYOM's title (TON, COMBO, VOLAR) is not a jutsu's; nor is it once the title is
            // done, so the typed letters go
            CCheat::PortCheatString()[0] = 0;
            SetCondition(script, false);
            return true;
        }
        bool matched = CleoTestCheat(CCheat::PortCheatString(), cheat);
        // v1.1.0 (55) P01 FIX 3: whether a script reaches its cheat test, and whether the typed word matched (V2507's
        // NEONON): once per script and word
        int traced = gCheatTrace.Note(ctx.name, cheat, matched);
        if (traced & cleo_cheat_trace::EV_FIRST_TEST)
            Log("%s tests cheat %s", ctx.name, cheat);
        if (traced & cleo_cheat_trace::EV_FIRST_MATCH)
            Log("%s: cheat %s matched", ctx.name, cheat);
        if (traced & cleo_cheat_trace::EV_FULL)
            Log("cheat tests: %d script/word pairs seen, no more are listed", (int)cleo_cheat_trace::kMaxEntries);
        SetCondition(script, matched);
        return true;
    }
    case 0x0ADE:
    {
        // CLEO 4: the text's address into a number variable; a text variable gets a copy
        char label[16];
        if (!ReadString(script, label, sizeof(label)))
            return false;
        char *text = TheText.Get(label);
        if (IsNumberOperand(script))
            SetResult(script, (Int32)PortPcBridgeTextAddress(text));
        else
            StringResult(script, text ? text : "");
        return true;
    }
    case 0x0ADF:
    {
        char label[64], text[256];
        if (!ReadString(script, label, sizeof(label)) || !ReadString(script, text, sizeof(text)))
        {
            Log("%s: cannot read a dynamic GXT entry; script stopped", ctx.name);
            return false;
        }
        PortModLoaderSetText(label, text);
        return true;
    }
    case 0x0AE0:
    {
        char label[64];
        if (!ReadString(script, label, sizeof(label)))
        {
            Log("%s: cannot read a dynamic GXT key; script stopped", ctx.name);
            return false;
        }
        PortModLoaderRemoveText(label);
        return true;
    }
    case 0x0AE1:
    case 0x0AE2:
    case 0x0AE3:
    {
        // v1.1.0 (56) P04-Fix1 (REG-201): every input operand of the opcode (cleo_sphere_enum.h), so the result lands
        // on the output operand: up to v55 0AE2's pass_wrecked was left unread and turn_indicators2.1.cs's 0AE2 /
        // 8AE2 stored its handle over it
        ScriptParamReader reader(script);
        cleo_sphere::Query query = cleo_sphere::ReadQuery(opcode, reader);
        UInt32 *last = query.kind == cleo_sphere::KIND_PED       ? &ctx.state->lastPed
                       : query.kind == cleo_sphere::KIND_VEHICLE ? &ctx.state->lastVehicle
                                                                  : &ctx.state->lastObject;
        unsigned int cursor = (unsigned int)*last;
        Int32 handle = -1;
        int slot;
        if (query.kind == cleo_sphere::KIND_PED)
        {
            SpherePedPool pool;
            slot = cleo_sphere::Find(query, &cursor, CPools::GetPedPool().GetSize(), pool);
            if (slot >= 0)
                handle = CPools::GetPedRef(CPools::GetPedPool().GetSlot(slot));
        }
        else if (query.kind == cleo_sphere::KIND_VEHICLE)
        {
            SphereVehiclePool pool;
            slot = cleo_sphere::Find(query, &cursor, CPools::GetVehiclePool().GetSize(), pool);
            if (slot >= 0)
                handle = CPools::GetVehicleRef(CPools::GetVehiclePool().GetSlot(slot));
        }
        else
        {
            SphereObjectPool pool;
            slot = cleo_sphere::Find(query, &cursor, CPools::GetObjectPool().GetSize(), pool);
            if (slot >= 0)
                handle = CPools::GetObjectRef(CPools::GetObjectPool().GetSlot(slot));
        }
        *last = (UInt32)cursor;
        SetResult(script, handle);
        SetCondition(script, slot >= 0);
        return true;
    }
    case 0x0AE4:  // folder exists
    case 0x0AE5:  // create folder
    case 0x0B00:  // delete file
    {
        char name[260];
        std::string path;
        if (!ReadString(script, name, sizeof(name)))
            return false;
        bool ok = ResolveFor(ctx, name, opcode != 0x0AE4, path) &&
                  (opcode == 0x0AE4   ? PortCleoIsFolder(path)
                   : opcode == 0x0AE5 ? PortCleoCreateFolder(path)
                                      : PortCleoDeleteFile(path));
        SetCondition(script, ok);
        return true;
    }
    case 0x0B01:  // delete folder, with what is in it if asked
    {
        char name[260];
        std::string path;
        if (!ReadString(script, name, sizeof(name)))
            return false;
        Int32 recursive = ParamInt(script);
        // ResolveFor refuses a name for the game's or the user's folder itself
        SetCondition(script, ResolveFor(ctx, name, true, path) && PortCleoDeleteFolder(path, recursive != 0));
        return true;
    }
    case 0x0B02:  // move file
    case 0x0B03:  // move folder
    case 0x0B04:  // copy file
    case 0x0B05:  // copy folder
    {
        char from[260], to[260];
        if (!ReadString(script, from, sizeof(from)) || !ReadString(script, to, sizeof(to)))
            return false;
        std::string source, target;
        bool ok = ResolveFor(ctx, from, opcode <= 0x0B03, source) && ResolveFor(ctx, to, true, target) &&
                  (opcode == 0x0B02   ? PortCleoMoveFile(source, target)
                   : opcode == 0x0B03 ? PortCleoMoveFolder(source, target)
                   : opcode == 0x0B04 ? PortCleoCopyFile(source, target)
                                      : PortCleoCopyFolder(source, target));
        SetCondition(script, ok);
        return true;
    }
    case 0x0AE6:  // find first file
    {
        char mask[260];
        if (!ReadString(script, mask, sizeof(mask)))
            return false;
        std::string text(mask), folder, pattern;
        size_t slash = text.find_last_of("/\\");
        pattern = slash == std::string::npos ? text : text.substr(slash + 1);
        bool ok = true;
        if (slash != std::string::npos && slash > 0)
            ok = ResolveFor(ctx, text.substr(0, slash).c_str(), false, folder);
        else
            folder = ctx.state->currentDir;
        FileSearch search;
        search.next = 0;
        if (ok)
            PortCleoFindFiles(folder, pattern, search.names);
        Int32 handle = -1;
        // Unclosed find handles otherwise retain one full directory listing per request.
        if (!search.names.empty() && ctx.state->finds.size() < 64 && gFinds.size() < 512)
        {
            handle = gNextFind++;
            ctx.state->finds.push_back(handle);
        }
        SetResult(script, handle);
        if (handle != -1)
        {
            StringResult(script, search.names[0].c_str());
            search.next = 1;
            gFinds[handle] = search;
        }
        else
        {
            SkipOperand(script);
        }
        SetCondition(script, handle != -1);
        return true;
    }
    case 0x0AE7:  // find next file
    {
        std::map<int, FileSearch>::iterator it = gFinds.find(ParamInt(script));
        bool more = it != gFinds.end() && it->second.next < it->second.names.size();
        if (more)
            StringResult(script, it->second.names[it->second.next++].c_str());
        else
            SkipOperand(script);
        SetCondition(script, more);
        return true;
    }
    case 0x0AE8:  // find close
    {
        Int32 handle = ParamInt(script);
        gFinds.erase(handle);
        ctx.state->finds.erase(std::remove(ctx.state->finds.begin(), ctx.state->finds.end(), handle),
                               ctx.state->finds.end());
        return true;
    }

    // IniFiles: a missing int reads as 0x80000000, a missing float or text
    // leaves the variable, and the condition says which
    case 0x0AF0:
    case 0x0AF2:
    case 0x0AF4:
    {
        char file[260], section[128], key[128];
        if (!ReadString(script, file, sizeof(file)) || !ReadString(script, section, sizeof(section)) ||
            !ReadString(script, key, sizeof(key)))
            return false;
        std::string path, value;
        bool found = ResolveFor(ctx, file, false, path) && cleoini::Get(path, section, key, value);
        if (opcode == 0x0AF0)
            SetResult(script, found ? (Int32)strtol(value.c_str(), NULL, 10) : (Int32)0x80000000u);
        else if (!found || value.empty())
        {
            found = false;
            SkipOperand(script);
        }
        else if (opcode == 0x0AF2)
            SetResultFloat(script, (float)atof(value.c_str()));
        else
            StringResult(script, value.c_str());
        SetCondition(script, found);
        return true;
    }
    case 0x0AF1:
    case 0x0AF3:
    case 0x0AF5:
    {
        char value[512] = "";
        bool have = true;
        if (opcode == 0x0AF1)
            snprintf(value, sizeof(value), "%d", (int)ParamInt(script));
        else if (opcode == 0x0AF3)
            snprintf(value, sizeof(value), "%g", ParamFloat(script));
        else
            have = ReadString(script, value, sizeof(value));  // text, or a number: a pointer to it
        char file[260], section[128], key[128];
        if (!ReadString(script, file, sizeof(file)) || !ReadString(script, section, sizeof(section)) ||
            !ReadString(script, key, sizeof(key)))
            return false;
        std::string path;
        SetCondition(script, have && ResolveFor(ctx, file, true, path) && cleoini::Set(path, section, key, value));
        return true;
    }

    case 0x0AE9:
        Log("%s: opcode 0AE9 (pop float) is not supported; script stopped", ctx.name);
        return false;
    case 0x0AEA:
    case 0x0AEB:
    case 0x0AEC:
        // a PC struct pointer -> handle; the pointer side is refused, so no handle
        ParamInt(script);
        SetResult(script, 0);
        return true;
    case 0x0AEE:
    {
        float base = ParamFloat(script);
        float power = ParamFloat(script);
        SetResultFloat(script, (float)pow(base, power));
        return true;
    }
    case 0x0AEF:
    {
        float value = ParamFloat(script);
        float base = ParamFloat(script);
        SetResultFloat(script, base > 0.0f && value > 0.0f ? (float)(log(value) / log(base)) : 0.0f);
        return true;
    }
    case 0x0B10:
    case 0x0B11:
    case 0x0B12:
    case 0x0B13:
    case 0x0B14:
    case 0x0B15:
    case 0x0B16:
    {
        Int32 a = ParamInt(script);
        Int32 b = opcode == 0x0B13 ? 0 : ParamInt(script);
        Int32 result = 0;
        switch (opcode)
        {
        case 0x0B10: result = a & b; break;
        case 0x0B11: result = a | b; break;
        case 0x0B12: result = a ^ b; break;
        case 0x0B13: result = ~a; break;
        case 0x0B14: result = b ? a % b : 0; break;
        case 0x0B15: result = (b < 0 || b >= 32) ? 0 : (Int32)((UInt32)a >> b); break;
        case 0x0B16: result = (b < 0 || b >= 32) ? 0 : (Int32)((UInt32)a << b); break;
        }
        SetResult(script, result);
        return true;
    }
    case 0x0B17:
    case 0x0B18:
    case 0x0B19:
    case 0x0B1A:
    case 0x0B1B:
    case 0x0B1C:
    case 0x0B1D:
    {
        Int32 *variable = script->GetPointerToScriptVariable(SCOPE_LOCAL);
        Int32 value = opcode == 0x0B1A ? 0 : ParamInt(script);
        if (variable)
        {
            switch (opcode)
            {
            case 0x0B17: *variable &= value; break;
            case 0x0B18: *variable |= value; break;
            case 0x0B19: *variable ^= value; break;
            case 0x0B1A: *variable = ~*variable; break;
            case 0x0B1B: *variable = value ? *variable % value : 0; break;
            case 0x0B1C: *variable = (value < 0 || value >= 32) ? 0 : (Int32)((UInt32)*variable >> value); break;
            case 0x0B1D: *variable = (value < 0 || value >= 32) ? 0 : (Int32)((UInt32)*variable << value); break;
            }
        }
        return true;
    }
    case 0x0DD5:  // platform: 0 = PC, which is what the supplied data is
    case 0x0DD6:
    case 0x0DD7:
        SetResult(script, 0);
        return true;
    case 0x0DD8:
    case 0x0DD9:
    case 0x0DDE:
        Log("%s: opcode %04X (native memory) is not supported; script stopped", ctx.name, (unsigned)opcode);
        return false;
    case 0x0DDC:
    {
        Int32 index = ParamInt(script);
        Int32 value = ParamInt(script);
        if (index >= 0 && index < kSharedVariables)
            gShared[index] = (UInt32)value;
        return true;
    }
    case 0x0DDD:
    {
        Int32 index = ParamInt(script);
        SetResult(script, index >= 0 && index < kSharedVariables ? (Int32)gShared[index] : 0);
        return true;
    }
    default:
    {
        // v1.1.0 (55) P05b: reached only for a command no case above handles, so an existing one always wins.
        // A game script (main.scm, a mission pack, DYOM) has no thread: cleo_ext refuses what needs one.
        ScriptExtIo io(script);
        cleo_ext::Call call = {io, PortCleoExtEngine(), gExtLists, (const void *)ctx.thread};
        const char *why = "";
        cleo_ext::Outcome outcome = cleo_ext::Dispatch(opcode, call, &why);
        if (outcome == cleo_ext::kDone)
            return true;
        if (outcome == cleo_ext::kUnsupported)
        {
            NoteExtensionUnsupported(ctx, script, opcode, why);  // nothing consumed: the existing path follows
            return false;
        }
    }
        Log("%s: opcode %04X is not implemented; script stopped", ctx.name, (unsigned)opcode);
        if (ctx.thread) {
            // v1.1.0 (55) P05: the Plugin Manager shows it (written by plugin_runtime.cpp's worker, not here)
            char why[64];
            snprintf(why, sizeof(why), "opcode %04X not implemented", (unsigned)opcode);
            PortRuntimeNote("cleo", ctx.thread->path, "runtime_error", why);
            PortRuntimeFlush("running");
        }
        return false;
    }
}

}  // namespace

// Preserve the full signed operand before the original engine narrows it to UInt16.
extern "C" Int32 *PortCleoArray(CRunningScript *script, UInt32 base, Int32 index, UInt8 width)
{
    if (script->ThisMustBeTheOnlyMissionRunning ||
        (index >= 0 && index < NUM_LOCAL_VARIABLES && base + (UInt32)(index + 1) * width <= NUM_LOCAL_VARIABLES))
        return script->GetPointerToLocalArrayElement(base, (UInt16)index, width);
    Thread *thread = ThreadFor(script);
    if (!thread) return script->GetPointerToLocalArrayElement(base, (UInt16)index, width);
    void *slot = PcBridgeLocalArray(script, script->Locals, base, index, width);
    if (slot) return (Int32 *)slot;
    if (!thread->stop)
        Log("%s: local array outside owned storage (base %u index %d width %u); script stopped",
            thread->name, (unsigned)base, (int)index, (unsigned)width);
    thread->stop = true;
    // Finish only the current instruction with a harmless temporary, never index past Locals.
    static Int32 scratch[256];
    memset(scratch, 0, sizeof(scratch));
    return scratch;
}

extern "C" int PortCleoIsScript(CRunningScript *script)
{
    return ThreadFor(script) != NULL ? 1 : 0;
}

extern "C" signed char PortCleoProcessOpcode(CRunningScript *script, int command)
{
    Thread *thread = ThreadFor(script);
    if (!thread)
    {
        // main.scm or a mission pack's script
        External *external = ExternalFor(script);
        if (!external->parked)
        {
            if (SkipPointerCommand(external, script, command))
                return 0;
            Context ctx = {external, NULL, external->name};
            if (HandleOpcode(ctx, script, command))
                return 0;
            // the command's length is unknown, so the script cannot go on
            Log("[external] %s: stopped at opcode %04X", external->name, (unsigned)command);
            external->parked = true;
        }
        script->ActivateTime = 0xFFFFFFFFu;
        return 1;
    }

    // These start code out of main.scm's ScriptSpace, at an offset a custom
    // script cannot know. CLEO's own 0A92/0A94 are the supported way to start
    // another script.
    if (command == COMMAND_START_NEW_SCRIPT || command == COMMAND_LAUNCH_MISSION)
    {
        Log("%s: starting a main.scm script (command %04X) is not supported; script stopped", thread->name,
            (unsigned)command);
        thread->stop = true;
        return 1;
    }

    Context ctx = {thread, thread, thread->name};
    if (HandleOpcode(ctx, script, command))
        return 0;
    thread->stop = true;
    return 1;
}

extern "C" void PortCleoInitialise()
{
    PortPcBridgeInitialise();
    Scan();
    PortRuntimeFlush("cleo-scanned");
}

// for the PC bridge (pc_compat_game.cpp): a .cs script's or a running game script's struct
extern "C" int PortCleoScriptAlive(CRunningScript *script)
{
    if (ThreadFor(script))
        return 1;
    uintptr_t at = (uintptr_t)script, first = (uintptr_t)&CTheScripts::ScriptsArray[0];
    if (at < first || (at - first) % sizeof(CRunningScript) != 0 || (at - first) / sizeof(CRunningScript) >= NUM_SCRIPTS)
        return 0;
    return script->bActive ? 1 : 0;
}

// a .cs script's own code buffer (0 for the game's scripts, whose code is ScriptSpace)
extern "C" int PortCleoScriptCode(CRunningScript *script, UInt8 **base, UInt32 *size)
{
    Thread *thread = ThreadFor(script);
    if (!thread || thread->code.empty())
        return 0;
    *base = &thread->code[0];
    *size = (UInt32)thread->code.size();
    return 1;
}

namespace {

bool LocateEntity(int kind, int entity, float position[3])
{
    CEntity *found = NULL;
    if (kind == PORT_CLEO_FOLLOW_PED)
        found = CPools::GetPedPool().GetAt(entity);
    else if (kind == PORT_CLEO_FOLLOW_VEHICLE)
        found = CPools::GetVehiclePool().GetAt(entity);
    else if (kind == PORT_CLEO_FOLLOW_OBJECT)
        found = CPools::GetObjectPool().GetAt(entity);
    if (!found)
        return false;
    CVector at = found->GetPosition();
    position[0] = at.x;
    position[1] = at.y;
    position[2] = at.z;
    return true;
}

// drops the state of the game's scripts that have ended
void SweepExternal()
{
    std::map<CRunningScript *, External *>::iterator it = gExternal.begin();
    while (it != gExternal.end())
    {
        std::map<CRunningScript *, External *>::iterator next = it;
        ++next;
        if (!it->first->bActive)
            DropExternal(it);
        it = next;
    }
}

// TIMERA / TIMERB: the unclipped game clock RunThreads last saw
UInt32 gLastTimerMs;
bool gTimerPrimed;

// The thread RunThreads is running now, for PortCleoTraceCommand's HUD mark
Thread *gRunningThread;
unsigned int gPerfHudPastBudget;  // HUD script runs past the budget since the last [perf] line

// The commands that draw for this frame only: a script that skips a frame makes them blink
bool DrawsThisFrame(int opcode)
{
    switch (opcode & 0x7FFF)
    {
    case 0x033E:  // DISPLAY_TEXT
    case 0x038D:  // DRAW_SPRITE
    case 0x038E:  // DRAW_RECT
    case 0x03F0:  // USE_TEXT_COMMANDS
    case 0x045A:  // DISPLAY_TEXT_WITH_NUMBER
    case 0x045B:  // DISPLAY_TEXT_WITH_2_NUMBERS
    case 0x045C:  // DISPLAY_TEXT_WITH_FLOAT (as the CLEO library names it)
    case 0x074B:  // DRAW_SPRITE_WITH_ROTATION
        return true;
    default:
        return false;
    }
}

// v1.0.0: Madara Uchia Jutsu Pack's high jump (cleo/salto.cs, thread IVKYO_JUMP) is off at every start; the CLEO menu's
// JUTSU tab and the in-game settings switch it on for the session (PortSetMadaraJumpEnabled). While off its thread is
// held where it is, not run
int gMadaraJump;

bool MadaraJumpThread(const Thread &thread)
{
    if (strcasecmp(thread.name, "IVKYO_JUMP") == 0 || strcasecmp(thread.name, "salto") == 0)
        return true;
    return EndsWithNoCase(thread.path, "/salto.cs") || EndsWithNoCase(thread.path, "\\salto.cs") ||
           strcasecmp(thread.path.c_str(), "salto.cs") == 0;
}

void RunThreads()
{
    CPlayerPed *player = FindPlayerPed(0);
    if (!player)
        return;

    if (!gStarted || (gLastPlayer && player != gLastPlayer))
    {
        if (gStarted)
            StopAll();
        gLastPlayer = player;
        StartAll();
    }
    gLastPlayer = player;

    // TIMERA and TIMERB (locals 32 and 33): CTheScripts::Process adds the frame's milliseconds to every script in
    // its list before running it, and CLEO's scripts are in that list on PC. These threads never were, so their
    // timers stood at 0: rev_counter's needle and gear (its TIMERB is each frame's delta) and its C+Alt switch
    // (TIMERA >= 500) never moved. Unclipped time, as the game's own scripts count it
    {
        UInt32 now = CTimer::m_snTimeInMillisecondsNonClipped;
        UInt32 step = (gTimerPrimed && now >= gLastTimerMs) ? now - gLastTimerMs : 0;
        if (step > 1000)
            step = 1000;  // a load or a long stall: no script should see seconds pass in one frame
        gLastTimerMs = now;
        gTimerPrimed = true;
        for (int i = 0; i < kMaxThreads; i++)
        {
            if (!gThreads[i].used || !gThreads[i].active)
                continue;
            gThreads[i].script.Locals[SCRIPT_TIMERA] += (Int32)step;
            gThreads[i].script.Locals[SCRIPT_TIMERB] += (Int32)step;
        }
    }

    // wall time: clock() would count the render thread's work too
    unsigned long long started = PortNanoseconds();
    const unsigned long long budget = kFrameBudgetMs * 1000000ull;
    const unsigned long long hudBudget = (kFrameBudgetMs + kHudGraceMs) * 1000000ull;
    const unsigned long long decryptBudget = (kFrameBudgetMs + kDecryptGraceMs) * 1000000ull;
    int totalSteps = 0;
    int first = gNextThread;
    bool deferred = false;
    gNextThread = 0;
    for (int n = 0; n < kMaxThreads; n++)
    {
        int i = (first + n) % kMaxThreads;
        Thread &thread = gThreads[i];
        if (!thread.used || !thread.active)
            continue;
        if (!__atomic_load_n(&gMadaraJump, __ATOMIC_ACQUIRE) && MadaraJumpThread(thread))
            continue;
        if (CTimer::GetTimeInMilliseconds() < thread.script.ActivateTime)
            continue;
        bool overBudget = totalSteps >= kStepsPerFrame || PortNanoseconds() - started > budget;
        if (overBudget)
        {
            if (!deferred)
            {
                deferred = true;
                gNextThread = i;  // the rest go first next frame
            }
            // a HUD script still runs (to its next wait, within the grace): fix 5 left the speedometer, the last of
            // 75 scripts, out of every other frame, and its sprites blinked
            if (!thread.drawsHud || PortNanoseconds() - started > hudBudget)
                continue;
            gPerfHudPastBudget++;
        }

        if (!thread.announced)
        {
            thread.announced = true;
            Log("running %s", thread.name);
        }
        int steps = 0;
        UInt8 *codeBegin = thread.code.empty() ? NULL : &thread.code[0];
        UInt8 *codeEnd = codeBegin ? codeBegin + thread.code.size() : NULL;
        // v1.0.3 (v53): a limit reached marks the thread, which stops at the first command outside an AND/OR block
        port_cleo_budget::Gate gate;
        const unsigned long long atomicGrace = kAtomicGraceMs * 1000000ull;
        gRunningThread = &thread;
        for (;;)
        {
            bool decryptBurst = thread.selfModified && !thread.hasWaited;
            int stepCap = decryptBurst ? kDecryptBurstSteps : kStepsPerThread;
            bool reached = gate.Pending() || steps >= stepCap ||
                           (!thread.drawsHud && !decryptBurst && totalSteps >= kStepsPerFrame);
            // the clock every 64 commands, not before each: a script command is well under a microsecond, and
            // clock_gettime once per command was a measurable part of CLEO's 2-3 ms a frame on the phone
            if (!reached && (steps & 63) == 63)
            {
                unsigned long long curLimit = port_cleo_budget::ThreadLimitNs(thread.drawsHud, decryptBurst, budget,
                                                                              hudBudget, decryptBudget, atomicGrace);
                reached = PortNanoseconds() - started > curLimit;
            }
            if (gate.MustYield(steps, reached, thread.script.AndOrState != 0))
                break;
            if (thread.stop)
                break;
            if (thread.script.PCPointer < codeBegin || thread.script.PCPointer >= codeEnd)
            {
                Log("%s: run past the end of the script", thread.name);
                PortRuntimeNote("cleo", thread.path, "ended", "ran past the end of its code");
                thread.stop = true;
                break;
            }
            Int8 result = thread.script.ProcessOneCommand();
            steps++;
            totalSteps++;
            thread.perfSteps++;
            if (result || !thread.script.bActive)
            {
                if (result)
                    thread.hasWaited = true;
                break;
            }
            if (CTimer::GetTimeInMilliseconds() < thread.script.ActivateTime)
            {
                thread.hasWaited = true;
                break;
            }
        }
        gRunningThread = NULL;

        if (thread.stop || !thread.script.bActive)
        {
            if (thread.stop)
                Log("%s: stopped by a command", thread.name);
            StopThread(&thread);
        }
        else if (steps >= ((thread.selfModified && !thread.hasWaited) ? kDecryptBurstSteps : kStepsPerThread))
        {
            thread.script.ActivateTime = CTimer::GetTimeInMilliseconds() + 1;
        }
    }
}

}  // namespace

static void SkinNoteModelChange(CRunningScript *script);  // below

extern "C" void PortCleoTraceCommand(CRunningScript *script, int opcode)
{
    gTraceScript = script;
    gTracePC = script->PCPointer;
    gTraceOpcode = opcode;
    gTraceFrame = CTimer::m_FrameCounter;
    if (gRunningThread && !gRunningThread->drawsHud && &gRunningThread->script == script && DrawsThisFrame(opcode))
        gRunningThread->drawsHud = true;
    // 09C7 SET_PLAYER_MODEL: the skin change itself, for the [skin] log
    if ((opcode & 0x7FFF) == 0x09C7)
        SkinNoteModelChange(script);
}

// For the crash handler (osw_linux.cpp): the script command begun last, or "" before the first. It reads only fixed
// arrays and the trace, as the process is dying
extern "C" const char *PortCleoCrashContext()
{
    static char text[256];
    text[0] = 0;
    if (!gTraceScript)
        return text;

    uintptr_t at = (uintptr_t)gTraceScript, first = (uintptr_t)&gThreads[0].script;
    const Thread *thread = NULL;
    if (at >= first && (at - first) / sizeof(Thread) < (uintptr_t)kMaxThreads)
        thread = &gThreads[(at - first) / sizeof(Thread)];

    UInt8 *start = gTracePC - 2;
    UInt8 *space = (UInt8 *)&CTheScripts::ScriptSpace[0];
    const UInt8 *base = start >= space && start < space + sizeof(CTheScripts::ScriptSpace)
                            ? space
                            : gTraceScript->BaseAddressOfThisScript;
    // a game script's ScriptName is 8 characters, not always terminated
    snprintf(text, sizeof(text), "last script command: %.*s+0x%lX opcode %04X (%s, frame %u)\n",
             thread ? (int)sizeof(thread->name) : SCRIPT_TEXT_LABEL_LENGTH,
             thread ? thread->name : gTraceScript->ScriptName, (unsigned long)(start - base), (unsigned)gTraceOpcode,
             thread ? "CLEO script" : "the game's script", (unsigned)gTraceFrame);
    return text;
}

// bMissionPackGame, for the Android overlay (main.c)
extern "C" int PortMadaraJumpEnabled() { return __atomic_load_n(&gMadaraJump, __ATOMIC_ACQUIRE); }

extern "C" int PortIsDyomTyping(void)
{
    if (!CGame::bMissionPackGame)
        return 0;
    return gDyomTyping.Active(CTimer::m_FrameCounter) || PortCleoIsTypingVirtualText() ? 1 : 0;
}

extern "C" void PortSetMadaraJumpEnabled(int on)
{
    int was = __atomic_exchange_n(&gMadaraJump, on ? 1 : 0, __ATOMIC_ACQ_REL);
    if (was != (on ? 1 : 0))
        Log("Madara high jump (salto.cs): %s", on ? "on" : "off");
}

extern "C" int PortMissionPackId()
{
    return CGame::bMissionPackGame;
}

// The scripts' share of the frame, for the [perf] line (osw_linux.cpp's SampleFrameRate)
static unsigned long long gPerfCleoNs;
static unsigned int gPerfCleoTicks;
// v1.1.0 (55) P09: running totals for the Performance Monitor (never reset: it takes differences), CLEO without Lua
static unsigned long long gMonitorCleoNs, gMonitorLuaNs;

extern "C" void PortCleoMonitorTotals(unsigned long long *cleo, unsigned long long *lua)
{
    *cleo = gMonitorCleoNs;
    *lua = gMonitorLuaNs;
}

// HUD script runs past the 8 ms budget since the last call, for the [perf] line
extern "C" unsigned int PortCleoTakeHudPastBudget()
{
    unsigned int n = gPerfHudPastBudget;
    gPerfHudPastBudget = 0;
    return n;
}

extern "C" void PortCleoTakeTiming(unsigned long long *ns, unsigned int *ticks)
{
    *ns = gPerfCleoNs;
    *ticks = gPerfCleoTicks;
    gPerfCleoNs = 0;
    gPerfCleoTicks = 0;
}

// The three scripts that ran the most commands since the last call, for the [perf] line: "name N, name N, name N"
// (commands a tick), or "" when none ran
extern "C" void PortCleoTopScripts(char *out, int size, unsigned int ticks)
{
    int best[3] = {-1, -1, -1};
    for (int i = 0; i < kMaxThreads; i++)
    {
        if (!gThreads[i].used || !gThreads[i].perfSteps)
            continue;
        for (int k = 0; k < 3; k++)
        {
            if (best[k] == -1 || gThreads[i].perfSteps > gThreads[best[k]].perfSteps)
            {
                for (int m = 2; m > k; m--)
                    best[m] = best[m - 1];
                best[k] = i;
                break;
            }
        }
    }
    int used = 0;
    out[0] = 0;
    for (int k = 0; k < 3 && best[k] != -1 && used < size; k++)
        used += snprintf(out + used, size - used, "%s%s %u", k ? ", " : "", gThreads[best[k]].name,
                         ticks ? gThreads[best[k]].perfSteps / ticks : gThreads[best[k]].perfSteps);
    for (int i = 0; i < kMaxThreads; i++)
        gThreads[i].perfSteps = 0;
}

// ---- [skin]: GTA IND's skin selector (CLEO/skin_o.cs) on the phone ----
// skin_o.cs: L1+L2 then L2 let go is the previous skin (its @2 -= 1), L1+R2 then R2 let go the next (@2 += 1). It
// writes the CLEO\SKIN.IMG entry's name into its own LOAD_SPECIAL_CHARACTER 10 (023C) and loads it as model 299. A
// few lines a press, none in steady state

namespace {

int gSkinLines = 400;  // the most [skin] lines a run writes

bool SkinScript(const Thread *thread)
{
    return thread && strncasecmp(thread->name, "skin_o", 6) == 0;
}

Thread *FindSkinThread()
{
    for (int i = 0; i < kMaxThreads; i++)
        if (gThreads[i].used && SkinScript(&gThreads[i]))
            return &gThreads[i];
    return NULL;
}

void SkinLog(const char *format, ...)
{
    if (gSkinLines <= 0)
        return;
    if (--gSkinLines == 0)
    {
        fputs("[skin] (no more [skin] lines this run)\n", stderr);
        return;
    }
    va_list args;
    va_start(args, format);
    fputs("[skin] ", stderr);
    vfprintf(stderr, format, args);
    fputc('\n', stderr);
    va_end(args);
}

// once a change of the touch shoulders: where skin_o is when a combo goes down or up
void TraceSkinCombo()
{
    static unsigned int last;
    unsigned int held = PortScriptPadHeld() & 0xF0u;  // 00E1's 4 L1, 5 L2, 6 R1, 7 R2
    if (held == last)
        return;
    bool wasCombo = (last & 0x10u) && (last & 0xA0u);
    last = held;
    bool combo = (held & 0x10u) && (held & 0xA0u);
    if (combo == wasCombo)
        return;
    Thread *thread = FindSkinThread();
    if (!thread)
    {
        SkinLog("touch L1+%s %s: skin_o.cs is not running", ((combo ? held : last) & 0x20u) ? "L2" : "R2",
                combo ? "down" : "up");
        return;
    }
    SkinLog("touch shoulders %s%s%s%s %s: %s at +0x%X, %s, waits %d ms", held & 0x10u ? "L1 " : "",
            held & 0x20u ? "L2 " : "", held & 0x40u ? "R1 " : "", held & 0x80u ? "R2 " : "", combo ? "down" : "up",
            thread->name, (unsigned)(thread->script.PCPointer - thread->script.BaseAddressOfThisScript),
            thread->active ? "running" : "stopped",
            (int)(thread->script.ActivateTime - CTimer::GetTimeInMilliseconds()));
}

}  // namespace

static void SkinNoteModelChange(CRunningScript *script)
{
    Thread *thread = ThreadFor(script);
    if (!thread)
        return;  // the game's own scripts (a new game's CJ): not the selector
    SkinLog("%s +0x%X: SET_PLAYER_MODEL (09C7), player model now %d", thread->name,
            (unsigned)(script->PCPointer - script->BaseAddressOfThisScript),
            FindPlayerPed() ? (int)FindPlayerPed()->GetModelIndex() : -1);
}

// Phase 7H: a SET_PLAYER_MODEL the 7F guard refused (script13.cpp), with why: a CLEO script's in the [skin] log; the
// game's own scripts' too, as they never pass a bad model
extern "C" void PortScriptNoteModelReject(CRunningScript *script, int model, const char *why)
{
    Thread *thread = ThreadFor(script);
    SkinLog("%.*s +0x%X: SET_PLAYER_MODEL (09C7) %d refused: %s", thread ? (int)sizeof(thread->name) : 8,
            thread ? thread->name : script->ScriptName,
            (unsigned)(script->PCPointer - script->BaseAddressOfThisScript), model, why);
}

// LOAD_SPECIAL_CHARACTER (script3.cpp): the slot and the name as the command read it, once a change of either
extern "C" void PortScriptNoteSpecialChar(CRunningScript *script, int slot, int model, const char *name)
{
    static char last[32][32];
    if (slot < 1 || slot > 32)
        return;
    if (strncmp(last[slot - 1], name, sizeof(last[0]) - 1) == 0)
        return;
    strncpy(last[slot - 1], name, sizeof(last[0]) - 1);
    Thread *thread = ThreadFor(script);
    SkinLog("%.*s +0x%X: LOAD_SPECIAL_CHARACTER %d (model %d) \"%s\"", thread ? (int)sizeof(thread->name) : 8,
            thread ? thread->name : script->ScriptName,
            thread ? (unsigned)(script->PCPointer - script->BaseAddressOfThisScript) : 0u, slot, model, name);
}

int PortCleoThreadCount()
{
    int n = 0;
    for (int i = 0; i < kMaxThreads; ++i)
        if (gThreads[i].used && gThreads[i].active) ++n;
    return n;
}

extern "C" void PortCleoTick()
{
    SweepExternal();
    TraceSkinCombo();
    unsigned long long started = PortNanoseconds();
    RunThreads();
    unsigned long long luaStarted = PortNanoseconds();
    gMonitorCleoNs += luaStarted - started;
#ifdef __ANDROID__
    PortMoonLoaderTick();
#endif
    gMonitorLuaNs += PortNanoseconds() - luaStarted;
    gPerfCleoNs += PortNanoseconds() - started;
    gPerfCleoTicks++;
    // after the scripts, so that the game's own (which ran earlier in the
    // frame) and the .cs ones both see the next state once
    PortCleoInputAdvance();
}

// v1.1.0 (56) P04: with launcher.conf input_trace=1, the clock set (not its own minute) and the weather changed: what a
// Cheat Indonesia time / weather step did
static void TraceClockAndWeather()
{
    if (!PortInputTraceOn())
        return;
    static int hours = -1, minutes = -1, weather = -1, forced = -1;
    int h = CClock::ms_nGameClockHours, m = CClock::ms_nGameClockMinutes;
    int jump = input_trace::ClockJump(hours, minutes, h, m);
    if (jump > 0)
        PortInputTraceNote("clock set %02d:%02d -> %02d:%02d", hours, minutes, h, m);
    hours = h;
    minutes = m;
    int w = CWeather::NewWeatherType, f = CWeather::ForcedWeatherType;
    if (weather != -1 && (w != weather || f != forced))
        PortInputTraceNote("weather %d -> %d (forced %d -> %d)", weather, w, forced, f);
    weather = w;
    forced = f;
}

extern "C" void PortCleoFrame()
{
    static bool wasPaused;
    bool paused = CTimer::m_UserPause || CTimer::m_CodePause;
    if (paused && !wasPaused)
        PortCleoInputRelease();
    wasPaused = paused;
    PortCleoAudioPause(PORT_CLEO_PAUSE_GAME, paused);
    if (paused)
        return;

    TraceClockAndWeather();

    CVector position = TheCamera.GetPosition();
    CVector forward = TheCamera.GetForward();
    CVector up = TheCamera.GetUp();
    float at[3] = {position.x, position.y, position.z};
    float ahead[3] = {forward.x, forward.y, forward.z};
    float above[3] = {up.x, up.y, up.z};
    PortCleoAudioProcess(at, ahead, above, FrontEndMenuManager.m_PrefsSfxVolume / (float)VOLUME_MAX, LocateEntity);
}

extern "C" void PortCleoHold(int reason, int held)
{
    PortCleoAudioPause(reason, held != 0);
    if (held)
        PortCleoInputRelease();
}

extern "C" void PortCleoScriptReset(CRunningScript *script)
{
    std::map<CRunningScript *, External *>::iterator it = gExternal.find(script);
    if (it != gExternal.end())
        DropExternal(it);
}

extern "C" void PortCleoReset()
{
    StopAll();
    gDyomTyping.Reset();
    gCheatTrace.Reset();  // v1.1.0 (55): each game lists its cheat tests again
#ifdef __ANDROID__
    PortMoonLoaderReset();
#endif
    while (!gExternal.empty())
        DropExternal(gExternal.begin());
    PortPcBridgeReset();  // every 0AC8 allocation and mapped address
    gExtLists.ReleaseOwner(NULL);  // v1.1.0 (55) P05b: every CLEO+ list
    gExtLogged.clear();
    gFinds.clear();
    gMissingAudio.clear();
    PortCleoPathCacheInvalidate();
    memset(gShared, 0, sizeof(gShared));
    gLastPlayer = NULL;
    gNextThread = 0;
    gTimerPrimed = false;
    gTraceScript = NULL;
    gTracePC = NULL;
    gTraceOpcode = 0;
    gTraceFrame = 0;
    cleo_diag::GlobalOnce().Clear();
    PortCleoAudioStopAll();
    PortCleoInputRelease();
}
