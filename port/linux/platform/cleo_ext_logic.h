// v1.1.0 (55) P05b: the CLEO+ / NewOpcodes compatible commands ("kompatibel CLEO+", written from the public command
// list and this engine; no CLEO+ or NewOpcodes code). Pure C++98 with no game header, so the host tests run the very
// handlers the game runs: a handler reads its operands through Io and touches the game only through Engine.
//
// The dispatcher is reached ONLY from cleo.cpp's HandleOpcode default:, after every command cleo.cpp has its own
// case for, so an existing command (0A9D READ_FILE of a mission pack, say) never comes here. An unsupported command
// consumes nothing and answers kUnsupported: cleo.cpp then takes its existing path (a CLEO script stops, a game
// script parks), never a false success.
#ifndef GTAIND_CLEO_EXT_LOGIC_H
#define GTAIND_CLEO_EXT_LOGIC_H

#include <math.h>
#include <string.h>

#include <string>
#include <vector>

namespace cleo_ext
{

enum Status
{
    NATIVE,       // the engine function or field itself
    TRANSLATED,   // engine data reshaped (an enum, a unit, an operand order)
    EMULATED,     // state this build keeps itself (lists)
    UNSUPPORTED,  // not in this build: the existing unsupported path, with a reason
    AMBIGUOUS     // an ID CLEO+ and NewOpcodes define differently: never guessed
};

enum Context
{
    ANY,          // also for main.scm, mission packs, DYOM
    NEEDS_THREAD  // owns per-script resources: refused without a CLEO thread
};

enum Extension
{
    EXT_CLEOPLUS = 1,
    EXT_NEWOPCODES = 2
};

// the operands of the command being run, in order (cleo.cpp binds it to CRunningScript; the tests to a byte list)
class Io
{
public:
    virtual ~Io() {}
    virtual int Int() = 0;
    virtual float Float() = 0;
    virtual void String(char *out, int capacity) = 0;  // always 0-terminated
    virtual void ResultInt(int value) = 0;
    virtual void ResultFloat(float value) = 0;
    virtual void ResultString(const char *text) = 0;
    virtual void Condition(bool result) = 0;  // NOT is applied by the game's UpdateCompareFlag, not here
};

struct PedView
{
    float x, y, z;
    float health, maxHealth;
    int pedState, moveState, randomSeed, weaponState, weaponClip;
    bool onFire;
};

struct VehicleView
{
    float x, y, z;
    int randomSeed;
    float gas, brake;
    bool ownedByPlayer;
    bool hasDamageManager;  // CAutomobile and its kind; a bike, boat or train has none
};

struct ObjectView
{
    float x, y, z;
    int randomSeed;
};

// the game, as far as these commands need it; a handle that is not a live entity answers false
class Engine
{
public:
    virtual ~Engine() {}
    virtual bool Ped(int handle, PedView &out) = 0;
    virtual bool Vehicle(int handle, VehicleView &out) = 0;
    virtual bool Object(int handle, ObjectView &out) = 0;
    virtual void SetVehicleOwnedByPlayer(int handle, bool owned) = 0;
    virtual bool LightDamaged(int handle, int light) = 0;              // light 0..3, damage manager checked
    virtual void SetLightDamaged(int handle, int light, bool damaged) = 0;
    virtual void AddLight(int type, const float pos[3], const float dir[3], float radius, float red, float green,
                          float blue, bool shadowsFromPlayerCarAndPed) = 0;
    virtual int WeatherOld() = 0;
    virtual int WeatherNew() = 0;
    virtual int WeatherForced() = 0;
    virtual void SetWeatherNew(int type) = 0;
    virtual float Rain() = 0;
    virtual void SetRain(float value) = 0;
    virtual float UnderWaterness() = 0;
    virtual int ClockHours() = 0;
    virtual int ClockMinutes() = 0;
    virtual unsigned int FrameCounter() = 0;
    virtual int Random100() = 0;  // 0..99
    virtual bool CutsceneRunning() = 0;
    virtual bool OnMission() = 0;
    virtual void LocalTime(int out[8]) = 0;  // year, month, weekday, day, hour, minute, second, millisecond
    // v1.1.0 (56) P02: input (pad 0..1 and 00E1's button numbers checked by the handlers)
    virtual bool MouseWheel(bool up) = 0;                  // CPad(0) NewMouseControllerState: moved this frame
    virtual float MouseSensitivity() = 0;                  // CCamera::m_fMouseAccelHorzntl
    virtual bool KeyJustPressed(int vk) = 0;               // key_state.h: down now and not in the last frame
    virtual bool ButtonJustPressed(int pad, int button) = 0;  // NewState and not OldState, button 4..19
    virtual bool AimPressed(int pad) = 0;                  // CPad::GetTarget
    virtual int PadIdleMs(int pad) = 0;                    // CPad::InputHowLongAgo
};

const int kPads = 2;            // PadId: Pad1 0, Pad2 1
const int kFirstPadButton = 4;  // 00E1's numbering: 0..3 are the sticks, 4 LeftShoulder1 .. 19 ShockButtonR
const int kLastPadButton = 19;

const int kWeatherTypes = 23;     // eWeatherType WEATHER_EXTRASUNNY_LA .. WEATHER_EXTRACOLOURS_2
const int kCarLights = 4;         // CDamageManager eLights
const int kPointLightTypes = 6;   // CPointLights PLTYPE_POINTLIGHT .. PLTYPE_SMOG
const int kMaxListsPerOwner = 256;
const int kMaxLists = 1024;
const int kMaxListEntries = 65536;
const int kMaxListString = 128;   // with its 0

inline bool Finite(float f)
{
    return f == f && f - f == 0.0f;  // not NaN, not infinite
}

inline float Clamp(float v, float lo, float hi)
{
    if (!Finite(v))
        return lo;
    return v < lo ? lo : (v > hi ? hi : v);
}

// 0..255 colour operand to the 0..1 the point lights take
inline float Colour(int v)
{
    return (float)(v < 0 ? 0 : (v > 255 ? 255 : v)) / 255.0f;
}

inline bool WithinRadius(float ax, float ay, float az, float bx, float by, float bz, float radius)
{
    if (!Finite(radius) || radius < 0.0f)
        return false;
    float dx = ax - bx, dy = ay - by, dz = az - bz;
    return dx * dx + dy * dy + dz * dz <= radius * radius;
}

// ---- the list store (CLEO+ CREATE_LIST and friends), owned per CLEO thread ----------------------------------------

class Lists
{
public:
    enum Type
    {
        INT = 0,
        FLOAT = 1,
        STRING = 2
    };

