// v1.1.0 (55) P09: the Performance Monitor's measurements. Fixed-size storage only: a ring of frame times, a snapshot
// made at most once an interval, handed to the overlay through a sequence lock (the game thread never waits).
// Pure C++98, no game headers: host-tested (tests/cpp/test_perf_monitor.cpp). Nothing runs while the monitor is OFF:
// Monitor::Frame returns before touching anything, and the engine calls it only behind Enabled().
#ifndef GTAIND_PERF_MONITOR_H
#define GTAIND_PERF_MONITOR_H

#include <algorithm>
#include <stddef.h>
#include <string.h>

namespace perf_monitor
{

enum Mode
{
    OFF = 0,
    FPS_ONLY = 1,
    COMPACT = 2,
    DETAILED = 3
};

// launcher.conf perf_monitor=<0..3>; anything else is OFF
inline int ParseMode(const char *text)
{
    if (!text || !text[0] || text[1])
        return OFF;
    return text[0] >= '0' && text[0] <= '3' ? text[0] - '0' : OFF;
}

// launcher.conf perf_interval=<ms>: 250..5000, else 1000
inline unsigned ParseInterval(const char *text)
{
    unsigned v = 0;
    for (int i = 0; text && text[i]; i++) {
        if (text[i] < '0' || text[i] > '9' || i > 5)
            return 1000;
        v = v * 10 + (unsigned)(text[i] - '0');
    }
    return v >= 250 && v <= 5000 ? v : 1000;
}

// The snapshot's fields, in the order the JNI copies them to Java (PerfMonitor.java's F_*). N/A is -1.
enum Field
{
    F_FPS,          // frames in the last interval, per second
    F_FRAME_MS,     // their mean frame time
    F_P95_MS,       // over the ring (the last RING frames)
    F_P99_MS,
    F_WORST_MS,
    F_RSS_MB,
    F_STREAM_MB,
    F_STREAM_CAP_MB,
    F_STREAM_PENDING,
    F_CLEO_MS,      // a frame's CLEO scripts (Lua excluded), mean over the interval
    F_LUA_MS,       // a frame's MoonLoader work
    F_PEDS,
    F_PEDS_MAX,
    F_CARS,
    F_CARS_MAX,
    F_OBJECTS,
    F_OBJECTS_MAX,
    F_TRIMS,        // memory trims since the start
    F_SEQUENCE,     // the snapshot's number (0: none yet)
    F_COUNT
};

// What the engine reads at snapshot time (cheap counters; -1 for what it cannot say now, as pools outside a game)
struct Engine
{
    float rssMb, streamMb, streamCapMb, streamPending, peds, pedsMax, cars, carsMax, objects, objectsMax, trims;
    unsigned long long cleoNs, luaNs;  // running totals

    Engine()
        : rssMb(-1), streamMb(-1), streamCapMb(-1), streamPending(-1), peds(-1), pedsMax(-1), cars(-1), carsMax(-1),
          objects(-1), objectsMax(-1), trims(-1), cleoNs(0), luaNs(0)
    {
    }
};

enum
{
    RING = 600  // ten seconds at 60 fps
};

// a sequence-locked read is good when no write was under way (even) and none happened during it (unchanged)
inline bool Stable(unsigned before, unsigned after)
{
    return !(before & 1) && before == after;
}

// p (0..100) of n sorted values, nearest rank
inline float Percentile(const float *sorted, unsigned n, unsigned p)
{
    if (n == 0)
        return -1;
    unsigned rank = (p * n + 99) / 100;  // ceil(p/100 * n)
    if (rank < 1)
        rank = 1;
    if (rank > n)
        rank = n;
    return sorted[rank - 1];
}

class Monitor
{
public:
    Monitor() : mode_(OFF), intervalNs_(1000000000ull), work_(0)
    {
        Reset();
    }

    void Configure(int mode, unsigned intervalMs)
    {
        mode_ = mode >= OFF && mode <= DETAILED ? mode : OFF;
        intervalNs_ = (unsigned long long)(intervalMs >= 250 && intervalMs <= 5000 ? intervalMs : 1000) * 1000000ull;
        Reset();
    }

    bool Enabled() const { return mode_ != OFF; }
    int Mode() const { return mode_; }
    unsigned long long Work() const { return work_; }  // frames measured: stays 0 while OFF

    // Once a frame at nowNs. True when a snapshot is due: the caller reads the Engine counters and calls Publish.
    bool Frame(unsigned long long nowNs)
    {
        if (mode_ == OFF)
            return false;
        work_++;
        if (lastNs_ != 0 && nowNs > lastNs_) {
            float ms = (float)((nowNs - lastNs_) / 1000000.0);
            ring_[head_] = ms;
            head_ = (head_ + 1) % RING;
            if (count_ < RING)
                count_++;
            intervalFrames_++;
            intervalMs_ += ms;
        }
        lastNs_ = nowNs;
        if (nextNs_ == 0)
            nextNs_ = nowNs + intervalNs_;
        return nowNs >= nextNs_;
    }

