// Android pure Lua scripts. Each file owns one VM and a set of cooperative jobs.
// Do not open io/os/debug, load binary chunks or expose native pointers.
//
// v1.1.0 (55) P10: every name comes from moon_api.def (registered here; the docs and the launcher's scanner are checked
// against it); drawing goes through moon_render.h's per-frame queue (drawn by the HUD pass, PortMoonLoaderDraw), the
// gtaind.* touch buttons through moon_touch.h (the Android overlay draws them). A script that fails or ends loses its
// threads, fonts, textures and buttons at once.
#include "moonloader.h"
#include "win32_virtual.h"
#include "modloader.h"
#ifndef MOON_HOST
#include "platform.h"
#include "cleo_input.h"
#include "cleo.h"  // v1.0.0 (v41): PortIsDyomTyping
#include "pc_compat_game.h"
#else
#include "pc_compat_bridge.h"
#include <string>
unsigned long long PortNanoseconds();  // the host tests' clock (tests/lua/moon_host.cpp)
unsigned long long PortThreadNanoseconds();  // the host tests' thread CPU clock
#endif
#include "moon_render.h"
#include "moon_touch.h"
#include "moon_ui_lua.inc"  // v1.1.0 (55) P10: kMoonUiLua, generated from moon_ui.lua
#ifndef MOON_HOST
#include "plugin_runtime.h"  // v1.1.0 (55) P05: the launcher's policy before a script runs
#define MOON_NOTE(path, state, reason) PortRuntimeNote("lua", path, state, reason)
#define MOON_FLUSH() PortRuntimeFlush("lua-runtime")
#else
extern void HostNote(const std::string &path, const char *state, const std::string &reason);
#define MOON_NOTE(path, state, reason) HostNote(path, state, reason)
#define MOON_FLUSH() ((void)0)
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <math.h>
#include <time.h>
#include <sys/stat.h>
#include <algorithm>
#include <vector>
#include <string>
#ifdef _WIN32
#include <direct.h>
#include <io.h>
#define MOON_MKDIR(p) _mkdir(p)
#define strcasecmp _stricmp  // the host tests (MinGW hides strcasecmp in strict C++98)
#else
#include <unistd.h>
#define MOON_MKDIR(p) mkdir(p, 0755)
#endif
extern "C" {
#include "lua.h"
#include "lualib.h"
#include "lauxlib.h"
}
#ifndef MOON_HOST
#include <pthread.h>
#include <rtpng.h>
#include "Core/World.h"
#include "Core/Pools.h"
#include "Core/Clock.h"
#include "Core/Timer.h"
#include "Core/Game.h"
#include "Core/player.h"
#include "Peds/PlayerPed.h"
#include "Peds/PedIntelligence.h"
#include "Event/Events.h"
#include "Task/TaskAttack.h"
#include "Peds/copped.h"
#include "Vehicles/Heli.h"
#include "Renderer/Streaming.h"
#include "Renderer/weather.h"
#include "Renderer/font.h"
#include "Renderer/sprite2d.h"
#include "Renderer/Sprite.h"
#include "FrontEnd/hud.h"
#include "Control/carctrl.h"
#include "Control/script.h"
#include "Text/messages.h"
#include "ModelInfo/ModelInfo.h"
#include "Audio/AudioEngine.h"
#include "skeleton/skeleton.h"
#include "gtaind_mods.h"  // PortHudSuspend / PortHudResume
#endif
#undef fopen
#undef fclose
#undef fread
#undef fwrite
#undef fgets
#undef fputs
#undef fseek
#undef ftell

#ifdef MOON_HOST
// tests/lua/moon_host.cpp
int HostStall(lua_State *L);
void *HostLoadTexture(const std::string &path, int *width, int *height);
void HostDestroyTexture(void *texture);
float HostScreenWidth();
float HostScreenHeight();
unsigned HostClock();
bool HostDyomTyping();
#endif

