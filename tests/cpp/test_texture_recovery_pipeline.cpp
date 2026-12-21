// EOL 74 P03: End-to-end behavioral tests for complete automatic texture recovery:
// Phase 1 full catalog boundary (65535/65536/65537/100000), archive header/fstat/directory failure completeness,
// Phase 2 runtime PortTextureRecoveryCoordinator -> PortMaterialRecoveryEngine -> TXD request -> load -> assign,
// cancellation, material/model destruction during scan, ambiguous rejection, negative cache invalidation, thread failure.
#include "harness.h"
#include "material_tex_recovery.h"
#include "texture_catalog.h"

#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

namespace
{

void PutLE(unsigned char *p, unsigned v)
{
    p[0] = (unsigned char)(v & 0xffu);
    p[1] = (unsigned char)((v >> 8) & 0xffu);
    p[2] = (unsigned char)((v >> 16) & 0xffu);
    p[3] = (unsigned char)((v >> 24) & 0xffu);
}

// Synthetic in-memory VER2 IMG reader that can hold up to 100,000+ textures without allocating gigabytes of RAM:
// generates valid VER2 header, directory entries, and RW TXD/texture headers on the fly!
struct SyntheticImgReader
{
    unsigned txdCount;
    unsigned texPerTxd;
    unsigned startIdx;
    unsigned long long size;
    const char *prefix;
    const char *specialTxd;
    const char *specialTex;
    bool failHeaderRead;
    bool corruptMagic;
    bool corruptDirCount;
    unsigned headerReadCalls;

    SyntheticImgReader(unsigned txds, unsigned perTxd, unsigned start, const char *pfx,
                       const char *specTxd, const char *specTex)
        : txdCount(txds), texPerTxd(perTxd), startIdx(start), size(0), prefix(pfx),
          specialTxd(specTxd), specialTex(specTex), failHeaderRead(false), corruptMagic(false),
          corruptDirCount(false), headerReadCalls(0)
    {
        unsigned totalTxds = txdCount + (specialTxd ? 1u : 0u);
        unsigned dirSectors = (unsigned)(((uint64_t)8 + (uint64_t)totalTxds * 32ull + 2047ull) / 2048ull);
        unsigned txdSectors = (unsigned)((28u + texPerTxd * 64u + 2047u) / 2048u);
        if (txdSectors == 0) txdSectors = 1;
        size = ((uint64_t)dirSectors + (uint64_t)totalTxds * (uint64_t)txdSectors) * 2048ull;
    }

