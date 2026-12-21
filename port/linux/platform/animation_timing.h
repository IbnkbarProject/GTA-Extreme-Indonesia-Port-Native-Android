#ifndef GTAIND_ANIMATION_TIMING_H
#define GTAIND_ANIMATION_TIMING_H
// Game thread only. Sample the whole moving-entity animation pass, never individual bones.
struct PortAnimationWindow {
    typedef unsigned long long Ns;
    Ns previous, total, peak, gap, cleoBase;
    unsigned samples;
    PortAnimationWindow() { Reset(0); }
    void Reset(Ns cleo) {
        previous = total = peak = gap = 0;
        cleoBase = cleo;
        samples = 0;
    }
    void Record(Ns start, Ns end) {
        if (!start || end < start) return;
        Ns cost = end - start;
        total += cost;
        if (cost > peak) peak = cost;
        if (previous && start > previous && start - previous > gap) gap = start - previous;
        previous = start;
        ++samples;
    }
};
#endif