namespace {
enum { IMPL_ENGINE, IMPL_RENDER, IMPL_TOUCH, IMPL_CORE, IMPL_NONE };
enum { ST_SUPPORTED, ST_PARTIAL, ST_UNSUPPORTED };
struct ApiEntry {
    const char *name, *group;
    int impl, status;
    const char *note;
};
#define MOON_API(name, group, impl, status, note) {#name, #group, IMPL_##impl, ST_##status, note},
const ApiEntry kApi[] = {
#include "moon_api.def"
};
#undef MOON_API
const size_t kApiCount = sizeof(kApi) / sizeof(kApi[0]);

const int MAX_SCRIPTS = 32, MAX_JOBS = 128;

struct Script {
    lua_State *root;
    std::string name, path, directory, packPrefix;
    size_t bytes;
    int id;     // 1..32: the owner of its fonts, textures and buttons
    bool dead;  // failed or ended: its jobs go, its resources are released
};
struct Job {
    Script *owner;
    lua_State *co;
    int ref;
    unsigned wake;
    bool chunk;
    bool sleeping;
};
std::vector<Script *> scripts;
std::vector<Job> jobs;
std::string folder;
unsigned now;
size_t cursor, running;
unsigned long long deadline;
// v1.1.0 (56) P11: the running resume's own budget: its start on the wall and thread CPU clocks, and the file/texture
// time credited to it (IoTime). A script is stopped for its own Lua time, not for the frame's wall clock: a script
// started late in the frame, or a game thread preempted by the system, is not killed for time it did not use
const unsigned long long kScriptBudgetNs = 2000000ULL;
unsigned long long resumeWall, resumeCpu, ioCredit;
bool previous[256], keys[256];
moon_render::Queue gRender;
moon_touch::Registry gTouch;
unsigned gTouchMask;  // the overlay's reasons (moon_touch Suspend); DYOM typing and the pause are added per tick

#ifndef MOON_HOST
pthread_mutex_t gTouchLock = PTHREAD_MUTEX_INITIALIZER;
struct TouchLock {
    TouchLock() { pthread_mutex_lock(&gTouchLock); }
    ~TouchLock() { pthread_mutex_unlock(&gTouchLock); }
};
#else
struct TouchLock {
    TouchLock() {}
};
#endif

enum { SUSPEND_PAUSE = 1, SUSPEND_DYOM = 2 };  // native reasons; the overlay's start at 4 (LuaTouchButtons.java)

void *Allocate(void *ud, void *ptr, size_t old, size_t size)
{
    Script *script = (Script *)ud;
    if (!ptr) old = 0;
    size_t used = script->bytes - old;
    if (size > 4*1024*1024 - used) return NULL;
    if (!size) { free(ptr); script->bytes = used; return NULL; }
    void *p = realloc(ptr, size);
    if (p) script->bytes = used + size;
    return p;
}

void Log(const char *text)
{
    FILE *f = fopen((folder + "/moonloader.log").c_str(), "a");
    if (!f) return;
    fprintf(f, "[%u] %s: %.1024s\n", now, running < jobs.size() ? jobs[running].owner->name.c_str() : "loader",
            text ? text : "Lua error");
    fclose(f);
}

Script *Current()
{
    return running < jobs.size() ? jobs[running].owner : NULL;
}

int Owner()
{
    Script *s = Current();
    return s ? s->id : 0;
}

// ---- textures: loaded in the Lua tick, never while drawing ----
#ifndef MOON_HOST
const RwInt32 kMaxTextureSide = 1024;

void *LoadTexture(const std::string &path, int *width, int *height)
{
    RwImage *image = RtPNGImageRead(path.c_str());
    if (!image) return NULL;
    RwInt32 w = RwImageGetWidth(image), h = RwImageGetHeight(image), longest = w > h ? w : h;
    if (longest > kMaxTextureSide) {
        RwInt32 sw = (RwInt32)((long long)w * kMaxTextureSide / longest), sh = (RwInt32)((long long)h * kMaxTextureSide / longest);
        RwImage *smaller = RwImageCreateResample(image, sw > 0 ? sw : 1, sh > 0 ? sh : 1);
        RwImageDestroy(image);
        if (!smaller) return NULL;
        image = smaller;
    }
    RwTexture *texture = NULL;
    RwInt32 rw, rh, depth, flags;
    if (RwImageFindRasterFormat(image, rwRASTERTYPETEXTURE, &rw, &rh, &depth, &flags)) {
        RwRaster *raster = RwRasterCreate(rw, rh, depth, flags);
        if (raster) {
            if (RwRasterSetFromImage(raster, image)) texture = RwTextureCreate(raster);
            if (!texture) RwRasterDestroy(raster);
        }
        *width = rw;
        *height = rh;
    }
    RwImageDestroy(image);
    if (texture) RwTextureSetFilterMode(texture, rwFILTERLINEAR);
    return texture;
}

void DestroyTexture(void *texture)
{
    if (texture) RwTextureDestroy((RwTexture *)texture);
}
#else
void *LoadTexture(const std::string &path, int *width, int *height) { return HostLoadTexture(path, width, height); }
void DestroyTexture(void *texture) { HostDestroyTexture(texture); }
#endif

// a script's fonts, textures and buttons go (it failed, ended, or the session ends)
void ReleaseResources(Script *s)
{
    void *natives[moon_render::MAX_TEXTURES];
    int n = gRender.ReleaseOwner(s->id, natives, moon_render::MAX_TEXTURES);
    for (int i = 0; i < n; ++i) DestroyTexture(natives[i]);
    TouchLock lock;
    gTouch.RemoveOwner(s->id);
}

// failed (an error) or ended (no job left): its jobs are dropped as the tick meets them
void EndScript(Script *s, const char *state, const std::string &reason)
{
    if (s->dead) return;
    s->dead = true;
    ReleaseResources(s);
    MOON_NOTE(s->path, state, reason);
    MOON_FLUSH();
}

bool HasJobs(const Script *s)
{
    for (size_t i = 0; i < jobs.size(); ++i)
        if (jobs[i].owner == s) return true;
    return false;
}

void Budget(lua_State *L, lua_Debug *)
{
    unsigned long long allowed = kScriptBudgetNs + ioCredit;
    if (PortNanoseconds() - resumeWall < allowed) return;  // cheap first: thread time is never more than wall time
    if (PortThreadNanoseconds() - resumeCpu >= allowed) luaL_error(L, "frame budget exceeded");
}

int Wait(lua_State *L)
{
    int ms = luaL_optint(L, 1, 0);
    jobs[running].sleeping = ms == -1;
    jobs[running].wake = now + (ms > 0 ? ms : 0);
    return lua_yield(L, 0);
}

void AddJob(Script *s, lua_State *from, int index, bool chunk)
{
    Job j = {s, lua_newthread(from), 0, now, chunk, false};
    j.ref = luaL_ref(from, LUA_REGISTRYINDEX);
    lua_pushvalue(from, index);
    lua_xmove(from, j.co, 1);
    lua_sethook(j.co, Budget, LUA_MASKCOUNT, 500);
    jobs.push_back(j);
}

int Spawn(lua_State *L)
{
    luaL_checktype(L, 1, LUA_TFUNCTION);
    if (running >= jobs.size()) return luaL_error(L, "lua_thread.create: only from a running script");
    if (jobs.size() >= (size_t)MAX_JOBS) return luaL_error(L, "thread limit");
    AddJob(jobs[running].owner, L, 1, false);
    return 0;
}

int Print(lua_State *L)
{
    for (int i = 1; i <= lua_gettop(L); ++i)
        Log(lua_isboolean(L,i) ? (lua_toboolean(L,i) ? "true" : "false") :
            lua_isstring(L,i) ? lua_tostring(L,i) : luaL_typename(L,i));
    return 0;
}

// Integer bit operations used by HUD colour packing and flag checks.
static uint32_t BitArg(lua_State *L, int index)
{
    double n = luaL_checknumber(L,index);
    if (!(n >= -9007199254740991.0 && n <= 9007199254740991.0) || (double)(int64_t)n != n)
        luaL_error(L,"bit: expected an exact integer");
    return (uint32_t)(int64_t)n;
}

static int BitOp(lua_State *L)
{
    int op = lua_tointeger(L,lua_upvalueindex(1));
    uint32_t v = BitArg(L,1);
    if (op <= 2) {
        for (int i = 2; i <= lua_gettop(L); ++i) {
            uint32_t b = BitArg(L,i);
            if (op == 0) v &= b;
            else if (op == 1) v |= b;
            else v ^= b;
        }
    } else if (op == 3) v = ~v;
    else if (op >= 4 && op <= 8) {
        unsigned s = BitArg(L,2) & 31u;
        if (s) {
            if (op == 4) v <<= s;
            else if (op == 5) v >>= s;
            else if (op == 6) v = v & 0x80000000u ? ~(~v >> s) : v >> s;
            else if (op == 7) v = (v << s) | (v >> (32-s));
            else v = (v >> s) | (v << (32-s));
        }
    } else if (op == 9) {
        v = ((v & 0xffu) << 24) | ((v & 0xff00u) << 8) | ((v >> 8) & 0xff00u) | (v >> 24);
    } else if (op == 10) {
        int digits = luaL_optint(L,2,8);
        const char *alphabet = digits < 0 ? "0123456789ABCDEF" : "0123456789abcdef";
        int len = digits < -8 || digits > 8 ? 8 : (digits < 0 ? -digits : digits);
        char text[8];
        for (int i=len; i>0; --i) { text[i-1]=alphabet[v & 15]; v >>= 4; }
        lua_pushlstring(L,text,len);
        return 1;
    }
    lua_pushnumber(L,v > 0x7fffffffu ? (double)v - 4294967296.0 : (double)v);
    return 1;
}

int Memory(lua_State *L)
{
    double address = luaL_checknumber(L,1);
    if (!(address >= 0 && address <= UINT32_MAX)) return luaL_error(L,"invalid PC address");
    uint32_t at = (uint32_t)address, v = 0;
    int n = luaL_checkint(L,2);
    bool write = lua_toboolean(L,lua_upvalueindex(1));
    if ((n != 1 && n != 2 && n != 4) || at > UINT32_MAX - n + 1) return luaL_error(L,"bad address or width");
    if (write) {
        double value = luaL_checknumber(L,3);
        if (!(value >= INT32_MIN && value <= UINT32_MAX)) return luaL_error(L,"invalid integer");
        lua_pushboolean(L,PcBridgeWrite(at,n,(uint32_t)(int64_t)value));
    }
    else if (PcBridgeRead(at,n,&v)) lua_pushnumber(L,v);
    else lua_pushnil(L);
    return 1;
}

// names under the script folder: segments of [A-Za-z0-9_-] joined by single dots, 100 characters at most
bool ValidName(const char *name)
{
    size_t n = strlen(name);
    if (!n || n > 100 || name[0] == '.' || name[n - 1] == '.' || strstr(name, "..")) return false;
    return strspn(name, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.") == n;
}

bool ReadSmall(const std::string &path, std::string &out, size_t max)
{
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return false;
    std::vector<char> buffer(max + 1);
    size_t size = fread(&buffer[0], 1, buffer.size(), f);
    fclose(f);
    if (size > max) return false;
    out.assign(buffer.begin(), buffer.begin() + size);
    return true;
}

// a settings file is usable when it has text and no NUL (a torn or zeroed write is not)
bool UsableIni(const std::string &text)
{
    return !text.empty() && text.find('\0') == std::string::npos;
}

bool WriteAtomic(const std::string &path, const char *data, size_t size)
{
    std::string tmp = path + ".tmp", bak = path + ".bak";
    FILE *f = fopen(tmp.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(data, 1, size, f) == size && fflush(f) == 0;
#ifdef _WIN32
    ok = ok && _commit(_fileno(f)) == 0;
#else
    ok = ok && fsync(fileno(f)) == 0;
#endif
    ok = fclose(f) == 0 && ok;
    if (!ok) { remove(tmp.c_str()); return false; }
    // the old file becomes the backup; between the two renames a reader falls back to it
    struct stat st;
    if (stat(path.c_str(), &st) == 0) {
#ifdef _WIN32
        remove(bak.c_str());  // Windows' rename does not replace (the host tests)
#endif
        if (rename(path.c_str(), bak.c_str()) != 0) { remove(tmp.c_str()); return false; }
    }
    if (rename(tmp.c_str(), path.c_str()) != 0) return false;
    return true;
}

// _file(name, 0): a source module from lib/ (a.b = lib/a/b.lua, else lib/a/b/init.lua), loaded as a function.
// _file(name, 1): config/<name>.ini's text (the v54 place <name>.ini when there is none; .bak when damaged).
// _file(name, 2, text): config/<name>.ini written atomically.
// the time a file or texture takes is not the script's Lua time (it still holds the frame, as on PC): the budget's
// deadline moves on by it, at most 250 ms
struct IoTime {
    unsigned long long started;
    IoTime() : started(PortNanoseconds()) {}
    ~IoTime()
    {
        unsigned long long spent = PortNanoseconds() - started;
        unsigned long long credit = spent < 250000000ULL ? spent : 250000000ULL;
        deadline += credit;
        ioCredit += credit;
    }
};

// Each coroutine shares the allocator of its script VM. A pack cannot search another pack.
const Script &SourceScript(lua_State *L)
{
    void *owner = NULL;
    lua_getallocf(L, &owner);
    return *static_cast<Script *>(owner);
}

bool LocalAllowed(const Script &script, const std::string &rel)
{
    return script.directory == folder || PortModLoaderLuaFileAllowed((script.packPrefix + rel).c_str());
}

int File(lua_State *L)
{
    const Script &script = SourceScript(L);
    IoTime io;
    const char *name = luaL_checkstring(L,1);
    int mode = luaL_checkint(L,2);
    if (!ValidName(name)) return luaL_error(L,"invalid module name");
    if (mode == 0) {
        std::string rel = name;
        std::replace(rel.begin(), rel.end(), '.', '/');
        const std::string candidates[2] = {"lib/" + rel + ".lua", "lib/" + rel + "/init.lua"};
        const bool pack = script.directory != folder;
        for (int i = 0; i < (pack ? 4 : 2); ++i) {
            std::string text;
            const std::string &file = candidates[i % 2];
            if (i < 2 && !LocalAllowed(script, file)) continue;
            if (!ReadSmall((i < 2 ? script.directory : folder) + "/" + file, text, 65536)) continue;
            if (text.compare(0,3,"\xEF\xBB\xBF")==0) text.erase(0,3);
            if (text.empty() || text[0] == '\033') return luaL_error(L,"invalid module");
            if (luaL_loadbuffer(L,text.data(),text.size(),name)) return lua_error(L);
            return 1;
        }
        return 0;
    }
    if (!LocalAllowed(script, std::string("config/") + name + ".ini")) return 0;
    std::string ini = script.directory + "/config/" + name + ".ini";
    if (mode == 2) {
        size_t size = 0;
        const char *data = luaL_checklstring(L,3,&size);
        if (size > 65536) return luaL_error(L,"configuration too large");
        MOON_MKDIR((script.directory + "/config").c_str());
        lua_pushboolean(L, WriteAtomic(ini, data, size));
        return 1;
    }
    std::string text;
    if (ReadSmall(ini, text, 65536) && UsableIni(text)) { lua_pushlstring(L,text.data(),text.size()); return 1; }
    struct stat st;
    bool exists = stat(ini.c_str(), &st) == 0;
    if (exists || stat((ini + ".bak").c_str(), &st) == 0) {
        if (ReadSmall(ini + ".bak", text, 65536) && UsableIni(text)) {
            std::string note = std::string("inicfg: ") + name + ".ini " + (exists ? "damaged" : "missing") + ", read its backup";
            Log(note.c_str());
            lua_pushlstring(L,text.data(),text.size());
            return 1;
        }
        return 0;
    }
    if (LocalAllowed(script, std::string(name) + ".ini") && ReadSmall(script.directory + "/" + name + ".ini", text, 65536) && UsableIni(text)) {  // v54 kept it beside the scripts
        lua_pushlstring(L,text.data(),text.size());
        return 1;
    }
    return 0;
}

// a name the build lists but does not do: the script stops with the reason, never a fake result
int Unsupported(lua_State *L)
{
    return luaL_error(L, "unsupported: %s (%s)", lua_tostring(L,lua_upvalueindex(1)), lua_tostring(L,lua_upvalueindex(2)));
}

int SandboxIndex(lua_State *L)
{
    return luaL_error(L, "%s is not available on Android (%s)", lua_tostring(L,lua_upvalueindex(1)),
                      lua_tostring(L,lua_upvalueindex(2)));
}

unsigned Color(lua_State *L, int index)
{
    double c = luaL_checknumber(L, index);
    if (!(c >= -2147483648.0 && c <= 4294967295.0)) return 0xFFFFFFFFu;
    return c < 0 ? (unsigned)(int)c : (unsigned)c;
}

float ScreenWidth();
float ScreenHeight();

// ---- screen ----
int ScreenResolution(lua_State *L)
{
    lua_pushinteger(L, (lua_Integer)ScreenWidth());
    lua_pushinteger(L, (lua_Integer)ScreenHeight());
    return 2;
}

int GameToWindow(lua_State *L)
{
    float x, y;
    moon_render::GameToScreen((float)luaL_checknumber(L,1), (float)luaL_checknumber(L,2), ScreenWidth(), ScreenHeight(), &x, &y);
    lua_pushnumber(L, x);
    lua_pushnumber(L, y);
    return 2;
}

int WindowToGame(lua_State *L)
{
    float x, y;
    moon_render::ScreenToGame((float)luaL_checknumber(L,1), (float)luaL_checknumber(L,2), ScreenWidth(), ScreenHeight(), &x, &y);
    lua_pushnumber(L, x);
    lua_pushnumber(L, y);
    return 2;
}

int GameTimer(lua_State *L)
{
    lua_pushnumber(L, now);
    return 1;
}

int LocalClock(lua_State *L)
{
    lua_pushnumber(L, PortNanoseconds() / 1e9);
    return 1;
}

int EpochSeconds(lua_State *L)
{
    if (lua_gettop(L)) return luaL_error(L,"os.time only supports the current time");
    lua_pushnumber(L,(lua_Number)time(NULL));
    return 1;
}

int IsLuaFunction(lua_State *L)
{
    lua_pushboolean(L,lua_isfunction(L,1) && !lua_iscfunction(L,1));
    return 1;
}

int Constant(lua_State *L)
{
    lua_pushvalue(L, lua_upvalueindex(1));
    return 1;
}

// ---- render (queued; drawn by PortMoonLoaderDraw) ----
float TextWidth(const moon_render::Font &font, const char *text);

std::string TexturePath(lua_State *L, const char *given, bool allowAudio = false)
{
    const Script &script = SourceScript(L);
    std::string p = given, base = script.directory;
    std::replace(p.begin(), p.end(), '\\', '/');
    std::replace(base.begin(), base.end(), '\\', '/');
    if (p.compare(0, base.size(), base) == 0 && p.size() > base.size() && p[base.size()] == '/')
        p = p.substr(base.size() + 1);  // getWorkingDirectory() .. '\\resource\\x.png', as PC scripts write it
    if (p.empty() || p.size() > 200 || p[0] == '/' || p.find("..") != std::string::npos || p.find("//") != std::string::npos)
        return std::string();
    size_t slash = p.rfind('/');
    if (slash != std::string::npos && p.compare(0, slash + 1, "resource/") != 0) return std::string();
    if (strspn(p.c_str(), "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-./ ") != p.size()) return std::string();
    if (p.size() < 5 || (strcasecmp(p.c_str() + p.size() - 4, ".png") != 0 &&
        (!allowAudio || strcasecmp(p.c_str() + p.size() - 4, ".mp3") != 0))) return std::string();
    return LocalAllowed(script, p) ? script.directory + "/" + p : std::string();
}

int DoesFileExist(lua_State *L)
{
    size_t len=0;
    const char *name=luaL_checklstring(L,1,&len);
    std::string path=len==strlen(name) ? TexturePath(L,name,true) : std::string();
    struct stat st;
    lua_pushboolean(L,!path.empty() && stat(path.c_str(),&st)==0 && S_ISREG(st.st_mode));
    return 1;
}

int Render(lua_State *L)
{
    const char *fn = lua_tostring(L,lua_upvalueindex(1));
    int owner = Owner();
#define IS(name) (!strcmp(fn,#name))
    if (IS(renderCreateFont)) {
        const char *face = luaL_checkstring(L,1);
        float size = (float)luaL_checknumber(L,2);
        int flags = luaL_optint(L,3,0);
        int handle = gRender.CreateFont(owner, moon_render::FontStyleFromName(face), size, flags);
        if (handle) lua_pushinteger(L, handle); else lua_pushnil(L);
        return 1;
    }
    if (IS(renderReleaseFont)) { gRender.ReleaseFont(owner, luaL_checkint(L,1)); return 0; }
    if (IS(renderFontDrawText)) {
        int font = luaL_checkint(L,1);
        if (!gRender.FindFont(owner, font)) return luaL_error(L, "invalid font handle");
        gRender.AddText(owner, font, luaL_checkstring(L,2), (float)luaL_checknumber(L,3), (float)luaL_checknumber(L,4),
                        Color(L,5), luaL_optint(L,6,moon_render::ALIGN_LEFT));
        return 0;
    }
    if (IS(renderGetFontDrawTextLength) || IS(renderGetFontDrawHeight)) {
        const moon_render::Font *font = gRender.FindFont(owner, luaL_checkint(L,1));
        if (!font) return luaL_error(L, "invalid font handle");
        lua_pushnumber(L, IS(renderGetFontDrawHeight) ? font->size : TextWidth(*font, luaL_checkstring(L,2)));
        return 1;
    }
    if (IS(renderDrawBox)) {
        gRender.AddRect(owner, (float)luaL_checknumber(L,1), (float)luaL_checknumber(L,2), (float)luaL_checknumber(L,3),
                        (float)luaL_checknumber(L,4), Color(L,5));
        return 0;
    }
    if (IS(renderDrawBoxWithBorder)) {
        float x = (float)luaL_checknumber(L,1), y = (float)luaL_checknumber(L,2), w = (float)luaL_checknumber(L,3),
              h = (float)luaL_checknumber(L,4), b = (float)luaL_checknumber(L,6);
        unsigned fill = Color(L,5), border = Color(L,7);
        if (!(b > 0) || b * 2 >= w || b * 2 >= h) { gRender.AddRect(owner, x, y, w, h, border); return 0; }
        gRender.AddRect(owner, x, y, w, h, border);
        gRender.AddRect(owner, x + b, y + b, w - 2 * b, h - 2 * b, fill);
        return 0;
    }
    if (IS(renderDrawLine)) {
        gRender.AddLine(owner, (float)luaL_checknumber(L,1), (float)luaL_checknumber(L,2), (float)luaL_checknumber(L,3),
                        (float)luaL_checknumber(L,4), (float)luaL_checknumber(L,5), Color(L,6));
        return 0;
    }
    if (IS(renderLoadTextureFromFile)) {
        std::string path = TexturePath(L,luaL_checkstring(L,1));
        if (path.empty()) return luaL_error(L, "texture: a PNG in moonloader/ or moonloader/resource/ only");
        int w = 0, h = 0;
        IoTime io;
        void *native = LoadTexture(path, &w, &h);
        int handle = native ? gRender.AddTexture(owner, w, h, native) : 0;
        if (!handle) {
            if (native) DestroyTexture(native);  // over the script's 8 MiB, or 16 textures
            Log(native ? "texture refused: over the script's texture budget" : "texture could not be read");
            lua_pushnil(L);
        }
        else lua_pushinteger(L, handle);
        return 1;
    }
    if (IS(renderReleaseTexture)) { DestroyTexture(gRender.ReleaseTexture(owner, luaL_checkint(L,1))); return 0; }
    if (IS(renderGetTextureSize)) {
        const moon_render::Texture *t = gRender.FindTexture(owner, luaL_checkint(L,1));
        if (!t) return luaL_error(L, "invalid texture handle");
        lua_pushinteger(L, t->width);
        lua_pushinteger(L, t->height);
        return 2;
    }
    if (IS(renderDrawTexture)) {
        int texture = luaL_checkint(L,1);
        if (!gRender.FindTexture(owner, texture)) return luaL_error(L, "invalid texture handle");
        gRender.AddImage(owner, texture, (float)luaL_checknumber(L,2), (float)luaL_checknumber(L,3),
                         (float)luaL_checknumber(L,4), (float)luaL_checknumber(L,5), (float)luaL_optnumber(L,6,0),
                         lua_isnoneornil(L,7) ? 0xFFFFFFFFu : Color(L,7));
        return 0;
    }
#undef IS
    return luaL_error(L, "render: %s", fn);
}

// ---- gtaind.* touch buttons ----
int Touch(lua_State *L)
{
    const char *fn = lua_tostring(L,lua_upvalueindex(1));
    int owner = Owner();
    TouchLock lock;
#define IS(name) (!strcmp(fn,#name))
    if (IS(addButton) || IS(addArea)) {
        bool area = IS(addArea);
        int base = area ? 1 : 2;
        const char *label = area ? "" : luaL_checkstring(L,1);
        int handle = gTouch.Add(owner, (float)luaL_checknumber(L,base), (float)luaL_checknumber(L,base+1),
                                (float)luaL_checknumber(L,base+2), (float)luaL_checknumber(L,base+3), label,
                                !area && lua_toboolean(L,base+4), area);
        if (handle) lua_pushinteger(L, handle); else lua_pushnil(L);
        return 1;
    }
    int h = luaL_checkint(L,1);
    // a removed button: the questions answer no (a script may still poll it), a change is an error
    bool query = IS(isButtonHeld) || IS(wasButtonPressed) || IS(wasButtonReleased) || IS(getButtonToggle) || IS(getTouch)
                 || IS(removeButton);
    if (!query && !gTouch.Exists(owner, h)) return luaL_error(L, "invalid button handle");
    if (IS(removeButton)) lua_pushboolean(L, gTouch.Remove(owner, h));
    else if (IS(setButtonPosition)) lua_pushboolean(L, gTouch.SetPosition(owner, h, (float)luaL_checknumber(L,2), (float)luaL_checknumber(L,3)));
    else if (IS(setButtonSize)) lua_pushboolean(L, gTouch.SetSize(owner, h, (float)luaL_checknumber(L,2), (float)luaL_checknumber(L,3)));
    else if (IS(setButtonOpacity)) lua_pushboolean(L, gTouch.SetOpacity(owner, h, (float)luaL_checknumber(L,2)));
    else if (IS(setButtonVisible)) lua_pushboolean(L, gTouch.SetVisible(owner, h, lua_toboolean(L,2) != 0));
    else if (IS(setButtonLabel)) lua_pushboolean(L, gTouch.SetLabel(owner, h, luaL_checkstring(L,2)));
    else if (IS(isButtonHeld)) lua_pushboolean(L, gTouch.Held(owner, h));
    else if (IS(wasButtonPressed)) lua_pushboolean(L, gTouch.TakePress(owner, h));
    else if (IS(wasButtonReleased)) lua_pushboolean(L, gTouch.TakeRelease(owner, h));
    else if (IS(getButtonToggle)) lua_pushboolean(L, gTouch.On(owner, h));
    else if (IS(setButtonToggle)) lua_pushboolean(L, gTouch.SetToggle(owner, h, lua_toboolean(L,2) != 0));
    else if (IS(getTouch)) {
        float x, y;
        if (!gTouch.Touch(owner, h, &x, &y)) { lua_pushnil(L); return 1; }
        lua_pushnumber(L, x);
        lua_pushnumber(L, y);
        return 2;
    }
    else return luaL_error(L, "gtaind: %s", fn);
#undef IS
    return 1;
}

#ifndef MOON_HOST
float ScreenWidth() { return (float)RsGlobal.screenWidth; }
float ScreenHeight() { return (float)RsGlobal.screenHeight; }

float TextWidth(const moon_render::Font &font, const char *text)
{
    char gxt[512];
    char ascii[256];
    snprintf(ascii, sizeof(ascii), "%s", text);
    AsciiToGxtChar(ascii, gxt);
    CFont::SetFontStyle((uint8)font.style);
    CFont::SetScale(moon_render::FontScaleX(font.size), moon_render::FontScaleY(font.size));
    CFont::SetProportional(true);
    return CFont::GetStringWidth(gxt, true, false);
}

int Player()
{
    CPlayerPed *ped = FindPlayerPed();
    return ped ? CPools::GetPedPool().GetIndex(ped) : -1;
}

bool PedDead(CPed *ped)
{
    return ped->GetPedState() == PED_DEAD || ped->GetPedState() == PED_DIE || ped->GetPedState() == PED_DIE_BY_STEALTH;
}

int Api(lua_State *L)
{
    const char *fn = lua_tostring(L,lua_upvalueindex(1));
    int id = lua_tointeger(L,1);
#define IS(name) (!strcmp(fn,#name))
    if (IS(isKeyDown) || IS(isKeyJustPressed) || IS(wasKeyPressed) || IS(wasKeyReleased))
        lua_pushboolean(L,id>=0 && id<256 && (IS(wasKeyReleased) ? previous[id] && !keys[id] && !PortIsDyomTyping()
            : keys[id] && (IS(isKeyDown) || !previous[id])));
    else if (IS(getAllChars) || IS(getAllVehicles)) {
        lua_newtable(L);
        int count = 0;
        if (IS(getAllChars)) {
            for (int i=0; i<CPools::GetPedPool().GetSize(); ++i)
                if (CPed *p = CPools::GetPedPool().GetSlot(i)) {
                    lua_pushinteger(L,CPools::GetPedRef(p)); lua_rawseti(L,-2,++count);
                }
        } else {
            for (int i=0; i<CPools::GetVehiclePool().GetSize(); ++i)
                if (CVehicle *v = CPools::GetVehiclePool().GetSlot(i)) {
                    lua_pushinteger(L,CPools::GetVehicleRef(v)); lua_rawseti(L,-2,++count);
                }
        }
    }
    else if (IS(isPlayerPlaying)) lua_pushboolean(L,id == 0 && FindPlayerPed() && CWorld::Players[0].PlayerState == 0);
    else if (IS(getPlayerMoney) || IS(givePlayerMoney) || IS(storeWantedLevel) || IS(alterWantedLevel)) {
        // v1.1.0 (55) P10: player 0 only, with its ped there
        CPlayerPed *ped = FindPlayerPed();
        if (id != 0 || !ped) return luaL_error(L,"invalid player handle");
        if (IS(getPlayerMoney)) lua_pushinteger(L,CWorld::Players[0].Score);
        else if (IS(givePlayerMoney)) { CWorld::Players[0].Score += luaL_checkint(L,2); return 0; }
        else if (IS(storeWantedLevel)) lua_pushinteger(L,ped->GetWantedLevel());
        else {
            int level = luaL_checkint(L,2);
            if (level >= 0 && level <= 6) ped->SetWantedLevel(level);
            return 0;
        }
    }
    else if (IS(setTimeOfDay)) {
        int m = luaL_checkint(L,2);
        if ((unsigned)id < 24 && (unsigned)m < 60) CClock::SetGameClock(id,m,0);
        return 0;
    } else if (IS(getTimeOfDay)) {
        lua_pushinteger(L,CClock::GetGameClockHours());
        lua_pushinteger(L,CClock::GetGameClockMinutes());
        return 2;
    } else if (IS(forceWeatherNow)) {
        if ((unsigned)id < WEATHER_LAST) CWeather::ForceWeatherNow(id);
        return 0;
    } else if (IS(releaseWeather)) { CWeather::ReleaseWeather(); return 0; }
    else if (IS(getCurrentWeather)) lua_pushinteger(L,CWeather::OldWeatherType);
    else if (IS(getActiveInterior)) lua_pushinteger(L,CGame::currArea);
    else if (IS(getGroundZFor3dCoord)) {
        lua_pushnumber(L,CWorld::FindGroundZFor3DCoord((float)luaL_checknumber(L,1),(float)luaL_checknumber(L,2),
                                                       (float)luaL_checknumber(L,3),NULL,NULL));
    } else if (IS(convert3DCoordsToScreen)) {
        RwV3d in = {(float)luaL_checknumber(L,1),(float)luaL_checknumber(L,2),(float)luaL_checknumber(L,3)}, out;
        float sx, sy;
        if (!CSprite::CalcScreenCoors(in,&out,&sx,&sy,true,true)) { lua_pushnil(L); return 1; }
        lua_pushnumber(L,out.x); lua_pushnumber(L,out.y);
        return 2;
    } else if (IS(printStringNow) || IS(printHelpString)) {
        static char text[32][256];
        static unsigned slot;
        char *out = text[slot++ % 32];
        snprintf(out,256,"%s",luaL_checkstring(L,1));
        if (IS(printHelpString)) CHud::SetHelpMessage(out,false,false,false);
        else CMessages::AddMessageJumpQ(out,luaL_optint(L,2,2000),0,false);
        return 0;
    } else if (IS(addOneOffSound)) {
        CVector pos(luaL_checknumber(L,1),luaL_checknumber(L,2),luaL_checknumber(L,3));
        AudioEngine.ReportMissionAudioEvent(luaL_checkint(L,4),pos);
        return 0;
    } else if (IS(loadAllModelsNow)) {
        CStreaming::LoadAllRequestedModels(false);
        return 0;
    } else if (IS(requestModel) || IS(hasModelLoaded) || IS(createCar) || IS(markModelAsNoLongerNeeded)) {
        CBaseModelInfo *info = (unsigned)id < NUM_MODEL_INFOS ? CModelInfo::GetModelInfo(id) : NULL;
        if (IS(requestModel)) {
            if (info) CStreaming::RequestModel(id,STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
            return 0;
        }
        if (IS(markModelAsNoLongerNeeded)) {
            if (info) CStreaming::SetMissionDoesntRequireModel(id);
            return 0;
        }
        if (IS(hasModelLoaded)) lua_pushboolean(L,info && CStreaming::HasModelLoaded(id));
        else {
            CVector pos(luaL_checknumber(L,2),luaL_checknumber(L,3),luaL_checknumber(L,4));
            CVehicle *car = info && info->GetModelType() == MI_TYPE_VEHICLE && CStreaming::HasModelLoaded(id)
                && CPools::GetVehiclePool().GetNoOfFreeSpaces() ? CCarCtrl::CreateCarForScript(id,pos,false) : NULL;
            lua_pushinteger(L,car ? CPools::GetVehiclePool().GetIndex(car) : -1);
        }
    } else if (IS(doesCharExist)) lua_pushboolean(L,CPools::GetPedPool().GetAt(id) != NULL);
    else if (IS(doesVehicleExist)) lua_pushboolean(L,CPools::GetVehiclePool().GetAt(id) != NULL);
    else {
        // every other name takes a ped or a car handle: a stale or invalid one is an error, never an access
        bool car = IS(getCarCoordinates) || IS(setCarCoordinates) || IS(getCarHeading) || IS(setCarHeading) ||
                   IS(getCarHealth) || IS(setCarHealth) || IS(getCarModel) || IS(getCarSpeed) ||
                   IS(markCarAsNoLongerNeeded) || IS(getCarSpeedVector);
        CPed *ped = car ? NULL : CPools::GetPedPool().GetAt(id);
        CVehicle *vehicle = car ? CPools::GetVehiclePool().GetAt(id) : NULL;
        CEntity *entity = car ? (CEntity *)vehicle : (CEntity *)ped;
        if (!entity) return luaL_error(L,"invalid entity handle");
        if (IS(isCharInAnyCar)) lua_pushboolean(L,ped->m_nPedFlags.bInVehicle && ped->m_pMyVehicle);
        else if (IS(isCharOnFoot)) lua_pushboolean(L,!ped->m_nPedFlags.bInVehicle);
        else if (IS(isCharInCar)) {
            CVehicle *other = CPools::GetVehiclePool().GetAt(luaL_checkint(L,2));
            if (!other) return luaL_error(L,"invalid vehicle handle");
            lua_pushboolean(L,ped->m_nPedFlags.bInVehicle && ped->m_pMyVehicle == other);
        }
        else if (IS(isCharDead)) lua_pushboolean(L,PedDead(ped));
        else if (IS(storeCarCharIsInNoSave)) lua_pushinteger(L,ped->m_nPedFlags.bInVehicle && ped->m_pMyVehicle ?
                CPools::GetVehiclePool().GetIndex(ped->m_pMyVehicle) : -1);
        else if (IS(getCharHealth)) lua_pushnumber(L,ped->GetHealth());
        else if (IS(setCharHealth)) { ped->m_nHealth = luaL_checknumber(L,2); return 0; }
        else if (IS(getCharArmour)) lua_pushnumber(L,ped->m_nArmour);
        else if (IS(taskKillCharOnFoot) || IS(taskShootAtCoord)) {
            if (PedDead(ped) || ped->m_nPedFlags.bInVehicle || !ped->GetPedIntelligence())
                return luaL_error(L,"on-foot actor required");
            CTask *task=NULL;
            if (IS(taskKillCharOnFoot)) {
                CPed *other=CPools::GetPedPool().GetAt(luaL_checkint(L,2));
                if (!other || other==ped || PedDead(other) || other->m_nPedFlags.bInVehicle)
                    return luaL_error(L,"invalid on-foot target");
                task=new CTaskComplexKillPedOnFoot(other,3000,0,0,0,1);
            } else {
                if ((unsigned)ped->m_nCurrentWeapon>=NUM_WEAPON_SLOTS)
                    return luaL_error(L,"invalid weapon slot");
                int type=ped->GetWeapon()->GetWeaponType();
                if ((type<22 || type>34) && type!=38) return luaL_error(L,"firearm required");
                CVector point(luaL_checknumber(L,2),luaL_checknumber(L,3),luaL_checknumber(L,4));
                int ms=luaL_checkint(L,5);
                if (!(fabs(point.x)<=20000 && fabs(point.y)<=20000 && fabs(point.z)<=20000 && ms>0 && ms<=3000))
                    return luaL_error(L,"invalid point or duration");
                task=new CTaskSimpleGunControl(NULL,&point,NULL,FTASK_FIRE_RANDOM_BURSTS,5,ms);
            }
            if (!task) return luaL_error(L,"task pool full");
            CEventScriptCommand action(TASK_PRIORITY_PRIMARY,task,false);
            ped->GetPedIntelligence()->AddEvent(action,false);
            return 0;
        }
        else if (IS(getAmmoInCharWeapon)) {
            int type=luaL_checkint(L,2), ammo=0;
            if ((unsigned)type < WEAPONTYPE_LAST_WEAPONTYPE)
                for (int slot=0; slot<NUM_WEAPON_SLOTS; ++slot)
                    if ((int)ped->m_WeaponSlots[slot].GetWeaponType()==type) {
                        ammo=ped->m_WeaponSlots[slot].GetWeaponAmmoTotal();
                        break;
                    }
            lua_pushinteger(L,ammo);
        }
        else if (IS(getCurrentCharWeapon)) {
            if ((unsigned)ped->m_nCurrentWeapon >= NUM_WEAPON_SLOTS) return luaL_error(L,"invalid weapon slot");
            lua_pushinteger(L,ped->GetWeapon()->GetWeaponType());
        }
        else if (IS(getCharSpeed)) lua_pushnumber(L,ped->GetMoveSpeed().Magnitude() * TIMER_STEPS_PER_SECOND);
        else if (IS(getCarSpeedVector)) {
            CVector v = vehicle->GetMoveSpeed();
            lua_pushnumber(L,v.x); lua_pushnumber(L,v.y); lua_pushnumber(L,v.z);
            return 3;
        }
        else if (IS(getCharModel)) lua_pushinteger(L,ped->GetModelIndex());
        else if (IS(getCharHeading)) {
            CVehicle *in = ped->m_nPedFlags.bInVehicle ? ped->m_pMyVehicle : NULL;
            lua_pushnumber(L,(in ? in->GetHeading() : ped->GetHeading()) * 180.0f / PI);
        }
        else if (IS(setCharHeading)) {
            float heading = (float)luaL_checknumber(L,2);
            if (!(heading == heading)) return luaL_error(L,"invalid heading");
            heading = fmodf(heading, 360.0f);
            if (heading < 0.0f) heading += 360.0f;
            if (!(ped->m_nPedFlags.bInVehicle && ped->m_pMyVehicle)) {
                ped->m_fCurrentHeading = DEGTORAD(heading);
                ped->m_fDesiredHeading = DEGTORAD(heading);
                ped->SetHeading(DEGTORAD(heading));
                ped->UpdateRwMatrix();
            }
            return 0;
        }
        else if (IS(getCarHeading)) lua_pushnumber(L,vehicle->GetHeading() * 180.0f / PI);
        else if (IS(setCarHeading)) {
            float heading = (float)luaL_checknumber(L,2);
            if (!(heading == heading)) return luaL_error(L,"invalid heading");
            vehicle->SetHeading(DEGTORAD(fmodf(heading, 360.0f)));
            vehicle->UpdateRwMatrix();
            return 0;
        }
        else if (IS(getCarHealth)) lua_pushnumber(L,vehicle->m_nHealth);
        else if (IS(setCarHealth)) { vehicle->m_nHealth = (float)luaL_checknumber(L,2); return 0; }
        else if (IS(getCarModel)) lua_pushinteger(L,vehicle->GetModelIndex());
        else if (IS(getCarSpeed)) lua_pushnumber(L,vehicle->GetMoveSpeed().Magnitude() * TIMER_STEPS_PER_SECOND);
        else if (IS(markCarAsNoLongerNeeded)) { CTheScripts::CleanUpThisVehicle(vehicle); return 0; }
        else if (IS(giveWeaponToChar)) {
            int type = luaL_checkint(L,2), ammo = luaL_checkint(L,3);
            if ((unsigned)type < WEAPONTYPE_LAST_WEAPONTYPE && ammo >= 0)
                ped->GiveWeapon((eWeaponType)type,ammo,true);
            return 0;
        } else if (IS(getCharCoordinates) || IS(getCarCoordinates)) {
            CVector p = entity->GetPosition();
            lua_pushnumber(L,p.x); lua_pushnumber(L,p.y); lua_pushnumber(L,p.z);
            return 3;
        } else if (IS(setCharCoordinates) || IS(setCarCoordinates)) {
            CVector p(luaL_checknumber(L,2),luaL_checknumber(L,3),luaL_checknumber(L,4));
            entity->Teleport(p,false);
            return 0;
        } else return luaL_error(L,"engine: %s", fn);
    }
#undef IS
    return 1;
}
#else
float ScreenWidth() { return HostScreenWidth(); }
float ScreenHeight() { return HostScreenHeight(); }
float TextWidth(const moon_render::Font &font, const char *text) { return (float)strlen(text) * font.size * 0.5f; }
int Api(lua_State *L)
{
    return luaL_error(L, "engine function %s (host build)", lua_tostring(L,lua_upvalueindex(1)));
}
#endif

bool Named(const char *a, const char *b) { return !strcmp(a, b); }

// what the loader registers for one moon_api.def line; the rest (CORE) is the bootstrap's or set up in Load
void Register(lua_State *L, const ApiEntry &e)
{
    const char *dot = strchr(e.name, '.');
    if (e.impl == IMPL_ENGINE) {
        lua_pushstring(L,e.name); lua_pushcclosure(L,Api,1); lua_setglobal(L,e.name);
    } else if (e.impl == IMPL_RENDER) {
        lua_pushstring(L,e.name); lua_pushcclosure(L,Render,1); lua_setglobal(L,e.name);
    } else if (e.impl == IMPL_TOUCH && dot) {
        lua_getglobal(L,"gtaind");
        lua_pushstring(L,dot + 1); lua_pushcclosure(L,Touch,1); lua_setfield(L,-2,dot + 1);
        lua_pop(L,1);
    } else if (e.impl == IMPL_NONE) {
        bool event = e.name[0] == 'o' && e.name[1] == 'n' && e.name[2] >= 'A' && e.name[2] <= 'Z';
        bool module = dot || Named(e.name,"ffi") || Named(e.name,"mimgui") || Named(e.name,"lfs");
        if (event) return;  // a function the script defines; never called here (the scanner reports it)
        if (module) {  // require stops with the reason (the bootstrap reads _unsupported)
            lua_getglobal(L,"_unsupported");
            lua_pushstring(L,e.note); lua_setfield(L,-2,e.name);
            lua_pop(L,1);
        } else if (Named(e.name,"io") || Named(e.name,"os")) {
            lua_newtable(L);
            lua_newtable(L);
            lua_pushstring(L,e.name); lua_pushstring(L,e.note); lua_pushcclosure(L,SandboxIndex,2);
            lua_setfield(L,-2,"__index");
            lua_setmetatable(L,-2);
            lua_setglobal(L,e.name);
        } else {
            lua_pushstring(L,e.name); lua_pushstring(L,e.note); lua_pushcclosure(L,Unsupported,2);
            lua_setglobal(L,e.name);
        }
    }
}

const char bootstrap[] =
    // Lua 5.1 cannot yield through C pcall. Keep the coroutine library private.
    // New threads inherit the count hook and share the current job's wake time and CPU budget.
    "do local co, luaFn, raw = coroutine, _luaFn, pcall; coroutine=nil; _luaFn=nil\n"
    " local depth=setmetatable({}, {__mode='k'})\n"
    " local function relay(t,ok,...)\n"
    "  if not ok or co.status(t)=='dead' then return ok,... end\n"
    "  co.yield(); return relay(t,co.resume(t)) end\n"
    " function pcall(f,...)\n"
    "  if not luaFn(f) then return raw(f,...) end\n"
    "  local d=depth[co.running()] or 0; if d>=8 then return false,'protected call depth exceeded' end\n"
    "  local t=co.create(f); depth[t]=d+1; return relay(t,co.resume(t,...)) end end\n"
    "function getHeadingFromVector2d(x,y) if x==0 and y==0 then return 0 end return math.deg(math.atan2(-x,y))%360 end\n"
    "function isPointOnScreen(x,y,z) local a,b=convert3DCoordsToScreen(x,y,z); local w,h=getScreenResolution(); return a~=nil and a>=0 and b>=0 and a<w and b<h end\n"
    "local meta, loaded, file, unsupported, imguiOn = {filename=_filename,path=getWorkingDirectory()..'/'.._filename}, {memory=memory}, _file, _unsupported, _imgui\n"
    "_filename=nil\n"
    "local makeUi, makeImgui = _moon_ui, _moon_imgui\n"
    "_file=nil; _unsupported=nil; _imgui=nil\n"
    "function thisScript() return meta end\n"
    "function script_name(v) meta.name=v end function script_author(v) meta.author=v end\n"
    "function script_version(v) meta.version=v end function script_description(v) meta.description=v end\n"
    "function script_version_number(v) meta.version_num=v end function script_authors(...) meta.authors={...}; meta.author=meta.authors[1] end\n"
    "function script_properties(...) meta.properties={...} end function script_dependencies(...) meta.dependencies={...} end\n"
    "readMemory=memory.read; writeMemory=memory.write\n"
    "function getDistanceBetweenCoords2d(a,b,c,d) return math.sqrt((c-a)^2+(d-b)^2) end\n"
    "function getDistanceBetweenCoords3d(a,b,c,d,e,f) return math.sqrt((d-a)^2+(e-b)^2+(f-c)^2) end\n"
    "local loading = {}\n"
    "function require(k)\n"
    " if type(k)~='string' then error('module name must be a string',2) end\n"
    " if k:sub(1,4)=='lib.' then k=k:sub(5) end\n"
    " if loaded[k]~=nil then return loaded[k] end\n"
    " local why = unsupported[k] or ((k:match('^samp') or k:match('^lib%.samp')) and 'no SA-MP on Android')\n"
    " if why then print('unsupported module '..k..': '..why); error('unsupported module '..k..': '..why,2) end\n"
    " if k=='imgui' or k=='mimgui' then\n"
    "  if not imguiOn then error('unsupported module '..k..': EXPERIMENTAL, off (launcher: MODS > MOONLOADER > ImGui)',2) end\n"
    "  loaded[k]=makeImgui(require('gtaind.ui')); return loaded[k] end\n"
    " if k=='gtaind.ui' then loaded[k]=makeUi(); return loaded[k] end\n"
    " if loading[k] then error('cyclic require: '..k,2) end\n"
    " loading[k]=true\n"
    " local f=file(k,0)\n"
    " if not f then loading[k]=nil; error('module missing: '..k,2) end\n"
    " local r=f(k); loading[k]=nil\n"
    " if r==nil then r=true end\n"
    " loaded[k]=r; return r end\n"
    "local function ininame(n) n=tostring(n or meta.name or 'settings'); return (n:gsub('%.ini$','')) end\n"
    "local function inivalue(v) if v=='true' then return true elseif v=='false' then return false end return tonumber(v) or v end\n"
    "loaded.inicfg={load=function(default,n)\n"
    " local text=file(ininame(n),1)\n"
    " if not text then return default end\n"
    " local t={} if type(default)=='table' then for s,items in pairs(default) do\n"
    "  if type(items)=='table' then t[s]={} for k,v in pairs(items) do t[s][k]=v end else t[s]=items end end end\n"
    " local section=t\n"
    " for line in text:gmatch('[^\\r\\n]+') do\n"
    "  local s=line:match('^%s*%[([^%]]+)%]')\n"
    "  if s then t[s]=t[s] or {}; section=t[s] else\n"
    "  local k,v=line:match('^%s*([%w_]+)%s*=%s*(.-)%s*$'); if k and type(section)=='table' then section[k]=inivalue(v) end end end\n"
    " return t end,\n"
    " save=function(t,n) local a={} local names={}\n"
    "  for s,items in pairs(t) do if type(items)=='table' then names[#names+1]=tostring(s) end end table.sort(names)\n"
    "  for _,s in ipairs(names) do a[#a+1]='['..s..']' local keys={}\n"
    "   for k in pairs(t[s]) do keys[#keys+1]=tostring(k) end table.sort(keys)\n"
    "   for _,k in ipairs(keys) do a[#a+1]=k..'='..tostring(t[s][k]) end end\n"
    "  return file(ininame(n),2,table.concat(a,'\\n')..'\\n') end}\n"
    "loaded.vkeys=_moon_vkeys(); for k,v in pairs(loaded.vkeys) do if type(v)=='number' then _G[k]=v end end\n"
    "loaded.moonloader=loaded.vkeys; _moon_compat(loaded); _moon_compat=nil\n";

int ScriptIdFree()
{
    for (int id = 1; id <= MAX_SCRIPTS; ++id) {
        bool used = false;
        for (size_t i = 0; i < scripts.size(); ++i)
            if (scripts[i]->id == id) used = true;
        if (!used) return id;
    }
    return 0;
}

int ModuleHandle(lua_State *L)
{
    size_t n;
    const char *name = luaL_checklstring(L, 1, &n);
    lua_pushinteger(L, n == strlen(name) ? win32_virtual::LibraryHandle(name) : 0);
    return 1;
}

int ModuleProc(lua_State *L)
{
    const lua_Number handle = luaL_checknumber(L, 1);
    size_t n;
    const char *name = luaL_checklstring(L, 2, &n);
    const uint32_t token = handle >= 0 && handle <= 4294967295.0 ? (uint32_t)handle : 0;
    lua_pushinteger(L, handle == token && n == strlen(name) ? win32_virtual::ProcAddress(token, name) : 0);
    return 1;
}

void Load(const std::string &path)
{
    const size_t slash = path.rfind('/');
    const std::string name = path.substr(slash + 1);
    int id = ScriptIdFree();
    if (!id) return;
    Script *s = new Script;
    s->bytes = 0;
    s->name = name;
    s->path = path;
    s->directory = path.substr(0, slash);
    if (s->directory != folder) {
        const size_t start = std::string(getenv("GTASA_DATA")).size() + 1;
        const size_t pack = path.find('/', start);
        const size_t end = pack == std::string::npos ? pack : path.find('/', pack + 1);
        if (end != std::string::npos && end < slash) s->packPrefix = path.substr(end + 1, slash - end);
    }
    s->id = id;
    s->dead = false;
    lua_State *L = s->root = lua_newstate(Allocate,s);
    if (!L) { delete s; return; }
    scripts.push_back(s);
    luaopen_base(L); luaopen_string(L); luaopen_table(L); luaopen_math(L);
    lua_settop(L,0);
    const char *blocked[] = {"dofile","loadfile","load","loadstring","getfenv","setfenv",NULL};
    for (int i=0; blocked[i]; ++i) { lua_pushnil(L); lua_setglobal(L,blocked[i]); }
    lua_register(L,"print",Print);
    lua_register(L,"wait",Wait);
    lua_register(L,"_file",File);
    lua_register(L,"getScreenResolution",ScreenResolution);
    lua_register(L,"convertGameScreenCoordsToWindowScreenCoords",GameToWindow);
    lua_register(L,"convertWindowScreenCoordsToGameScreenCoords",WindowToGame);
    lua_register(L,"localClock",LocalClock);
    lua_register(L,"_luaFn",IsLuaFunction);
    lua_register(L,"doesFileExist",DoesFileExist);
    lua_newtable(L);
    lua_pushcfunction(L,LocalClock); lua_setfield(L,-2,"clock");
    lua_pushcfunction(L,EpochSeconds); lua_setfield(L,-2,"time");
    lua_newtable(L);
    lua_pushliteral(L,"os"); lua_pushliteral(L,"only clock/time are available");
    lua_pushcclosure(L,SandboxIndex,2); lua_setfield(L,-2,"__index");
    lua_setmetatable(L,-2);
    lua_setglobal(L,"os");
    lua_register(L,"getGameTimer",GameTimer);
    lua_pushlstring(L,name.data(),name.size()); lua_setglobal(L,"_filename");
    lua_register(L,"getModuleHandle",ModuleHandle);
    lua_register(L,"getModuleProcAddress",ModuleProc);
    lua_pushstring(L,s->directory.c_str()); lua_pushcclosure(L,Constant,1); lua_setglobal(L,"getWorkingDirectory");
    const char *never[] = {"isSampAvailable","isSampLoaded","isSampfuncsLoaded",NULL};
    for (int i=0; never[i]; ++i) { lua_pushboolean(L,0); lua_pushcclosure(L,Constant,1); lua_setglobal(L,never[i]); }
    lua_pushboolean(L,1); lua_pushcclosure(L,Constant,1); lua_setglobal(L,"isCleoLoaded");
    lua_newtable(L); lua_pushcfunction(L,Spawn); lua_setfield(L,-2,"create"); lua_setglobal(L,"lua_thread");
    lua_newtable(L);
    for (int i=0; i<2; ++i) {
        lua_pushboolean(L,i); lua_pushcclosure(L,Memory,1); lua_setfield(L,-2,i?"write":"read");
    }
    lua_setglobal(L,"memory");
    const char *bitOps[] = {"band","bor","bxor","bnot","lshift","rshift","arshift","rol","ror","bswap","tohex","tobit",NULL};
    lua_newtable(L);
    for (int i=0; bitOps[i]; ++i) {
        lua_pushinteger(L,i); lua_pushcclosure(L,BitOp,1); lua_setfield(L,-2,bitOps[i]);
    }
    lua_setglobal(L,"bit");
    lua_newtable(L); lua_setglobal(L,"gtaind");
    lua_newtable(L); lua_setglobal(L,"_unsupported");
    for (size_t i=0; i<kApiCount; ++i) Register(L,kApi[i]);
    // MoonLoader's font flags; ALIGN_* for renderFontDrawText's extra argument (Android)
    const char *names[] = {"FCR_NONE","FCR_BOLD","FCR_ITALICS","FCR_BORDER","FCR_SHADOW","FCR_UNDERLINE","FCR_STRIKEOUT",
                           "ALIGN_LEFT","ALIGN_CENTER","ALIGN_RIGHT",NULL};
    const int values[] = {0,1,2,4,8,16,32,0,1,2};
    for (int i=0; names[i]; ++i) { lua_pushinteger(L,values[i]); lua_setglobal(L,names[i]); }
    const char *imgui = getenv("GTASA_PORT_LUA_IMGUI");
    lua_pushboolean(L,imgui && !strcmp(imgui,"1")); lua_setglobal(L,"_imgui");
    lua_pushinteger(L,0); lua_setglobal(L,"PLAYER_HANDLE");
    lua_pushinteger(L,-1); lua_setglobal(L,"PLAYER_PED");
#ifdef MOON_HOST
    // the host tests compare the registered names with moon_api.def
    lua_newtable(L);
    for (size_t i=0; i<kApiCount; ++i) {
        lua_pushstring(L,kApi[i].impl == IMPL_NONE ? "none" : kApi[i].status == ST_PARTIAL ? "partial" : "supported");
        lua_setfield(L,-2,kApi[i].name);
    }
    lua_setglobal(L,"_host_api");
    lua_register(L,"_host_stall",HostStall);  // v1.1.0 (56) P11: the thread off the CPU, as when preempted
#endif
    // the widgets and the ImGui subset (moon_ui.lua) define _moon_ui / _moon_imgui / _moon_vkeys for the bootstrap
    if (luaL_loadbuffer(L,kMoonUiLua,strlen(kMoonUiLua),"=moon_ui") || lua_pcall(L,0,0,0) || luaL_dostring(L,bootstrap)) {
        Log(lua_tostring(L,-1)); MOON_NOTE(path, "failed", "bootstrap"); return;
    }
    const char *helpers[] = {"_moon_ui","_moon_imgui","_moon_vkeys",NULL};
    for (int i=0; helpers[i]; ++i) { lua_pushnil(L); lua_setglobal(L,helpers[i]); }
    FILE *file = fopen(path.c_str(),"rb");
    if (!file) { MOON_NOTE(path, "failed", "cannot read"); return; }
    std::vector<char> data(256*1024);
    size_t len = fread(&data[0],1,data.size(),file);
    fclose(file);
    const size_t bom = len>=3 && !memcmp(&data[0],"\xEF\xBB\xBF",3) ? 3 : 0;
    if (len == data.size() || (len>bom && data[bom] == '\033')) {
        Log("rejected binary or oversized script");
        MOON_NOTE(path, "unsupported", len == data.size() ? "over 256 KiB" : "Lua bytecode");
        return;
    }
    if (luaL_loadbuffer(L,&data[bom],len-bom,name.c_str())) {
        std::string why = lua_tostring(L,-1) ? lua_tostring(L,-1) : "syntax error";
        Log(why.c_str());
        MOON_NOTE(path, "failed", why);
        return;
    }
    AddJob(s,L,-1,true);
    lua_pop(L,1);
    MOON_NOTE(path, "running", "");
}

void CloseAll()
{
    for (size_t i=0; i<scripts.size(); ++i) ReleaseResources(scripts[i]);
    jobs.clear();
    for (size_t i=0; i<scripts.size(); ++i) { lua_close(scripts[i]->root); delete scripts[i]; }
    scripts.clear();
    gRender.Clear();
    TouchLock lock;
    gTouch.Clear();
}
}

void PortMoonLoaderReset()
{
    CloseAll();
    cursor = running = 0;
    now = 0; // A new game can restart its clock before the previous session's last tick.
    memset(keys,0,sizeof(keys));
    const char *root = getenv("GTASA_DATA");
    if (!root) return;
    folder = std::string(root) + "/moonloader";
    DIR *dir = opendir(folder.c_str());
    if (!dir) {
        DIR *data = opendir(root);
        if (data) {
            while (dirent *e = readdir(data)) {
                if (strcasecmp(e->d_name,"moonloader") == 0) {
                    folder = std::string(root) + "/" + e->d_name;
                    dir = opendir(folder.c_str());
                    break;
                }
            }
            closedir(data);
        }
    }
    std::vector<std::string> paths;
    const bool haveFolder = dir != NULL;
    if (dir) {
        while (dirent *e = readdir(dir)) {
            std::string n = e->d_name;
            if (n.size()>4 && !strcasecmp(n.c_str()+n.size()-4,".lua")) paths.push_back(folder + "/" + n);
        }
        closedir(dir);
        std::sort(paths.begin(),paths.end());
    }
    // Root scripts retain precedence and the same process-wide 32-script budget.
    for (int i = 0; ; ++i) {
        const char *pack = PortModLoaderLua(i);
        if (!pack) break;
        paths.push_back(pack);
    }
    size_t started = 0;
    for (size_t i=0; i<paths.size(); ++i) {
        const std::string &path = paths[i];
#ifndef MOON_HOST
        if (!PortPluginAllowed("lua", path)) continue;
#endif
        if (started >= (size_t)MAX_SCRIPTS) { MOON_NOTE(path, "skipped", "more than 32 scripts"); continue; }
        if (!started && !haveFolder) MOON_MKDIR(folder.c_str());
        ++started;
        fprintf(stderr,"[moonloader] starting %.180s\n",path.c_str());
        Load(path);
    }
#ifndef MOON_HOST
    PortRuntimeFlush("lua");
#endif
}

void PortMoonLoaderTick()
{
    if (jobs.empty()) { gRender.Commit(); return; }
#ifndef MOON_HOST
    if (!FindPlayerPed() || CTimer::m_UserPause || CTimer::m_CodePause) {
        TouchLock lock;
        gTouch.Suspend(gTouchMask | SUSPEND_PAUSE);  // a held button is released, not left down through the pause
        return;
    }
#endif
    deadline = PortNanoseconds() + 2000000ULL;
#ifdef MOON_HOST
    now = HostClock();
    bool dyomTyping = HostDyomTyping();
    memcpy(previous,keys,sizeof(keys));  // no virtual keys on the host: both stay up
#else
    now = CTimer::m_snTimeInMilliseconds;
    memcpy(previous,keys,sizeof(keys));
    // v1.0.0 (v41): no key while DYOM takes a text (cleo.h PortIsDyomTyping), as for the .cs scripts
    bool dyomTyping = PortIsDyomTyping() != 0;
    for (int i=0; i<256; ++i) keys[i] = dyomTyping ? 0 : PortCleoIsVirtualKeyDown(i);
#endif
    {
        TouchLock lock;
        gTouch.Suspend(gTouchMask | (dyomTyping ? SUSPEND_DYOM : 0));
    }
    size_t remaining = jobs.size();
    while (remaining-- && !jobs.empty() && PortNanoseconds() < deadline) {
        running = cursor % jobs.size();
        cursor = running + 1;
        Job j = jobs[running];
        bool drop = j.owner->dead;
        if (!drop) {
            if (j.sleeping || (int)(now - j.wake) < 0) continue;
#ifndef MOON_HOST
            // Raw global access avoids dispatching user metamethods outside lua_resume.
            lua_pushliteral(j.co,"PLAYER_PED");
            lua_pushinteger(j.co,Player());
            lua_rawset(j.co,LUA_GLOBALSINDEX);
#endif
            resumeWall = PortNanoseconds();
            resumeCpu = PortThreadNanoseconds();
            ioCredit = 0;
            int result = lua_resume(j.co,0);
            if (result == LUA_YIELD) continue;
            if (result) {
                // v1.1.0 (55) P10: an error ends the whole script, as on PC: its threads, fonts, textures, buttons
                std::string why = lua_tostring(j.co,-1) ? lua_tostring(j.co,-1) : "Lua error";
                Log(why.c_str());
                EndScript(j.owner, "failed", why);
            }
            else if (j.chunk) {
                lua_pushliteral(j.owner->root,"onD3DPresent");
                lua_rawget(j.owner->root,LUA_GLOBALSINDEX);
                if (lua_isfunction(j.owner->root,-1) && jobs.size() < (size_t)MAX_JOBS) {
                    lua_pushliteral(j.owner->root,"_moon_present");
                    lua_rawget(j.owner->root,LUA_GLOBALSINDEX);
                    if (lua_isfunction(j.owner->root,-1)) AddJob(j.owner,j.owner->root,-1,false);
                    lua_pop(j.owner->root,1);
                }
                lua_pop(j.owner->root,1);
                lua_pushliteral(j.owner->root,"main");
                lua_rawget(j.owner->root,LUA_GLOBALSINDEX);
                if (lua_isfunction(j.owner->root,-1)) AddJob(j.owner,j.owner->root,-1,false);
                lua_pop(j.owner->root,1);
            }
        }
        Script *owner = j.owner;
        luaL_unref(owner->root,LUA_REGISTRYINDEX,j.ref);
        jobs.erase(jobs.begin()+running);
        cursor = running;
        if (!owner->dead && !HasJobs(owner)) EndScript(owner, "finished", "");
    }
    // the scripts that failed or ended leave no job behind (their remaining ones are dropped as met above)
    for (size_t i = jobs.size(); i-- > 0;)
        if (jobs[i].owner->dead) {
            luaL_unref(jobs[i].owner->root,LUA_REGISTRYINDEX,jobs[i].ref);
            jobs.erase(jobs.begin()+i);
            if (cursor > i) --cursor;
        }
    gRender.Commit();
}

// v1.1.0 (55) P10: the overlay's side of the touch buttons (UI thread)
extern "C" int PortLuaTouchEvent(int handle, int action, float x, float y)
{
    TouchLock lock;
    switch (action) {
    case 0: return gTouch.Press(handle, x, y) ? 1 : 0;
    case 1: return gTouch.Move(handle, x, y) ? 1 : 0;
    case 2: return gTouch.Release(handle) ? 1 : 0;
    case 3: return gTouch.ReleaseAll();
    default: return 0;
    }
}

// v1.1.0 (55) P11: a native plugin's HUD line (plugin_api.cpp), queued with the scripts' frame and drawn by the same
// HUD pass. Plugin 0..7 = owner 40..47 (scripts are 1..32); its font is made again when the size changes or a session
// reset cleared the queue. x, y: 0..1 of the screen.
extern "C" int PortMoonPluginText(int plugin, float x, float y, unsigned argb, float sizePx, const char *text)
{
    static int fonts[8];
    static float sizes[8];
    if (plugin < 0 || plugin >= 8 || !text) return 0;
    int owner = 40 + plugin;
    if (!gRender.FindFont(owner, fonts[plugin]) || sizes[plugin] != sizePx) {
        gRender.ReleaseFont(owner, fonts[plugin]);
        fonts[plugin] = gRender.CreateFont(owner, 1, sizePx, 8);  // the sans style with a shadow
        sizes[plugin] = sizePx;
    }
    return gRender.AddText(owner, fonts[plugin], text, x * ScreenWidth(), y * ScreenHeight(), argb,
                           moon_render::ALIGN_LEFT) ? 1 : 0;
}

// v1.1.0 (56) P09: a native adapter's 2D (adapter_services.cpp, d2d_subset.h), owner 48 (plugins 40..47, scripts
// 1..32), in the same frame as the scripts and plugins. x, y, w, h: 0..1 of the screen.
extern "C" int PortMoonAdapterText(float x, float y, unsigned argb, float sizePx, const char *text)
{
    static int font;
    static float size;
    const int owner = 48;
    if (!text) return 0;
    if (!gRender.FindFont(owner, font) || size != sizePx) {
        gRender.ReleaseFont(owner, font);
        font = gRender.CreateFont(owner, 1, sizePx, 8);
        size = sizePx;
    }
    return gRender.AddText(owner, font, text, x * ScreenWidth(), y * ScreenHeight(), argb,
                           moon_render::ALIGN_LEFT) ? 1 : 0;
}

extern "C" int PortMoonAdapterRect(float x, float y, float w, float h, unsigned argb)
{
    return gRender.AddRect(48, x * ScreenWidth(), y * ScreenHeight(), w * ScreenWidth(), h * ScreenHeight(), argb)
        ? 1 : 0;
}

extern "C" int PortMoonAdapterLine(float x1, float y1, float x2, float y2, float width, unsigned argb)
{
    return gRender.AddLine(48, x1 * ScreenWidth(), y1 * ScreenHeight(), x2 * ScreenWidth(), y2 * ScreenHeight(), width,
                           argb) ? 1 : 0;
}

// the overlay's reasons (HUD editor, sniper scope, cutscene, menus, hidden controls): 4 and up
extern "C" void PortLuaTouchSuspend(unsigned mask)
{
    TouchLock lock;
    gTouchMask = mask & ~(unsigned)(SUSPEND_PAUSE | SUSPEND_DYOM);
    gTouch.Suspend(gTouchMask | (gTouch.Suspended() & (SUSPEND_PAUSE | SUSPEND_DYOM)));
}

extern "C" unsigned PortLuaTouchChanges()
{
    TouchLock lock;
    return gTouch.Changes();
}

extern "C" int PortLuaTouchSnapshot(char *out, int cap)
{
    TouchLock lock;
    return gTouch.Snapshot(out, cap);
}

#ifdef MOON_HOST
// the host tests' view of the frame and the leak counters
const moon_render::Queue &HostRenderQueue() { return gRender; }
int HostLiveResources()
{
    TouchLock lock;
    return gRender.LiveResources() + gTouch.Live();
}
int HostHeldButtons()
{
    TouchLock lock;
    return gTouch.HeldCount();
}
#else
// v1.1.0 (55) P10: the scripts' frame, drawn by the HUD pass (hud.cpp, after the script text) in screen pixels
void PortMoonLoaderDraw()
{
    int n = gRender.ReadyCount();
    if (!n) return;
    int depth = PortHudSuspend();  // pixels, not the HUD's mapping
    bool text = false;
    for (int i = 0; i < n; ++i) {
        const moon_render::Command &c = gRender.Ready(i);
        unsigned char r, g, b, a;
        moon_render::Argb(c.color, &r, &g, &b, &a);
        CRGBA rgba(r, g, b, a);
        if (c.kind == moon_render::CMD_TEXT) {
            const moon_render::Font *font = gRender.FontForDraw(c);
            if (!font) continue;
            char ascii[moon_render::MAX_TEXT + 1], gxt[2 * moon_render::MAX_TEXT + 2];
            snprintf(ascii, sizeof(ascii), "%s", gRender.ReadyText(c));
            AsciiToGxtChar(ascii, gxt);
            CFont::SetFontStyle((uint8)font->style);
            CFont::SetScale(moon_render::FontScaleX(font->size), moon_render::FontScaleY(font->size));
            CFont::SetColor(rgba);
            CFont::SetProportional(true);
            CFont::SetJustify(false);
            CFont::SetBackground(false, false);
            CFont::SetWrapx(ScreenWidth() * 4);
            CFont::SetCentreSize(ScreenWidth() * 4);
            CFont::SetRightJustifyWrap(0);
            CFont::SetOrientation(c.align == moon_render::ALIGN_CENTRE ? FO_CENTRE
                                  : c.align == moon_render::ALIGN_RIGHT ? FO_RIGHT : FO_LEFT);
            CFont::SetEdge((font->flags & 4) ? 1 : 0);
            CFont::SetDropShadowPosition((font->flags & 8) ? 1 : 0);
            CFont::SetDropColor(CRGBA(0, 0, 0, a));
            CFont::PrintString(c.x, c.y, gxt);
            text = true;
            continue;
        }
        if (text) { CFont::RenderFontBuffer(); text = false; }  // what was printed first stays underneath
        if (c.kind == moon_render::CMD_RECT)
            CSprite2d::DrawRect(CRect(c.x, c.y, c.x + c.w, c.y + c.h), rgba);
        else if (c.kind == moon_render::CMD_LINE) {
            float dx = c.w - c.x, dy = c.h - c.y, len = sqrtf(dx * dx + dy * dy);
            if (len <= 0) continue;
            float nx = -dy / len * c.extra * 0.5f, ny = dx / len * c.extra * 0.5f;
            CSprite2d::Draw2DPolygon(c.x + nx, c.y + ny, c.w + nx, c.h + ny, c.x - nx, c.y - ny, c.w - nx, c.h - ny, rgba);
        } else if (c.kind == moon_render::CMD_IMAGE) {
            const moon_render::Texture *t = gRender.TextureForDraw(c);
            if (!t) continue;
            CSprite2d sprite;
            sprite.mpTexture = (RwTexture *)t->native;
            if (c.extra == 0)
                sprite.Draw(CRect(c.x, c.y, c.x + c.w, c.y + c.h), rgba);
            else {
                float cx = c.x + c.w * 0.5f, cy = c.y + c.h * 0.5f, rad = c.extra * PI / 180.0f;
                float cs = cosf(rad), sn = sinf(rad), hw = c.w * 0.5f, hh = c.h * 0.5f;
                // corners top left, top right, bottom left, bottom right, turned about the centre
                float px[4] = {-hw, hw, -hw, hw}, py[4] = {-hh, -hh, hh, hh}, ox[4], oy[4];
                for (int k = 0; k < 4; ++k) { ox[k] = cx + px[k] * cs - py[k] * sn; oy[k] = cy + px[k] * sn + py[k] * cs; }
                sprite.Draw(ox[2], oy[2], ox[3], oy[3], ox[0], oy[0], ox[1], oy[1], rgba);
            }
            sprite.mpTexture = NULL;  // the queue owns it: the sprite's destructor must not delete it
        }
    }
    if (text) CFont::RenderFontBuffer();
    // the HUD's own text expects these defaults back
    CFont::SetEdge(0);
    CFont::SetDropShadowPosition(0);
    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetJustify(false);
    CFont::SetOrientation(FO_LEFT);
    PortHudResume(depth);
}
#endif
