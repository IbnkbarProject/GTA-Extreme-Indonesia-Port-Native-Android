// Read only the directory and RW headers of the user's active PC IMG archives.
// No DFF parsing, pixel decoding or RenderWare access on the reader thread.
// EOL 73 P07: incremental deduplicating compaction (keeps ambiguous names sticky across archives),
// 64-bit overflow-safe sector math for ARMv7 large IMGs, strict completeness tracking (never claims
// uniqueness from a partial/overflowed/cancelled scan), and a 4 KiB bounded targeted scanner fallback.
#pragma once
#include <algorithm>
#include <vector>
#include <string.h>
#include <stdint.h>

class PortTextureCatalog
{
    struct Entry {
        char texture[32], dictionary[24]; // dictionary[0] == '\0' marks ambiguous owner
        bool operator<(const Entry &b) const { return strcmp(texture, b.texture) < 0; }
    };
    std::vector<Entry> entries;
    bool overflow;
    bool incomplete;
    unsigned reads;

    enum {
        kMaxUniqueEntries = 65536,
        kCompactTrigger = 65536,
        kMaxTexHeaderReads = 262144
    };

    static unsigned LE(const unsigned char *p) {
        return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
    }

    static bool Key(char *out, const char *in, int cap) {
        if (!in) return false;
        for (int i = 0; i < cap; ++i) {
            unsigned char c = (unsigned char)in[i];
            if (c == 0) { out[i] = 0; return i > 0; }
            if (c < 32 || c == '/' || c == '\\' || c == ':') return false;
            out[i] = c >= 'A' && c <= 'Z' ? (char)(c + 32) : (char)c;
        }
        return false;
    }

    // Deduplicate entries in-place while preserving ambiguous tombstones (dictionary[0] == '\0')
    // so a name seen in two different dictionaries stays permanently ambiguous across subsequent archives.
    void Compact() {
        if (entries.empty()) return;
        std::sort(entries.begin(), entries.end());
        size_t kept = 0;
        for (size_t i = 0; i < entries.size();) {
            size_t j = i + 1;
            bool ambiguous = (entries[i].dictionary[0] == '\0');
            const char *dict = entries[i].dictionary;
            while (j < entries.size() && !strcmp(entries[i].texture, entries[j].texture)) {
                if (entries[j].dictionary[0] == '\0' || (!ambiguous && strcmp(dict, entries[j].dictionary) != 0))
                    ambiguous = true;
                ++j;
            }
            entries[kept] = entries[i];
            if (ambiguous)
                entries[kept].dictionary[0] = '\0';
            ++kept;
            i = j;
        }
        entries.resize(kept);
    }

public:
    PortTextureCatalog() : overflow(false), incomplete(false), reads(0) {}

    void Clear() {
        std::vector<Entry>().swap(entries);
        overflow = false;
        incomplete = false;
        reads = 0;
    }

    void MarkIncomplete() { incomplete = true; }
    bool IsOverflow() const { return overflow; }
    bool IsComplete() const { return !overflow && !incomplete; }
    unsigned ReadCount() const { return reads; }

    void Finish() {
        if (overflow || incomplete) {
            // Never return owners from a partial or overflowed index where unseen archives might collide.
            std::vector<Entry>().swap(entries);
            return;
        }
        Compact();
        // Strip ambiguous tombstones now that all archives have been examined completely.
        size_t kept = 0;
        for (size_t i = 0; i < entries.size(); ++i) {
            if (entries[i].dictionary[0] != '\0')
                entries[kept++] = entries[i];
        }
        entries.resize(kept);
        std::vector<Entry>(entries).swap(entries);
    }

    size_t Size() const { return entries.size(); }

    // A short name such as "eye" or "hand" is unsafe across unrelated skins.
    const char *Owner(const char *name) const {
        Entry key = {};
        if (overflow || incomplete || !Key(key.texture, name, 32) || strlen(key.texture) < 6) return NULL;
        std::vector<Entry>::const_iterator it = std::lower_bound(entries.begin(), entries.end(), key);
        if (it == entries.end() || strcmp(it->texture, key.texture) || it->dictionary[0] == '\0') return NULL;
        return it->dictionary;
    }

