// v1.0.4 (v54): when the streamer may read a file whose TXD, parent TXD or IFP is not yet a loaded dictionary
// (streaming.cpp's GetNextFileOnCd and RequestModelStream). Standard C++98 only, no game header: host-tested.
//
// PC accepts a dependency that is STRINFO_LOADING. On PC both channels' reads ended in the order they started, so a
// TXD read by channel 0 had been converted before channel 1's model needed it. On Android the two reads end in either
// order (cdstream_linux.cpp's reader serves the queue, FUSE answers out of order), and a model whose TXD was still in
// the other channel came to ConvertBufferToObject first: "txd missing", the model dropped and read again
// (port_TECNO_KL4_v53.log: 232 of 238 refusals). A dependency still being read is waited for now, except when it is
// earlier in the same channel's batch: ProcessLoadingChannel converts a batch in its order.
//
// The priority tier: a priority request can wait on a dependency that is queued but not priority (an IFP or a parent
// TXD is requested with STRFLAG_FORCE_LOAD only, streaming.cpp's GetNextFileOnCd), so "nothing priority is readable"
// must not leave the channels idle: such a dependency is read by the non-priority walk, which prefers it (the hints).
// Only a dependency really in a channel is waited for, and only for so long.
#pragma once

#include <stdint.h>

// Streaming.h's STRINFO_ values (streaming.cpp asserts that they match)
enum
{
    PORT_SI_NOTLOADED = 0,
    PORT_SI_LOADED = 1,
    PORT_SI_LOADREQUESTED = 2,
    PORT_SI_LOADING = 3,
    PORT_SI_LOADING_LARGEFILE = 4
};

enum PortDepState
{
    PORT_DEP_READY,        // loaded
    PORT_DEP_SAME_BATCH,   // being read earlier in the same channel batch: converted before the file that needs it
    PORT_DEP_IN_FLIGHT,    // being read in a channel (or a large file between its two halves)
    PORT_DEP_QUEUED,       // requested, waiting for a channel
    PORT_DEP_NEED_REQUEST, // not loaded and not requested
    PORT_DEP_INVALID       // an unknown status
};

inline PortDepState PortClassifyDep(int status, bool inBatchBefore)
{
    switch (status)
    {
    case PORT_SI_LOADED:
        return PORT_DEP_READY;
    case PORT_SI_LOADING:
        return inBatchBefore ? PORT_DEP_SAME_BATCH : PORT_DEP_IN_FLIGHT;
    case PORT_SI_LOADING_LARGEFILE:
        return PORT_DEP_IN_FLIGHT;  // its second half is not converted yet: never in the same batch
    case PORT_SI_LOADREQUESTED:
        return PORT_DEP_QUEUED;
    case PORT_SI_NOTLOADED:
        return PORT_DEP_NEED_REQUEST;
    default:
        return PORT_DEP_INVALID;
    }
}

// a file may go to a channel with this dependency
inline bool PortDepAllowsRead(PortDepState s)
{
    return s == PORT_DEP_READY || s == PORT_DEP_SAME_BATCH;
}

// a slot index of a pool of size entries (CTxdStore's GetSlot has no check: a model with TXD -1 read slot 19999's
// streaming info as its TXD's)
inline bool PortValidSlot(int32_t slot, int32_t size)
{
    return slot >= 0 && slot < size;
}

// why a priority request was passed over
enum PortBlockKind
{
    PORT_BLOCK_NONE,
    PORT_BLOCK_IN_FLIGHT, // its dependency is being read
    PORT_BLOCK_QUEUED,    // its dependency waits for a channel (or was just requested)
    PORT_BLOCK_CONDITION  // a rule, not a dependency (an IFP waiting for MALE01 or a cutscene)
};

