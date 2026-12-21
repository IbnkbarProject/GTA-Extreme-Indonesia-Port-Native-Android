// P05b (REG-128..REG-131): the CLEO+ / NewOpcodes compatible commands, run through the production dispatcher and
// handlers (cleo_ext_handlers.cpp) with a fake operand list and a fake game. The registry is checked against
// cleo.cpp (GTAIND_PLATFORM_SRC), the launcher asset and the compatibility document.
// BUILD-WITH: cleo_ext_handlers.cpp
#include "harness.h"

#include "cleo_ext_logic.h"

#include <stdio.h>
#include <stdlib.h>

#include <map>
#include <set>
#include <string>
#include <vector>

using namespace cleo_ext;

namespace
{

// operands handed out in order; reads past the list are counted as errors
class FakeIo : public Io
{
public:
    FakeIo() : reads(0), overreads(0), conditions(0), condition(false), ii(0), fi(0), si(0), oi(0) {}
    std::vector<int> ints;
    std::vector<float> floats;
    std::vector<std::string> strings;
    std::vector<char> order;  // 'i', 'f', 's': the operand kinds, as given
    int reads, overreads, conditions;
    bool condition;
    std::vector<int> outInts;
    std::vector<float> outFloats;
    std::vector<std::string> outStrings;
    std::vector<char> outOrder;

    FakeIo &I(int v) { ints.push_back(v); order.push_back('i'); return *this; }
    FakeIo &F(float v) { floats.push_back(v); order.push_back('f'); return *this; }
    FakeIo &S(const char *v) { strings.push_back(v); order.push_back('s'); return *this; }

    int Int()
    {
        reads++;
        if (Take('i'))
            return ints[ii++];
        return 0;
    }
    float Float()
    {
        reads++;
        if (Take('f'))
            return floats[fi++];
        return 0.0f;
    }
    void String(char *out, int capacity)
    {
        reads++;
        out[0] = 0;
        if (Take('s'))
        {
            strncpy(out, strings[si].c_str(), (size_t)capacity - 1);
            out[capacity - 1] = 0;
            si++;
        }
    }
    void ResultInt(int v) { outInts.push_back(v); outOrder.push_back('i'); }
    void ResultFloat(float v) { outFloats.push_back(v); outOrder.push_back('f'); }
    void ResultString(const char *t) { outStrings.push_back(t); outOrder.push_back('s'); }
    void Condition(bool r) { conditions++; condition = r; }

private:
    size_t ii, fi, si, oi;
    bool Take(char kind)
    {
        if (oi >= order.size() || order[oi] != kind)
        {
            overreads++;
            oi++;
            return false;
        }
        oi++;
        return true;
    }
};

class FakeEngine : public Engine
{
public:
    FakeEngine()
        : weatherOld(3), weatherNew(8), weatherForced(-1), rain(0.25f), underwater(0.5f), hours(13), minutes(37),
          frame(10), random(49), cutscene(false), mission(true), lightCalls(0), damageReads(0), damageWrites(0),
          wheelUp(false), wheelDown(false), sensitivity(0.0025f), justKey(0), justPad(-1), justButton(-1), aimPad(-1),
          idleMs(4321), inputCalls(0), lastPad(-1)
    {
        PedView p = {1.0f, 2.0f, 3.0f, 50.0f, 200.0f, 7, 4, 1234, 2, 17, true};
        peds[1] = p;
        PedView q = {4.0f, 2.0f, 3.0f, 0.0f, 0.0f, 1, 1, 9, 0, 0, false};
        peds[2] = q;
        VehicleView v = {1.0f, 2.0f, 6.0f, 555, 0.75f, 0.25f, true, true};
        vehicles[10] = v;
        VehicleView bike = {100.0f, 0.0f, 0.0f, 1, 0.0f, 0.0f, false, false};
        vehicles[11] = bike;
        ObjectView o = {1.0f, 2.0f, 3.5f, 77};
        objects[20] = o;
        for (int i = 0; i < 4; i++)
            damage[i] = (i == 2);
    }
    std::map<int, PedView> peds;
    std::map<int, VehicleView> vehicles;
    std::map<int, ObjectView> objects;
    int weatherOld, weatherNew, weatherForced;
    float rain, underwater;
    int hours, minutes;
    unsigned int frame;
    int random;
    bool cutscene, mission;
    bool damage[4];
    int lightCalls, damageReads, damageWrites;
    int lightType;
    float lightPos[3], lightDir[3], lightRadius, lightR, lightG, lightB;
    bool lightShadows;
    std::map<int, bool> owned;