    template<class Reader> void Scan(Reader &r) {
        unsigned char header[8], dir[32 * 64], txd[28], chunk[64];
        if (overflow || incomplete) return;
        if (r.size < 8 || !r.Read(0, header, 8)) { incomplete = true; return; }
        if (memcmp(header, "VER2", 4) != 0) { incomplete = true; return; }
        unsigned n = LE(header + 4);
        if (n > 65536 || (uint64_t)8 + (uint64_t)32 * (uint64_t)n > r.size) { incomplete = true; return; }
        const uint64_t dirEndSector = ((uint64_t)8 + (uint64_t)n * 32ull + 2047ull) / 2048ull;
        for (unsigned first = 0; first < n; first += 64) {
            unsigned block = n - first < 64 ? n - first : 64;
            if (!r.Read((uint64_t)8 + (uint64_t)first * 32ull, dir, block * 32)) {
                incomplete = true;
                return;
            }
            for (unsigned k = 0; k < block; ++k) {
                const unsigned char *d = dir + 32 * k;
                Entry item = {};
                if (!Key(item.dictionary, (const char *)d + 8, 24)) continue;
                size_t len = strlen(item.dictionary);
                if (len <= 4 || strcmp(item.dictionary + len - 4, ".txd")) continue;
                item.dictionary[len - 4] = 0;
                unsigned sectors = LE(d + 4);
                sectors = (sectors >> 16) ? (sectors >> 16) : (sectors & 65535u);
                const uint64_t startSector = (uint64_t)LE(d);
                if (!sectors || startSector < dirEndSector) continue;
                const uint64_t at0 = startSector * 2048ull;
                const uint64_t span = (uint64_t)sectors * 2048ull;
                if (span < 28 || span > r.size || at0 > r.size - span) continue;
                if (!r.Read(at0, txd, 28)) {
                    incomplete = true;
                    return;
                }
                const unsigned txdChunkSize = LE(txd + 4);
                if (LE(txd) != 22 || txdChunkSize < 16 || (uint64_t)txdChunkSize > span - 12 ||
                    LE(txd + 12) != 1 || LE(txd + 16) != 4)
                    continue;
                unsigned count = LE(txd + 24) & 65535u;
                unsigned remaining = txdChunkSize - 16;
                if (count > 4096 || count > remaining / 64) continue;
                // Never publish half a dictionary. Modded archives can contain a TXD
                // with an inflated texture count followed by an extension chunk.
                std::vector<Entry> staged;
                staged.reserve(count);
                bool valid = true;
                uint64_t at = at0 + 28;
                for (unsigned i = 0; i < count; ++i) {
                    if (++reads > kMaxTexHeaderReads) { overflow = true; return; }
                    if (remaining < 64) { valid = false; break; }
                    if (!r.Read(at, chunk, 64)) {
                        incomplete = true;
                        return;
                    }
                    const unsigned cSize = LE(chunk + 4);
                    const unsigned sSize = LE(chunk + 16);
                    if (LE(chunk) != 21 || cSize < 52 || cSize > remaining - 12 ||
                        LE(chunk + 12) != 1 || sSize < 40 || sSize > cSize - 12 ||
                        (LE(chunk + 24) != 8 && LE(chunk + 24) != 9)) {
                        valid = false;
                        break;
                    }
                    if (Key(item.texture, (const char *)chunk + 32, 32) && strlen(item.texture) >= 6) {
                        staged.push_back(item);
                    }
                    const unsigned advance = cSize + 12;
                    if (advance < 64 || advance > remaining) { valid = false; break; }
                    remaining -= advance;
                    at += advance;
                }
                if (!valid) continue;
                for (size_t nEntry = 0; nEntry < staged.size(); ++nEntry) {
                    if (entries.size() >= kCompactTrigger) {
                        Compact();
                        if (entries.size() >= kMaxUniqueEntries) { overflow = true; return; }
                    }
                    entries.push_back(staged[nEntry]);
                }
            }
        }
    }
};

// Bounded O(1)-RAM (~4 KiB) targeted fallback scanner for extreme modpacks where the full catalog overflows.
// Examines ALL active IMG archives strictly for up to kMaxTargets requested texture names; proves uniqueness
// across every archive before returning any owner, and marks multi-owner names permanently ambiguous.
class PortTargetedTextureScanner
{
public:
    enum { kMaxTargets = 64, kMaxTexHeaderReads = 524288 };
    enum State { kUnseen = 0, kUnique = 1, kAmbiguous = 2 };

    struct Target {
        char texture[32];
        char dictionary[24];
        State state;
    };

    PortTargetedTextureScanner() : count(0), incomplete(false), reads(0) {}

