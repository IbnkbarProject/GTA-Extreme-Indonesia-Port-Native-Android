// v1.0.3 (v53): where cleo.cpp's RunThreads lets a CLEO thread go for the frame, C++98 with no game headers for the
// host tests.
//
// The v51 cut (2500 commands or 8 ms) came in the middle of pool scans: Saitama's ROCK1 / SAITAMA / DSAITAMA_E and SS8
// test a handle and use it a few commands on, and cannon.cs walks the car pool the same way. Cut between the test and
// the use, the next frame's use met an object or car the game had removed meanwhile (09CC, 0400, 0441 on a NULL, the
// v52 crash logs). Each command is still guarded in src/; here the cut itself waits for a better place:
//   - a limit that is reached only marks the thread; it stops at the first command boundary outside an AND/OR
//     condition block (00D6's AndOrState back at 0), never between two of its tests
//   - a thread that runs into its time limit has kAtomicGraceMs more (one hard ceiling), so a scan that is almost done
//     ends before the frame does
//   - a block that never closes (a broken script) is still cut kAndOrMaxSteps commands after the limit: no loop runs
//     forever
#ifndef PORT_CLEO_BUDGET_H
#define PORT_CLEO_BUDGET_H

namespace port_cleo_budget {

// commands past a reached limit while an AND/OR block is open (00D6 takes at most 8 conditions after its own)
static const int kAndOrMaxSteps = 64;

/** The time a running thread may take this frame, in ns since RunThreads began (Ns: cleo.cpp's 64-bit count). */
template <class Ns>
inline Ns ThreadLimitNs(bool drawsHud, bool decryptBurst, Ns budgetNs, Ns hudBudgetNs, Ns decryptBudgetNs,
                        Ns atomicGraceNs)
{
    if (decryptBurst)
        return decryptBudgetNs;
    Ns limit = budgetNs + atomicGraceNs;
    if (drawsHud && hudBudgetNs > limit)
        limit = hudBudgetNs;
    return limit;
}

/** One thread's run this frame: MustYield() before each command, Pending() once a limit was reached. */
class Gate
{
public:
    Gate() : m_pendingSince(-1) {}

    bool Pending() const { return m_pendingSince >= 0; }

    /**
     * steps: commands this thread has run this frame. limitReached: its step cap, the frame's or the time limit
     * is reached now. andOrOpen: the script's AndOrState is not 0. True when the thread stops before its next command.
     */
    bool MustYield(int steps, bool limitReached, bool andOrOpen)
    {
        if (m_pendingSince < 0)
        {
            if (!limitReached)
                return false;
            m_pendingSince = steps;
        }
        if (!andOrOpen)
            return true;
        return steps - m_pendingSince >= kAndOrMaxSteps;
    }

private:
    int m_pendingSince;
};

} // namespace port_cleo_budget

#endif
