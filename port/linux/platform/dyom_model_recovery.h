// v1.1.0 (55) P01a: a DYOM actor whose ped model can never load gets a working civilian of the same kind in its place
// (C++98, no game headers: the decisions only; script3.cpp / script.cpp / script13.cpp ask them and do the work).
//
// What it fixes (port_23021RAA2Y_v54.log, port (12).log): GTA IND v7.1's gta3.img has bmyap.dff (16) and bmybar.dff
// (176) as empty clump stubs, so v54's streaming marks the model broken (streaming.cpp, PortStreamingModelBroken) and
// never loads it. DYOM's scr.scm (MPACK5 0x13D94, MPACK9 0x13FD3) loads an actor's model in its ACTLOAD thread with
//     REQUEST_MODEL $9AE8 / LOAD_ALL_MODELS_NOW / WAIT 0 / HAS_MODEL_LOADED $9AE8 / GOTO_IF_FALSE back to the WAIT
// and copies $9AE8 to $9AEC once it is loaded; the thread that places the actor waits for $9AEC and then does
// CREATE_CHAR 4 $9AEC (MPACK5 0x2267E, 0x2288A, 0x22D8C, 0x3188B, 0x3326D) or SET_PLAYER_MODEL $PLAYER $9AEC (0x1BCFF ...)
// and later MARK_MODEL_AS_NO_LONGER_NEEDED $9AEC. A DYOM mission with a BMYAP actor (DYOM5.dat's #2 and #12) so waits
// for ever behind its fade: the black screen.
//
// The rules:
//  - a model is replaced only when streaming has given it up (TERMINAL_BROKEN): never because it is slow, waits for its
//    TXD, is being read, or failed once;
//  - only in DYOM's context (a mission-pack game, the pack's own scr.scm thread, not a CLEO script: the convention of
//    cleo.cpp's 0AB0) and only a generic civilian ped (CIVMALE / CIVFEMALE, not the player's, a cutscene's, a special
//    character's or an emergency service's model);
//  - the replacement is the first of a short fixed list of the same kind that the game has, in its image, not broken
//    and itself not reserved (checked through Probe, not assumed); a replacement that breaks too gives way to the next;
//    none left is RECOVERY_FAILED: HAS_MODEL_LOADED stays FALSE (never a false TRUE), the thread keeps waiting the way
//    the script wrote it, and the player gets one message;
//  - the map original -> replacement is the game's (every script thread sees it: the request and the actor's creation
//    are in different threads); a script's claims on a replacement are counted, so a release by one original never
//    drops a model the same script still holds through another (or asked for itself);
//  - Reset() at every script start (New Game, Load, a mission pack's start): nothing carries over. The table of broken
//    models is the streaming's and the process's: the game's process ends with each game (GameActivity.onDestroy), so a
//    launch with another installation or profile starts with none.
#pragma once

#include <stddef.h>

namespace dyom_recovery
{

enum State
{
    ST_LOADED,  // in memory with its clump
    ST_PENDING,  // requested or not yet, nothing failed
    ST_DEPENDENCY_WAIT,  // waits for its TXD / IFP
    ST_TRANSIENT_FAILED,  // a load failed, streaming will try again
    ST_TERMINAL_BROKEN,  // streaming gave it up (PortStreamingModelBroken)
    ST_INVALID  // no such model, or not a ped
};

enum Civ
{
    CIV_OTHER = 0,
    CIV_MALE = 1,
    CIV_FEMALE = 2
};

// What the game knows about one model now (filled by the game's Probe)
struct Facts
{
    bool known;  // in range, with a model info
    bool ped;  // MI_TYPE_PED
    int civ;  // Civ of its default ped type
    bool reserved;  // the player's, a cutscene's, a special character's (290-299) or an emergency service's model
    bool inImage;  // an image has its file
    bool broken;  // PortStreamingModelBroken
    bool loaded;  // CStreaming::HasModelLoaded
    bool rwObject;  // its model info has the clump
    bool dependencyWait;  // waits for its TXD / IFP
    int failures;  // failed loads streaming still forgives