    void Clear() {
        count = 0;
        incomplete = false;
        reads = 0;
    }

    bool AddTarget(const char *texName) {
        if (count >= kMaxTargets || !texName) return false;
        char norm[32];
        if (!Key(norm, texName, 32) || strlen(norm) < 6) return false;
        for (int i = 0; i < count; ++i)
            if (strcmp(targets[i].texture, norm) == 0) return true;
        memcpy(targets[count].texture, norm, sizeof(norm));
        targets[count].dictionary[0] = '\0';
        targets[count].state = kUnseen;
        ++count;
        return true;
    }

    bool IsComplete() const { return !incomplete; }
    void MarkIncomplete() { incomplete = true; }
    int TargetCount() const { return count; }
    unsigned ReadCount() const { return reads; }
    const char *TargetName(int idx) const { return (idx >= 0 && idx < count) ? targets[idx].texture : NULL; }
    State TargetState(int idx) const { return (idx >= 0 && idx < count) ? targets[idx].state : kUnseen; }
    const char *TargetDictionary(int idx) const {
        return (!incomplete && idx >= 0 && idx < count && targets[idx].state == kUnique) ? targets[idx].dictionary : NULL;
    }

    const char *Owner(const char *texName) const {
        if (incomplete || !texName) return NULL;
        char norm[32];
        if (!Key(norm, texName, 32) || strlen(norm) < 6) return NULL;
        for (int i = 0; i < count; ++i) {
            if (strcmp(targets[i].texture, norm) == 0)
                return targets[i].state == kUnique ? targets[i].dictionary : NULL;
        }
        return NULL;
    }

    template<class Reader> void Scan(Reader &r) {
        unsigned char header[8], dir[32 * 64], txd[28], chunk[64];
        if (incomplete || count == 0) return;
        if (r.size < 8 || !r.Read(0, header, 8)) { incomplete = true; return; }
        if (memcmp(header, "VER2", 4) != 0) { incomplete = true; return; }
        unsigned n = LE(header + 4);
        if (n > 65536 || (uint64_t)8 + (uint64_t)32 * (uint64_t)n > r.size) { incomplete = true; return; }
        const uint64_t dirEndSector = ((uint64_t)8 + (uint64_t)n * 32ull + 2047ull) / 2048ull;
        for (unsigned first = 0; first < n; first += 64) {
            unsigned block = n - first < 64 ? n - first : 64;
            if (!r.Read((uint64_t)8 + (uint64_t)first * 32ull, dir, block * 32)) {
                incomplete = true;
                return;
            }
            for (unsigned k = 0; k < block; ++k) {
                const unsigned char *d = dir + 32 * k;
                char dictName[24];
                if (!Key(dictName, (const char *)d + 8, 24)) continue;
                size_t len = strlen(dictName);
                if (len <= 4 || strcmp(dictName + len - 4, ".txd")) continue;
                dictName[len - 4] = 0;
                unsigned sectors = LE(d + 4);
                sectors = (sectors >> 16) ? (sectors >> 16) : (sectors & 65535u);
                const uint64_t startSector = (uint64_t)LE(d);
                if (!sectors || startSector < dirEndSector) continue;
                const uint64_t at0 = startSector * 2048ull;
                const uint64_t span = (uint64_t)sectors * 2048ull;
                if (span < 28 || span > r.size || at0 > r.size - span) continue;
                if (!r.Read(at0, txd, 28)) { incomplete = true; return; }
                const unsigned txdChunkSize = LE(txd + 4);
                if (LE(txd) != 22 || txdChunkSize < 16 || (uint64_t)txdChunkSize > span - 12 ||
                    LE(txd + 12) != 1 || LE(txd + 16) != 4)
                    continue;
                unsigned tCount = LE(txd + 24) & 65535u;
                unsigned remaining = txdChunkSize - 16;
                if (tCount > 4096 || tCount > remaining / 64) continue;
                bool matched[kMaxTargets] = {};
                bool valid = true;
                uint64_t at = at0 + 28;
                for (unsigned i = 0; i < tCount; ++i) {
                    if (++reads > kMaxTexHeaderReads) { incomplete = true; return; }
                    if (remaining < 64) { valid = false; break; }
                    if (!r.Read(at, chunk, 64)) { incomplete = true; return; }
                    const unsigned cSize = LE(chunk + 4);
                    const unsigned sSize = LE(chunk + 16);
                    if (LE(chunk) != 21 || cSize < 52 || cSize > remaining - 12 ||
                        LE(chunk + 12) != 1 || sSize < 40 || sSize > cSize - 12 ||
                        (LE(chunk + 24) != 8 && LE(chunk + 24) != 9)) {
                        valid = false;
                        break;
                    }
                    char texName[32];
                    if (Key(texName, (const char *)chunk + 32, 32) && strlen(texName) >= 6) {
                        for (int t = 0; t < count; ++t) {
                            if (strcmp(targets[t].texture, texName) == 0) {
                                matched[t] = true;
                                break;
                            }
                        }
                    }
                    const unsigned advance = cSize + 12;
                    if (advance < 64 || advance > remaining) { valid = false; break; }
                    remaining -= advance;
                    at += advance;
                }
                if (!valid) continue;
                for (int t = 0; t < count; ++t) {
                    if (!matched[t]) continue;
                    if (targets[t].state == kUnseen) {
                        targets[t].state = kUnique;
                        memcpy(targets[t].dictionary, dictName, sizeof(dictName));
                    } else if (targets[t].state == kUnique && strcmp(targets[t].dictionary, dictName) != 0) {
                        targets[t].state = kAmbiguous;
                        targets[t].dictionary[0] = 0;
                    }
                }
            }
        }
    }

private:
    Target targets[kMaxTargets];
    int count;
    bool incomplete;
    unsigned reads;

