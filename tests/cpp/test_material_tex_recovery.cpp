// Build 70 hotfix: host behavioral & wiring tests for material_tex_recovery.h (missing vegetation/map textures,
// case-insensitive fallback lookup, delayed recovery on TXD load, lifetime safety, cycle guard, and grass raster guard).
#include "harness.h"
#include "material_tex_recovery.h"
#include "texture_catalog.h"

#include <stdlib.h>
#include <string>
#include <vector>

namespace
{

struct P07MemReader
{
    std::vector<unsigned char> data;
    unsigned long long size;
    bool Read(unsigned long long off, unsigned char *dst, unsigned len)
    {
        if (off > size || len > size - off)
            return false;
        memcpy(dst, &data[(size_t)off], len);
        return true;
    }
};

struct P07ImgBuilder
{
    static void PutLE(unsigned char *p, unsigned v)
    {
        p[0] = (unsigned char)(v & 0xffu);
        p[1] = (unsigned char)((v >> 8) & 0xffu);
        p[2] = (unsigned char)((v >> 16) & 0xffu);
        p[3] = (unsigned char)((v >> 24) & 0xffu);
    }
    static P07MemReader Build(const char *txdName, const char *const *texNames, int texCount)
    {
        std::vector<unsigned char> txd(28 + (size_t)texCount * 64, 0);
        PutLE(&txd[0], 22);
        PutLE(&txd[4], (unsigned)(16 + texCount * 64));
        PutLE(&txd[12], 1);
        PutLE(&txd[16], 4);
        PutLE(&txd[24], (unsigned)texCount);
        for (int i = 0; i < texCount; ++i)
        {
            unsigned char *c = &txd[28 + (size_t)i * 64];
            PutLE(c + 0, 21);
            PutLE(c + 4, 52);
            PutLE(c + 12, 1);
            PutLE(c + 16, 40);
            PutLE(c + 24, 9);
            strncpy((char *)(c + 32), texNames[i], 31);
        }
        unsigned sectors = (unsigned)((txd.size() + 2047) / 2048);
        P07MemReader r;
        r.data.assign(2048 + (size_t)sectors * 2048, 0);
        memcpy(&r.data[0], "VER2", 4);
        PutLE(&r.data[4], 1);
        PutLE(&r.data[8], 1);
        PutLE(&r.data[12], sectors);
        strncpy((char *)&r.data[16], txdName, 23);
        memcpy(&r.data[2048], &txd[0], txd.size());
        r.size = r.data.size();
        return r;
    }
};

enum
{
    kMaxFakeTxds = 32,
    kMaxFakeModels = 1024
};

struct FakeTexture
{
    char name[32];
    int refCount;
};

struct FakeTxd
{
    char name[32];
    int parentId;
    bool loaded;
    bool hasCdData;
    int requestCount;
    std::vector<FakeTexture *> textures;
};

struct FakeMaterial
{
    int id;
    FakeTexture *assigned;
    int assignCount;
};

struct FakeWorld
{
    FakeTxd txds[kMaxFakeTxds];
    int txdCount;
    const char *modelNames[kMaxFakeModels];
    std::vector<std::string> logs;

    FakeWorld() : txdCount(0)
    {
        for (int i = 0; i < kMaxFakeTxds; ++i)
        {
            txds[i].name[0] = '\0';
            txds[i].parentId = -1;
            txds[i].loaded = false;
            txds[i].hasCdData = false;
            txds[i].requestCount = 0;
        }
        for (int i = 0; i < kMaxFakeModels; ++i)
            modelNames[i] = NULL;
    }

    ~FakeWorld()
    {
        for (int i = 0; i < txdCount; ++i)
        {
            for (size_t j = 0; j < txds[i].textures.size(); ++j)
                delete txds[i].textures[j];
        }
    }