    bool Read(unsigned long long off, unsigned char *dst, unsigned len)
    {
        if (off == 0)
            ++headerReadCalls;
        if (failHeaderRead && off == 0)
            return false;
        if (off > size || len > size - off)
            return false;
        memset(dst, 0, len);

        unsigned totalTxds = txdCount + (specialTxd ? 1u : 0u);
        unsigned dirSectors = (unsigned)(((uint64_t)8 + (uint64_t)totalTxds * 32ull + 2047ull) / 2048ull);
        unsigned txdSectors = (unsigned)((28u + texPerTxd * 64u + 2047u) / 2048ull);
        if (txdSectors == 0) txdSectors = 1;

        if (off == 0 && len == 8)
        {
            memcpy(dst, corruptMagic ? "BAD!" : "VER2", 4);
            PutLE(dst + 4, corruptDirCount ? 70000u : totalTxds);
            return true;
        }

        // Directory region: 8 .. 8 + 32*totalTxds
        if (off >= 8 && off < 8ull + (uint64_t)totalTxds * 32ull && (off - 8) % 32 == 0 && len % 32 == 0)
        {
            unsigned first = (unsigned)((off - 8) / 32);
            unsigned count = len / 32;
            for (unsigned i = 0; i < count && first + i < totalTxds; ++i)
            {
                unsigned idx = first + i;
                unsigned char *e = dst + i * 32;
                unsigned startSec = dirSectors + idx * txdSectors;
                PutLE(e + 0, startSec);
                PutLE(e + 4, txdSectors);
                char name[24];
                if (specialTxd && idx == txdCount)
                    snprintf(name, sizeof(name), "%s.txd", specialTxd);
                else
                    snprintf(name, sizeof(name), "%s%04u.txd", prefix, idx);
                strncpy((char *)(e + 8), name, 23);
            }
            return true;
        }

        // TXD data region
        uint64_t dataBase = (uint64_t)dirSectors * 2048ull;
        if (off >= dataBase)
        {
            uint64_t rel = off - dataBase;
            uint64_t stride = (uint64_t)txdSectors * 2048ull;
            unsigned idx = (unsigned)(rel / stride);
            unsigned inTxd = (unsigned)(rel % stride);
            if (idx >= totalTxds)
                return false;
            bool isSpecial = (specialTxd != NULL && idx == txdCount);
            unsigned cnt = isSpecial ? 1u : texPerTxd;
            if (inTxd == 0 && len == 28)
            {
                PutLE(dst + 0, 22);
                PutLE(dst + 4, 16u + cnt * 64u);
                PutLE(dst + 12, 1);
                PutLE(dst + 16, 4);
                PutLE(dst + 24, cnt);
                return true;
            }
            if (inTxd >= 28 && (inTxd - 28) % 64 == 0 && len == 64)
            {
                unsigned tIdx = (inTxd - 28) / 64;
                if (tIdx >= cnt)
                    return false;
                PutLE(dst + 0, 21);
                PutLE(dst + 4, 52);
                PutLE(dst + 12, 1);
                PutLE(dst + 16, 40);
                PutLE(dst + 24, 9);
                char tname[32];
                if (isSpecial)
                    snprintf(tname, sizeof(tname), "%s", specialTex);
                else
                    snprintf(tname, sizeof(tname), "%s_t%07u", prefix, startIdx + idx * texPerTxd + tIdx);
                strncpy((char *)(dst + 32), tname, 31);
                return true;
            }
        }
        return false;
    }
};

struct TinyReader
{
    uint64_t size;
    bool Read(uint64_t, unsigned char *, unsigned) { return false; }
};

struct FakeTex { char name[32]; int refs; };
struct FakeTxdSlot { char name[32]; bool loaded; bool hasCd; int requests; std::vector<FakeTex *> texs; };
struct FakeMat { int id; FakeTex *assigned; };

struct PipelineWorld
{
    std::vector<FakeTxdSlot> txds;
    std::vector<std::string> logs;
    PortTextureRecoveryCoordinator coord;

    ~PipelineWorld()
    {
        for (size_t i = 0; i < txds.size(); ++i)
            for (size_t j = 0; j < txds[i].texs.size(); ++j)
                delete txds[i].texs[j];
    }

    int AddTxd(const char *name, bool loaded, bool hasCd)
    {
        FakeTxdSlot s;
        PortMaterialTexCopyStr(s.name, sizeof(s.name), name);
        s.loaded = loaded;
        s.hasCd = hasCd;
        s.requests = 0;
        txds.push_back(s);
        return (int)txds.size() - 1;
    }