    static unsigned LE(const unsigned char *p) {
        return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
    }

    static bool Key(char *out, const char *in, int cap) {
        if (!in) return false;
        for (int i = 0; i < cap; ++i) {
            unsigned char c = (unsigned char)in[i];
            if (c == 0) { out[i] = 0; return i > 0; }
            if (c < 32 || c == '/' || c == '\\' || c == ':') return false;
            out[i] = c >= 'A' && c <= 'Z' ? (char)(c + 32) : (char)c;
        }
        return false;
    }
};

// EOL 74 P03: Two-phase runtime texture recovery coordinator wired directly into cdstream_linux.cpp.
// Phase 1 runs the full PortTextureCatalog across all active IMG archives on a background thread.
// If Phase 1 overflows (>65,536 unique textures or >262,144 reads) or encounters a partial/corrupt archive,
// Phase 2 automatically activates bounded targeted batches (PortTargetedTextureScanner, <=64 targets/batch)
// with deduplicated queueing, bounded negative caching invalidated on archive/profile Reset, and generation checks.
class PortTextureRecoveryCoordinator
{
public:
    enum Mode {
        kModeIdle = 0,
        kModeFullIndexing = 1,
        kModeFullReady = 2,
        kModeTargetedReady = 3,
        kModeTargetedIndexing = 4,
        kModeDisabled = 5
    };

    enum JobKind {
        kJobNone = 0,
        kJobFull = 1,
        kJobTargeted = 2
    };

    enum {
        kMaxQueuedTargets = 128,
        kMaxCacheEntries = 512
    };

    PortTextureRecoveryCoordinator() {
        m_generation = 1;
        ResetInternal(false);
    }

    // Invalidates generation, clears full index, targeted queue, and negative cache (safe on archive/profile change).
    void Reset() {
        ++m_generation;
        ResetInternal(true);
    }

    void RequestFullScan() {
        if (m_mode == kModeIdle)
            m_fullWanted = true;
    }

    unsigned Generation() const { return m_generation; }
    Mode CurrentMode() const { return m_mode; }
    JobKind ActiveJobKind() const { return m_activeJob; }
    bool FullCatalogComplete() const { return m_catalog.IsComplete(); }
    size_t FullCatalogSize() const { return m_catalog.Size(); }
    unsigned FullCatalogReads() const { return m_catalog.ReadCount(); }
    unsigned TargetedBatchesCompleted() const { return m_targetedBatchesCompleted; }
    unsigned TargetedLastReads() const { return m_scanner.ReadCount(); }
    int TargetedLastCount() const { return m_scanner.TargetCount(); }
    bool TargetedLastComplete() const { return m_scanner.IsComplete(); }
    int QueuedTargetCount() const { return m_queueCount; }
    int CacheEntryCount() const { return m_cacheCount; }