    Facts()
        : known(false), ped(false), civ(CIV_OTHER), reserved(false), inImage(false), broken(false), loaded(false),
          rwObject(false), dependencyWait(false), failures(0)
    {
    }
};

class Probe
{
public:
    virtual ~Probe() {}
    virtual Facts Get(int model) const = 0;
};

inline State Classify(const Facts &f)
{
    if (!f.known || !f.ped)
        return ST_INVALID;
    if (f.broken)
        return ST_TERMINAL_BROKEN;
    if (f.loaded && f.rwObject)
        return ST_LOADED;
    if (f.dependencyWait)
        return ST_DEPENDENCY_WAIT;
    if (f.failures > 0)
        return ST_TRANSIENT_FAILED;
    return ST_PENDING;
}

// HAS_MODEL_LOADED's answer for a replaced model: its replacement is in memory with its clump (never TRUE otherwise)
inline bool LoadedForScript(const Facts &replacement)
{
    return replacement.known && replacement.ped && replacement.loaded && replacement.rwObject;
}

inline const char *StateName(State s)
{
    switch (s)
    {
    case ST_LOADED: return "loaded";
    case ST_PENDING: return "pending";
    case ST_DEPENDENCY_WAIT: return "dependency_wait";
    case ST_TRANSIENT_FAILED: return "transient_failed";
    case ST_TERMINAL_BROKEN: return "terminal_broken";
    default: return "invalid";
    }
}

// What a telemetry line says; each is logged once for its model (Mapping::logged)
enum Event
{
    EV_NONE = 0,
    EV_TERMINAL = 1,  // "original=16 state=terminal_broken"
    EV_REQUESTED = 2,  // "original=16 fallback=7 state=requested"
    EV_LOADED = 4,  // "original=16 effective=7 state=loaded"
    EV_CREATED = 8,  // "original=16 effective=7 state=created"
    EV_FAILED = 16  // "original=16 state=recovery_failed"
};

// The answer to a request / a load test of `original`
struct Route
{
    int model;  // the model to request / test: the replacement when there is one, else the original
    bool request;  // a replacement chosen just now: it needs requesting (for a load test that would wait for ever)
    int events;  // Event bits to log now (each only once)
    Route() : model(-1), request(false), events(EV_NONE) {}
};

enum Release
{
    REL_UNTRACKED,  // not a claim this table holds: the game's own release, as without recovery
    REL_KEEP,  // the script still holds the model through another claim: keep it
    REL_RELEASE  // the script's last claim on the model: release it
};

class Recovery
{
public:
    enum
    {
        kMaxMappings = 16,
        kMaxCandidates = 4,
        kMaxClaims = 64
    };

    // male / female: the replacements to try in order (at most kMaxCandidates each, -1 ends a shorter list)
    Recovery(const int *male, const int *female)
    {
        for (int i = 0; i < kMaxCandidates; ++i)
        {
            m_male[i] = male ? male[i] : -1;
            m_female[i] = female ? female[i] : -1;
        }
        Reset();
    }

    void Reset()
    {
        for (int i = 0; i < kMaxMappings; ++i)
            m_map[i].Clear();
        for (int i = 0; i < kMaxClaims; ++i)
            m_claim[i].Clear();
        m_waitOriginal = -1;
        m_waitEffective = -1;
        m_waitStart = 0;
        m_waitLast = 0;
        m_overflow = 0;
    }

    // REQUEST_MODEL (request true) or HAS_MODEL_LOADED (false) of `original` by a script; dyom: the script runs in
    // DYOM's context
    Route Ask(int original, bool dyom, const Probe &probe, bool request)
    {
        Route r;
        r.model = original;
        r.request = false;
        if (!dyom)
            return r;
        Mapping *m = Find(original);
        if (!m)
        {
            Facts f = probe.Get(original);
            if (Classify(f) != ST_TERMINAL_BROKEN || !Eligible(f))
                return r;
            m = Add(original, f.civ);
            if (!m)
            {
                ++m_overflow;
                return r;
            }
            r.events |= Once(m, EV_TERMINAL);
        }
        if (m->failed)
            return r;
        // the replacement in use, unless it broke meanwhile: then the next
        if (m->effective >= 0 && Usable(probe.Get(m->effective), m->civ))
        {
            r.model = m->effective;
            return r;
        }
        int next = Next(m, probe);
        if (next < 0)
        {
            m->failed = true;
            m->effective = -1;
            r.events |= Once(m, EV_FAILED);
            return r;
        }
        Retarget(original, next);
        m->effective = next;
        m->logged &= ~(EV_REQUESTED | EV_LOADED | EV_CREATED);
        r.model = next;
        r.request = !request;
        r.events |= Once(m, EV_REQUESTED);
        return r;
    }