    FakeTex *AddTex(int slot, const char *name)
    {
        FakeTex *t = new FakeTex();
        PortMaterialTexCopyStr(t->name, sizeof(t->name), name);
        t->refs = 1;
        txds[(size_t)slot].texs.push_back(t);
        return t;
    }
};

PipelineWorld *gPW = NULL;

const char *PwGetTxdName(int s) { return (gPW && s >= 0 && s < (int)gPW->txds.size()) ? gPW->txds[(size_t)s].name : NULL; }
const char *PwGetModelName(int) { return "test_veg_model"; }
int PwFindTxdSlot(const char *n)
{
    if (!gPW || !n) return -1;
    for (size_t i = 0; i < gPW->txds.size(); ++i)
        if (PortMaterialTexEqIgnoreCase(gPW->txds[i].name, n))
            return (int)i;
    return -1;
}
int PwGetTxdParent(int) { return -1; }
bool PwIsTxdLoaded(int s) { return gPW && s >= 0 && s < (int)gPW->txds.size() && gPW->txds[(size_t)s].loaded; }
bool PwHasTxdCd(int s) { return gPW && s >= 0 && s < (int)gPW->txds.size() && gPW->txds[(size_t)s].hasCd; }
void PwRequestTxd(int s) { if (gPW && s >= 0 && s < (int)gPW->txds.size()) gPW->txds[(size_t)s].requests++; }
void *PwFindTex(int s, const char *name)
{
    if (!PwIsTxdLoaded(s) || !name) return NULL;
    FakeTxdSlot &d = gPW->txds[(size_t)s];
    for (size_t i = 0; i < d.texs.size(); ++i)
        if (PortMaterialTexEqIgnoreCase(d.texs[i]->name, name)) { d.texs[i]->refs++; return d.texs[i]; }
    return NULL;
}
bool PwAssign(void *m, void *t)
{
    if (!m || !t) return false;
    ((FakeMat *)m)->assigned = (FakeTex *)t;
    return true;
}
void PwLog(const char *msg) { if (gPW && msg) gPW->logs.push_back(msg); }
int PwAutoOwner(const char *name)
{
    const char *owner = NULL;
    if (!gPW->coord.QueryOwner(name, &owner))
        return PortMaterialRecoveryEngine::kIndexing;
    return owner ? PwFindTxdSlot(owner) : -1;
}

PortMaterialRecoveryOps MakePwOps()
{
    PortMaterialRecoveryOps ops;
    ops.getTxdName = PwGetTxdName;
    ops.getModelName = PwGetModelName;
    ops.findTxdSlot = PwFindTxdSlot;
    ops.getTxdParent = PwGetTxdParent;
    ops.isTxdLoaded = PwIsTxdLoaded;
    ops.hasTxdCdData = PwHasTxdCd;
    ops.requestTxd = PwRequestTxd;
    ops.findTexInTxdWithAddRef = PwFindTex;
    ops.assignMaterialTex = PwAssign;
    ops.logLine = PwLog;
    ops.autoOwner = PwAutoOwner;
    return ops;
}

std::string ReadPortSrc(const char *rel)
{
    const char *base = getenv("GTAIND_GAME_SRC");
    std::string path = (base && base[0]) ? std::string(base) + "/../port/" + rel : std::string("port/") + rel;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return std::string();
    std::string out;
    char buf[4096];
    size_t n = 0;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        out.append(buf, n);
    fclose(f);
    return out;
}

}  // namespace