    // Game-thread query: returns true when resolved (*outOwner is unique dict name or NULL if absent/ambiguous);
    // returns false while a Phase 1 or Phase 2 background scan is pending for this texture.
    bool QueryOwner(const char *texture, const char **outOwner) {
        if (outOwner) *outOwner = NULL;
        char norm[32];
        if (!NormalizeKey(norm, texture, 32) || strlen(norm) < 6)
            return true;

        if (m_mode == kModeDisabled)
            return true;

        if (m_mode == kModeFullReady) {
            if (outOwner) *outOwner = m_catalog.Owner(norm);
            return true;
        }

        if (m_mode == kModeIdle) {
            m_fullWanted = true;
            EnqueueTarget(norm);
            return false;
        }

        if (m_mode == kModeFullIndexing) {
            EnqueueTarget(norm);
            return false;
        }

        // Phase 2: kModeTargetedReady or kModeTargetedIndexing.
        int cacheIdx = FindCache(norm);
        if (cacheIdx >= 0) {
            if (outOwner)
                *outOwner = m_cache[cacheIdx].dictionary[0] ? m_cache[cacheIdx].dictionary : NULL;
            return true;
        }

        if (IsInActiveBatch(norm))
            return false;

        if (EnqueueTarget(norm))
            return false;

        // Queue saturated (128 simultaneous unresolved distinct names): fail closed without spinning.
        return true;
    }

    // Game-thread check: prepares the next background job (Phase 1 full scan or Phase 2 targeted batch).
    // Returns kJobNone if nothing should be launched now.
    JobKind PrepareNextJob(unsigned *outJobGen) {
        if (m_activeJob != kJobNone || m_mode == kModeDisabled)
            return kJobNone;

        if (m_mode == kModeIdle && m_fullWanted) {
            m_catalog.Clear();
            m_mode = kModeFullIndexing;
            m_activeJob = kJobFull;
            m_activeJobGen = m_generation;
            if (outJobGen) *outJobGen = m_activeJobGen;
            return kJobFull;
        }

        if (m_mode == kModeTargetedReady && m_queueCount > 0) {
            m_scanner.Clear();
            int moved = 0;
            while (moved < m_queueCount && moved < PortTargetedTextureScanner::kMaxTargets) {
                m_scanner.AddTarget(m_queue[moved]);
                ++moved;
            }
            if (moved > 0) {
                for (int i = moved; i < m_queueCount; ++i)
                    memcpy(m_queue[i - moved], m_queue[i], sizeof(m_queue[0]));
                m_queueCount -= moved;
            }
            if (m_scanner.TargetCount() == 0)
                return kJobNone;
            m_mode = kModeTargetedIndexing;
            m_activeJob = kJobTargeted;
            m_activeJobGen = m_generation;
            if (outJobGen) *outJobGen = m_activeJobGen;
            return kJobTargeted;
        }

        return kJobNone;
    }

    // Worker-thread methods (called ONLY while worker owns m_catalog / m_scanner).
    template<class Reader> void WorkerScanReader(Reader &r) {
        if (m_activeJob == kJobFull)
            m_catalog.Scan(r);
        else if (m_activeJob == kJobTargeted)
            m_scanner.Scan(r);
    }

    void WorkerMarkIncomplete() {
        if (m_activeJob == kJobFull)
            m_catalog.MarkIncomplete();
        else if (m_activeJob == kJobTargeted)
            m_scanner.MarkIncomplete();
    }

    void WorkerFinish() {
        if (m_activeJob == kJobFull)
            m_catalog.Finish();
    }

    // Game-thread notification if spawning the background worker failed (e.g. pthread_create != 0).
    void OnWorkerStartFailed() {
        m_activeJob = kJobNone;
        m_fullWanted = false;
        m_catalog.Clear();
        m_scanner.Clear();
        m_queueCount = 0;
        m_mode = kModeDisabled;
    }