    int AddTxd(const char *name, bool loaded, bool hasCd)
    {
        int id = txdCount++;
        PortMaterialTexCopyStr(txds[id].name, sizeof(txds[id].name), name);
        txds[id].loaded = loaded;
        txds[id].hasCdData = hasCd;
        return id;
    }

    FakeTexture *AddTexture(int txdSlot, const char *texName)
    {
        FakeTexture *t = new FakeTexture();
        PortMaterialTexCopyStr(t->name, sizeof(t->name), texName);
        t->refCount = 1;
        txds[txdSlot].textures.push_back(t);
        return t;
    }
};

FakeWorld *gWorld = NULL;

const char *MockGetTxdName(int txdSlot)
{
    if (!gWorld || txdSlot < 0 || txdSlot >= gWorld->txdCount)
        return NULL;
    return gWorld->txds[txdSlot].name;
}

const char *MockGetModelName(int modelId)
{
    if (!gWorld || modelId < 0 || modelId >= kMaxFakeModels)
        return NULL;
    return gWorld->modelNames[modelId];
}

int MockFindTxdSlot(const char *name)
{
    if (!gWorld || !name)
        return -1;
    for (int i = 0; i < gWorld->txdCount; ++i)
    {
        if (PortMaterialTexEqIgnoreCase(gWorld->txds[i].name, name))
            return i;
    }
    return -1;
}

int MockGetTxdParent(int txdSlot)
{
    if (!gWorld || txdSlot < 0 || txdSlot >= gWorld->txdCount)
        return -1;
    return gWorld->txds[txdSlot].parentId;
}

bool MockIsTxdLoaded(int txdSlot)
{
    if (!gWorld || txdSlot < 0 || txdSlot >= gWorld->txdCount)
        return false;
    return gWorld->txds[txdSlot].loaded;
}

bool MockHasTxdCdData(int txdSlot)
{
    if (!gWorld || txdSlot < 0 || txdSlot >= gWorld->txdCount)
        return false;
    return gWorld->txds[txdSlot].hasCdData;
}

void MockRequestTxd(int txdSlot)
{
    if (!gWorld || txdSlot < 0 || txdSlot >= gWorld->txdCount)
        return;
    gWorld->txds[txdSlot].requestCount++;
}

void *MockFindTexWithAddRef(int txdSlot, const char *texName)
{
    if (!gWorld || !MockIsTxdLoaded(txdSlot) || !texName)
        return NULL;
    FakeTxd &d = gWorld->txds[txdSlot];
    for (size_t i = 0; i < d.textures.size(); ++i)
    {
        if (PortMaterialTexEqIgnoreCase(d.textures[i]->name, texName))
        {
            d.textures[i]->refCount++;
            return d.textures[i];
        }
    }
    return NULL;
}

bool MockAssignMaterialTex(void *materialPtr, void *texturePtr)
{
    if (!materialPtr || !texturePtr)
        return false;
    FakeMaterial *m = (FakeMaterial *)materialPtr;
    FakeTexture *t = (FakeTexture *)texturePtr;
    // Mirrors GameAssignMaterialTex: +1 for material ownership, -1 to consume FindWithAddRef's temp ref -> net +1.
    t->refCount++;
    t->refCount--;
    m->assigned = t;
    m->assignCount++;
    return true;
}

void MockLogLine(const char *msg)
{
    if (gWorld && msg)
        gWorld->logs.push_back(msg);
}

PortMaterialRecoveryOps MockOps()
{
    PortMaterialRecoveryOps ops;
    ops.getTxdName = MockGetTxdName;
    ops.getModelName = MockGetModelName;
    ops.findTxdSlot = MockFindTxdSlot;
    ops.getTxdParent = MockGetTxdParent;
    ops.isTxdLoaded = MockIsTxdLoaded;
    ops.hasTxdCdData = MockHasTxdCdData;
    ops.requestTxd = MockRequestTxd;
    ops.findTexInTxdWithAddRef = MockFindTexWithAddRef;
    ops.assignMaterialTex = MockAssignMaterialTex;
    ops.logLine = MockLogLine;
    return ops;
}

std::string ReadGameFile(const char *relPath)
{
    const char *base = getenv("GTAIND_GAME_SRC");
    std::string path = (base && base[0]) ? std::string(base) + "/" + relPath : std::string("src/") + relPath;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return std::string();
    std::string out;
    char buf[4096];
    size_t n = 0;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        out.append(buf, n);
    fclose(f);
    return out;
}

}  // namespace

