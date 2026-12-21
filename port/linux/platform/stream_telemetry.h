// v1.0.4 (v54): the streamer's [stream] lines for the phone tests (streaming.cpp, osw_linux.cpp's PerfLine). Fixed
// size, no heap, standard C++98 only: host-tested.
//
// A request's latency runs on a monotonic millisecond clock from its first request to its load (the game clock
// stopped in menus and ran apart from the reads). Seven buckets per class (a near-camera file, another model, another
// TXD), the worst four files of each, and the catch-up's own time and overshoot.
#pragma once

#include <stdint.h>
#include <string.h>

#define PORT_LAT_BUCKETS 7
enum PortLatClass
{
    PORT_LAT_NEAR,
    PORT_LAT_MODEL,
    PORT_LAT_TXD,
    PORT_LAT_CLASSES
};

// <=50, 51-100, 101-250, 251-500, 501-1000, 1001-2000, >2000 ms
inline int PortLatencyBucket(uint32_t ms)
{
    static const uint32_t edges[PORT_LAT_BUCKETS - 1] = {50, 100, 250, 500, 1000, 2000};
    for (int i = 0; i < PORT_LAT_BUCKETS - 1; i++)
        if (ms <= edges[i])
            return i;
    return PORT_LAT_BUCKETS - 1;
}

// a stamp is the clock | 1 (0: none); the age is signed, so a wrap of the 32-bit clock is no huge age
inline uint32_t PortStampAge(uint32_t now, uint32_t stamp)
{
    if (stamp == 0)
        return 0;
    int32_t d = (int32_t)(now - stamp);
    return d > 0 ? (uint32_t)d : 0u;
}

inline uint32_t PortMakeStamp(uint32_t now)
{
    return now | 1u;
}

#define PORT_LAT_WORST 4

struct PortLatencyStats
{
    uint32_t hist[PORT_LAT_CLASSES][PORT_LAT_BUCKETS];
    uint32_t count[PORT_LAT_CLASSES];
    uint32_t maxMs[PORT_LAT_CLASSES];
    int32_t worstId[PORT_LAT_CLASSES][PORT_LAT_WORST];
    uint32_t worstMs[PORT_LAT_CLASSES][PORT_LAT_WORST];
    int worstUsed[PORT_LAT_CLASSES];

    void Reset() { memset(this, 0, sizeof(*this)); }

    void Add(int cls, int32_t id, uint32_t ms)
    {
        if (cls < 0 || cls >= PORT_LAT_CLASSES)
            return;
        hist[cls][PortLatencyBucket(ms)]++;
        count[cls]++;
        if (ms > maxMs[cls])
            maxMs[cls] = ms;
        // the worst four, worst first; an id already listed keeps its worst
        for (int k = 0; k < worstUsed[cls]; k++)
        {
            if (worstId[cls][k] == id)
            {
                if (ms <= worstMs[cls][k])
                    return;
                worstMs[cls][k] = ms;
                Bubble(cls, k);
                return;
            }
        }
        int at;
        if (worstUsed[cls] < PORT_LAT_WORST)
            at = worstUsed[cls]++;
        else if (ms > worstMs[cls][PORT_LAT_WORST - 1])
            at = PORT_LAT_WORST - 1;
        else
            return;
        worstId[cls][at] = id;
        worstMs[cls][at] = ms;
        Bubble(cls, at);
    }

private:
    void Bubble(int cls, int at)
    {
        for (int i = at; i > 0 && worstMs[cls][i] > worstMs[cls][i - 1]; i--)
        {
            uint32_t m = worstMs[cls][i];
            worstMs[cls][i] = worstMs[cls][i - 1];
            worstMs[cls][i - 1] = m;
            int32_t d = worstId[cls][i];
            worstId[cls][i] = worstId[cls][i - 1];
            worstId[cls][i - 1] = d;
        }
    }
};