    // Game-thread completion after worker thread has been joined.
    // Returns true if new owner resolutions are ready for PortMaterialRecoveryEngine::ResolveIndexed().
    bool OnWorkerFinished(unsigned finishedGen, bool wasCancelled) {
        const JobKind kind = m_activeJob;
        m_activeJob = kJobNone;
        if (kind == kJobNone)
            return false;

        if (wasCancelled || finishedGen != m_generation) {
            m_catalog.Clear();
            m_scanner.Clear();
            if (m_mode == kModeFullIndexing)
                m_mode = kModeIdle;
            else if (m_mode == kModeTargetedIndexing)
                m_mode = kModeTargetedReady;
            return false;
        }

        if (kind == kJobFull) {
            m_fullWanted = false;
            if (m_catalog.IsComplete()) {
                m_queueCount = 0;
                m_mode = kModeFullReady;
                return true;
            }
            // Full catalog overflowed or hit an unreadable archive: switch to Phase 2 targeted fallback!
            // If overflow caused incompleteness (not a fatal missing archive), targeted scan can still prove uniqueness
            // across all archives in O(1) RAM.
            m_mode = kModeTargetedReady;
            return m_queueCount == 0;
        }

        if (kind == kJobTargeted) {
            ++m_targetedBatchesCompleted;
            const int n = m_scanner.TargetCount();
            const bool complete = m_scanner.IsComplete();
            for (int i = 0; i < n; ++i) {
                const char *tex = m_scanner.TargetName(i);
                const char *dict = complete ? m_scanner.TargetDictionary(i) : NULL;
                StoreCache(tex, dict);
            }
            m_mode = kModeTargetedReady;
            return true;
        }

        return false;
    }

private:
    struct CacheEntry {
        char texture[32];
        char dictionary[24]; // "" means negative / ambiguous / incomplete-refused
    };

    PortTextureCatalog m_catalog;
    PortTargetedTextureScanner m_scanner;
    Mode m_mode;
    JobKind m_activeJob;
    unsigned m_generation;
    unsigned m_activeJobGen;
    bool m_fullWanted;
    unsigned m_targetedBatchesCompleted;
    char m_queue[kMaxQueuedTargets][32];
    int m_queueCount;
    CacheEntry m_cache[kMaxCacheEntries];
    int m_cacheCount;
    int m_cacheNextEvict;

    void ResetInternal(bool clearContainers) {
        if (clearContainers) {
            m_catalog.Clear();
            m_scanner.Clear();
        }
        m_mode = kModeIdle;
        m_activeJob = kJobNone;
        m_activeJobGen = 0;
        m_fullWanted = false;
        m_targetedBatchesCompleted = 0;
        m_queueCount = 0;
        m_cacheCount = 0;
        m_cacheNextEvict = 0;
    }

    static bool NormalizeKey(char *out, const char *in, int cap) {
        if (!in) return false;
        for (int i = 0; i < cap; ++i) {
            unsigned char c = (unsigned char)in[i];
            if (c == 0) { out[i] = 0; return i > 0; }
            if (c < 32 || c == '/' || c == '\\' || c == ':') return false;
            out[i] = c >= 'A' && c <= 'Z' ? (char)(c + 32) : (char)c;
        }
        return false;
    }

    int FindCache(const char *norm) const {
        for (int i = 0; i < m_cacheCount; ++i) {
            if (strcmp(m_cache[i].texture, norm) == 0)
                return i;
        }
        return -1;
    }

    bool IsInActiveBatch(const char *norm) const {
        if (m_activeJob != kJobTargeted)
            return false;
        const int n = m_scanner.TargetCount();
        for (int i = 0; i < n; ++i) {
            const char *t = m_scanner.TargetName(i);
            if (t && strcmp(t, norm) == 0)
                return true;
        }
        return false;
    }

    bool EnqueueTarget(const char *norm) {
        for (int i = 0; i < m_queueCount; ++i) {
            if (strcmp(m_queue[i], norm) == 0)
                return true;
        }
        if (m_queueCount >= kMaxQueuedTargets)
            return false;
        memcpy(m_queue[m_queueCount], norm, 32);
        ++m_queueCount;
        return true;
    }

    void StoreCache(const char *tex, const char *dict) {
        if (!tex || !tex[0])
            return;
        int idx = FindCache(tex);
        if (idx < 0) {
            if (m_cacheCount < kMaxCacheEntries) {
                idx = m_cacheCount++;
            } else {
                idx = m_cacheNextEvict;
                m_cacheNextEvict = (m_cacheNextEvict + 1) % kMaxCacheEntries;
            }
        }
        strncpy(m_cache[idx].texture, tex, sizeof(m_cache[idx].texture) - 1);
        m_cache[idx].texture[sizeof(m_cache[idx].texture) - 1] = '\0';
        if (dict && dict[0]) {
            strncpy(m_cache[idx].dictionary, dict, sizeof(m_cache[idx].dictionary) - 1);
            m_cache[idx].dictionary[sizeof(m_cache[idx].dictionary) - 1] = '\0';
        } else {
            m_cache[idx].dictionary[0] = '\0';
        }
    }
};
