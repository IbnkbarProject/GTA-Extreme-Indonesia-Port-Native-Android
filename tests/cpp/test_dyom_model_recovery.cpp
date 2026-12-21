// P01a: port/linux/platform/dyom_model_recovery.h (DYOM's actor models that can never load).
// A fake streaming world stands for the game; the opcode steps below do what dyom_recovery.cpp does around the helper.
// Real data, when this PC has it (read only, never copied): MPACK5/9 scr.scm's ACTLOAD loop and DYOM5.dat's actors.
#include "harness.h"
#include "dyom_model_recovery.h"

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

using namespace dyom_recovery;

namespace
{

const int kMale[4] = {7, 14, 15, -1};
const int kFemale[4] = {9, 10, 12, 13};

// One model in the fake world
struct Model
{
    bool known, ped, reserved, inImage, emptyFile;
    int civ;
    int loadTicks;  // ticks a read takes
    int failures;  // failed reads so far (2 = broken, as streaming.cpp)
    bool broken, requested, loaded, rw;
    int left;
    int missionRefs;  // MISSION_REQUIRED holders, as the resource manager would release them
    Model()
        : known(false), ped(false), reserved(false), inImage(false), emptyFile(false), civ(CIV_OTHER), loadTicks(1),
          failures(0), broken(false), requested(false), loaded(false), rw(false), left(0), missionRefs(0)
    {
    }
};

struct World : public Probe
{
    Model m[400];
    int requests[400];
    World()
    {
        memset(requests, 0, sizeof(requests));
        Ped(7, CIV_MALE);
        Ped(14, CIV_MALE);
        Ped(15, CIV_MALE);
        Ped(9, CIV_FEMALE);
        Ped(10, CIV_FEMALE);
        Ped(12, CIV_FEMALE);
        Ped(13, CIV_FEMALE);
        Ped(16, CIV_MALE);
        m[16].emptyFile = true;  // bmyap.dff
        Ped(176, CIV_MALE);
        m[176].emptyFile = true;  // bmybar.dff
        Ped(17, CIV_MALE);
        Ped(19, CIV_MALE);
        Ped(0, CIV_MALE);
        m[0].reserved = true;  // the player's
        Ped(290, CIV_MALE);
        m[290].reserved = true;  // a special character
        Ped(280, CIV_OTHER);
        m[280].reserved = true;  // a cop
        Ped(105, CIV_OTHER);  // a gang member
        m[105].emptyFile = true;
        m[400 - 1].known = false;
        m[300].known = true;  // a vehicle-ish model: not a ped
        m[300].inImage = true;
    }
    void Ped(int i, int civ)
    {
        m[i].known = m[i].ped = m[i].inImage = true;
        m[i].civ = civ;
    }
    Facts Get(int i) const
    {
        Facts f;
        if (i < 0 || i >= 400 || !m[i].known)
            return f;
        f.known = true;
        f.ped = m[i].ped;
        f.civ = m[i].civ;
        f.reserved = m[i].reserved;
        f.inImage = m[i].inImage;
        f.broken = m[i].broken;
        f.loaded = m[i].loaded;
        f.rwObject = m[i].rw;
        f.failures = m[i].broken ? 0 : m[i].failures;
        return f;
    }
    void Request(int i)
    {
        if (i < 0 || i >= 400 || m[i].broken || m[i].loaded || m[i].requested)
            return;  // RequestModel returns at once for a broken model (streaming.cpp:1453)
        ++requests[i];
        m[i].requested = true;
        m[i].left = m[i].loadTicks;
    }
    // one streaming update (LOAD_ALL_MODELS_NOW or a frame)
    void Tick()
    {
        for (int i = 0; i < 400; ++i)
        {
            Model &x = m[i];
            if (!x.requested || --x.left > 0)
                continue;
            x.requested = false;
            if (x.emptyFile)
            {
                if (++x.failures >= 2)
                    x.broken = true;
                else
                    Request(i);  // ConvertBufferToObject asks again
                continue;
            }
            x.loaded = x.rw = true;
        }
    }
    void Evict(int i) { m[i].loaded = m[i].rw = false; }
};

// The opcodes as dyom_recovery.cpp runs them
struct Game
{
    World w;
    Recovery rec;
    bool dyom;
    std::vector<int> peds;
    Game() : rec(kMale, kFemale), dyom(true) {}