inline PortBlockKind PortBlockOf(PortDepState s)
{
    switch (s)
    {
    case PORT_DEP_IN_FLIGHT:
        return PORT_BLOCK_IN_FLIGHT;
    case PORT_DEP_QUEUED:
    case PORT_DEP_NEED_REQUEST:
        return PORT_BLOCK_QUEUED;
    case PORT_DEP_INVALID:
        return PORT_BLOCK_CONDITION;
    default:
        return PORT_BLOCK_NONE;
    }
}

#define PORT_DEP_HINTS 16

// the walk's record of what held the priority requests back: queued dependencies (read first by the fallback), and
// how many blocks of each kind
struct PortDepHints
{
    int32_t index[PORT_DEP_HINTS];
    int count;
    unsigned overflow;
    unsigned inFlight, queued, condition;
    // the dependencies in flight (the first few): a read the channels no longer hold is not waited for
    int32_t flight[8];
    int flightCount;

    void Reset()
    {
        count = 0;
        overflow = 0;
        inFlight = queued = condition = 0;
        flightCount = 0;
    }

    bool Contains(int32_t i) const
    {
        for (int k = 0; k < count; k++)
            if (index[k] == i)
                return true;
        return false;
    }

    // a block; dep is the queued dependency's index (or -1)
    void Note(PortBlockKind kind, int32_t dep)
    {
        if (kind == PORT_BLOCK_IN_FLIGHT)
        {
            inFlight++;
            if (dep >= 0 && flightCount < 8)
            {
                bool seen = false;
                for (int k = 0; k < flightCount; k++)
                    seen |= flight[k] == dep;
                if (!seen)
                    flight[flightCount++] = dep;
            }
        }
        else if (kind == PORT_BLOCK_CONDITION)
            condition++;
        else if (kind == PORT_BLOCK_QUEUED)
        {
            queued++;
            if (dep >= 0 && !Contains(dep))
            {
                if (count < PORT_DEP_HINTS)
                    index[count++] = dep;
                else
                    overflow++;
            }
        }
    }
};

enum PortPriorityAction
{
    PORT_PRI_WALK_ALL, // read without the priority tier (PC's fallback), the hints first
    PORT_PRI_WAIT      // leave the channel idle: every priority request waits for a read in flight
};

// no priority request could be read. livePriority: the priority requests really in the request list. staleInFlight:
// the in-flight wait has lasted too long or its read is in no channel
inline PortPriorityAction PortDecideNoPriorityCandidate(int32_t livePriority, const PortDepHints &hints,
                                                        bool staleInFlight)
{
    if (livePriority <= 0)
        return PORT_PRI_WALK_ALL;
    if (hints.queued || hints.condition)
        return PORT_PRI_WALK_ALL;
    if (hints.inFlight && !staleInFlight)
        return PORT_PRI_WAIT;
    return PORT_PRI_WALK_ALL;
}

// how long the priority tier may wait on reads in flight before the fallback reads something else
#define PORT_INFLIGHT_WAIT_MS 2000u

// the in-flight wait's clock (monotonic milliseconds): started by the first PORT_PRI_WAIT, cleared by anything else
struct PortInFlightWatch
{
    uint32_t since;  // 0: not waiting
    bool active;

    void Clear()
    {
        since = 0;
        active = false;
    }

    // a wait this call; true when it has lasted past the limit
    bool Stale(uint32_t nowMs, uint32_t limitMs)
    {
        if (!active)
        {
            active = true;
            since = nowMs;
            return false;
        }
        return (uint32_t)(nowMs - since) > limitMs;
    }
};

// the priority counter after a resync: the priority requests counted in the list (never negative)
inline int32_t PortResyncPriorityCount(int32_t livePriority)
{
    return livePriority > 0 ? livePriority : 0;
}

// RequestModelStream's batch: the priority tier holds for the batch only when its first file is a priority request
// (a fallback's non-priority first file with priority requests still counted read nothing before: 0 bytes)
inline bool PortBatchStopsAtNonPriority(bool gate, int32_t numPriorityRequests, bool isPriority)
{
    return gate && numPriorityRequests != 0 && !isPriority;
}
