// REG-001 CLEO 0AB2 multi-return, REG-007 SCM parameter synchronization, REG-008 DBALL Z Kamehameha (the raycast's
// three return values). Production header: port/linux/platform/scm_return.h.
#include "harness.h"
#include "scm_return.h"

#include <vector>

namespace {

// a script operand stream: (type, value) pairs; CollectOne / SkipOne / StoreOne consume one
struct FakeIo
{
    std::vector<int> types;
    std::vector<int> values;
    size_t pos;
    std::vector<int> stored;

    FakeIo() : pos(0) {}

    void Add(int type, int value)
    {
        types.push_back(type);
        values.push_back(value);
    }
    int NextType() const { return pos < types.size() ? types[pos] : port_scm_return::kArgEnd; }
    int CollectOne() { return values[pos++]; }
    void SkipOne() { pos++; }
    void StoreOne(int v)
    {
        stored.push_back(v);
        pos++;
    }
};

}  // namespace

int main()
{
    using namespace port_scm_return;

    CASE("three values each kept in their own slot (DBALL Z GOKU raycast 0AB2: ret 3 0@ 1@ 2@)", "REG-001,REG-008");
    {
        FakeIo io;
        io.Add(kArgLocal, 11);
        io.Add(kArgLocal, 22);
        io.Add(kArgLocal, 33);
        io.Add(kArgEnd, 0);
        int r[kMaxValues];
        int n = CollectReturns(io, 3, r);
        CHECK_EQ(n, 3);
        CHECK_EQ(r[0], 11);
        CHECK_EQ(r[1], 22);
        CHECK_EQ(r[2], 33);
        CHECK_EQ(io.pos, (size_t)3);  // the list's 0 is not consumed
    }

    CASE("ret N with fewer written values stops at the list end", "REG-001,REG-007");
    {
        FakeIo io;
        io.Add(kArgValue, 5);
        io.Add(kArgFloat, 6);
        io.Add(kArgEnd, 0);
        int r[kMaxValues];
        CHECK_EQ(CollectReturns(io, 3, r), 2);
        CHECK_EQ(r[0], 5);
        CHECK_EQ(r[1], 6);
    }

    CASE("a text operand is stepped over and returns 0", "REG-001,REG-007");
    {
        FakeIo io;
        io.Add(9, 0);  // a text operand (type 9: 8-byte string)
        io.Add(kArgValue, 7);
        io.Add(kArgEnd, 0);
        int r[kMaxValues];
        CHECK_EQ(CollectReturns(io, 2, r), 2);
        CHECK_EQ(r[0], 0);
        CHECK_EQ(r[1], 7);
        CHECK_EQ(io.pos, (size_t)2);
    }

    CASE("counts are clamped to [0, kMaxValues]", "REG-001");
    {
        CHECK_EQ(ClampCount(-4), 0);
        CHECK_EQ(ClampCount(0), 0);
        CHECK_EQ(ClampCount(kMaxValues), kMaxValues);
        CHECK_EQ(ClampCount(kMaxValues + 9), kMaxValues);
    }

    CASE("store: variables take values in order, constants take none", "REG-001,REG-007");
    {
        FakeIo io;
        io.Add(kArgGlobal, 0);
        io.Add(kArgValue, 0);  // a constant in the output list
        io.Add(kArgLocalArray, 0);
        io.Add(kArgEnd, 0);
        int values[3] = {100, 200, 300};
        int stored = StoreReturns(io, values, 3);
        CHECK_EQ(stored, 2);
        CHECK_EQ(io.stored.size(), (size_t)2);
        CHECK_EQ(io.stored[0], 100);
        CHECK_EQ(io.stored[1], 300);  // the constant took value [1] and nothing was written for it
    }

    CASE("store: never past the output list's 0", "REG-001,REG-007");
    {
        FakeIo io;
        io.Add(kArgLocal, 0);
        io.Add(kArgEnd, 0);
        int values[3] = {1, 2, 3};
        CHECK_EQ(StoreReturns(io, values, 3), 1);
        CHECK_EQ(io.pos, (size_t)1);
    }

    CASE("type classes", "REG-001");
    {
        CHECK(IsNumber(kArgValue) && IsNumber(kArgLocalArray) && !IsNumber(kArgEnd) && !IsNumber(9));
        CHECK(IsVariable(kArgGlobal) && IsVariable(kArgLocal) && IsVariable(kArgGlobalArray) &&
              IsVariable(kArgLocalArray));
        CHECK(!IsVariable(kArgValue) && !IsVariable(kArgFloat) && !IsVariable(kArgValue8) && !IsVariable(kArgValue16));
    }

    return gtaind_test::Finish("scm_return");
}