// counters since the last [stream] line
struct PortStreamCounters
{
    uint32_t dffConverted, txdConverted, nearDone;
    uint32_t depDeferred;      // a file passed over: its dependency was still in the other channel
    uint32_t txdMissing, parentMissing, txdFileFailed, reread;
    uint32_t emptyBatch;       // RequestModelStream found nothing to read after GetNextFileOnCd's pick (no 0-byte read)
    uint32_t priorityResync;   // ms_numPriorityRequests corrected to the priority requests in the list
    uint32_t priorityFallback; // no priority request readable: the non-priority walk (queued dependencies first)
    uint32_t priorityWait;     // every priority request waited for a read in flight: channel left idle
    uint32_t inFlightStale;    // that wait lasted past PORT_INFLIGHT_WAIT_MS
    uint32_t hintPicked;       // the fallback read a dependency a priority request waited for
    uint32_t invalidSlot;      // a model or TXD whose TXD slot is outside the pool
    uint32_t catchUpPasses, catchUpConversions, catchUpNoProgress, catchUpBudgetOut, catchUpQueueEmpty;
    uint32_t catchUpMaxUs, catchUpOvershootUs;
    uint32_t imgReads;
    uint64_t imgReadUsSum;
    uint32_t imgReadMaxUs;
    uint64_t convertUsSum[2];  // 0 model, 1 TXD
    uint32_t convertMaxUs[2];
    uint32_t convertCount[2];

    void Reset() { memset(this, 0, sizeof(*this)); }
};

// the catch-up's progress test: a pass that converted nothing and started no read
struct PortCatchUpProgress
{
    uint32_t conversions, reads;
    int noProgress;

    void Start(uint32_t c, uint32_t r)
    {
        conversions = c;
        reads = r;
        noProgress = 0;
    }

    // after a pass: true when the catch-up should stop (two passes in a row without progress)
    bool Stop(uint32_t c, uint32_t r)
    {
        if (c != conversions || r != reads)
        {
            conversions = c;
            reads = r;
            noProgress = 0;
            return false;
        }
        return ++noProgress >= 2;
    }
};

// v1.1.0 (55) P02: the catch-up starts a pass only when the budget left still holds what a pass has lately cost.
// v54's 5033D log: "longest 39.40 ms, overshoot 35.40 ms" against a 4 ms budget: the time test ran before a pass,
// never against what the pass would take, so one DFF conversion (39 ms) landed in a frame that had 4 ms for it. The
// estimate is a decaying peak: a pass raises it to its own cost, each frame takes 1/8 off, so after a 39 ms pass the
// catch-up rests ~17 frames (the frame's normal LoadRequestedModels still streams) and takes small passes again.
struct PortCatchUpPacer
{
    uint64_t estimateNs;

    void Reset() { estimateNs = 0; }

    // once a frame, before the catch-up's early returns
    void Frame() { estimateNs -= estimateNs / 8; }

    // elapsedNs: the catch-up's time so far this frame
    bool MayStart(uint64_t elapsedNs, uint64_t budgetNs) const
    {
        return elapsedNs < budgetNs && estimateNs <= budgetNs - elapsedNs;
    }

    // after a pass, its own time
    void Note(uint64_t passNs)
    {
        if (passNs > estimateNs)
            estimateNs = passNs;
    }
};

// the catch-up's choice for a pass
enum PortCatchUpStep
{
    PORT_CU_STOP,        // nothing to do (or nothing ready while no request waits)
    PORT_CU_CONVERT,     // no request waits: convert the channels whose reads have ended, start nothing
    PORT_CU_WAIT_THEN_LOAD, // requests wait and both channels are mid-read: wait a little (PC's 1.5 ms), then load
    PORT_CU_LOAD         // requests wait and a channel is ready or idle
};

// pending: requests waiting; busyN: channel N is not idle; readyN: its read has ended (only meaningful when busy)
inline PortCatchUpStep PortCatchUpDecide(int32_t pending, bool busy0, bool ready0, bool busy1, bool ready1)
{
    if (pending <= 0)
    {
        if ((busy0 && ready0) || (busy1 && ready1))
            return PORT_CU_CONVERT;
        return PORT_CU_STOP;  // no wait, no spin: the reads end on their own
    }
    bool usable0 = !busy0 || ready0, usable1 = !busy1 || ready1;
    if (!usable0 && !usable1)
        return PORT_CU_WAIT_THEN_LOAD;
    return PORT_CU_LOAD;
}