struct ImgReader {
    unsigned char bytes[4096];
    uint64_t size;
    bool Read(uint64_t offset,unsigned char *out,unsigned count) {
        if (offset>size || count>size-offset) return false;
        memcpy(out,bytes+(size_t)offset,count);
        return true;
    }
    ImgReader(const char *dictionary,const char *texture) : size(sizeof(bytes)) {
        memset(bytes,0,sizeof(bytes));
        memcpy(bytes,"VER2",4); bytes[4]=1;
        bytes[8]=1; bytes[12]=1;
        strcpy((char*)bytes+16,dictionary);
        unsigned char *txd=bytes+2048;
        txd[0]=22;txd[4]=132;txd[12]=1;txd[16]=4;txd[24]=1;
        unsigned char *native=txd+28;
        native[0]=21;native[4]=104;native[12]=1;native[16]=92;native[24]=9;
        strcpy((char*)native+32,texture);
    }
};
static int indexedSlot;
static int AutoOwner(const char *) { return indexedSlot; }

int main()
{
    CASE("Auto index bounds, ambiguous ownership and case folding","MAT-INDEX");
    {
        PortTextureCatalog cat;
        ImgReader a("Forest.TXD","Bark_special"), b("city.txd","bark_special"), shortName("ped.txd","hand");
        cat.Scan(a);
        cat.Scan(shortName);
        cat.Finish();
        CHECK(cat.Owner("hand")==NULL);
        const char *result=cat.Owner("bark_SPECIAL");
        CHECK(result && !strcmp(result,"forest"));
        cat.Scan(b); cat.Finish();
        CHECK(cat.Owner("BARK_SPECIAL")==NULL);
        cat.Clear();
        a.size=2058;
        cat.Scan(a);
        b.bytes[2048+28+7]=0xff;
        cat.Scan(b);
        cat.Finish();
        CHECK_EQ(cat.Size(),(size_t)0);
    }
    CASE("Index finishes after load and destroyed materials cannot be assigned", "MAT-ASYNC");
    {
        FakeWorld w;
        gWorld=&w;
        int primary=w.AddTxd("tropical",true,true);
        int fallback=w.AddTxd("extra",false,true);
        PortMaterialRecoveryEngine eng;
        PortMaterialRecoveryOps ops=MockOps();
        ops.autoOwner=AutoOwner;
        indexedSlot=-2;
        FakeMaterial mat[2]={{1,NULL,0},{2,NULL,0}};
        eng.BeginModel(64,primary);
        for(int i=0;i<2;++i) {
            eng.RecordLastMissing("green_leaf","");
            CHECK(eng.OnMissingMaterial(ops,&mat[i])==NULL);
        }
        eng.EndModel();
        CHECK_EQ(eng.ActivePendingCount(),2);
        CHECK_EQ(eng.ResolveIndexed(ops,0),0);
        eng.OnMaterialDestroy(&mat[0]);
        indexedSlot=fallback;
        eng.ResolveIndexed(ops,0);
        CHECK(eng.AwaitingTxd(fallback));
        w.txds[fallback].loaded=true;
        FakeTexture *leaf=w.AddTexture(fallback,"GREEN_LEAF");
        eng.OnTxdLoaded(ops,fallback);
        CHECK(!mat[0].assigned && mat[1].assigned==leaf && mat[1].assignCount==1);
        CHECK_EQ(eng.ActivePendingCount(),0);
        eng.BeginModel(65,primary);
        eng.RecordLastMissing("green_leaf","");
        CHECK(eng.OnMissingMaterial(ops,&mat[0])==leaf);
        eng.EndModel();
        gWorld=NULL;
    }
    CASE("IDE generic can use the exact model dictionary even for a short texture name","MAT-HAND");
    {
        FakeWorld w;
        gWorld=&w;
        int base=w.AddTxd("generic",true,true);
        int hand=w.AddTxd("shandl",true,true);
        w.modelNames[394]="SHANDL";
        FakeTexture *blue=w.AddTexture(hand,"blue2");
        FakeMaterial mat={1,NULL,0};
        PortMaterialRecoveryEngine eng;
        eng.BeginModel(394,base);
        eng.RecordLastMissing("blue2","");
        CHECK(eng.OnMissingMaterial(MockOps(),&mat)==blue);
        eng.EndModel();
        gWorld=NULL;
    }
    CASE("EI scrub recovers all three materials without replacing a working primary", "MAT-748");
    {
        FakeWorld w;
        gWorld = &w;
        int rock = w.AddTxd("GTAROCK_DESERTS", true, true);
        int backup = w.AddTxd("badlands", false, true);
        const char *names[] = {"bsor_des_bush_01", "trees_list_09", "trees_bark_05"};
        FakeMaterial mat[3] = {{1,NULL,0},{2,NULL,0},{3,NULL,0}};
        FakeTexture *expected[3];
        PortMaterialRecoveryEngine eng;
        PortMaterialRecoveryOps ops = MockOps();
        eng.BeginModel(748, rock);
        for (int i=0;i<3;++i)
        {
            expected[i] = w.AddTexture(backup,names[i]);
            eng.RecordLastMissing(names[i], "");
            CHECK(eng.OnMissingMaterial(ops,&mat[i]) == NULL);
        }
        CHECK(eng.AwaitingTxd(backup));
        CHECK(!eng.AwaitingTxd(rock));
        w.txds[backup].loaded = true;
        eng.OnTxdLoaded(ops,backup);
        for (int i=0;i<3;++i)
            CHECK(mat[i].assigned == expected[i]);
        CHECK(!eng.AwaitingTxd(backup));
        CHECK_EQ(eng.ActivePendingCount(),0);
        FakeTexture *original = w.AddTexture(rock,names[0]);
        eng.RecordLastMissing(names[0], "");
        CHECK(eng.OnMissingMaterial(ops,&mat[0]) == original);
        eng.EndModel();
        gWorld = NULL;
    }
    CASE("Override missing the bush tries the next dictionary; removed material cancels the dependency", "MAT-748b");
    {
        FakeWorld w;
        gWorld = &w;
        int rock = w.AddTxd("gtarock_deserts", true, true);
        int backup = w.AddTxd("badlands", false, true);
        int desert = w.AddTxd("gta_procdesert", false, true);
        PortMaterialRecoveryEngine eng;
        PortMaterialRecoveryOps ops = MockOps();
        FakeMaterial mat = {1,NULL,0};
        eng.BeginModel(748,rock);
        eng.RecordLastMissing("bsor_des_bush_01","");
        CHECK(eng.OnMissingMaterial(ops,&mat)==NULL);
        eng.EndModel();
        w.txds[backup].loaded=true;
        eng.OnTxdLoaded(ops,backup);
        CHECK(!eng.AwaitingTxd(backup) && eng.AwaitingTxd(desert));
        CHECK_EQ(w.txds[desert].requestCount,1);
        eng.OnMaterialDestroy(&mat);
        CHECK(!eng.AwaitingTxd(desert));
        w.txds[desert].loaded=true;
        w.AddTexture(desert,"bsor_des_bush_01");
        eng.OnTxdLoaded(ops,desert);
        CHECK(mat.assigned==NULL);
        gWorld = NULL;
    }

    CASE("Immediate case-insensitive fallback resolution for veg_fuzzyplant -> gta_procflowers", "MAT-01");
    {
        FakeWorld w;
        gWorld = &w;
        int fuzzy = w.AddTxd("veg_fuzzyplant", true, true);
        int flowers = w.AddTxd("GTA_ProcFlowers", true, true);
        FakeTexture *star = w.AddTexture(flowers, "StarFlower1");
        w.modelNames[875] = "veg_procfpatch01";

        PortMaterialRecoveryEngine eng;
        PortMaterialRecoveryOps ops = MockOps();
        FakeMaterial mat = {1, NULL, 0};

        eng.BeginModel(875, fuzzy);
        eng.RecordLastMissing("starflower1", "");
        void *resolved = eng.OnMissingMaterial(ops, &mat);
        eng.EndModel();

        CHECK(resolved == star);
        CHECK_EQ(star->refCount, 2);
        CHECK_EQ(eng.ActivePendingCount(), 0);
        CHECK(w.logs.size() == 1);
        CHECK(w.logs[0].find("veg_procfpatch01") != std::string::npos);
        CHECK(w.logs[0].find("resolved_fallback") != std::string::npos);
        gWorld = NULL;
    }

    CASE("Delayed recovery when cedar3_po parent/fallback TXD (tree2prc / bsor_tree_prc) streams later", "MAT-02");
    {
        FakeWorld w;
        gWorld = &w;
        int pine = w.AddTxd("gta_tree_pineprc", true, true);
        int tree2 = w.AddTxd("tree2prc", false, true);  // Not loaded yet!
        w.txds[pine].parentId = tree2;
        w.modelNames[883] = "cedar3_po";

        PortMaterialRecoveryEngine eng;
        PortMaterialRecoveryOps ops = MockOps();
        FakeMaterial mat = {2, NULL, 0};

        eng.BeginModel(883, pine);
        eng.RecordLastMissing("cedarbare", "cedarbarea");
        void *firstTry = eng.OnMissingMaterial(ops, &mat);
        eng.EndModel();

        CHECK(firstTry == NULL);
        CHECK(mat.assigned == NULL);
        CHECK_EQ(w.txds[tree2].requestCount, 1);  // Async TXD request issued
        CHECK_EQ(eng.ActivePendingCount(), 1);
        CHECK(w.logs.size() == 1);
        CHECK(w.logs[0].find("not_in_txd_or_parent_awaiting_fallback") != std::string::npos);

        // Now tree2prc finishes streaming with CEDARBARE inside it
        w.txds[tree2].loaded = true;
        FakeTexture *cedarTex = w.AddTexture(tree2, "CEDARBARE");
        eng.OnTxdLoaded(ops, tree2);

        CHECK(mat.assigned == cedarTex);
        CHECK_EQ(mat.assignCount, 1);
        CHECK_EQ(cedarTex->refCount, 2);
        CHECK_EQ(eng.ActivePendingCount(), 0);
        CHECK(w.logs.size() == 2);
        CHECK(w.logs[1].find("recovered") != std::string::npos);
        CHECK(w.logs[1].find("from_txd=tree2prc") != std::string::npos);
        gWorld = NULL;
    }

    CASE("Unrelated TXDs do NOT steal tree/flower textures blindly", "MAT-03");
    {
        FakeWorld w;
        gWorld = &w;
        int wall = w.AddTxd("generic_wall", true, true);
        int flowers = w.AddTxd("gta_procflowers", true, true);
        w.AddTexture(flowers, "starflower1");
        w.modelNames[900] = "wall_mesh";

        PortMaterialRecoveryEngine eng;
        PortMaterialRecoveryOps ops = MockOps();
        FakeMaterial mat = {3, NULL, 0};

        eng.BeginModel(900, wall);
        eng.RecordLastMissing("starflower1", "");
        void *resolved = eng.OnMissingMaterial(ops, &mat);
        eng.EndModel();

        CHECK(resolved == NULL);
        CHECK_EQ(eng.ActivePendingCount(), 0);
        CHECK(w.logs.size() == 1);
        CHECK(w.logs[0].find("not_in_txd_or_fallback") != std::string::npos);
        gWorld = NULL;
    }

    CASE("OnMaterialDestroy and OnModelRemoved prevent dangling RpMaterial recovery", "MAT-04");
    {
        FakeWorld w;
        gWorld = &w;
        int t3 = w.AddTxd("tree3prc", true, true);
        int pine = w.AddTxd("gta_tree_pineprc", false, true);
        w.modelNames[700] = "pine_tree";
        w.modelNames[701] = "other_tree";

        PortMaterialRecoveryEngine eng;
        PortMaterialRecoveryOps ops = MockOps();
        FakeMaterial mDestroy = {4, NULL, 0};
        FakeMaterial mUnloadedModel = {5, NULL, 0};

        eng.BeginModel(700, t3);
        eng.RecordLastMissing("bthuja1", "");
        CHECK(eng.OnMissingMaterial(ops, &mDestroy) == NULL);
        eng.EndModel();

        eng.BeginModel(701, t3);
        eng.RecordLastMissing("bzelka1", "");
        CHECK(eng.OnMissingMaterial(ops, &mUnloadedModel) == NULL);
        eng.EndModel();

        CHECK_EQ(eng.ActivePendingCount(), 2);
        eng.OnMaterialDestroy(&mDestroy);
        CHECK_EQ(eng.ActivePendingCount(), 1);
        eng.OnModelRemoved(701);
        CHECK_EQ(eng.ActivePendingCount(), 0);

        w.txds[pine].loaded = true;
        w.AddTexture(pine, "bthuja1");
        w.AddTexture(pine, "bzelka1");
        eng.OnTxdLoaded(ops, pine);

        CHECK(mDestroy.assigned == NULL);
        CHECK(mUnloadedModel.assigned == NULL);
        gWorld = NULL;
    }

    CASE("TXDP cycle prevention and depth-2 chain allowance", "MAT-05");
    {
        FakeWorld w;
        gWorld = &w;
        int a = w.AddTxd("gta_potplants", false, true);
        int b = w.AddTxd("gta_tree_palm", false, true);
        int c = w.AddTxd("gta_tree_bevhills", false, true);
        // Valid 2-hop chain: a -> b -> c
        w.txds[a].parentId = b;
        w.txds[b].parentId = c;

        CHECK(!PortTxdChainCreatesCycle(a, b, MockGetTxdParent, 16));
        // Closing c -> a creates a cycle c -> a -> b -> c
        CHECK(PortTxdChainCreatesCycle(c, a, MockGetTxdParent, 16));
        // Self-cycle b -> b
        CHECK(PortTxdChainCreatesCycle(b, b, MockGetTxdParent, 16));
        gWorld = NULL;
    }

    CASE("Grass null texture / null raster guard & deduplicated diagnostic budget", "MAT-06");
    {
        CHECK(!PortGrassShouldRender(false, false));
        CHECK(!PortGrassShouldRender(true, false));
        CHECK(PortGrassShouldRender(true, true));

        FakeWorld w;
        gWorld = &w;
        int wall = w.AddTxd("test_txd", true, true);
        PortMaterialRecoveryEngine eng;
        PortMaterialRecoveryOps ops = MockOps();
        FakeMaterial mat = {6, NULL, 0};

        // Repeated identical misses only emit 1 diagnostic line
        for (int r = 0; r < 5; ++r)
        {
            eng.BeginModel(100, wall);
            eng.RecordLastMissing("missing_leaf", "missing_leafa");
            eng.OnMissingMaterial(ops, &mat);
            eng.EndModel();
        }
        CHECK_EQ((int)w.logs.size(), 1);
        CHECK_EQ(eng.UniqueLogCount(), 1);

        eng.NoteGrassMissing(ops, "txgrass0_0", "grass_texture_missing");
        eng.NoteGrassMissing(ops, "txgrass0_0", "grass_texture_missing");
        CHECK_EQ((int)w.logs.size(), 2);
        CHECK_EQ(eng.UniqueLogCount(), 2);
        gWorld = NULL;
    }

    CASE("Production game src/ wiring contract under PLATFORM_LINUX", "MAT-07");
    {
        const std::string babintex = ReadGameFile("RenderWare/src/babintex.c");
        const std::string bamateri = ReadGameFile("RenderWare/world/bamateri.c");
        const std::string txdstore = ReadGameFile("Game/RwStuff/TxdStore.cpp");
        const std::string streaming = ReadGameFile("Game/Renderer/streaming.cpp");
        const std::string fileloader = ReadGameFile("Game/Core/FileLoader_overlay.cpp");
        const std::string plants = ReadGameFile("Game/Pipes/PC_PlantsMgr_overlay.cpp");
        const std::string grass = ReadGameFile("Game/Pipes/PC_GrassRenderer.cpp");

        CHECK(babintex.find("PortMaterialTexRecordLastMissing") != std::string::npos);
        CHECK(bamateri.find("PortMaterialTexOnMissing") != std::string::npos);
        CHECK(bamateri.find("PortMaterialTexOnMaterialDestroy") != std::string::npos);
        CHECK(txdstore.find("PortMaterialTexOnTxdLoaded") != std::string::npos);
        CHECK(txdstore.find("PortMaterialTexOnTxdRegistered") != std::string::npos);
        CHECK(txdstore.find("PortTxdWouldCycle") != std::string::npos);
        CHECK(streaming.find("PortMaterialTexBeginModel") != std::string::npos);
        CHECK(streaming.find("PortMaterialTexOnModelRemoved") != std::string::npos);
        CHECK(fileloader.find("PortApplyVegTxdParentFallbacks") != std::string::npos);
        CHECK(fileloader.find("PortMaterialTexNoteModelName") != std::string::npos);
        CHECK(plants.find("PortMaterialTexNoteGrassMissing") != std::string::npos);
        CHECK(grass.find("PortGrassShouldRender") != std::string::npos);
    }

    CASE("P07 catalog incremental compaction, strict overflow rejection, targeted fallback & request dedup", "MAT-P07");
    {
        // 1. Request deduplication: two materials awaiting the same unstreamed TXD only trigger 1 requestTxd
        FakeWorld w;
        gWorld = &w;
        int pine = w.AddTxd("gta_tree_pineprc", true, true);
        int tree2 = w.AddTxd("tree2prc", false, true);
        w.txds[pine].parentId = tree2;
        PortMaterialRecoveryEngine eng;
        PortMaterialRecoveryOps ops = MockOps();
        FakeMaterial m1 = {101, NULL, 0}, m2 = {102, NULL, 0};

        eng.BeginModel(883, pine);
        eng.RecordLastMissing("cedarbare", "");
        CHECK(eng.OnMissingMaterial(ops, &m1) == NULL);
        eng.RecordLastMissing("bthuja1", "");
        CHECK(eng.OnMissingMaterial(ops, &m2) == NULL);
        eng.EndModel();
        CHECK_EQ(w.txds[tree2].requestCount, 1);  // deduplicated!

        // Destroy m1 before tree2 loads -> only m2 recovers
        eng.OnMaterialDestroy(&m1);
        w.txds[tree2].loaded = true;
        FakeTexture *bark = w.AddTexture(tree2, "bthuja1");
        w.AddTexture(tree2, "cedarbare");
        eng.OnTxdLoaded(ops, tree2);
        CHECK(m1.assigned == NULL);
        CHECK(m2.assigned == bark);
        CHECK_EQ(eng.ActivePendingCount(), 0);
        gWorld = NULL;

        {
            const char *textures[] = {"fixture_leaf", "fixture_grass"};
            P07MemReader broken = P07ImgBuilder::Build("broken.txd", textures, 2);
            broken.data[2048 + 28 + 64] = 0; // invalid second RW texture chunk
            PortTextureCatalog full;
            full.Scan(broken);
            full.Finish();
            PortTargetedTextureScanner targeted;
            targeted.AddTarget(textures[0]);
            targeted.Scan(broken);
            CHECK(full.IsComplete() && targeted.IsComplete()); // corrupt TXD skipped atomically
            CHECK(!full.Owner(textures[0]) && !targeted.Owner(textures[0]));
            CHECK(!targeted.TargetDictionary(0));
        }

        // 2. Targeted scanner resolves unique target & marks ambiguous target across archives in 4 KiB RAM
        const char *a1[] = {"unique_leaf_tex", "shared_bark_tex", "eye"};
        const char *a2[] = {"shared_bark_tex", "second_unique_tex"};
        P07MemReader img1 = P07ImgBuilder::Build("veg_pack_a.txd", a1, 3);
        P07MemReader img2 = P07ImgBuilder::Build("veg_pack_b.txd", a2, 2);

        PortTextureCatalog cat;
        cat.Scan(img1);
        cat.Scan(img2);
        cat.Finish();
        CHECK(cat.IsComplete());
        CHECK(!cat.IsOverflow());
        CHECK(cat.Owner("unique_leaf_tex") != NULL && strcmp(cat.Owner("unique_leaf_tex"), "veg_pack_a") == 0);
        CHECK(cat.Owner("second_unique_tex") != NULL && strcmp(cat.Owner("second_unique_tex"), "veg_pack_b") == 0);
        CHECK(cat.Owner("shared_bark_tex") == NULL);  // ambiguous across archives
        CHECK(cat.Owner("eye") == NULL);              // short name (<6) refused

        // Incomplete/cancelled catalog MUST refuse to claim uniqueness
        PortTextureCatalog partial;
        partial.Scan(img1);
        partial.MarkIncomplete();
        partial.Finish();
        CHECK(!partial.IsComplete());
        CHECK_EQ((int)partial.Size(), 0);
        CHECK(partial.Owner("unique_leaf_tex") == NULL);

        // Targeted 4KB fallback scanner proves uniqueness across multiple archives
        PortTargetedTextureScanner targeted;
        CHECK(targeted.AddTarget("unique_leaf_tex"));
        CHECK(targeted.AddTarget("shared_bark_tex"));
        CHECK(!targeted.AddTarget("eye"));
        targeted.Scan(img1);
        targeted.Scan(img2);
        CHECK(targeted.IsComplete());
        CHECK(targeted.Owner("unique_leaf_tex") != NULL && strcmp(targeted.Owner("unique_leaf_tex"), "veg_pack_a") == 0);
        CHECK(targeted.Owner("shared_bark_tex") == NULL);

        // Malformed empty / truncated / huge-sector archive never crashes
        P07MemReader bad;
        bad.data.assign(64, 0);
        memcpy(&bad.data[0], "VER2", 4);
        P07ImgBuilder::PutLE(&bad.data[4], 1);
        P07ImgBuilder::PutLE(&bad.data[8], 1);
        P07ImgBuilder::PutLE(&bad.data[12], 0xffff0000u);  // huge sector count
        strncpy((char *)&bad.data[16], "broken.txd", 23);
        bad.size = bad.data.size();
        PortTextureCatalog badCat;
        badCat.Scan(bad);
        badCat.Finish();
        CHECK_EQ((int)badCat.Size(), 0);
    }

    return gtaind_test::Finish("material_tex_recovery");
}