int main()
{
    CASE("Reproducer: failed archive header Read / bad magic / truncated size / corrupt dir marks incomplete", "TEX74-01");
    {
        SyntheticImgReader good(1, 2, 0, "ok", "palm_a", "palm_leaf_01");

        // Archive 2 header Read fails
        SyntheticImgReader badHdr(1, 2, 100, "bad", NULL, NULL);
        badHdr.failHeaderRead = true;
        PortTextureCatalog c1;
        c1.Scan(good);
        c1.Scan(badHdr);
        c1.Finish();
        CHECK(!c1.IsComplete());
        CHECK_EQ(c1.Size(), (size_t)0);
        CHECK(c1.Owner("palm_leaf_01") == NULL);

        // Same for PortTargetedTextureScanner
        PortTargetedTextureScanner ts1;
        CHECK(ts1.AddTarget("palm_leaf_01"));
        ts1.Scan(good);
        ts1.Scan(badHdr);
        CHECK(!ts1.IsComplete());
        CHECK(ts1.Owner("palm_leaf_01") == NULL);

        // Truncated <8 bytes archive
        TinyReader tiny;
        tiny.size = 4;
        PortTextureCatalog c2;
        c2.Scan(good);
        c2.Scan(tiny);
        c2.Finish();
        CHECK(!c2.IsComplete());
        CHECK(c2.Owner("palm_leaf_01") == NULL);

        // Bad magic archive
        SyntheticImgReader badMagic(1, 1, 200, "bm", NULL, NULL);
        badMagic.corruptMagic = true;
        PortTextureCatalog c3;
        c3.Scan(good);
        c3.Scan(badMagic);
        c3.Finish();
        CHECK(!c3.IsComplete());

        // Corrupt directory entry count > 65536
        SyntheticImgReader badDir(1, 1, 300, "bd", NULL, NULL);
        badDir.corruptDirCount = true;
        PortTextureCatalog c4;
        c4.Scan(good);
        c4.Scan(badDir);
        c4.Finish();
        CHECK(!c4.IsComplete());
    }

    CASE("Exact full catalog boundary: 65535 OK, 65536 OK, 65537 overflow, 100000 overflow", "TEX74-02");
    {
        // 65535 = 65 * 1000 + 535 -> test via 256*255 + 255 = 65535
        {
            SyntheticImgReader r1(255, 256, 0, "b1", NULL, NULL);     // 65280
            SyntheticImgReader r2(1, 255, 65280, "b1", NULL, NULL);   // +255 = 65535
            PortTextureCatalog cat;
            cat.Scan(r1);
            cat.Scan(r2);
            cat.Finish();
            CHECK(cat.IsComplete());
            CHECK(!cat.IsOverflow());
            CHECK_EQ(cat.Size(), (size_t)65535);
        }
        // 65536 exact
        {
            SyntheticImgReader r1(256, 256, 0, "b2", NULL, NULL);     // 65536
            PortTextureCatalog cat;
            cat.Scan(r1);
            cat.Finish();
            CHECK(cat.IsComplete());
            CHECK(!cat.IsOverflow());
            CHECK_EQ(cat.Size(), (size_t)65536);
        }
        // 65537 overflows -> Size()==0, IsComplete()==false
        {
            SyntheticImgReader r1(256, 256, 0, "b3", "extra_txd", "extra_unique_leaf"); // 65536 + 1 = 65537
            PortTextureCatalog cat;
            cat.Scan(r1);
            cat.Finish();
            CHECK(!cat.IsComplete());
            CHECK(cat.IsOverflow());
            CHECK_EQ(cat.Size(), (size_t)0);
            CHECK(cat.Owner("extra_unique_leaf") == NULL);
        }
        // 100000 entries overflows safely
        {
            SyntheticImgReader r1(400, 250, 0, "b4", "huge_txd", "huge_unique_leaf"); // 100001
            PortTextureCatalog cat;
            cat.Scan(r1);
            cat.Finish();
            CHECK(!cat.IsComplete());
            CHECK(cat.IsOverflow());
            CHECK_EQ(cat.Size(), (size_t)0);
        }
    }

    CASE("End-to-end runtime pipeline: overflow at 65537 -> Phase 2 targeted fallback -> TXD request -> load -> assign", "TEX74-03");
    {
        PipelineWorld pw;
        gPW = &pw;
        int primary = pw.AddTxd("broken_veg", true, true);
        int ownerTxd = pw.AddTxd("palm_hidden", false, true);
        int otherTxd = pw.AddTxd("shared_other", false, true);
        (void)otherTxd;

        SyntheticImgReader arch1(256, 256, 0, "big", "palm_hidden", "hidden_palm_leaf"); // 65537 unique -> overflows Phase 1!
        SyntheticImgReader arch2(1, 1, 900000, "a2", "shared_other", "shared_bark_tex");
        SyntheticImgReader arch3(1, 1, 910000, "a3", "palm_hidden", "shared_bark_tex"); // makes shared_bark_tex ambiguous!

        PortMaterialRecoveryEngine eng;
        PortMaterialRecoveryOps ops = MakePwOps();
        FakeMat matUnique = {1, NULL};
        FakeMat matAmbig = {2, NULL};
        FakeMat matDestroyed = {3, NULL};

        // Missing materials arrive -> Phase 1 full scan queued
        eng.BeginModel(500, primary);
        eng.RecordLastMissing("hidden_palm_leaf", "");
        CHECK(eng.OnMissingMaterial(ops, &matUnique) == NULL);
        eng.RecordLastMissing("shared_bark_tex", "");
        CHECK(eng.OnMissingMaterial(ops, &matAmbig) == NULL);
        eng.RecordLastMissing("hidden_palm_leaf", "");
        CHECK(eng.OnMissingMaterial(ops, &matDestroyed) == NULL);
        eng.EndModel();
        CHECK_EQ(eng.ActivePendingCount(), 3);

        // Phase 1 job launches and overflows
        unsigned gen1 = 0;
        CHECK_EQ((int)pw.coord.PrepareNextJob(&gen1), (int)PortTextureRecoveryCoordinator::kJobFull);
        pw.coord.WorkerScanReader(arch1);
        pw.coord.WorkerScanReader(arch2);
        pw.coord.WorkerScanReader(arch3);
        pw.coord.WorkerFinish();
        pw.coord.OnWorkerFinished(gen1, false);
        CHECK_EQ((int)pw.coord.CurrentMode(), (int)PortTextureRecoveryCoordinator::kModeTargetedReady);
        CHECK(!pw.coord.FullCatalogComplete());

        // Destroy one material while targeted scan is pending
        eng.OnMaterialDestroy(&matDestroyed);
        CHECK_EQ(eng.ActivePendingCount(), 2);

        // Phase 2 targeted job launches automatically with queued targets
        unsigned gen2 = 0;
        CHECK_EQ((int)pw.coord.PrepareNextJob(&gen2), (int)PortTextureRecoveryCoordinator::kJobTargeted);
        CHECK_EQ(pw.coord.TargetedLastCount(), 2);
        pw.coord.WorkerScanReader(arch1);
        pw.coord.WorkerScanReader(arch2);
        pw.coord.WorkerScanReader(arch3);
        pw.coord.WorkerFinish();
        CHECK(pw.coord.OnWorkerFinished(gen2, false));
        CHECK_EQ(pw.coord.TargetedBatchesCompleted(), 1u);

        // ResolveIndexed runs on game thread: requests palm_hidden ONCE, rejects ambiguous shared_bark_tex!
        int cur = 0;
        while (cur >= 0)
            cur = eng.ResolveIndexed(ops, cur);
        CHECK_EQ(pw.txds[(size_t)ownerTxd].requests, 1);
        CHECK_EQ(eng.ActivePendingCount(), 1); // matAmbig retired, matUnique awaiting ownerTxd!

        // Negative cache hit: querying shared_bark_tex again does NOT schedule another targeted scan
        const char *ambOwner = NULL;
        CHECK(pw.coord.QueryOwner("shared_bark_tex", &ambOwner));
        CHECK(ambOwner == NULL);
        unsigned genNone = 0;
        CHECK_EQ((int)pw.coord.PrepareNextJob(&genNone), (int)PortTextureRecoveryCoordinator::kJobNone);

        // Streaming loads ownerTxd -> matUnique gets assigned, destroyed mat stays NULL!
        pw.txds[(size_t)ownerTxd].loaded = true;
        FakeTex *leafTex = pw.AddTex(ownerTxd, "hidden_palm_leaf");
        eng.OnTxdLoaded(ops, ownerTxd);
        CHECK(matUnique.assigned == leafTex);
        CHECK(matAmbig.assigned == NULL);
        CHECK(matDestroyed.assigned == NULL);
        CHECK_EQ(eng.ActivePendingCount(), 0);

        // Reset invalidates negative cache (e.g. mod profile / archive change)
        pw.coord.Reset();
        CHECK_EQ(pw.coord.CacheEntryCount(), 0);
        CHECK_EQ((int)pw.coord.CurrentMode(), (int)PortTextureRecoveryCoordinator::kModeIdle);
        gPW = NULL;
    }

    CASE("Cancel during scan, failed fstat (WorkerMarkIncomplete), and thread start failure", "TEX74-04");
    {
        PortTextureRecoveryCoordinator coord;
        const char *owner = NULL;
        CHECK(!coord.QueryOwner("target_leaf_01", &owner));

        // Cancel Phase 1 mid-scan -> must not enter Ready or publish owners
        unsigned g1 = 0;
        CHECK_EQ((int)coord.PrepareNextJob(&g1), (int)PortTextureRecoveryCoordinator::kJobFull);
        coord.WorkerMarkIncomplete();
        coord.WorkerFinish();
        CHECK(!coord.OnWorkerFinished(g1, true));
        CHECK_EQ((int)coord.CurrentMode(), (int)PortTextureRecoveryCoordinator::kModeIdle);

        // Simulate Phase 1 overflow -> Phase 2 hits fstat failure -> refuses partial owners & caches negative (no loop)
        SyntheticImgReader rOverflow(256, 256, 0, "ov", "good_txd", "target_leaf_01");
        CHECK(!coord.QueryOwner("target_leaf_01", &owner));
        unsigned g2 = 0;
        CHECK_EQ((int)coord.PrepareNextJob(&g2), (int)PortTextureRecoveryCoordinator::kJobFull);
        coord.WorkerScanReader(rOverflow);
        coord.WorkerFinish();
        coord.OnWorkerFinished(g2, false);
        CHECK_EQ((int)coord.CurrentMode(), (int)PortTextureRecoveryCoordinator::kModeTargetedReady);

        unsigned g3 = 0;
        CHECK_EQ((int)coord.PrepareNextJob(&g3), (int)PortTextureRecoveryCoordinator::kJobTargeted);
        coord.WorkerScanReader(rOverflow);
        coord.WorkerMarkIncomplete(); // e.g. archive 2 fstat failed!
        coord.WorkerFinish();
        CHECK(coord.OnWorkerFinished(g3, false));
        CHECK(coord.QueryOwner("target_leaf_01", &owner));
        CHECK(owner == NULL); // refused partial owner!
        unsigned g4 = 0;
        CHECK_EQ((int)coord.PrepareNextJob(&g4), (int)PortTextureRecoveryCoordinator::kJobNone); // no spin loop!

        // Thread start failure degrades safely to disabled
        coord.Reset();
        CHECK(!coord.QueryOwner("target_leaf_02", &owner));
        unsigned g5 = 0;
        CHECK_EQ((int)coord.PrepareNextJob(&g5), (int)PortTextureRecoveryCoordinator::kJobFull);
        coord.OnWorkerStartFailed();
        CHECK_EQ((int)coord.CurrentMode(), (int)PortTextureRecoveryCoordinator::kModeDisabled);
        CHECK(coord.QueryOwner("target_leaf_02", &owner));
        CHECK(owner == NULL);
    }

    CASE("Production wiring: cdstream_linux.cpp uses PortTextureRecoveryCoordinator and marks fstat fail incomplete", "TEX74-05");
    {
        const std::string cds = ReadPortSrc("linux/platform/cdstream_linux.cpp");
        const std::string cat = ReadPortSrc("linux/platform/texture_catalog.h");
        CHECK(cds.find("PortTextureRecoveryCoordinator") != std::string::npos);
        CHECK(cds.find("WorkerMarkIncomplete") != std::string::npos);
        CHECK(cds.find("PrepareNextJob") != std::string::npos);
        CHECK(cds.find("OnWorkerFinished") != std::string::npos);
        CHECK(cat.find("if (r.size < 8 || !r.Read(0, header, 8)) { incomplete = true; return; }") != std::string::npos);
    }

    return gtaind_test::Finish("texture_recovery_pipeline");
}