    // CREATE_CHAR / SET_PLAYER_MODEL / MARK_MODEL_AS_NO_LONGER_NEEDED: the model `original` stands for now (only
    // looks: a model is mapped by a request or a load test)
    int Effective(int original, bool dyom) const
    {
        if (!dyom)
            return original;
        const Mapping *m = FindConst(original);
        return m && !m->failed && m->effective >= 0 ? m->effective : original;
    }

    bool Mapped(int original) const
    {
        const Mapping *m = FindConst(original);
        return m && !m->failed && m->effective >= 0;
    }

    bool Failed(int original) const
    {
        const Mapping *m = FindConst(original);
        return m && m->failed;
    }

    // HAS_MODEL_LOADED's answer for `original` came true through its replacement (once per replacement), and an actor
    // or the player was made with it
    int NoteLoaded(int original) { Mapping *m = Find(original); return m ? Once(m, EV_LOADED) : 0; }
    int NoteCreated(int original) { Mapping *m = Find(original); return m ? Once(m, EV_CREATED) : 0; }

    // a script's request of `original`, through `effective`: counted so that releases match. Only a mapped original or
    // a model that is (or can become) a replacement is tracked; anything else is the game's own business
    void Claim(size_t script, int original, int effective)
    {
        if (original == effective && !IsCandidate(original))
            return;
        for (int i = 0; i < kMaxClaims; ++i)
            if (m_claim[i].used && m_claim[i].script == script && m_claim[i].original == original)
            {
                m_claim[i].effective = effective;  // a script's second request of a model is the same one claim
                return;
            }
        for (int i = 0; i < kMaxClaims; ++i)
            if (!m_claim[i].used)
            {
                m_claim[i].used = true;
                m_claim[i].script = script;
                m_claim[i].original = original;
                m_claim[i].effective = effective;
                return;
            }
        ++m_overflow;
    }

    // MARK_MODEL_AS_NO_LONGER_NEEDED of `model` by a script; *effective: the model to release
    Release Unclaim(size_t script, int model, int *effective)
    {
        int found = -1;
        for (int i = 0; i < kMaxClaims; ++i)
            if (m_claim[i].used && m_claim[i].script == script && m_claim[i].original == model)
            {
                found = i;
                break;
            }
        if (found < 0)
            return REL_UNTRACKED;
        int eff = m_claim[found].effective;
        m_claim[found].Clear();
        if (effective)
            *effective = eff;
        for (int i = 0; i < kMaxClaims; ++i)
            if (m_claim[i].used && m_claim[i].script == script && m_claim[i].effective == eff)
                return REL_KEEP;
        return REL_RELEASE;
    }

    int Claims() const
    {
        int n = 0;
        for (int i = 0; i < kMaxClaims; ++i)
            n += m_claim[i].used ? 1 : 0;
        return n;
    }

    int Mappings() const
    {
        int n = 0;
        for (int i = 0; i < kMaxMappings; ++i)
            n += m_map[i].used ? 1 : 0;
        return n;
    }

    int Overflows() const { return m_overflow; }

    // a load test of `original` that came out false / true at game time `ms` (the game's clock, which stops in a
    // pause): what the black-screen diagnostics name as the model a script waits for
    void NoteWait(int original, int effective, bool loaded, unsigned int ms)
    {
        if (loaded)
        {
            if (original == m_waitOriginal)
                m_waitOriginal = -1;
            return;
        }
        if (original != m_waitOriginal)
        {
            m_waitOriginal = original;
            m_waitStart = ms;
        }
        m_waitEffective = effective;
        m_waitLast = ms;
    }