    bool Ped(int h, PedView &out)
    {
        std::map<int, PedView>::iterator it = peds.find(h);
        if (it == peds.end())
            return false;
        out = it->second;
        return true;
    }
    bool Vehicle(int h, VehicleView &out)
    {
        std::map<int, VehicleView>::iterator it = vehicles.find(h);
        if (it == vehicles.end())
            return false;
        out = it->second;
        return true;
    }
    bool Object(int h, ObjectView &out)
    {
        std::map<int, ObjectView>::iterator it = objects.find(h);
        if (it == objects.end())
            return false;
        out = it->second;
        return true;
    }
    void SetVehicleOwnedByPlayer(int h, bool o) { vehicles[h].ownedByPlayer = o; owned[h] = o; }
    bool LightDamaged(int, int light) { damageReads++; return light >= 0 && light < 4 && damage[light]; }
    void SetLightDamaged(int, int light, bool d)
    {
        damageWrites++;
        if (light >= 0 && light < 4)
            damage[light] = d;
    }
    void AddLight(int type, const float pos[3], const float dir[3], float radius, float r, float g, float b, bool s)
    {
        lightCalls++;
        lightType = type;
        for (int i = 0; i < 3; i++)
            lightPos[i] = pos[i], lightDir[i] = dir[i];
        lightRadius = radius, lightR = r, lightG = g, lightB = b, lightShadows = s;
    }
    int WeatherOld() { return weatherOld; }
    int WeatherNew() { return weatherNew; }
    int WeatherForced() { return weatherForced; }
    void SetWeatherNew(int t) { weatherNew = t; }
    float Rain() { return rain; }
    void SetRain(float v) { rain = v; }
    float UnderWaterness() { return underwater; }
    int ClockHours() { return hours; }
    int ClockMinutes() { return minutes; }
    unsigned int FrameCounter() { return frame; }
    int Random100() { return random; }
    bool CutsceneRunning() { return cutscene; }
    bool OnMission() { return mission; }
    // v1.1.0 (56) P02
    bool wheelUp, wheelDown;
    float sensitivity;
    int justKey, justPad, justButton, aimPad, idleMs;
    int inputCalls, lastPad;
    bool MouseWheel(bool up) { inputCalls++; return up ? wheelUp : wheelDown; }
    float MouseSensitivity() { inputCalls++; return sensitivity; }
    bool KeyJustPressed(int vk) { inputCalls++; return vk == justKey; }
    bool ButtonJustPressed(int pad, int button)
    {
        inputCalls++;
        lastPad = pad;
        return pad == justPad && button == justButton;
    }
    bool AimPressed(int pad) { inputCalls++; lastPad = pad; return pad == aimPad; }
    int PadIdleMs(int pad) { inputCalls++; lastPad = pad; return idleMs + pad; }
    void LocalTime(int out[8])
    {
        for (int i = 0; i < 8; i++)
            out[i] = 2026 + i;  // distinct values: their order is what is checked
    }
};

const int kOwner = 1;
const void *Owner() { return &kOwner; }

Outcome Run(int id, FakeIo &io, FakeEngine &engine, Lists &lists, const void *owner, const char **why)
{
    Call call = {io, engine, lists, owner};
    return Dispatch(id, call, why);
}

// the facts of cleo_ext_table.inc: operand count and condition of each (id, extension)
struct Fact
{
    int operands;
    int condition;
};
std::map<std::pair<int, int>, Fact> Facts()
{
    std::map<std::pair<int, int>, Fact> out;
#define CLEO_EXT(e, n)
#define EXT_DEFAULT 0
#define CLEO_OP(id, ext, operands, args, labels, cond, name)                                                            \
    {                                                                                                                  \
        Fact f = {operands, cond};                                                                                     \
        out[std::make_pair(id, (int)ext)] = f;                                                                         \
    }
#include "cleo_ext_table.inc"
#undef CLEO_OP
#undef EXT_DEFAULT
#undef CLEO_EXT
    return out;
}

std::string ReadText(const std::string &path)
{
    std::string text;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return text;
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        text.append(buf, n);
    fclose(f);
    std::string out;
    for (size_t i = 0; i < text.size(); i++)
        if (text[i] != '\r')
            out += text[i];
    return out;
}

std::string RepoPath(const char *rel)
{
    std::string here = __FILE__;
    size_t slash = here.find_last_of("/\\");
    return (slash == std::string::npos ? std::string(".") : here.substr(0, slash)) + "/../../" + rel;
}

const char *StatusName(Status s)
{
    static const char *const k[] = {"NATIVE", "TRANSLATED", "EMULATED", "UNSUPPORTED", "AMBIGUOUS"};
    return k[s];
}

}  // namespace

