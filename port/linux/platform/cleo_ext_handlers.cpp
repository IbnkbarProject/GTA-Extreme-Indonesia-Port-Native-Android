// v1.1.0 (55) P05b: the handlers of the CLEO+ / NewOpcodes compatible commands and their registry. Pure C++98: the
// game binds Io and Engine in cleo.cpp / cleo_plus.cpp, the host tests bind them to fakes and run this same file.
// Each handler reads exactly the operands the command has, in the order of the public command list, and writes
// exactly its outputs; a handle that is no live entity gives 0 / false, never a dereference.
#include "cleo_ext_logic.h"
#include "win32_virtual.h"

namespace cleo_ext
{
namespace
{

// ---- weather and time (B) ----------------------------------------------------------------------------------------

void H_0D59(Call &c) { c.io.ResultInt(c.engine.WeatherOld()); }        // GET_CURRENT_WEATHER (both)
void H_0E04(Call &c) { c.io.ResultInt(c.engine.WeatherNew()); }        // GET_NEXT_WEATHER
void H_0EB0(Call &c) { c.io.ResultInt(c.engine.WeatherForced()); }     // GET_FORCED_WEATHER
void H_0E06(Call &c) { c.io.ResultFloat(c.engine.Rain()); }            // GET_RAIN_INTENSITY
void H_0E6D(Call &c) { c.io.ResultFloat(c.engine.UnderWaterness()); }  // GET_UNDERWATERNESS
void H_0E40(Call &c) { c.io.ResultInt(c.engine.ClockHours()); }        // GET_CURRENT_HOUR
void H_0E41(Call &c) { c.io.ResultInt(c.engine.ClockMinutes()); }      // GET_CURRENT_MINUTE

void H_0E05(Call &c)  // SET_NEXT_WEATHER
{
    int type = c.io.Int();
    if (type >= 0 && type < kWeatherTypes)
        c.engine.SetWeatherNew(type);
}

void H_0E07(Call &c)  // SET_RAIN_INTENSITY
{
    float value = c.io.Float();
    if (Finite(value))
        c.engine.SetRain(Clamp(value, 0.0f, 1.0f));
}

void H_0D2D(Call &c)  // GET_LOCAL_TIME (both): year, month, weekday, day, hour, minute, second, millisecond
{
    int t[8];
    c.engine.LocalTime(t);
    for (int i = 0; i < 8; i++)
        c.io.ResultInt(t[i]);
}

void H_0E45(Call &c)  // FRAME_MOD
{
    int mod = c.io.Int();
    c.io.Condition(mod > 0 && c.engine.FrameCounter() % (unsigned int)mod == 0);
}

void H_0E4D(Call &c)  // RANDOM_PERCENT
{
    int percent = c.io.Int();
    c.io.Condition(c.engine.Random100() < percent);
}

void H_0E1D(Call &c) { c.io.Condition(c.engine.OnMission()); }        // IS_ON_MISSION
void H_0E20(Call &c) { c.io.Condition(false); }                       // IS_ON_SAMP: never, on Android
void H_0E25(Call &c) { c.io.Condition(c.engine.CutsceneRunning()); }  // IS_ON_CUTSCENE

// ---- v1.1.0 (56) P02: input ----------------------------------------------------------------------------------------
// Operands as the Sanny Builder Library (sa.json 1.70) lists them; each answer is the engine's own state.

void H_0E10(Call &c) { c.io.Condition(c.engine.MouseWheel(true)); }    // IS_MOUSE_WHEEL_UP
void H_0E11(Call &c) { c.io.Condition(c.engine.MouseWheel(false)); }   // IS_MOUSE_WHEEL_DOWN
void H_0E23(Call &c) { c.io.ResultFloat(c.engine.MouseSensitivity()); }  // GET_MOUSE_SENSIBILITY

// RZL optionally probes CLEO+.cleo. An installed PC file is not a loaded module.
void H_0EFE(Call &c)
{
    char name[260] = {0};
    c.io.String(name, sizeof(name));
    uint32_t handle = win32_virtual::LibraryHandle(name);
    c.io.ResultInt((int)handle);
    c.io.Condition(handle != 0);
}

void H_0E3D(Call &c)  // IS_KEY_JUST_PRESSED keyCode
{
    int vk = c.io.Int();
    c.io.Condition(vk > 0 && vk < 256 && c.engine.KeyJustPressed(vk));
}

void H_0E3E(Call &c)  // IS_BUTTON_JUST_PRESSED pad buttonId: the sticks (0..3) have no press
{
    int pad = c.io.Int(), button = c.io.Int();
    c.io.Condition(pad >= 0 && pad < kPads && button >= kFirstPadButton && button <= kLastPadButton &&
                   c.engine.ButtonJustPressed(pad, button));
}

void H_0E67(Call &c)  // IS_AIM_BUTTON_PRESSED pad
{
    int pad = c.io.Int();
    c.io.Condition(pad >= 0 && pad < kPads && c.engine.AimPressed(pad));
}

void H_0F13(Call &c)  // GET_TIME_NOT_TOUCHING_PAD pad -> timeInMs
{
    int pad = c.io.Int();
    c.io.ResultInt(pad >= 0 && pad < kPads ? c.engine.PadIdleMs(pad) : 0);
}

// ---- math and strings (D) ----------------------------------------------------------------------------------------

void H_0EF3(Call &c)  // LERP a b t
{
    float a = c.io.Float(), b = c.io.Float(), t = c.io.Float();
    c.io.ResultFloat(a + (b - a) * t);
}

void H_0EF4(Call &c)  // CLAMP_FLOAT value min max
{
    float v = c.io.Float(), lo = c.io.Float(), hi = c.io.Float();
    c.io.ResultFloat(v < lo ? lo : (v > hi ? hi : v));
}

void H_0EF7(Call &c)  // CLAMP_INT value min max
{
    int v = c.io.Int(), lo = c.io.Int(), hi = c.io.Int();
    c.io.ResultInt(v < lo ? lo : (v > hi ? hi : v));
}

void H_0D4C(Call &c)  // GET_STRING_LENGTH (CLEO+) / STRING_LEN (NewOpcodes)
{
    char text[256];
    c.io.String(text, sizeof(text));
    c.io.ResultInt((int)strlen(text));
}

// ---- peds, vehicles, objects (A, C) ------------------------------------------------------------------------------

void H_0D39(Call &c)  // GET_CHAR_MAX_HEALTH (both)
{
    PedView p;
    c.io.ResultFloat(c.engine.Ped(c.io.Int(), p) ? p.maxHealth : 0.0f);
}

void H_0E5C(Call &c)  // GET_CHAR_HEALTH_PERCENT
{
    PedView p;
    float percent = 0.0f;
    if (c.engine.Ped(c.io.Int(), p) && p.maxHealth > 0.0f)
        percent = p.health / p.maxHealth * 100.0f;
    c.io.ResultFloat(percent);
}

void H_0EA4(Call &c)  // IS_CHAR_ON_FIRE
{
    PedView p;
    c.io.Condition(c.engine.Ped(c.io.Int(), p) && p.onFire);
}

void H_0EAB(Call &c) { PedView p; c.io.ResultInt(c.engine.Ped(c.io.Int(), p) ? p.pedState : 0); }    // PEDSTATE
void H_0ECB(Call &c) { PedView p; c.io.ResultInt(c.engine.Ped(c.io.Int(), p) ? p.moveState : 0); }   // MOVE_STATE
void H_0EC8(Call &c) { PedView p; c.io.ResultInt(c.engine.Ped(c.io.Int(), p) ? p.randomSeed : 0); }  // RANDOM_SEED
void H_0E8B(Call &c) { PedView p; c.io.ResultInt(c.engine.Ped(c.io.Int(), p) ? p.weaponState : 0); }
void H_0E8C(Call &c) { PedView p; c.io.ResultInt(c.engine.Ped(c.io.Int(), p) ? p.weaponClip : 0); }

void H_0EC9(Call &c) { VehicleView v; c.io.ResultInt(c.engine.Vehicle(c.io.Int(), v) ? v.randomSeed : 0); }
void H_0ECA(Call &c) { ObjectView o; c.io.ResultInt(c.engine.Object(c.io.Int(), o) ? o.randomSeed : 0); }

void H_0EF5(Call &c)  // IS_CAR_OWNED_BY_PLAYER
{
    VehicleView v;
    c.io.Condition(c.engine.Vehicle(c.io.Int(), v) && v.ownedByPlayer);
}

void H_0EF6(Call &c)  // SET_CAR_OWNED_BY_PLAYER car owned
{
    int handle = c.io.Int();
    bool owned = c.io.Int() != 0;
    VehicleView v;
    if (c.engine.Vehicle(handle, v))
        c.engine.SetVehicleOwnedByPlayer(handle, owned);
}

void H_0EFD(Call &c)  // GET_CAR_PEDALS -> gas brake
{
    VehicleView v;
    bool ok = c.engine.Vehicle(c.io.Int(), v);
    c.io.ResultFloat(ok ? v.gas : 0.0f);
    c.io.ResultFloat(ok ? v.brake : 0.0f);
}

void H_0D5C(Call &c)  // GET_CAR_LIGHT_DAMAGE_STATUS car light -> damaged
{
    int handle = c.io.Int();
    int light = c.io.Int();
    VehicleView v;
    bool damaged = false;
    if (light >= 0 && light < kCarLights && c.engine.Vehicle(handle, v) && v.hasDamageManager)
        damaged = c.engine.LightDamaged(handle, light);
    c.io.ResultInt(damaged ? 1 : 0);
}

void H_0D5D(Call &c)  // SET_CAR_LIGHT_DAMAGE_STATUS car light damaged
{
    int handle = c.io.Int();
    int light = c.io.Int();
    bool damaged = c.io.Int() != 0;
    VehicleView v;
    if (light >= 0 && light < kCarLights && c.engine.Vehicle(handle, v) && v.hasDamageManager)
        c.engine.SetLightDamaged(handle, light, damaged);
}

void H_0D52(Call &c)  // DRAW_TEMPORARY_LIGHT type x y z dirX dirY dirZ radius red BLUE GREEN affectEntity
{
    int type = c.io.Int();
    float pos[3], dir[3];
    for (int i = 0; i < 3; i++)
        pos[i] = c.io.Float();
    for (int i = 0; i < 3; i++)
        dir[i] = c.io.Float();
    float radius = c.io.Float();
    int red = c.io.Int();
    int blue = c.io.Int();  // the command list's order: red, blue, green
    int green = c.io.Int();
    bool affect = c.io.Int() != 0;
    if (type < 0 || type >= kPointLightTypes || !Finite(radius) || radius <= 0.0f)
        return;
    for (int i = 0; i < 3; i++)
        if (!Finite(pos[i]) || !Finite(dir[i]))
            return;
    // CPointLights keeps NUM_POINTLIGHTS per frame and drops the rest itself
    c.engine.AddLight(type, pos, dir, radius, Colour(red), Colour(green), Colour(blue), affect);
}

// LOCATE_*_DISTANCE_TO_*: the first entity within radius (3D) of the second, or of a point
enum Kind
{
    PED,
    VEHICLE,
    OBJECT
};

bool Position(Call &c, Kind kind, int handle, float out[3])
{
    if (kind == PED)
    {
        PedView p;
        if (!c.engine.Ped(handle, p))
            return false;
        out[0] = p.x, out[1] = p.y, out[2] = p.z;
    }
    else if (kind == VEHICLE)
    {
        VehicleView v;
        if (!c.engine.Vehicle(handle, v))
            return false;
        out[0] = v.x, out[1] = v.y, out[2] = v.z;
    }
    else
    {
        ObjectView o;
        if (!c.engine.Object(handle, o))
            return false;
        out[0] = o.x, out[1] = o.y, out[2] = o.z;
    }
    return true;
}

void LocateEntities(Call &c, Kind a, Kind b)
{
    int first = c.io.Int(), second = c.io.Int();
    float radius = c.io.Float();
    float p[3], q[3];
    bool ok = Position(c, a, first, p) && Position(c, b, second, q);
    c.io.Condition(ok && WithinRadius(p[0], p[1], p[2], q[0], q[1], q[2], radius));
}

void LocatePoint(Call &c, Kind a)
{
    int handle = c.io.Int();
    float x = c.io.Float(), y = c.io.Float(), z = c.io.Float(), radius = c.io.Float();
    float p[3];
    c.io.Condition(Position(c, a, handle, p) && WithinRadius(p[0], p[1], p[2], x, y, z, radius));
}

void H_0EE4(Call &c) { LocateEntities(c, PED, PED); }
void H_0EE5(Call &c) { LocateEntities(c, PED, VEHICLE); }
void H_0EE6(Call &c) { LocateEntities(c, PED, OBJECT); }
void H_0EE7(Call &c) { LocateEntities(c, VEHICLE, OBJECT); }
void H_0EE8(Call &c) { LocateEntities(c, VEHICLE, VEHICLE); }
void H_0EE9(Call &c) { LocateEntities(c, OBJECT, OBJECT); }
void H_0EEA(Call &c) { LocatePoint(c, PED); }
void H_0EEB(Call &c) { LocatePoint(c, VEHICLE); }
void H_0EEC(Call &c) { LocatePoint(c, OBJECT); }

// ---- lists (D, EMULATED; NEEDS_THREAD: the dispatcher made sure owner is set) ------------------------------------

void H_0E72(Call &c) { c.io.ResultInt(c.lists.Create(c.owner, c.io.Int())); }  // CREATE_LIST type -> handle
void H_0E73(Call &c) { c.lists.Delete(c.io.Int()); }                              // DELETE_LIST
void H_0E79(Call &c) { c.lists.Clear(c.io.Int()); }                               // RESET_LIST
void H_0E7E(Call &c) { c.lists.Reverse(c.io.Int()); }                             // REVERSE_LIST
void H_0E77(Call &c) { c.io.ResultInt(c.lists.Size(c.io.Int())); }               // GET_LIST_SIZE

void H_0E74(Call &c)  // LIST_ADD list value
{
    int list = c.io.Int();
    int value = c.io.Int();  // an int or a float's bits, as the script variable holds it
    c.lists.AddNumber(list, value);
}

void H_0E76(Call &c)  // LIST_REMOVE_INDEX list index
{
    int list = c.io.Int();
    c.lists.RemoveIndex(list, c.io.Int());
}

void H_0E78(Call &c)  // GET_LIST_VALUE_BY_INDEX list index -> value
{
    int list = c.io.Int();
    int index = c.io.Int();
    c.io.ResultInt(c.lists.Number(list, index));
}

void H_0E7A(Call &c)  // GET_LIST_STRING_VALUE_BY_INDEX list index -> string
{
    int list = c.io.Int();
    int index = c.io.Int();
    c.io.ResultString(c.lists.Text(list, index));
}

void H_0E7B(Call &c)  // LIST_ADD_STRING list string
{
    int list = c.io.Int();
    char text[kMaxListString];
    c.io.String(text, sizeof(text));
    c.lists.AddString(list, text);
}

void H_0F06(Call &c)  // REPLACE_LIST_VALUE_BY_INDEX list index value
{
    int list = c.io.Int(), index = c.io.Int(), value = c.io.Int();
    c.lists.ReplaceNumber(list, index, value);
}

void H_0F07(Call &c)  // REPLACE_LIST_STRING_VALUE_BY_INDEX list index string
{
    int list = c.io.Int(), index = c.io.Int();
    char text[kMaxListString];
    c.io.String(text, sizeof(text));
    c.lists.ReplaceString(list, index, text);
}

void H_0F08(Call &c)  // INSERT_LIST_VALUE_BY_INDEX list index value
{
    int list = c.io.Int(), index = c.io.Int(), value = c.io.Int();
    c.lists.InsertNumber(list, index, value);
}

void H_0F09(Call &c)  // INSERT_LIST_STRING_VALUE_BY_INDEX list index string
{
    int list = c.io.Int(), index = c.io.Int();
    char text[kMaxListString];
    c.io.String(text, sizeof(text));
    c.lists.InsertString(list, index, text);
}

// ---- the registry ------------------------------------------------------------------------------------------------

struct Name
{
    int id;
    int extension;
    const char *name;
};

#define CLEO_EXT(e, n)
#define CLEO_OP(id, ext, operands, args, labels, cond, name) {id, ext, name},
const Name kNames[] = {
#include "cleo_ext_table.inc"
};
#undef CLEO_OP
#undef CLEO_EXT

#define CLEO_EXT_ROW(id, ext, status, context, handler, note) {id, ext, status, context, handler, note, ""},
Row gRows[] = {
#include "cleo_ext_status.def"
};
#undef CLEO_EXT_ROW

const int kRowCount = (int)(sizeof(gRows) / sizeof(gRows[0]));

bool Named()
{
    static bool done = false;
    if (done)
        return true;
    for (int i = 0; i < kRowCount; i++)
        for (size_t j = 0; j < sizeof(kNames) / sizeof(kNames[0]); j++)
            if (kNames[j].id == gRows[i].id && kNames[j].extension == gRows[i].extension)
                gRows[i].name = kNames[j].name;
    done = true;
    return true;
}

}  // namespace

const Row *Rows(int *count)
{
    Named();
    *count = kRowCount;
    return gRows;
}

const Row *Find(int id, int *count)
{
    Named();
    int lo = 0, hi = kRowCount;
    while (lo < hi)
    {
        int mid = (lo + hi) / 2;
        if (gRows[mid].id < id)
            lo = mid + 1;
        else
            hi = mid;
    }
    int n = 0;
    while (lo + n < kRowCount && gRows[lo + n].id == id)
        n++;
    *count = n;
    return n ? &gRows[lo] : NULL;
}

Outcome Dispatch(int id, Call &call, const char **why)
{
    int n = 0;
    const Row *rows = Find(id, &n);
    *why = "";
    if (!rows)
        return kNotExtension;
    // an ID both extensions define runs only when both rows agree (test_cleo_ext_registry checks they do)
    for (int i = 0; i < n; i++)
        if (rows[i].status == UNSUPPORTED || rows[i].status == AMBIGUOUS || !rows[i].handler ||
            rows[i].handler != rows[0].handler)
        {
            *why = rows[i].status == AMBIGUOUS ? "ambiguous_shared_id" : rows[i].note;
            return kUnsupported;
        }
    if (rows[0].context == NEEDS_THREAD && !call.owner)
    {
        *why = "needs_cleo_thread";  // a game script: no owner to free its resources with, so none is made up
        return kUnsupported;
    }
    rows[0].handler(call);
    return kDone;
}

}  // namespace cleo_ext