    void Request(size_t s, int model)
    {
        Route r = rec.Ask(model, dyom, w, true);
        if (dyom)
            rec.Claim(s, model, r.model);
        w.Request(r.model);
        ++w.m[r.model].missionRefs;
    }
    bool Has(size_t s, int model, unsigned ms = 0)
    {
        Route r = rec.Ask(model, dyom, w, false);
        if (r.request)
        {
            w.Request(r.model);
            ++w.m[r.model].missionRefs;
            rec.Claim(s, model, r.model);
        }
        bool loaded = r.model != model ? LoadedForScript(w.Get(r.model)) : w.m[model].loaded;
        if (dyom)
            rec.NoteWait(model, r.model, loaded, ms);
        return loaded;
    }
    void Mark(size_t s, int model)
    {
        int eff = model;
        Release rel = dyom ? rec.Unclaim(s, model, &eff) : REL_UNTRACKED;
        if (rel == REL_KEEP)
            return;
        if (rel == REL_UNTRACKED)
        {
            if (!rec.Mapped(model) || !dyom)
            {
                if (w.m[model].missionRefs > 0)
                    --w.m[model].missionRefs;
                return;
            }
            eff = rec.Effective(model, true);
            return;  // another thread's request: the game's manager finds no entry of this script (vanilla's FALSE)
        }
        if (w.m[eff].missionRefs > 0)
            --w.m[eff].missionRefs;
    }
    // -1 as the guard stores it
    int CreateChar(int model)
    {
        int eff = rec.Effective(model, dyom);
        if (eff < 0 || eff >= 400 || !w.m[eff].ped || !w.m[eff].loaded || !w.m[eff].rw)
            return -1;
        peds.push_back(eff);
        return (int)peds.size() - 1;
    }
    // DYOM's ACTLOAD: REQUEST, then LOAD_ALL + WAIT + HAS until loaded; true when it got out within `limit` rounds
    bool ActLoad(size_t s, int model, int limit, int *rounds = 0)
    {
        Request(s, model);
        for (int i = 0; i < limit; ++i)
        {
            w.Tick();
            if (Has(s, model, (unsigned)i * 16u))
            {
                if (rounds)
                    *rounds = i + 1;
                return true;
            }
        }
        return false;
    }
};

const size_t kActLoad = 0x1000, kCreator = 0x2000, kOther = 0x3000;

bool ReadFile(const char *path, std::vector<unsigned char> &out)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    unsigned char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        out.insert(out.end(), buf, buf + n);
    fclose(f);
    return true;
}

const char *kUser = "C:/Users/Administrator/Documents/GTA San Andreas User Files/";

}  // namespace