    // the model a DYOM thread waits for (false: none), and for how long in game time
    bool Waiting(int *original, int *effective, unsigned int *forMs) const
    {
        if (m_waitOriginal < 0)
            return false;
        if (original)
            *original = m_waitOriginal;
        if (effective)
            *effective = m_waitEffective;
        if (forMs)
            *forMs = m_waitLast - m_waitStart;
        return true;
    }

private:
    struct Mapping
    {
        bool used;
        bool failed;
        int original;
        int effective;
        int civ;
        int tried[kMaxCandidates];
        int logged;
        void Clear()
        {
            used = false;
            failed = false;
            original = -1;
            effective = -1;
            civ = CIV_OTHER;
            for (int i = 0; i < kMaxCandidates; ++i)
                tried[i] = -1;
            logged = 0;
        }
    };

    struct ClaimEntry
    {
        bool used;
        size_t script;
        int original;
        int effective;
        void Clear()
        {
            used = false;
            script = 0;
            original = -1;
            effective = -1;
        }
    };

    static bool Eligible(const Facts &f)
    {
        return f.known && f.ped && !f.reserved && (f.civ == CIV_MALE || f.civ == CIV_FEMALE);
    }

    static bool Usable(const Facts &f, int civ)
    {
        return f.known && f.ped && !f.reserved && f.civ == civ && f.inImage && !f.broken;
    }

    bool IsCandidate(int model) const
    {
        for (int i = 0; i < kMaxCandidates; ++i)
            if (model >= 0 && (m_male[i] == model || m_female[i] == model))
                return true;
        return false;
    }

    static int Once(Mapping *m, int ev)
    {
        if (m->logged & ev)
            return 0;
        m->logged |= ev;
        return ev;
    }

    Mapping *Find(int original)
    {
        for (int i = 0; i < kMaxMappings; ++i)
            if (m_map[i].used && m_map[i].original == original)
                return &m_map[i];
        return NULL;
    }

    const Mapping *FindConst(int original) const
    {
        for (int i = 0; i < kMaxMappings; ++i)
            if (m_map[i].used && m_map[i].original == original)
                return &m_map[i];
        return NULL;
    }

    Mapping *Add(int original, int civ)
    {
        for (int i = 0; i < kMaxMappings; ++i)
            if (!m_map[i].used)
            {
                m_map[i].Clear();
                m_map[i].used = true;
                m_map[i].original = original;
                m_map[i].civ = civ;
                return &m_map[i];
            }
        return NULL;
    }

    // the next replacement not tried yet that the game can use; -1: none left
    int Next(Mapping *m, const Probe &probe)
    {
        const int *list = m->civ == CIV_FEMALE ? m_female : m_male;
        for (int i = 0; i < kMaxCandidates; ++i)
        {
            int c = list[i];
            if (c < 0 || c == m->original)
                continue;
            bool tried = false;
            for (int t = 0; t < kMaxCandidates; ++t)
                if (m->tried[t] == c)
                    tried = true;
            if (tried)
                continue;
            if (!Usable(probe.Get(c), m->civ))
                continue;
            for (int t = 0; t < kMaxCandidates; ++t)
                if (m->tried[t] < 0)
                {
                    m->tried[t] = c;
                    break;
                }
            return c;
        }
        return -1;
    }

    // the claims through an original's old replacement follow it to the new one
    void Retarget(int original, int next)
    {
        for (int i = 0; i < kMaxClaims; ++i)
            if (m_claim[i].used && m_claim[i].original == original)
                m_claim[i].effective = next;
    }

    int m_male[kMaxCandidates];
    int m_female[kMaxCandidates];
    Mapping m_map[kMaxMappings];
    ClaimEntry m_claim[kMaxClaims];
    int m_waitOriginal;
    int m_waitEffective;
    unsigned int m_waitStart;
    unsigned int m_waitLast;
    int m_overflow;
};

}  // namespace dyom_recovery
