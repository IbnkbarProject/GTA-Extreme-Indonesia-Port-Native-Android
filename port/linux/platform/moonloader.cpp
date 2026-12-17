// Android pure Lua scripts. Each file owns one VM and a set of cooperative jobs.
// Do not open io/os/debug, load binary chunks or expose native pointers.
#include "moonloader.h"
#include "platform.h"
#include "cleo_input.h"
#include "cleo.h"  // v1.0.0 (v41): PortIsDyomTyping
#include "pc_compat_game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <math.h>
#include <algorithm>
#include <vector>
#include <string>
extern "C" {
#include "lua.h"
#include "lualib.h"
#include "lauxlib.h"
}
#ifndef MOON_HOST
#include "Core/World.h"
#include "Core/Pools.h"
#include "Core/Clock.h"
#include "Core/Timer.h"
#include "Core/player.h"
#include "Peds/PlayerPed.h"
#include "Peds/copped.h"
#include "Vehicles/Heli.h"
#include "Renderer/Streaming.h"
#include "Renderer/weather.h"
#include "FrontEnd/hud.h"
#include "Control/carctrl.h"
#include "Text/messages.h"
#include "ModelInfo/ModelInfo.h"
#include "Audio/AudioEngine.h"
#endif
#undef fopen
#undef fclose
#undef fread
#undef fwrite
#undef fgets
#undef fputs
#undef fseek
#undef ftell