int main()
{
    CASE("model 16 empty: replaced by male01 and the ACTLOAD loop ends", "REG-095");
    {
        Game g;
        int rounds = 0;
        CHECK(g.ActLoad(kActLoad, 16, 50, &rounds));
        CHECK(rounds < 10);
        CHECK_EQ(g.rec.Effective(16, true), 7);
        CHECK(g.w.m[16].broken);
        CHECK_EQ(g.CreateChar(16), 0);
        CHECK_EQ(g.peds[0], 7);
    }
    CASE("without recovery (v54) the same loop never ends", "REG-095");
    {
        Game g;
        g.dyom = false;
        CHECK(!g.ActLoad(kActLoad, 16, 500));
        CHECK_EQ(g.CreateChar(16), -1);
    }
    CASE("a valid replacement BMYAP (ModLoader) is used as it is", "REG-095");
    {
        Game g;
        g.w.m[16].emptyFile = false;
        CHECK(g.ActLoad(kActLoad, 16, 50));
        CHECK_EQ(g.rec.Effective(16, true), 16);
        CHECK_EQ(g.rec.Mappings(), 0);
        CHECK_EQ(g.w.requests[7], 0);
    }
    CASE("GTA SA clean (bmyap valid): nothing replaced", "REG-095");
    {
        Game g;
        g.w.m[16].emptyFile = false;
        g.w.m[16].loadTicks = 3;
        CHECK(g.ActLoad(kActLoad, 16, 50));
        CHECK_EQ(g.rec.Mappings(), 0);
    }
    CASE("another broken model (176 bmybar) is replaced too", "REG-095");
    {
        Game g;
        CHECK(g.ActLoad(kActLoad, 176, 50));
        CHECK_EQ(g.rec.Effective(176, true), 7);
    }
    CASE("a normal model is never replaced", "REG-095");
    {
        Game g;
        CHECK(g.ActLoad(kActLoad, 17, 50));
        CHECK_EQ(g.rec.Mappings(), 0);
        CHECK_EQ(g.rec.Effective(17, true), 17);
    }
    CASE("a transient failure that then loads is not replaced", "REG-095");
    {
        Game g;
        Facts f;
        g.w.m[19].failures = 1;
        CHECK_EQ(Classify(g.w.Get(19)), ST_TRANSIENT_FAILED);
        CHECK(g.ActLoad(kActLoad, 19, 50));
        CHECK_EQ(g.rec.Mappings(), 0);
    }
    CASE("a slow model (long read) keeps the script waiting, no replacement", "REG-095,REG-096");
    {
        Game g;
        g.w.m[19].loadTicks = 40;
        g.Request(kActLoad, 19);
        for (int i = 0; i < 30; ++i)
        {
            g.w.Tick();
            CHECK(!g.Has(kActLoad, 19));
        }
        CHECK_EQ(g.rec.Mappings(), 0);
        for (int i = 0; i < 20; ++i)
            g.w.Tick();
        CHECK(g.Has(kActLoad, 19));
    }
    CASE("a model waiting for its TXD is DEPENDENCY_WAIT, never replaced", "REG-095");
    {
        Facts f;
        f.known = f.ped = f.inImage = true;
        f.civ = CIV_MALE;
        f.dependencyWait = true;
        CHECK_EQ(Classify(f), ST_DEPENDENCY_WAIT);
        Game g;
        g.w.m[19].requested = true;  // in flight
        g.w.m[19].left = 100;
        CHECK(!g.Has(kActLoad, 19));
        CHECK_EQ(g.rec.Mappings(), 0);
    }
    CASE("broken before the request: the request itself asks for the replacement", "REG-095");
    {
        Game g;
        g.w.m[16].broken = true;
        g.Request(kActLoad, 16);
        CHECK_EQ(g.w.requests[7], 1);
        CHECK_EQ(g.w.requests[16], 0);
        g.w.Tick();
        CHECK(g.Has(kActLoad, 16));
    }
    CASE("broken after the request: the load test asks for the replacement once", "REG-095");
    {
        Game g;
        g.Request(kActLoad, 16);
        g.w.Tick();
        g.w.Tick();
        CHECK(g.w.m[16].broken);
        CHECK(!g.Has(kActLoad, 16));  // asks for 7 now: not in memory yet
        CHECK_EQ(g.w.requests[7], 1);
        CHECK(!g.Has(kActLoad, 16));
        CHECK_EQ(g.w.requests[7], 1);
        g.w.Tick();
        CHECK(g.Has(kActLoad, 16));
    }
    CASE("replacement not loaded yet: FALSE, never a false TRUE", "REG-096");
    {
        Game g;
        g.w.m[7].loadTicks = 5;
        g.w.m[16].broken = true;
        g.Request(kActLoad, 16);
        for (int i = 0; i < 4; ++i)
        {
            CHECK(!g.Has(kActLoad, 16));
            g.w.Tick();
        }
        CHECK(!g.Has(kActLoad, 16));  // 4 of its 5 ticks
        g.w.Tick();
        CHECK(g.Has(kActLoad, 16));
    }
    CASE("replacement broken too: the next one (bmori 14)", "REG-095");
    {
        Game g;
        g.w.m[7].emptyFile = true;
        CHECK(g.ActLoad(kActLoad, 16, 50));
        CHECK_EQ(g.rec.Effective(16, true), 14);
        CHECK(g.w.m[7].broken);
    }
    CASE("every replacement broken: RECOVERY_FAILED, FALSE, bounded requests", "REG-100");
    {
        Game g;
        g.w.m[7].emptyFile = g.w.m[14].emptyFile = g.w.m[15].emptyFile = true;
        CHECK(!g.ActLoad(kActLoad, 16, 200));
        CHECK(g.rec.Failed(16));
        CHECK(g.w.requests[7] <= 2 && g.w.requests[14] <= 2 && g.w.requests[15] <= 2);
        CHECK_EQ(g.CreateChar(16), -1);
        CHECK_EQ(g.rec.Effective(16, true), 16);
    }
    CASE("recovery_failed is reported once", "REG-100");
    {
        Game g;
        g.w.m[7].broken = g.w.m[14].broken = g.w.m[15].broken = true;
        g.w.m[16].broken = true;
        Route a = g.rec.Ask(16, true, g.w, true);
        Route b = g.rec.Ask(16, true, g.w, false);
        CHECK((a.events & EV_FAILED) != 0);
        CHECK_EQ(b.events & EV_FAILED, 0);
        CHECK((a.events & EV_TERMINAL) != 0);
    }
    CASE("two actors with model 16 share one replacement", "REG-095,REG-098");
    {
        Game g;
        CHECK(g.ActLoad(kActLoad, 16, 50));
        CHECK_EQ(g.CreateChar(16), 0);
        CHECK(g.ActLoad(kActLoad, 16, 50));
        CHECK_EQ(g.CreateChar(16), 1);
        CHECK_EQ(g.rec.Mappings(), 1);
        CHECK_EQ(g.w.requests[7], 1);
    }
    CASE("an actor of 7 and a replaced 16 in one script: releasing 16 keeps 7", "REG-098");
    {
        Game g;
        g.Request(kActLoad, 7);
        g.w.Tick();
        CHECK(g.ActLoad(kActLoad, 16, 50));
        int refs = g.w.m[7].missionRefs;
        g.Mark(kActLoad, 16);
        CHECK_EQ(g.w.m[7].missionRefs, refs);  // KEEP: the script still asked for 7 itself
        g.Mark(kActLoad, 7);
        CHECK_EQ(g.w.m[7].missionRefs, refs - 1);
        CHECK_EQ(g.rec.Claims(), 0);
    }
    CASE("request in ACTLOAD, creation and release in the actor thread", "REG-098");
    {
        Game g;
        CHECK(g.ActLoad(kActLoad, 16, 50));
        CHECK_EQ(g.CreateChar(16), 0);  // another thread: the map is the game's
        int refs = g.w.m[7].missionRefs;
        g.Mark(kCreator, 16);  // untracked: as vanilla, another script's entry stays
        CHECK_EQ(g.w.m[7].missionRefs, refs);
        CHECK_EQ(g.rec.Claims(), 1);
        g.Mark(kActLoad, 16);
        CHECK_EQ(g.rec.Claims(), 0);
    }
    CASE("a release by the requesting script drops the replacement once (no double release)", "REG-098");
    {
        Game g;
        CHECK(g.ActLoad(kActLoad, 16, 50));
        int refs = g.w.m[7].missionRefs;
        g.Mark(kActLoad, 16);
        g.Mark(kActLoad, 16);
        CHECK_EQ(g.w.m[7].missionRefs, refs - 1);
    }
    CASE("New Game / Load / restart: Reset drops the map and the claims", "REG-099");
    {
        Game g;
        CHECK(g.ActLoad(kActLoad, 16, 50));
        g.rec.Reset();
        CHECK_EQ(g.rec.Mappings(), 0);
        CHECK_EQ(g.rec.Claims(), 0);
        CHECK_EQ(g.rec.Effective(16, true), 16);
        CHECK(g.ActLoad(kActLoad, 16, 50));  // still broken in this game: replaced again
        CHECK_EQ(g.rec.Effective(16, true), 7);
    }
    CASE("mission abort and cleanup then a second run", "REG-099");
    {
        Game g;
        for (int run = 0; run < 3; ++run)
        {
            CHECK(g.ActLoad(kActLoad, 16, 50));
            CHECK(g.CreateChar(16) >= 0);
            g.Mark(kActLoad, 16);
            g.rec.Reset();
        }
        CHECK_EQ(g.w.requests[7], 1);
    }
    CASE("installation A (broken) -> B (clean) -> A: nothing carries over", "REG-099");
    {
        Game a;
        CHECK(a.ActLoad(kActLoad, 16, 50));
        Game b;  // a new game process: a new table
        b.w.m[16].emptyFile = false;
        CHECK(b.ActLoad(kActLoad, 16, 50));
        CHECK_EQ(b.rec.Mappings(), 0);
        Game a2;
        CHECK(a2.ActLoad(kActLoad, 16, 50));
        CHECK_EQ(a2.rec.Effective(16, true), 7);
    }
    CASE("profile switch with a valid bmyap: the slot is clean again", "REG-099");
    {
        Game g;
        g.w.m[16].emptyFile = false;
        g.w.m[16].broken = false;
        g.w.m[16].failures = 0;
        CHECK(g.ActLoad(kActLoad, 16, 50));
        CHECK_EQ(g.rec.Mappings(), 0);
    }
    CASE("pause / resume: the wait clock is game time", "REG-100");
    {
        Game g;
        g.w.m[7].loadTicks = 1000;
        g.w.m[16].broken = true;
        g.Request(kActLoad, 16);
        g.Has(kActLoad, 16, 1000);
        g.Has(kActLoad, 16, 1000);  // paused: the game clock does not move
        int o = -1, e = -1;
        unsigned ms = 99;
        CHECK(g.rec.Waiting(&o, &e, &ms));
        CHECK_EQ(o, 16);
        CHECK_EQ(e, 7);
        CHECK_EQ(ms, 0u);
        g.Has(kActLoad, 16, 1500);
        CHECK(g.rec.Waiting(&o, &e, &ms));
        CHECK_EQ(ms, 500u);
    }
    CASE("eviction of the replacement then a reload", "REG-095,REG-096");
    {
        Game g;
        CHECK(g.ActLoad(kActLoad, 16, 50));
        g.w.Evict(7);
        CHECK(!g.Has(kActLoad, 16));
        g.Request(kActLoad, 16);
        g.w.Tick();
        CHECK(g.Has(kActLoad, 16));
    }
    CASE("invalid and negative models: no mapping, no crash", "REG-095");
    {
        Game g;
        CHECK_EQ(g.rec.Ask(-5, true, g.w, true).model, -5);
        CHECK_EQ(g.rec.Ask(399, true, g.w, true).model, 399);
        CHECK_EQ(g.rec.Ask(300, true, g.w, true).model, 300);
        CHECK_EQ(g.rec.Mappings(), 0);
        CHECK_EQ(Classify(g.w.Get(-1)), ST_INVALID);
    }
    CASE("the map is bounded (16) and overflows only count", "REG-095");
    {
        Game g;
        for (int i = 20; i < 40; ++i)
        {
            g.w.Ped(i, CIV_MALE);
            g.w.m[i].broken = true;
            g.rec.Ask(i, true, g.w, true);
        }
        CHECK_EQ(g.rec.Mappings(), (int)Recovery::kMaxMappings);
        CHECK_EQ(g.rec.Overflows(), 4);
    }
    CASE("SMOKE (special 290) and the player's model are never replaced", "REG-095");
    {
        Game g;
        g.w.m[290].broken = true;
        g.w.m[0].broken = true;
        CHECK_EQ(g.rec.Ask(290, true, g.w, true).model, 290);
        CHECK_EQ(g.rec.Ask(0, true, g.w, true).model, 0);
        CHECK_EQ(g.rec.Mappings(), 0);
    }
    CASE("a cop or a gang model is not replaced; a vehicle/object is not a ped", "REG-095");
    {
        Game g;
        g.w.m[280].broken = true;
        CHECK_EQ(g.rec.Ask(280, true, g.w, true).model, 280);
        CHECK(!g.ActLoad(kActLoad, 105, 20));
        CHECK_EQ(g.rec.Mappings(), 0);
    }
    CASE("story scripts and CLEO (not DYOM's context): never replaced", "REG-095");
    {
        Game g;
        g.dyom = false;
        g.w.m[16].broken = true;
        CHECK_EQ(g.rec.Ask(16, false, g.w, true).model, 16);
        CHECK_EQ(g.rec.Effective(16, false), 16);
        g.dyom = true;
        CHECK(g.ActLoad(kActLoad, 16, 50));
        CHECK_EQ(g.rec.Effective(16, false), 16);  // the map exists, a CLEO script still gets its own model
    }
    CASE("female originals get a female replacement", "REG-095");
    {
        Game g;
        g.w.Ped(41, CIV_FEMALE);
        g.w.m[41].emptyFile = true;
        CHECK(g.ActLoad(kActLoad, 41, 50));
        CHECK_EQ(g.rec.Effective(41, true), 9);
    }
    CASE("a replacement a mod made reserved or of another kind is skipped", "REG-095");
    {
        Game g;
        g.w.m[7].civ = CIV_FEMALE;
        CHECK(g.ActLoad(kActLoad, 16, 50));
        CHECK_EQ(g.rec.Effective(16, true), 14);
    }
    CASE("a replacement without its clump is not loaded for the script", "REG-096");
    {
        Facts f;
        f.known = f.ped = f.loaded = true;
        CHECK(!LoadedForScript(f));
        f.rwObject = true;
        CHECK(LoadedForScript(f));
        f.ped = false;
        CHECK(!LoadedForScript(f));
    }
    CASE("telemetry: each transition once", "REG-100");
    {
        Game g;
        g.w.m[16].broken = true;
        Route r1 = g.rec.Ask(16, true, g.w, true);
        CHECK_EQ(r1.events, EV_TERMINAL | EV_REQUESTED);
        Route r2 = g.rec.Ask(16, true, g.w, true);
        CHECK_EQ(r2.events, 0);
        CHECK_EQ(g.rec.NoteLoaded(16), (int)EV_LOADED);
        CHECK_EQ(g.rec.NoteLoaded(16), 0);
        CHECK_EQ(g.rec.NoteCreated(16), (int)EV_CREATED);
        CHECK_EQ(g.rec.NoteCreated(16), 0);
        CHECK_EQ(g.rec.NoteCreated(17), 0);
        CHECK(strcmp(StateName(ST_TERMINAL_BROKEN), "terminal_broken") == 0);
    }
    CASE("v54 streaming: 2 failed reads make broken, never more requests", "REG-039,REG-095");
    {
        Game g;
        g.dyom = false;
        g.ActLoad(kActLoad, 16, 100);
        CHECK(g.w.m[16].broken);
        CHECK_EQ(g.w.requests[16], 2);
    }
    CASE("no endless retries, no false loaded, no leak across many rounds", "REG-095,REG-096,REG-098");
    {
        Game g;
        for (int i = 0; i < 40; ++i)
        {
            size_t s = kOther + (size_t)(i % 3);
            CHECK(g.ActLoad(s, 16, 50));
            g.Mark(s, 16);
        }
        CHECK_EQ(g.w.requests[7], 1);
        CHECK_EQ(g.rec.Claims(), 0);
        CHECK_EQ(g.rec.Mappings(), 1);
    }

    // real data (read only)
    {
        static const struct
        {
            const char *pack;
            unsigned long at;
            unsigned long loop;
        } kLoops[] = {{"MPACK/MPACK5/scr.scm", 0x13D94, 0x13D9B}, {"MPACK/MPACK9/scr.scm", 0x13FD3, 0x13FDA}};
        for (int k = 0; k < 2; ++k)
        {
            std::vector<unsigned char> d;
            std::string path = std::string(kUser) + kLoops[k].pack;
            if (!ReadFile(path.c_str(), d))
            {
                printf("SKIP %s: not on this PC\n", kLoops[k].pack);
                continue;
            }
            CASE("DYOM scr.scm ACTLOAD loop bytes (REQUEST/LOAD_ALL/WAIT/HAS/GOTO_IF_FALSE)", "REG-101");
            {
                const unsigned char want[] = {0x47, 0x02, 0x02, 0xE8, 0x9A, 0x8B, 0x03, 0x01, 0x00, 0x04, 0x00,
                                              0x48, 0x02, 0x02, 0xE8, 0x9A, 0x4D, 0x00, 0x01};
                unsigned long at = kLoops[k].at;
                CHECK(d.size() > at + sizeof(want) + 4);
                CHECK(memcmp(&d[at], want, sizeof(want)) == 0);
                unsigned long target = d[at + 19] | (d[at + 20] << 8) | ((unsigned long)d[at + 21] << 16) |
                                       ((unsigned long)d[at + 22] << 24);
                CHECK_EQ(target, kLoops[k].loop);
                // the loop as bytes: model global 0x9AE8 = 16, run it with and without recovery
                Game with, without;
                without.dyom = false;
                CHECK(with.ActLoad(kActLoad, 16, 100));
                CHECK(!without.ActLoad(kActLoad, 16, 1000));
            }
        }
        std::vector<unsigned char> dat;
        std::string dyom5 = std::string(kUser) + "DYOM5.dat";
        if (!ReadFile(dyom5.c_str(), dat))
            printf("SKIP DYOM5.dat: not on this PC\n");
        else
        {
            CASE("DYOM5.dat: actors #2 and #12 are model 16, replaced and created", "REG-101");
            {
                CHECK_EQ(dat.size(), (size_t)29872);
                size_t base = dat.size() - 0x5398;
                int models[15];
                for (int i = 0; i < 15; ++i)
                    models[i] = dat[base + 4 * i] | (dat[base + 4 * i + 1] << 8);
                CHECK_EQ(models[1], 16);
                CHECK_EQ(models[11], 16);
                Game g;
                int made = 0;
                for (int i = 0; i < 15; ++i)
                {
                    g.w.Ped(models[i], CIV_MALE);
                    if (models[i] == 16)
                        g.w.m[16].emptyFile = true;
                    if (g.ActLoad(kActLoad, models[i], 50) && g.CreateChar(models[i]) >= 0)
                        ++made;
                    g.Mark(kActLoad, models[i]);
                }
                CHECK_EQ(made, 15);
            }
        }
    }
    CASE("DYOM7 (old, synthetic): actors #7 and #24 are 16; the new DYOM7 has none", "REG-101");
    {
        // the old file's layout: the actor models at size - 0x5398 (29534 - 0x5398 = 0x1FC6)
        std::vector<unsigned char> old7(29534, 0);
        size_t base = old7.size() - 0x5398;
        CHECK_EQ(base, (size_t)0x1FC6);
        old7[base + 4 * 6] = 16;
        old7[base + 4 * 23] = 16;
        Game g;
        int created = 0;
        for (int i = 0; i < 32; ++i)
        {
            int model = old7[base + 4 * i] ? old7[base + 4 * i] : 17;
            if (g.ActLoad(kActLoad, model, 50) && g.CreateChar(model) >= 0)
                ++created;
        }
        CHECK_EQ(created, 32);
        Game clean;  // a mission without 16: no map at all
        for (int i = 0; i < 32; ++i)
            clean.ActLoad(kActLoad, 17, 50);
        CHECK_EQ(clean.rec.Mappings(), 0);
    }
    return gtaind_test::Finish("dyom_model_recovery");
}
