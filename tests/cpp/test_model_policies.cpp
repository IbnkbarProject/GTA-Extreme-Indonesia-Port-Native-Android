// REG-025 Saitama DFF/TXD pairing, REG-027 white skin, REG-028 duplicate basename, REG-029 cache stamp,
// REG-031 IDE model store overflow, REG-032 invalid model type override.
// Production headers: modloader_policy.h, model_store_policy.h.
#include "harness.h"
#include "modloader_policy.h"
#include "model_store_policy.h"

#include <map>
#include <string>

int main()
{
    using namespace port_modloader_policy;

    CASE("Saitama: the .img folder TXD is streamed, models/txd TXD keeps the name match", "REG-025,REG-027,REG-028");
    {
        std::map<std::string, TxdCandidates> c;
        NoteTxdCandidate(c, "saitama.txd", "Saitama/gta3.img/Saitama.txd", "models/gta3.img/saitama.txd", true, true);
        NoteTxdCandidate(c, "saitama.txd", "Saitama/models/txd/saitama.txd", "models/txd/saitama.txd", false, true);
        std::map<std::string, std::string> models, byBase, settled;
        models["saitama.txd"] = "Saitama/models/txd/saitama.txd";  // v53's wrong winner
        CHECK_EQ(ApplyTxdConflicts(c, models, byBase, &settled), 1);
        CHECK(models["saitama.txd"] == "Saitama/gta3.img/Saitama.txd");
        CHECK(byBase["saitama.txd"] == "Saitama/models/txd/saitama.txd");
    }

    CASE("only the proven conflict changes: a lone models/txd TXD stays as it was", "REG-028");
    {
        std::map<std::string, TxdCandidates> c;
        NoteTxdCandidate(c, "hud.txd", "Pack/models/txd/hud.txd", "models/txd/hud.txd", false, true);
        NoteTxdCandidate(c, "car.dff", "Pack/gta3.img/car.dff", "models/gta3.img/car.dff", true, true);
        std::map<std::string, std::string> models, byBase;
        CHECK_EQ(ApplyTxdConflicts(c, models, byBase, 0), 0);
        CHECK(models.empty() && byBase.empty());
        CHECK(IsStandaloneTxdPath("models/txd/a.txd"));
        CHECK(!IsStandaloneTxdPath("models/txd/"));
        CHECK(!IsStandaloneTxdPath("models/gta3.img/a.txd"));
    }

    CASE("the pack policy version is the v54 one (a repack once on change)", "REG-029");
    {
        CHECK(std::string(kPackPolicyVersion) == "pack-policy-v54-standalone-txd");
    }

    CASE("store decisions: new, last-wins reuse, conflicts, live, full, invalid id", "REG-031,REG-032");
    {
        PortExistingModel none = {PORT_MK_NONE, false, 0, false};
        PortExistingModel weapon = {PORT_MK_WEAPON, false, 0, false};
        PortExistingModel live = {PORT_MK_WEAPON, true, 0, false};
        CHECK_EQ(PortStoreDecide(10, 20000, none, PORT_MK_WEAPON, 51, 160, true), PORT_SD_ALLOC_NEW);
        CHECK_EQ(PortStoreDecide(10, 20000, none, PORT_MK_WEAPON, 160, 160, true), PORT_SD_REJECT_FULL);
        CHECK_EQ(PortStoreDecide(10, 20000, weapon, PORT_MK_WEAPON, 51, 160, true), PORT_SD_REUSE_SAME_KIND);
        CHECK_EQ(PortStoreDecide(10, 20000, weapon, PORT_MK_CLUMP, 51, 160, true), PORT_SD_REJECT_TYPE_CONFLICT);
        CHECK_EQ(PortStoreDecide(10, 20000, live, PORT_MK_WEAPON, 51, 160, true), PORT_SD_REJECT_LIVE);
        CHECK_EQ(PortStoreDecide(10, 20000, weapon, PORT_MK_WEAPON, 51, 160, false), PORT_SD_REJECT_LIVE);
        CHECK_EQ(PortStoreDecide(-1, 20000, none, PORT_MK_WEAPON, 0, 160, true), PORT_SD_REJECT_INVALID_ID);
        CHECK_EQ(PortStoreDecide(20000, 20000, none, PORT_MK_WEAPON, 0, 160, true), PORT_SD_REJECT_INVALID_ID);
    }

    CASE("the v53 weapon store overflow: the 52nd definition is refused when the store holds 51", "REG-031");
    {
        PortExistingModel none = {PORT_MK_NONE, false, 0, false};
        CHECK_EQ(PortStoreDecide(400, 20000, none, PORT_MK_WEAPON, 51, 51, true), PORT_SD_REJECT_FULL);
    }

    CASE("anim name freed only once, only before conversion, only for the clump family", "REG-031");
    {
        CHECK(PortReuseFreesAnimName(PORT_MK_PED, false, (intptr_t)0x1234));
        CHECK(!PortReuseFreesAnimName(PORT_MK_PED, true, (intptr_t)0x1234));
        CHECK(!PortReuseFreesAnimName(PORT_MK_ATOMIC, false, (intptr_t)0x1234));
        CHECK(!PortReuseFreesAnimName(PORT_MK_PED, false, (intptr_t)-1));
        CHECK(!PortReuseFreesAnimName(PORT_MK_PED, false, (intptr_t)0));
    }

    CASE("strict IDE integer tokens", "REG-021,REG-032");
    {
        long v = 0;
        CHECK(PortStrictInt("123", 3, 0, 20000, &v) && v == 123);
        CHECK(!PortStrictInt("12a", 3, 0, 20000, &v));
        CHECK(!PortStrictInt("99999", 5, 0, 20000, &v));
        CHECK(!PortStrictInt("", 0, 0, 20000, &v));
        CHECK(PortStrictInt("-5", 2, -10, 10, &v) && v == -5);
    }

    return gtaind_test::Finish("model_policies");
}