namespace {
struct Script {
    lua_State *root;
    std::string name;
    size_t bytes;
};
struct Job {
    Script *owner;
    lua_State *co;
    int ref;
    unsigned wake;
    bool chunk;
};
std::vector<Script *> scripts;
std::vector<Job> jobs;
std::string folder;
unsigned now;
size_t cursor, running;
unsigned long long deadline;
bool previous[256], keys[256];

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

void Budget(lua_State *L, lua_Debug *)
{
    if (PortNanoseconds() >= deadline) luaL_error(L, "frame budget exceeded");
}

int Wait(lua_State *L)
{
    int ms = luaL_optint(L, 1, 0);
    jobs[running].wake = now + (ms > 0 ? ms : 0);
    return lua_yield(L, 0);
}

void AddJob(Script *s, lua_State *from, int index, bool chunk)
{
    Job j = {s, lua_newthread(from), 0, now, chunk};
    j.ref = luaL_ref(from, LUA_REGISTRYINDEX);
    lua_pushvalue(from, index);
    lua_xmove(from, j.co, 1);
    lua_sethook(j.co, Budget, LUA_MASKCOUNT, 500);
    jobs.push_back(j);
}

int Spawn(lua_State *L)
{
    luaL_checktype(L, 1, LUA_TFUNCTION);
    if (jobs.size() >= 128) return luaL_error(L, "thread limit");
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

// Source modules and configuration files stay under the script directory.
int File(lua_State *L)
{
    const char *name = luaL_checkstring(L,1);
    int mode = luaL_checkint(L,2);
    if (!*name || strlen(name)>100 || strspn(name,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.") != strlen(name) ||
        strstr(name,"..")) return luaL_error(L,"invalid module name");
    char path[1024];
    snprintf(path,sizeof(path),"%s/%s%s.%s",folder.c_str(),mode ? "" : "lib/",name,mode ? "ini" : "lua");
    size_t size = 0;
    const char *data = mode == 2 ? luaL_checklstring(L,3,&size) : NULL;
    if (size > 65536) return luaL_error(L,"configuration too large");
    FILE *f = fopen(path, data ? "wb" : "rb");
    if (!f) return 0;
    if (data) {
        bool ok = fwrite(data,1,size,f) == size;
        fclose(f);
        lua_pushboolean(L,ok);
    } else {
        char buffer[65537];
        size = fread(buffer,1,sizeof(buffer),f);
        fclose(f);
        if (!size || size == sizeof(buffer) || buffer[0] == '\033') return luaL_error(L,"invalid module");
        if (mode) lua_pushlstring(L,buffer,size);
        else if (luaL_loadbuffer(L,buffer,size,name)) return lua_error(L);
    }
    return 1;
}

#ifndef MOON_HOST
int Player()
{
    CPlayerPed *ped = FindPlayerPed();
    return ped ? CPools::GetPedPool().GetIndex(ped) : -1;
}
int Api(lua_State *L)
{
    const char *fn = lua_tostring(L,lua_upvalueindex(1));
    int id = lua_tointeger(L,1);
#define IS(name) (!strcmp(fn,#name))
    if (IS(isKeyDown) || IS(isKeyJustPressed))
        lua_pushboolean(L,id>=0 && id<256 && keys[id] && (IS(isKeyDown) || !previous[id]));
    else if (IS(isPlayerPlaying)) lua_pushboolean(L,id == 0 && FindPlayerPed() && CWorld::Players[0].PlayerState == 0);
    else if (IS(setTimeOfDay)) {
        int m = luaL_checkint(L,2);
        if ((unsigned)id < 24 && (unsigned)m < 60) CClock::SetGameClock(id,m,0);
        return 0;
    } else if (IS(forceWeatherNow)) {
        if ((unsigned)id < WEATHER_LAST) CWeather::ForceWeatherNow(id);
        return 0;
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
    } else if (IS(requestModel) || IS(hasModelLoaded) || IS(createCar)) {
        CBaseModelInfo *info = (unsigned)id < NUM_MODEL_INFOS ? CModelInfo::GetModelInfo(id) : NULL;
        if (IS(requestModel)) {
            if (info) CStreaming::RequestModel(id,STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
            return 0;
        }
        if (IS(hasModelLoaded)) lua_pushboolean(L,info && CStreaming::HasModelLoaded(id));
        else {
            CVector pos(luaL_checknumber(L,2),luaL_checknumber(L,3),luaL_checknumber(L,4));
            CVehicle *car = info && info->GetModelType() == MI_TYPE_VEHICLE && CStreaming::HasModelLoaded(id)
                && CPools::GetVehiclePool().GetNoOfFreeSpaces() ? CCarCtrl::CreateCarForScript(id,pos,false) : NULL;
            lua_pushinteger(L,car ? CPools::GetVehiclePool().GetIndex(car) : -1);
        }
    } else {
        bool car = IS(getCarCoordinates) || IS(setCarCoordinates);
        CPed *ped = car ? NULL : CPools::GetPedPool().GetAt(id);
        CEntity *entity = car ? (CEntity *)CPools::GetVehiclePool().GetAt(id) : (CEntity *)ped;
        if (!entity) return luaL_error(L,"invalid entity handle");
        if (IS(isCharInAnyCar)) lua_pushboolean(L,ped->m_nPedFlags.bInVehicle && ped->m_pMyVehicle);
        else if (IS(storeCarCharIsInNoSave)) lua_pushinteger(L,ped->m_nPedFlags.bInVehicle && ped->m_pMyVehicle ?
                CPools::GetVehiclePool().GetIndex(ped->m_pMyVehicle) : -1);
        else if (IS(getCharHealth)) lua_pushnumber(L,ped->GetHealth());
        else if (IS(setCharHealth)) { ped->m_nHealth = luaL_checknumber(L,2); return 0; }
        else if (IS(giveWeaponToChar)) {
            int type = luaL_checkint(L,2), ammo = luaL_checkint(L,3);
            if ((unsigned)type < WEAPONTYPE_LAST_WEAPONTYPE && ammo >= 0)
                ped->GiveWeapon((eWeaponType)type,ammo,true);
            return 0;
        } else if (IS(getCharCoordinates) || IS(getCarCoordinates)) {
            CVector p = entity->GetPosition();
            lua_pushnumber(L,p.x); lua_pushnumber(L,p.y); lua_pushnumber(L,p.z);
            return 3;
        } else {
            CVector p(luaL_checknumber(L,2),luaL_checknumber(L,3),luaL_checknumber(L,4));
            entity->Teleport(p,false);
            return 0;
        }
    }
#undef IS
    return 1;
}
#endif
const char bootstrap[] =
    "local meta, loaded, file = {}, {memory=memory}, _file; _file=nil\n"
    "function thisScript() return meta end\n"
    "function script_name(v) meta.name=v end function script_author(v) meta.author=v end\n"
    "function script_version(v) meta.version=v end\n"
    "function require(k) if loaded[k] then return loaded[k] end\n"
    " if k=='ffi' or k:match('^samp') then print('unsupported '..k); error('unsupported '..k) end\n"
    " local f=assert(file(k,0),'module missing: '..k); loaded[k]=true; loaded[k]=f() or true; return loaded[k] end\n"
    "loaded.inicfg={load=function(t,n) t=t or {}; local section=t\n"
    " for line in (file(n or 'settings',1) or ''):gmatch('[^\\r\\n]+') do\n"
    " local s=line:match('^%[([^%]]+)%]'); if s then t[s]=t[s] or {}; section=t[s] else\n"
    " local k,v=line:match('^%s*([%w_]+)%s*=%s*(.-)%s*$'); if k then if v=='false' then section[k]=false\n"
    " else section[k]=tonumber(v) or v=='true' or v end end end end return t end,\n"
    " save=function(t,n) local a={} for s,items in pairs(t) do table.insert(a,'['..s..']')\n"
    " for k,v in pairs(items) do table.insert(a,k..'='..tostring(v)) end end return file(n or 'settings',2,table.concat(a,'\\n')) end}\n";

void Load(const std::string &name)
{
    Script *s = new Script;
    s->bytes = 0;
    s->name = name;
    lua_State *L = s->root = lua_newstate(Allocate,s);
    if (!L) { delete s; return; }
    scripts.push_back(s);
    luaopen_base(L); luaopen_string(L); luaopen_table(L); luaopen_math(L);
    lua_settop(L,0);
    const char *blocked[] = {"dofile","loadfile","load","loadstring","coroutine","getfenv","setfenv",NULL};
    for (int i=0; blocked[i]; ++i) { lua_pushnil(L); lua_setglobal(L,blocked[i]); }
    lua_register(L,"print",Print);
    lua_register(L,"wait",Wait);
    lua_register(L,"_file",File);
    lua_newtable(L); lua_pushcfunction(L,Spawn); lua_setfield(L,-2,"create"); lua_setglobal(L,"lua_thread");
    lua_newtable(L);
    for (int i=0; i<2; ++i) {
        lua_pushboolean(L,i); lua_pushcclosure(L,Memory,1); lua_setfield(L,-2,i?"write":"read");
    }
    lua_setglobal(L,"memory");
#ifndef MOON_HOST
    const char *api[] = {"isKeyDown","isKeyJustPressed","isPlayerPlaying","isCharInAnyCar","storeCarCharIsInNoSave",
        "getCharCoordinates","setCharCoordinates","getCarCoordinates","setCarCoordinates","getCharHealth","setCharHealth",
        "giveWeaponToChar","requestModel","hasModelLoaded","loadAllModelsNow","createCar","printStringNow","printHelpString",
        "addOneOffSound","setTimeOfDay","forceWeatherNow",NULL};
    for (int i=0; api[i]; ++i) { lua_pushstring(L,api[i]); lua_pushcclosure(L,Api,1); lua_setglobal(L,api[i]); }
#endif
    lua_pushinteger(L,0); lua_setglobal(L,"PLAYER_HANDLE");
    lua_pushinteger(L,-1); lua_setglobal(L,"PLAYER_PED");
    if (luaL_dostring(L,bootstrap)) { Log(lua_tostring(L,-1)); return; }
    FILE *file = fopen((folder + "/" + name).c_str(),"rb");
    if (!file) return;
    std::vector<char> data(256*1024);
    size_t len = fread(&data[0],1,data.size(),file);
    fclose(file);
    if (len == data.size() || data[0] == '\033') { Log("rejected binary or oversized script"); return; }
    if (luaL_loadbuffer(L,&data[0],len,name.c_str())) { Log(lua_tostring(L,-1)); return; }
    AddJob(s,L,-1,true);
    lua_pop(L,1);
}
}

void PortMoonLoaderReset()
{
    jobs.clear();
    for (size_t i=0; i<scripts.size(); ++i) { lua_close(scripts[i]->root); delete scripts[i]; }
    scripts.clear();
    cursor = running = 0;
    now = 0; // A new game can restart its clock before the previous session's last tick.
    memset(keys,0,sizeof(keys));
    const char *root = getenv("GTASA_DATA");
    if (!root) return;
    folder = std::string(root) + "/moonloader";
    DIR *dir = opendir(folder.c_str());
    if (!dir) return;
    std::vector<std::string> names;
    while (dirent *e = readdir(dir)) {
        std::string n = e->d_name;
        if (n.size()>4 && !strcasecmp(n.c_str()+n.size()-4,".lua")) names.push_back(n);
    }
    closedir(dir);
    std::sort(names.begin(),names.end());
    for (size_t i=0; i<names.size() && i<32; ++i) Load(names[i]);
}

void PortMoonLoaderTick()
{
    if (jobs.empty()) return;
#ifndef MOON_HOST
    if (!FindPlayerPed() || CTimer::m_UserPause || CTimer::m_CodePause) return;
#endif
    deadline = PortNanoseconds() + 2000000ULL;
#ifdef MOON_HOST
    extern unsigned HostClock();
    now = HostClock();
#else
    now = CTimer::m_snTimeInMilliseconds;
    memcpy(previous,keys,sizeof(keys));
    // v1.0.0 (v41): no key while DYOM takes a text (cleo.h PortIsDyomTyping), as for the .cs scripts
    bool dyomTyping = PortIsDyomTyping() != 0;
    for (int i=0; i<256; ++i) keys[i] = dyomTyping ? 0 : PortCleoIsVirtualKeyDown(i);
#endif
    size_t remaining = jobs.size();
    while (remaining-- && !jobs.empty() && PortNanoseconds() < deadline) {
        running = cursor % jobs.size();
        cursor = running + 1;
        Job j = jobs[running];
        if ((int)(now - j.wake) < 0) continue;
#ifndef MOON_HOST
        // Raw global access avoids dispatching user metamethods outside lua_resume.
        lua_pushliteral(j.co,"PLAYER_PED");
        lua_pushinteger(j.co,Player());
        lua_rawset(j.co,LUA_GLOBALSINDEX);
#endif
        int result = lua_resume(j.co,0);
        if (result == LUA_YIELD) continue;
        if (result) Log(lua_tostring(j.co,-1));
        if (!result && j.chunk) {
            lua_pushliteral(j.owner->root,"main");
            lua_rawget(j.owner->root,LUA_GLOBALSINDEX);
            if (lua_isfunction(j.owner->root,-1)) AddJob(j.owner,j.owner->root,-1,false);
            lua_pop(j.owner->root,1);
        }
        luaL_unref(j.owner->root,LUA_REGISTRYINDEX,j.ref);
        jobs.erase(jobs.begin()+running);
        cursor = running;
    }
}