int main()
{
    FakeEngine engine;
    Lists lists;
    const char *why = "";

    CASE("the registry: 433 rows, sorted, one per (ID, extension), named, handler exactly when implemented",
         "REG-128");
    {
        int n = 0;
        const Row *rows = Rows(&n);
        CHECK(n == 433);
        int plus = 0, newop = 0, ambiguous = 0;
        bool sorted = true, unique = true, handlers = true, named = true;
        std::set<int> ids;
        for (int i = 0; i < n; i++)
        {
            ids.insert(rows[i].id);
            if (rows[i].extension == EXT_CLEOPLUS)
                plus++;
            else if (rows[i].extension == EXT_NEWOPCODES)
                newop++;
            if (i && (rows[i].id < rows[i - 1].id ||
                      (rows[i].id == rows[i - 1].id && rows[i].extension == rows[i - 1].extension)))
                (rows[i].id < rows[i - 1].id ? sorted : unique) = false;
            bool implemented = rows[i].status == NATIVE || rows[i].status == TRANSLATED || rows[i].status == EMULATED;
            if (implemented != (rows[i].handler != NULL))
                handlers = false;
            if (!rows[i].name || !rows[i].name[0])
                named = false;
            if (rows[i].status == AMBIGUOUS)
                ambiguous++;
        }
        CHECK(sorted);
        CHECK(unique);
        CHECK(handlers);
        CHECK(named);
        CHECK(plus == 318 && newop == 115);
        CHECK(ids.size() == 397);
        CHECK(ambiguous == 58);  // 29 shared IDs, both rows
    }

    CASE("a shared ID: both rows agree (status, context, handler) or both are AMBIGUOUS; AMBIGUOUS only when shared",
         "REG-128");
    {
        int n = 0;
        const Row *rows = Rows(&n);
        int shared = 0;
        bool agree = true, onlyShared = true;
        for (int i = 0; i < n; i++)
        {
            int k = 0;
            const Row *same = Find(rows[i].id, &k);
            if (k == 2 && same == rows + i)
            {
                shared++;
                if (same[0].status != same[1].status || same[0].handler != same[1].handler ||
                    same[0].context != same[1].context)
                    agree = false;
            }
            if (k == 1 && rows[i].status == AMBIGUOUS)
                onlyShared = false;
        }
        CHECK(shared == 36);
        CHECK(agree);
        CHECK(onlyShared);
    }

    CASE("every implemented command reads and writes exactly its operand count; only conditions set the flag",
         "REG-129");
    {
        std::map<std::pair<int, int>, Fact> facts = Facts();
        int n = 0;
        const Row *rows = Rows(&n);
        int checked = 0;
        for (int i = 0; i < n; i++)
        {
            if (!rows[i].handler)
                continue;
            FakeIo io;
            // enough operands of every kind: the handler takes what it needs; the fake counts the rest as unread
            for (int k = 0; k < 20; k++)
                io.I(k == 0 ? 1 : 0);
            Call call = {io, engine, lists, Owner()};
            rows[i].handler(call);
            Fact fact = facts[std::make_pair(rows[i].id, rows[i].extension)];
            int used = io.reads + (int)io.outOrder.size();
            if (used != fact.operands || io.conditions != fact.condition)
                printf("  %04X %s: %d operands used (table %d), %d conditions (table %d)\n", rows[i].id,
                       rows[i].name, used, fact.operands, io.conditions, fact.condition);
            CHECK(used == fact.operands);
            CHECK(io.conditions == fact.condition);
            checked++;
        }
        CHECK(checked == 70);  // EOL 67 adds 0EFE (query virtual library, never load a DLL).
        lists.ReleaseOwner(NULL);
    }

    CASE("dispatch: an existing CLEO command is not ours, an unsupported one consumes nothing and says why",
         "REG-130");
    {
        FakeIo io;
        CHECK(Run(0x0A9D, io, engine, lists, NULL, &why) == kNotExtension);  // a mission pack's READ_FILE
        CHECK(Run(0x0A9D, io, engine, lists, Owner(), &why) == kNotExtension);
        CHECK(io.reads == 0 && io.outOrder.empty());
        CHECK(Run(0x0E03, io, engine, lists, Owner(), &why) == kUnsupported);  // PERLIN_NOISE
        CHECK_EQ(std::string(why), std::string("not_implemented"));
        CHECK(Run(0x0D2E, io, engine, lists, Owner(), &why) == kUnsupported);  // SET_SCRIPT_VAR / SET_THREAD_VAR
        CHECK_EQ(std::string(why), std::string("ambiguous_shared_id"));
        CHECK(Run(0x0EE2, io, engine, lists, Owner(), &why) == kUnsupported);  // READ_STRUCT_OFFSET_MULTI
        CHECK_EQ(std::string(why), std::string("pc_memory"));
        CHECK(io.reads == 0 && io.outOrder.empty() && io.conditions == 0);
        CHECK(Run(0x7FFF, io, engine, lists, Owner(), &why) == kNotExtension);
    }

    CASE("context: a list command from a game script (no CLEO thread) is refused before any operand; ANY runs",
         "REG-130");
    {
        FakeIo io;
        io.I(0);
        CHECK(Run(0x0E72, io, engine, lists, NULL, &why) == kUnsupported);
        CHECK_EQ(std::string(why), std::string("needs_cleo_thread"));
        CHECK(io.reads == 0 && io.outOrder.empty() && lists.Live() == 0);
        FakeIo w;
        CHECK(Run(0x0D59, w, engine, lists, NULL, &why) == kDone);  // GET_CURRENT_WEATHER, shared, from DYOM
        CHECK(w.outInts.size() == 1 && w.outInts[0] == 3);
    }

    CASE("0D52 DRAW_TEMPORARY_LIGHT: red, BLUE, GREEN operands reach AddLight as red, green, blue", "REG-131");
    {
        FakeIo io;
        io.I(0).F(10.0f).F(20.0f).F(30.0f).F(0.0f).F(0.0f).F(-1.0f).F(5.0f).I(51).I(102).I(204).I(1);
        CHECK(Run(0x0D52, io, engine, lists, NULL, &why) == kDone);
        CHECK(engine.lightCalls == 1 && engine.lightType == 0);
        CHECK(gtaind_test::Near(engine.lightR, 0.2, 1e-6));
        CHECK(gtaind_test::Near(engine.lightB, 0.4, 1e-6));  // the 10th operand
        CHECK(gtaind_test::Near(engine.lightG, 0.8, 1e-6));  // the 11th
        CHECK(engine.lightPos[2] == 30.0f && engine.lightDir[2] == -1.0f && engine.lightRadius == 5.0f);
        CHECK(engine.lightShadows);
        CHECK(io.overreads == 0);
        // clamped colour, the last light type, then refusals: an unknown type, NaN, no radius
        FakeIo c;
        c.I(5).F(0).F(0).F(0).F(0).F(0).F(0).F(1.0f).I(300).I(-5).I(255).I(0);
        Run(0x0D52, c, engine, lists, NULL, &why);
        CHECK(engine.lightCalls == 2 && engine.lightR == 1.0f && engine.lightB == 0.0f && !engine.lightShadows);
        float nan = 0.0f;
        nan = nan / nan;
        FakeIo bad[3];
        bad[0].I(6).F(0).F(0).F(0).F(0).F(0).F(0).F(1.0f).I(1).I(1).I(1).I(0);
        bad[1].I(0).F(nan).F(0).F(0).F(0).F(0).F(0).F(1.0f).I(1).I(1).I(1).I(0);
        bad[2].I(0).F(0).F(0).F(0).F(0).F(0).F(0).F(0.0f).I(1).I(1).I(1).I(0);
        for (int i = 0; i < 3; i++)
        {
            CHECK(Run(0x0D52, bad[i], engine, lists, NULL, &why) == kDone);
            CHECK(bad[i].reads == 12);  // every operand consumed even when nothing is drawn
        }
        CHECK(engine.lightCalls == 2);
    }

    CASE("0D5C/0D5D light damage: index 0..3 only, a vehicle without a damage manager is never touched", "REG-131");
    {
        for (int light = -1; light <= 4; light++)
        {
            FakeIo io;
            io.I(10).I(light);
            Run(0x0D5C, io, engine, lists, NULL, &why);
            CHECK(io.outInts.size() == 1 && io.outInts[0] == (light == 2 ? 1 : 0));
        }
        CHECK(engine.damageReads == 4);
        FakeIo bike;
        bike.I(11).I(0);
        Run(0x0D5C, bike, engine, lists, NULL, &why);
        FakeIo none;
        none.I(999).I(0);
        Run(0x0D5C, none, engine, lists, NULL, &why);
        CHECK(engine.damageReads == 4 && bike.outInts[0] == 0 && none.outInts[0] == 0);
        FakeIo set;
        set.I(10).I(3).I(1);
        Run(0x0D5D, set, engine, lists, NULL, &why);
        CHECK(engine.damage[3] && engine.damageWrites == 1);
        FakeIo setBad[3];
        setBad[0].I(10).I(4).I(1);
        setBad[1].I(11).I(0).I(1);
        setBad[2].I(999).I(0).I(1);
        for (int i = 0; i < 3; i++)
            Run(0x0D5D, setBad[i], engine, lists, NULL, &why);
        CHECK(engine.damageWrites == 1);
    }

    CASE("weather and time: getters read the engine, setters keep to the valid range", "REG-131");
    {
        engine = FakeEngine();  // the operand-count case above ran the setters
        FakeIo g[6];
        int ids[6] = {0x0D59, 0x0E04, 0x0EB0, 0x0E40, 0x0E41, 0x0E06};
        for (int i = 0; i < 6; i++)
            Run(ids[i], g[i], engine, lists, NULL, &why);
        CHECK(g[0].outInts[0] == 3 && g[1].outInts[0] == 8 && g[2].outInts[0] == -1);
        CHECK(g[3].outInts[0] == 13 && g[4].outInts[0] == 37 && g[5].outFloats[0] == 0.25f);
        int values[4] = {22, 23, -1, 0};
        int expect[4] = {22, 22, 22, 0};
        for (int i = 0; i < 4; i++)
        {
            FakeIo s;
            s.I(values[i]);
            Run(0x0E05, s, engine, lists, NULL, &why);
            CHECK(engine.weatherNew == expect[i]);
        }
        float rains[3] = {1.5f, -2.0f, 0.5f};
        float after[3] = {1.0f, 0.0f, 0.5f};
        for (int i = 0; i < 3; i++)
        {
            FakeIo s;
            s.F(rains[i]);
            Run(0x0E07, s, engine, lists, NULL, &why);
            CHECK(engine.rain == after[i]);
        }
        float nan = 0.0f;
        nan = nan / nan;
        FakeIo n;
        n.F(nan);
        Run(0x0E07, n, engine, lists, NULL, &why);
        CHECK(engine.rain == 0.5f);
        FakeIo t;
        Run(0x0D2D, t, engine, lists, NULL, &why);
        CHECK(t.outInts.size() == 8 && t.outInts[0] == 2026 && t.outInts[7] == 2033);
        FakeIo u;
        Run(0x0E6D, u, engine, lists, NULL, &why);
        CHECK(u.outFloats[0] == 0.5f);
    }

    CASE("conditions: FRAME_MOD, RANDOM_PERCENT, IS_ON_MISSION, IS_ON_SAMP, IS_ON_CUTSCENE", "REG-131");
    {
        int mods[4] = {5, 3, 0, -2};
        bool want[4] = {true, false, false, false};
        for (int i = 0; i < 4; i++)
        {
            FakeIo io;
            io.I(mods[i]);
            Run(0x0E45, io, engine, lists, NULL, &why);
            CHECK(io.conditions == 1 && io.condition == want[i]);
        }
        int percents[3] = {50, 49, 0};
        bool rnd[3] = {true, false, false};
        for (int i = 0; i < 3; i++)
        {
            FakeIo io;
            io.I(percents[i]);
            Run(0x0E4D, io, engine, lists, NULL, &why);
            CHECK(io.condition == rnd[i]);
        }
        FakeIo m, s, c;
        Run(0x0E1D, m, engine, lists, NULL, &why);
        Run(0x0E20, s, engine, lists, NULL, &why);
        Run(0x0E25, c, engine, lists, NULL, &why);
        CHECK(m.condition && !s.condition && !c.condition);
        CHECK(m.conditions == 1 && s.conditions == 1 && c.conditions == 1);
    }

    CASE("peds, vehicles, objects: live handles read the entity, anything else answers 0 / false", "REG-131");
    {
        FakeIo a, b, c, d, e, f, g;
        a.I(1);
        Run(0x0D39, a, engine, lists, NULL, &why);
        b.I(1);
        Run(0x0E5C, b, engine, lists, NULL, &why);
        c.I(2);
        Run(0x0E5C, c, engine, lists, NULL, &why);  // max health 0
        d.I(1);
        Run(0x0EA4, d, engine, lists, NULL, &why);
        e.I(-1);
        Run(0x0EA4, e, engine, lists, NULL, &why);
        f.I(1);
        Run(0x0ECB, f, engine, lists, NULL, &why);
        g.I(12345);
        Run(0x0ECB, g, engine, lists, NULL, &why);
        CHECK(a.outFloats[0] == 200.0f && b.outFloats[0] == 25.0f && c.outFloats[0] == 0.0f);
        CHECK(d.condition && !e.condition && f.outInts[0] == 4 && g.outInts[0] == 0);
        int ids[5] = {0x0EAB, 0x0EC8, 0x0E8B, 0x0E8C, 0x0EC9};
        int handles[5] = {1, 1, 1, 1, 10};
        int expect[5] = {7, 1234, 2, 17, 555};
        for (int i = 0; i < 5; i++)
        {
            FakeIo io, dead;
            io.I(handles[i]);
            dead.I(0);
            Run(ids[i], io, engine, lists, NULL, &why);
            Run(ids[i], dead, engine, lists, NULL, &why);
            CHECK(io.outInts[0] == expect[i] && dead.outInts[0] == 0);
        }
        FakeIo seed;
        seed.I(20);
        Run(0x0ECA, seed, engine, lists, NULL, &why);
        CHECK(seed.outInts[0] == 77);
        FakeIo pedals;
        pedals.I(10);
        Run(0x0EFD, pedals, engine, lists, NULL, &why);
        CHECK(pedals.outFloats.size() == 2 && pedals.outFloats[0] == 0.75f && pedals.outFloats[1] == 0.25f);
        FakeIo own, set, isOwn;
        own.I(10);
        Run(0x0EF5, own, engine, lists, NULL, &why);
        set.I(10).I(0);
        Run(0x0EF6, set, engine, lists, NULL, &why);
        isOwn.I(10);
        Run(0x0EF5, isOwn, engine, lists, NULL, &why);
        CHECK(own.condition && !isOwn.condition);
        FakeIo ghost;
        ghost.I(999).I(1);
        Run(0x0EF6, ghost, engine, lists, NULL, &why);
        CHECK(engine.owned.count(999) == 0);
    }

    CASE("LOCATE_*_DISTANCE_TO_*: 3D, the radius itself counts, a dead handle or a negative radius is false",
         "REG-131");
    {
        struct L
        {
            int id, a, b;
            float radius;
            bool want;
        } kCases[] = {
            {0x0EE4, 1, 2, 3.0f, true},     {0x0EE4, 1, 2, 2.99f, false}, {0x0EE4, 1, 99, 100.0f, false},
            {0x0EE5, 1, 10, 3.0f, true},    {0x0EE5, 1, 10, 2.9f, false}, {0x0EE6, 1, 20, 0.5f, true},
            {0x0EE7, 10, 20, 2.5f, true},   {0x0EE8, 10, 11, 99.3f, true}, {0x0EE8, 10, 11, 99.1f, false},
            {0x0EE9, 20, 20, 0.0f, true},   {0x0EE4, 1, 2, -1.0f, false},
        };
        for (size_t i = 0; i < sizeof(kCases) / sizeof(kCases[0]); i++)
        {
            FakeIo io;
            io.I(kCases[i].a).I(kCases[i].b).F(kCases[i].radius);
            Run(kCases[i].id, io, engine, lists, NULL, &why);
            if (io.condition != kCases[i].want)
                printf("  locate case %u\n", (unsigned)i);
            CHECK(io.conditions == 1 && io.condition == kCases[i].want && io.reads == 3);
        }
        FakeIo p, q, r, s;
        p.I(1).F(1.0f).F(2.0f).F(4.0f).F(1.0f);
        Run(0x0EEA, p, engine, lists, NULL, &why);
        q.I(10).F(1.0f).F(2.0f).F(4.0f).F(1.0f);
        Run(0x0EEB, q, engine, lists, NULL, &why);
        r.I(20).F(1.0f).F(2.0f).F(4.0f).F(0.49f);
        Run(0x0EEC, r, engine, lists, NULL, &why);
        s.I(55).F(1.0f).F(2.0f).F(4.0f).F(1000.0f);
        Run(0x0EEC, s, engine, lists, NULL, &why);
        CHECK(p.condition && !q.condition && !r.condition && !s.condition);
    }

    CASE("math and strings: LERP, CLAMP_FLOAT, CLAMP_INT, GET_STRING_LENGTH", "REG-131");
    {
        FakeIo a, b, c, d, e, f;
        a.F(10.0f).F(20.0f).F(0.25f);
        Run(0x0EF3, a, engine, lists, NULL, &why);
        b.F(5.0f).F(0.0f).F(1.0f);
        Run(0x0EF4, b, engine, lists, NULL, &why);
        c.F(-5.0f).F(0.0f).F(1.0f);
        Run(0x0EF4, c, engine, lists, NULL, &why);
        d.I(7).I(1).I(5);
        Run(0x0EF7, d, engine, lists, NULL, &why);
        e.S("ABC");
        Run(0x0D4C, e, engine, lists, NULL, &why);
        f.S("");
        Run(0x0D4C, f, engine, lists, NULL, &why);
        CHECK(a.outFloats[0] == 12.5f && b.outFloats[0] == 1.0f && c.outFloats[0] == 0.0f);
        CHECK(d.outInts[0] == 5 && e.outInts[0] == 3 && f.outInts[0] == 0);
    }

    CASE("lists: types 0..2, insert/replace/remove/reverse, stale handles dead, freed with their script, caps",
         "REG-130");
    {
        Lists l;
        FakeIo mk;
        mk.I(0);
        CHECK(Run(0x0E72, mk, engine, l, Owner(), &why) == kDone);
        int h = mk.outInts[0];
        CHECK(h > 0 && l.TypeOf(h) == Lists::INT);
        int adds[3] = {5, 6, 7};
        for (int i = 0; i < 3; i++)
        {
            FakeIo add;
            add.I(h).I(adds[i]);
            Run(0x0E74, add, engine, l, Owner(), &why);
        }
        FakeIo ins;
        ins.I(h).I(0).I(4);
        Run(0x0F08, ins, engine, l, Owner(), &why);  // 4 5 6 7
        FakeIo app;
        app.I(h).I(4).I(8);
        Run(0x0F08, app, engine, l, Owner(), &why);  // index == size appends: 4 5 6 7 8
        FakeIo past;
        past.I(h).I(9).I(99);
        Run(0x0F08, past, engine, l, Owner(), &why);
        FakeIo rep;
        rep.I(h).I(1).I(50);
        Run(0x0F06, rep, engine, l, Owner(), &why);  // 4 50 6 7 8
        FakeIo rem;
        rem.I(h).I(0);
        Run(0x0E76, rem, engine, l, Owner(), &why);  // 50 6 7 8
        FakeIo rev;
        rev.I(h);
        Run(0x0E7E, rev, engine, l, Owner(), &why);  // 8 7 6 50
        FakeIo size, v0, v3, vout;
        size.I(h);
        Run(0x0E77, size, engine, l, Owner(), &why);
        v0.I(h).I(0);
        Run(0x0E78, v0, engine, l, Owner(), &why);
        v3.I(h).I(3);
        Run(0x0E78, v3, engine, l, Owner(), &why);
        vout.I(h).I(4);
        Run(0x0E78, vout, engine, l, Owner(), &why);
        CHECK(size.outInts[0] == 4 && v0.outInts[0] == 8 && v3.outInts[0] == 50 && vout.outInts[0] == 0);

        FakeIo ms;
        ms.I(2);
        Run(0x0E72, ms, engine, l, Owner(), &why);
        int s = ms.outInts[0];
        FakeIo a1, a2, i0, r1, g0, g1, wrong;
        a1.I(s).S("HELLO");
        Run(0x0E7B, a1, engine, l, Owner(), &why);
        a2.I(s).S("WORLD");
        Run(0x0E7B, a2, engine, l, Owner(), &why);
        i0.I(s).I(0).S("FIRST");
        Run(0x0F09, i0, engine, l, Owner(), &why);
        r1.I(s).I(1).S("SECOND");
        Run(0x0F07, r1, engine, l, Owner(), &why);
        g0.I(s).I(0);
        Run(0x0E7A, g0, engine, l, Owner(), &why);
        g1.I(s).I(1);
        Run(0x0E7A, g1, engine, l, Owner(), &why);
        wrong.I(h).S("X");
        Run(0x0E7B, wrong, engine, l, Owner(), &why);  // a string into an int list: refused
        CHECK_EQ(g0.outStrings[0], std::string("FIRST"));
        CHECK_EQ(g1.outStrings[0], std::string("SECOND"));
        CHECK(l.Size(s) == 3 && l.Size(h) == 4);
        std::string longText(300, 'x');
        CHECK(l.AddString(s, longText.c_str()) && strlen(l.Text(s, 3)) == (size_t)kMaxListString - 1);

        FakeIo reset;
        reset.I(h);
        Run(0x0E79, reset, engine, l, Owner(), &why);
        CHECK(l.Size(h) == 0 && l.TypeOf(h) == Lists::INT);
        FakeIo del;
        del.I(h);
        Run(0x0E73, del, engine, l, Owner(), &why);
        CHECK(l.TypeOf(h) == -1);
        int again = l.Create(Owner(), Lists::FLOAT);
        CHECK(again != h && l.TypeOf(h) == -1);  // the old handle stays dead in a reused slot
        FakeIo badType;
        badType.I(3);
        Run(0x0E72, badType, engine, l, Owner(), &why);
        CHECK(badType.outInts[0] == 0);

        int other = 2;
        int theirs = l.Create(&other, Lists::INT);
        CHECK(l.ReleaseOwner(Owner()) == 2 && l.Live() == 1 && l.TypeOf(theirs) == Lists::INT);
        CHECK(l.ReleaseOwner(NULL) == 1 && l.Live() == 0);
        int made = 0;
        for (int i = 0; i < kMaxListsPerOwner + 5; i++)
            if (l.Create(Owner(), Lists::INT))
                made++;
        CHECK(made == kMaxListsPerOwner);
        l.ReleaseOwner(NULL);
        CHECK(l.Live() == 0 && l.Create(NULL, Lists::INT) == 0);
    }

    CASE("cleo.cpp keeps its own commands: no row of cleo_ext_status.def is a case of HandleOpcode", "REG-130");
    {
        const char *root = getenv("GTAIND_PLATFORM_SRC");
        std::string src = ReadText(std::string(root ? root : ".") + "/cleo.cpp");
        CHECK(!src.empty());
        size_t start = src.find("bool HandleOpcode(Context &ctx, CRunningScript *script, Int32 opcode)");
        size_t end = src.find("\n}\n", start);
        CHECK(start != std::string::npos && end != std::string::npos);
        std::string body = start != std::string::npos ? src.substr(start, end - start) : "";
        int n = 0, cases = 0;
        const Row *rows = Rows(&n);
        bool clash = false;
        for (size_t at = body.find("\n    case 0x"); at != std::string::npos; at = body.find("\n    case 0x", at + 1))
        {
            int id = (int)strtol(body.substr(at + 13, 4).c_str(), NULL, 16);
            cases++;
            for (int i = 0; i < n; i++)
                if (rows[i].id == id)
                    clash = true;
        }
        CHECK(cases > 100);
        CHECK(!clash);
    }

    CASE("v56 P02: the CLEO+ input commands answer the engine's state and check pad, button and key first", "REG-222");
    {
        FakeEngine e;
        {
            FakeIo up, down;
            e.wheelUp = true;
            CHECK(Run(0x0E10, up, e, lists, NULL, &why) == kDone && up.conditions == 1 && up.condition);
            CHECK(Run(0x0E11, down, e, lists, NULL, &why) == kDone && down.conditions == 1 && !down.condition);
            e.wheelUp = false, e.wheelDown = true;
            FakeIo up2, down2;
            CHECK(Run(0x0E10, up2, e, lists, NULL, &why) == kDone && !up2.condition);
            CHECK(Run(0x0E11, down2, e, lists, NULL, &why) == kDone && down2.condition);
            CHECK(up.reads == 0 && down.reads == 0);
        }
        {
            FakeIo io;
            CHECK(Run(0x0E23, io, e, lists, NULL, &why) == kDone);
            CHECK(io.outFloats.size() == 1 && io.outFloats[0] == 0.0025f && io.outOrder.size() == 1);
            CHECK(io.conditions == 0);
        }
        {
            FakeIo optional, installed;
            optional.S("CLEO+.cleo");
            installed.S("CLEO.asi");
            CHECK(Run(0x0EFE, optional, e, lists, NULL, &why) == kDone && !optional.condition);
            CHECK(optional.reads == 1 && optional.outInts.size() == 1 && optional.outInts[0] == 0);
            CHECK(Run(0x0EFE, installed, e, lists, NULL, &why) == kDone && installed.condition);
            CHECK(installed.outInts.size() == 1 && installed.outInts[0] != 0);
        }
        {
            e.justKey = 0x51;  // Q
            FakeIo q, w, zero, big, negative;
            q.I(0x51), w.I(0x57), zero.I(0), big.I(256), negative.I(-1);
            CHECK(Run(0x0E3D, q, e, lists, NULL, &why) == kDone && q.condition && q.reads == 1);
            CHECK(Run(0x0E3D, w, e, lists, NULL, &why) == kDone && !w.condition);
            int before = e.inputCalls;
            e.justKey = 0;
            CHECK(Run(0x0E3D, zero, e, lists, NULL, &why) == kDone && !zero.condition);
            e.justKey = 256;
            CHECK(Run(0x0E3D, big, e, lists, NULL, &why) == kDone && !big.condition);
            e.justKey = -1;
            CHECK(Run(0x0E3D, negative, e, lists, NULL, &why) == kDone && !negative.condition);
            CHECK(e.inputCalls == before);  // a key outside 1..255 is not asked
        }
        {
            e.justPad = 0, e.justButton = 16;  // Cross
            FakeIo cross, circle, stick, pad2, badPad, last, past;
            cross.I(0).I(16), circle.I(0).I(17), stick.I(0).I(3), pad2.I(1).I(16), badPad.I(2).I(16);
            last.I(0).I(19), past.I(0).I(20);
            CHECK(Run(0x0E3E, cross, e, lists, NULL, &why) == kDone && cross.condition && cross.reads == 2);
            CHECK(Run(0x0E3E, circle, e, lists, NULL, &why) == kDone && !circle.condition);
            CHECK(Run(0x0E3E, pad2, e, lists, NULL, &why) == kDone && !pad2.condition && e.lastPad == 1);
            e.justButton = 19;
            CHECK(Run(0x0E3E, last, e, lists, NULL, &why) == kDone && last.condition);
            int before = e.inputCalls;
            e.justButton = 3;
            CHECK(Run(0x0E3E, stick, e, lists, NULL, &why) == kDone && !stick.condition);  // a stick has no press
            e.justButton = 20;
            CHECK(Run(0x0E3E, past, e, lists, NULL, &why) == kDone && !past.condition);
            e.justPad = 2, e.justButton = 16;
            CHECK(Run(0x0E3E, badPad, e, lists, NULL, &why) == kDone && !badPad.condition);
            CHECK(e.inputCalls == before);
            e.justPad = 0, e.justButton = 4;
            FakeIo first, below;
            first.I(0).I(4), below.I(0).I(3);
            CHECK(Run(0x0E3E, first, e, lists, NULL, &why) == kDone && first.condition);
        }
        {
            e.aimPad = 1;
            FakeIo one, zero, bad, negative;
            one.I(1), zero.I(0), bad.I(2), negative.I(-1);
            CHECK(Run(0x0E67, one, e, lists, NULL, &why) == kDone && one.condition && one.reads == 1);
            CHECK(Run(0x0E67, zero, e, lists, NULL, &why) == kDone && !zero.condition);
            int before = e.inputCalls;
            e.aimPad = 2;
            CHECK(Run(0x0E67, bad, e, lists, NULL, &why) == kDone && !bad.condition);
            e.aimPad = -1;
            CHECK(Run(0x0E67, negative, e, lists, NULL, &why) == kDone && !negative.condition);
            CHECK(e.inputCalls == before);
        }
        {
            FakeIo zero, one, bad;
            zero.I(0), one.I(1), bad.I(5);
            CHECK(Run(0x0F13, zero, e, lists, NULL, &why) == kDone && zero.outInts.size() == 1 &&
                  zero.outInts[0] == 4321 && zero.conditions == 0);
            CHECK(Run(0x0F13, one, e, lists, NULL, &why) == kDone && one.outInts[0] == 4322);
            int before = e.inputCalls;
            CHECK(Run(0x0F13, bad, e, lists, NULL, &why) == kDone && bad.outInts.size() == 1 && bad.outInts[0] == 0);
            CHECK(e.inputCalls == before);
        }
        // still unsupported: the semantics are not verified (no sa.json description in this repository)
        const int kept[] = {0x0E68, 0x0E69, 0x0E8D, 0x0F14, 0x0F15};
        for (int i = 0; i < 5; i++)
        {
            FakeIo io;
            CHECK(Run(kept[i], io, e, lists, NULL, &why) == kUnsupported);
            CHECK_EQ(std::string(why), std::string("not_implemented"));
            CHECK(io.reads == 0 && io.outOrder.empty() && io.conditions == 0);
        }
    }

    CASE("the launcher asset and the document say what the .def says, row for row", "REG-128");
    {
        std::string reg = ReadText(RepoPath("port/android/app/src/main/assets/cleo_ext_registry.tsv"));
        std::string doc = ReadText(RepoPath("docs/CLEO_EXTENSIONS_COMPATIBILITY.md"));
        CHECK(!reg.empty() && !doc.empty());
        int n = 0;
        const Row *rows = Rows(&n);
        int inReg = 0, inDoc = 0;
        for (int i = 0; i < n; i++)
        {
            char line[160];
            snprintf(line, sizeof(line), "\n%04X\t%s\t%s\t%s\t", rows[i].id,
                     rows[i].extension == EXT_CLEOPLUS ? "CLEO+" : "NewOpcodes", StatusName(rows[i].status),
                     rows[i].context == ANY ? "ANY" : "NEEDS_THREAD");
            if (reg.find(line) != std::string::npos)
                inReg++;
            else
                printf("  not in the asset: %s", line + 1);
            snprintf(line, sizeof(line), "\n| %04X | %s | %s |", rows[i].id, rows[i].name,
                     rows[i].extension == EXT_CLEOPLUS ? "CLEO+" : "NewOpcodes");
            size_t at = doc.find(line);
            size_t eol = at == std::string::npos ? at : doc.find('\n', at + 1);
            if (at != std::string::npos &&
                doc.substr(at, eol - at).find(std::string(" | ") + StatusName(rows[i].status) + " | ") !=
                    std::string::npos)
                inDoc++;
        }
        CHECK(inReg == 433);
        CHECK(inDoc == 433);
        int builtin = 0;
        for (size_t at = reg.find("\tBUILTIN\t"); at != std::string::npos; at = reg.find("\tBUILTIN\t", at + 1))
            builtin++;
        CHECK(builtin > 100);
    }

    return gtaind_test::Finish("cleo_ext");
}