    Lists() : mLive(0) {}

    // a handle (> 0) or 0 when the type is unknown or a cap is reached
    int Create(const void *owner, int type)
    {
        if (!owner || type < INT || type > STRING || mLive >= kMaxLists || OwnedBy(owner) >= kMaxListsPerOwner)
            return 0;
        size_t slot = 0;
        while (slot < mSlots.size() && mSlots[slot].owner)
            slot++;
        if (slot == mSlots.size())
            mSlots.push_back(Slot());
        Slot &s = mSlots[slot];
        s.owner = owner;
        s.type = type;
        s.generation = (s.generation + 1) & 0x7FF;
        if (!s.generation)
            s.generation = 1;
        s.numbers.clear();
        s.strings.clear();
        mLive++;
        return 0x10000000 | (s.generation << 16) | (int)slot;
    }

    bool Delete(int handle)
    {
        Slot *s = Find(handle);
        if (!s)
            return false;
        Free(*s);
        return true;
    }

    // every list of a script that ended (cleo.cpp StopThread) or of every script (PortCleoReset)
    int ReleaseOwner(const void *owner)
    {
        int freed = 0;
        for (size_t i = 0; i < mSlots.size(); i++)
            if (mSlots[i].owner && (owner == NULL || mSlots[i].owner == owner))
            {
                Free(mSlots[i]);
                freed++;
            }
        return freed;
    }

    int Live() const { return mLive; }

    int TypeOf(int handle) { Slot *s = Find(handle); return s ? s->type : -1; }

    int Size(int handle)
    {
        Slot *s = Find(handle);
        if (!s)
            return 0;
        return (int)(s->type == STRING ? s->strings.size() : s->numbers.size());
    }

    bool AddNumber(int handle, int value) { return InsertNumber(handle, Size(handle), value); }

    bool InsertNumber(int handle, int index, int value)
    {
        Slot *s = Find(handle);
        if (!s || s->type == STRING || index < 0 || index > (int)s->numbers.size() ||
            (int)s->numbers.size() >= kMaxListEntries)
            return false;
        s->numbers.insert(s->numbers.begin() + index, value);
        return true;
    }

    bool AddString(int handle, const char *text) { return InsertString(handle, Size(handle), text); }

    bool InsertString(int handle, int index, const char *text)
    {
        Slot *s = Find(handle);
        if (!s || s->type != STRING || index < 0 || index > (int)s->strings.size() ||
            (int)s->strings.size() >= kMaxListEntries)
            return false;
        s->strings.insert(s->strings.begin() + index, Bounded(text));
        return true;
    }