    // the snapshot from the ring and the counters; the next one an interval later
    void Publish(unsigned long long nowNs, const Engine &e)
    {
        float out[F_COUNT];
        for (int i = 0; i < F_COUNT; i++)
            out[i] = -1;
        double seconds = (nowNs - (nextNs_ - intervalNs_)) / 1e9;
        if (intervalFrames_ > 0 && seconds > 0) {
            out[F_FPS] = (float)(intervalFrames_ / seconds);
            out[F_FRAME_MS] = (float)(intervalMs_ / intervalFrames_);
        }
        unsigned n = count_;
        for (unsigned i = 0; i < n; i++)
            scratch_[i] = ring_[i];
        std::sort(scratch_, scratch_ + n);
        out[F_P95_MS] = Percentile(scratch_, n, 95);
        out[F_P99_MS] = Percentile(scratch_, n, 99);
        out[F_WORST_MS] = n ? scratch_[n - 1] : -1;
        out[F_RSS_MB] = e.rssMb;
        out[F_STREAM_MB] = e.streamMb;
        out[F_STREAM_CAP_MB] = e.streamCapMb;
        out[F_STREAM_PENDING] = e.streamPending;
        if (intervalFrames_ > 0 && haveTotals_) {
            out[F_CLEO_MS] = (float)((e.cleoNs - lastCleoNs_) / 1e6 / intervalFrames_);
            out[F_LUA_MS] = (float)((e.luaNs - lastLuaNs_) / 1e6 / intervalFrames_);
        }
        lastCleoNs_ = e.cleoNs;
        lastLuaNs_ = e.luaNs;
        haveTotals_ = true;
        out[F_PEDS] = e.peds;
        out[F_PEDS_MAX] = e.pedsMax;
        out[F_CARS] = e.cars;
        out[F_CARS_MAX] = e.carsMax;
        out[F_OBJECTS] = e.objects;
        out[F_OBJECTS_MAX] = e.objectsMax;
        out[F_TRIMS] = e.trims;
        // the sequence lock: odd while writing; a reader retries
        unsigned seq = __atomic_load_n(&sequence_, __ATOMIC_RELAXED);
        __atomic_store_n(&sequence_, seq + 1, __ATOMIC_RELEASE);
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
        published_ = (published_ + 1);
        out[F_SEQUENCE] = (float)published_;
        for (int i = 0; i < F_COUNT; i++)
            __atomic_store_n(&snapshot_[i], Bits(out[i]), __ATOMIC_RELAXED);
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
        __atomic_store_n(&sequence_, seq + 2, __ATOMIC_RELEASE);
        intervalFrames_ = 0;
        intervalMs_ = 0;
        nextNs_ = nowNs + intervalNs_;
    }

    // any thread: the latest snapshot (F_SEQUENCE 0: none yet). False when a writer kept it busy (try later).
    bool Read(float *out, int n) const
    {
        if (n > F_COUNT)
            n = F_COUNT;
        for (int attempt = 0; attempt < 8; attempt++) {
            unsigned before = __atomic_load_n(&sequence_, __ATOMIC_ACQUIRE);
            __atomic_thread_fence(__ATOMIC_SEQ_CST);
            for (int i = 0; i < n; i++)
                out[i] = Value(__atomic_load_n(&snapshot_[i], __ATOMIC_RELAXED));
            __atomic_thread_fence(__ATOMIC_SEQ_CST);
            if (Stable(before, __atomic_load_n(&sequence_, __ATOMIC_ACQUIRE)))
                return true;
        }
        return false;
    }

private:
    void Reset()
    {
        head_ = count_ = 0;
        lastNs_ = nextNs_ = 0;
        intervalFrames_ = 0;
        intervalMs_ = 0;
        lastCleoNs_ = lastLuaNs_ = 0;
        haveTotals_ = false;
        published_ = 0;
        sequence_ = 0;
        work_ = 0;
        for (int i = 0; i < F_COUNT; i++)
            snapshot_[i] = Bits(i == F_SEQUENCE ? 0.0f : -1.0f);
    }

    // the atomics take integers: a float's bits
    static unsigned Bits(float f)
    {
        unsigned u;
        memcpy(&u, &f, sizeof(u));
        return u;
    }

    static float Value(unsigned u)
    {
        float f;
        memcpy(&f, &u, sizeof(f));
        return f;
    }

    int mode_;
    unsigned long long intervalNs_;
    unsigned long long work_;
    float ring_[RING];
    float scratch_[RING];
    unsigned head_, count_;
    unsigned long long lastNs_, nextNs_;
    unsigned intervalFrames_;
    double intervalMs_;
    unsigned long long lastCleoNs_, lastLuaNs_;
    bool haveTotals_;
    unsigned published_;
    unsigned sequence_;
    unsigned snapshot_[F_COUNT];
};

}  // namespace perf_monitor

#endif
