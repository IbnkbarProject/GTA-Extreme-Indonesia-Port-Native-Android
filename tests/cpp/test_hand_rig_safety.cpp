// EOL 73 P05: Synthetic hierarchy & wiring tests for port/linux/platform/hand_rig_safety.h.
// Covers valid left/right hand, missing forearm, missing/empty hierarchy, negative bone index,
// last bone index OOB, malformed PUSH/POP flags, missing material, full-body rig in hand slot,
// mid-animation owner replacement, and src/ wiring contract.
#include "harness.h"
#include "hand_rig_safety.h"

#include <stdio.h>
#include <stdlib.h>
#include <string>

using namespace gtaind_rig;

namespace
{

const unsigned int kPush = 0x02u;
const unsigned int kPop = 0x01u;
const int kHead = 5;
const int kLThigh = 41;
const int kRThigh = 51;

std::string ReadGameFile(const char *rel)
{
    const char *base = getenv("GTAIND_GAME_SRC");
    std::string path = (base && base[0]) ? std::string(base) + "/" + rel : std::string("src/") + rel;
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

int main()
{
    CASE("Valid left/right forearm subtree computes exact descendant bone range", "RIG-01");
    {
        // Forearm at index 2, children at 3 (hand), 4 (thumb push), 5 (thumb tip pop), 6 (fingers pop -> exits subtree)
        unsigned int flags[] = {kPush, 0, kPush, 0, kPush, kPop, kPop, 0};
        int start = -1, end = -1;
        int count = ComputeSubtreeZeroRange(flags, 8, 2, kPush, kPop, &start, &end);
        CHECK_EQ(start, 3);
        CHECK_EQ(end, 7);
        CHECK_EQ(count, 4);
        CHECK(CanAttachHandAccessory(true, true, 8, 2, true, true, true, 1, false));
    }

    CASE("Missing forearm (-1), missing hierarchy, and empty hierarchy are rejected safely", "RIG-02");
    {
        unsigned int flags[] = {0, 0};
        int s = 0, e = 0;
        CHECK(!ValidateForearmBoneIndex(-1, 10));
        CHECK(!ValidateForearmBoneIndex(0, 0));
        CHECK(!IsValidHierarchyBasic(true, false, true, true, 10));
        CHECK(!IsValidHierarchyBasic(true, true, false, true, 10));
        CHECK(!IsValidHierarchyBasic(true, true, true, false, 10));
        CHECK(!IsValidHierarchyBasic(true, true, true, true, 0));
        CHECK_EQ(ComputeSubtreeZeroRange(flags, 2, -1, kPush, kPop, &s, &e), 0);
        CHECK_EQ(ComputeSubtreeZeroRange(NULL, 2, 0, kPush, kPop, &s, &e), 0);
        CHECK(!CanAttachHandAccessory(true, true, 10, -1, true, true, true, 1, false));
        CHECK(!CanAttachHandAccessory(true, false, 0, 0, true, true, true, 1, false));
    }

    CASE("Last bone index produces empty range without OOB matrix access", "RIG-03");
    {
        unsigned int flags[] = {0, 0, 0, 0};
        int s = -1, e = -1;
        CHECK(ValidateForearmBoneIndex(3, 4));
        CHECK_EQ(ComputeSubtreeZeroRange(flags, 4, 3, kPush, kPop, &s, &e), 0);
        CHECK_EQ(s, 0);
        CHECK_EQ(e, 0);
    }

    CASE("Malformed PUSH/POP flags (unmatched pushes, missing pop, combined PUSH|POP) stay strictly within numNodes", "RIG-04");
    {
        // Unmatched pushes all the way to the end of array
        unsigned int badPush[] = {0, kPush, kPush, kPush, kPush};
        int s = -1, e = -1;
        int count = ComputeSubtreeZeroRange(badPush, 5, 1, kPush, kPop, &s, &e);
        CHECK_EQ(s, 2);
        CHECK_EQ(e, 5);
        CHECK_EQ(count, 3);

        // Sibling node carrying both PUSH and POP cancels out cleanly (net 0) and terminates on next POP
        unsigned int both[] = {0, kPush, kPush | kPop, kPop, 0};
        count = ComputeSubtreeZeroRange(both, 5, 1, kPush, kPop, &s, &e);
        CHECK_EQ(s, 2);
        CHECK_EQ(e, 4);
        CHECK_EQ(count, 2);
    }

    CASE("Missing material/geometry/atomic and full-body rig in hand slot fall back cleanly", "RIG-05");
    {
        CHECK(!CanAttachHandAccessory(true, true, 32, 10, true, false, true, 1, false));
        CHECK(!CanAttachHandAccessory(true, true, 32, 10, true, true, false, 1, false));
        CHECK(!CanAttachHandAccessory(true, true, 32, 10, true, true, true, 0, false));
        CHECK(!CanAttachHandAccessory(true, true, 32, 10, true, true, true, 1, true));

        // Synthetic 32-node full-body rig (like GTA EI FHANDL) vs 17-node normal hand rig
        int fullBody[] = {1, 2, 3, 4, kHead, 21, 22, 31, 32, kLThigh, kRThigh};
        CHECK(IsFullPedBodyRig(fullBody, 11, kLThigh, kRThigh, kHead));

        int normalHand[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17};
        CHECK(!IsFullPedBodyRig(normalHand, 17, kLThigh, kRThigh, kHead));
    }

    CASE("Mid-animation owner replacement shrinking numNodes rejects stale m_boneIndex", "RIG-06");
    {
        CHECK(ValidateForearmBoneIndex(23, 32));
        // Owner skin replaced by a smaller custom 16-bone rig mid-animation:
        CHECK(!ValidateForearmBoneIndex(23, 16));
    }

    CASE("Production src/ wiring contract for HandObject, TaskAnims, and rphanim", "RIG-07");
    {
        const std::string hand = ReadGameFile("Game/Objects/HandObject.cpp");
        const std::string task = ReadGameFile("Game/Task/TaskAnims.cpp");
        const std::string hanim = ReadGameFile("RenderWare/plugin/hanim/rphanim.c");

        CHECK(hand.find("ComputeSubtreeZeroRange") != std::string::npos);
        CHECK(hand.find("ValidateForearmBoneIndex") != std::string::npos);
        CHECK(hand.find("RpGeometryGetNumMaterials") != std::string::npos);
        CHECK(task.find("PortCanSpawnHandAccessory") != std::string::npos);
        CHECK(task.find("PortSpawnSafeHand") != std::string::npos);
        CHECK(task.find("PortHandIsBody") != std::string::npos);
        CHECK(hanim.find("!hierarchy || !hierarchy->pNodeInfo") != std::string::npos);
    }

    return gtaind_test::Finish("hand_rig_safety");
}