    bool ReplaceNumber(int handle, int index, int value)
    {
        Slot *s = Find(handle);
        if (!s || s->type == STRING || index < 0 || index >= (int)s->numbers.size())
            return false;
        s->numbers[(size_t)index] = value;
        return true;
    }

    bool ReplaceString(int handle, int index, const char *text)
    {
        Slot *s = Find(handle);
        if (!s || s->type != STRING || index < 0 || index >= (int)s->strings.size())
            return false;
        s->strings[(size_t)index] = Bounded(text);
        return true;
    }

    bool RemoveIndex(int handle, int index)
    {
        Slot *s = Find(handle);
        if (!s || index < 0)
            return false;
        if (s->type == STRING)
        {
            if (index >= (int)s->strings.size())
                return false;
            s->strings.erase(s->strings.begin() + index);
        }
        else
        {
            if (index >= (int)s->numbers.size())
                return false;
            s->numbers.erase(s->numbers.begin() + index);
        }
        return true;
    }

    int Number(int handle, int index)
    {
        Slot *s = Find(handle);
        if (!s || s->type == STRING || index < 0 || index >= (int)s->numbers.size())
            return 0;
        return s->numbers[(size_t)index];
    }

    const char *Text(int handle, int index)
    {
        Slot *s = Find(handle);
        if (!s || s->type != STRING || index < 0 || index >= (int)s->strings.size())
            return "";
        return s->strings[(size_t)index].c_str();
    }

    void Clear(int handle)
    {
        Slot *s = Find(handle);
        if (s)
        {
            s->numbers.clear();
            s->strings.clear();
        }
    }

    void Reverse(int handle)
    {
        Slot *s = Find(handle);
        if (!s)
            return;
        for (size_t i = 0, j = s->numbers.size(); i + 1 < j; i++, j--)
        {
            int t = s->numbers[i];
            s->numbers[i] = s->numbers[j - 1];
            s->numbers[j - 1] = t;
        }
        for (size_t i = 0, j = s->strings.size(); i + 1 < j; i++, j--)
            s->strings[i].swap(s->strings[j - 1]);
    }

private:
    struct Slot
    {
        Slot() : owner(NULL), type(0), generation(0) {}
        const void *owner;
        int type;
        int generation;
        std::vector<int> numbers;
        std::vector<std::string> strings;
    };

    // a handle names a slot AND the generation it was made in: a deleted list's handle stays dead
    Slot *Find(int handle)
    {
        if ((handle & 0x70000000) != 0x10000000)
            return NULL;
        size_t slot = (size_t)(handle & 0xFFFF);
        int generation = (handle >> 16) & 0x7FF;
        if (slot >= mSlots.size() || !mSlots[slot].owner || mSlots[slot].generation != generation)
            return NULL;
        return &mSlots[slot];
    }

    int OwnedBy(const void *owner) const
    {
        int n = 0;
        for (size_t i = 0; i < mSlots.size(); i++)
            if (mSlots[i].owner == owner)
                n++;
        return n;
    }

    void Free(Slot &s)
    {
        s.owner = NULL;
        std::vector<int>().swap(s.numbers);
        std::vector<std::string>().swap(s.strings);
        mLive--;
    }

    static std::string Bounded(const char *text)
    {
        std::string s(text ? text : "");
        if (s.size() > (size_t)kMaxListString - 1)
            s.resize((size_t)kMaxListString - 1);
        return s;
    }

    std::vector<Slot> mSlots;
    int mLive;
};

// ---- the dispatcher --------------------------------------------------------------------------------------------

struct Call
{
    Io &io;
    Engine &engine;
    Lists &lists;
    const void *owner;  // the CLEO thread; NULL for main.scm, a mission pack or DYOM
};

typedef void (*Handler)(Call &call);

struct Row
{
    int id;
    int extension;
    Status status;
    Context context;
    Handler handler;
    const char *note;
    const char *name;  // filled from cleo_ext_table.inc
};

enum Outcome
{
    kNotExtension,  // not a CLEO+ / NewOpcodes ID: cleo.cpp's "not implemented"
    kDone,          // handled, every operand consumed
    kUnsupported    // nothing consumed; Why() says why
};

// the table of cleo_ext_status.def (433 rows), sorted by ID
const Row *Rows(int *count);
// the rows of one ID (1, or 2 for an ID both define); NULL when none
const Row *Find(int id, int *count);
Outcome Dispatch(int id, Call &call, const char **why);

}  // namespace cleo_ext

#endif
