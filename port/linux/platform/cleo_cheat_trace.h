// v1.1.0 (55) P01 FIX 3 (REG-106): which cheat words the CLEO scripts test (0ADC) and when one matched, once each.
// V2507's neon (neon_by_DK22.cs, ~3800 commands a tick, binary not available here) did not light: the log could not
// say whether the script ever reached its NEONON test, nor whether the typed word matched. This answers both with at
// most two lines per (script, word), with no per-frame log (C++98, fixed table, no allocation).
#pragma once

#include <string.h>

namespace cleo_cheat_trace
{

enum
{
    kMaxEntries = 64,
    kNameLength = 24,
    kWordLength = 32
};

enum Event
{
    EV_NONE = 0,
    EV_FIRST_TEST = 1,  // "<script> tests cheat <WORD>"
    EV_FIRST_MATCH = 2,  // "<script>: cheat <WORD> matched"
    EV_FULL = 4  // the table is full: said once, nothing more is traced
};

class Trace
{
public:
    Trace() { Reset(); }

    void Reset()
    {
        memset(m_entries, 0, sizeof(m_entries));
        m_used = 0;
        m_fullSaid = false;
    }

    // a 0ADC test of `word` by `script`, which `matched` or not: the Event bits to log now
    int Note(const char *script, const char *word, bool matched)
    {
        if (!script || !word || !word[0])
            return EV_NONE;
        Entry *e = Find(script, word);
        int ev = EV_NONE;
        if (!e)
        {
            if (m_used >= kMaxEntries)
            {
                if (m_fullSaid)
                    return EV_NONE;
                m_fullSaid = true;
                return EV_FULL;
            }
            e = &m_entries[m_used++];
            Copy(e->script, script, kNameLength);
            Copy(e->word, word, kWordLength);
            ev |= EV_FIRST_TEST;
        }
        if (matched && !e->matched)
        {
            e->matched = true;
            ev |= EV_FIRST_MATCH;
        }
        return ev;
    }

    int Entries() const { return m_used; }

private:
    struct Entry
    {
        char script[kNameLength];
        char word[kWordLength];
        bool matched;
    };

    static void Copy(char *to, const char *from, size_t size)
    {
        strncpy(to, from, size - 1);
        to[size - 1] = 0;
    }

    Entry *Find(const char *script, const char *word)
    {
        for (int i = 0; i < m_used; ++i)
            if (strncmp(m_entries[i].script, script, kNameLength - 1) == 0 &&
                strncmp(m_entries[i].word, word, kWordLength - 1) == 0)
                return &m_entries[i];
        return 0;
    }

    Entry m_entries[kMaxEntries];
    int m_used;
    bool m_fullSaid;
};

}  // namespace cleo_cheat_trace
