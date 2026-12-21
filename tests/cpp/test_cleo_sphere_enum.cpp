// v1.1.0 (56) P04-Fix1 (REG-201..204): CLEO 4's 0AE1 / 0AE2 / 0AE3 (cleo_sphere_enum.h). The operands are read from
// bytes the way CRunningScript::CollectParameters / StoreParameters read them, so the PC after the command is checked,
// on synthetic commands and on turn_indicators2.1.cs itself (read only, never copied; skipped when not on this PC).
#include "harness.h"

#include "cleo_script_walker.h"
#include "cleo_sphere_enum.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

namespace
{

// CollectParameters(1) / StoreParameters(1) over a byte buffer: immediates 01 (int32), 04 (int8), 05 (int16),
// 06 (float); variables 02 (global) and 03 (local) read from vars[]
struct ByteScript
{
    const unsigned char *code;
    size_t size;
    size_t pc;
    int vars[64];
    float fvars[64];
    bool fault;
    int storedType;
    int storedIndex;
    int storedValue;

    ByteScript(const unsigned char *c, size_t n, size_t at) : code(c), size(n), pc(at), fault(false), storedType(-1),
                                                              storedIndex(-1), storedValue(0)
    {
        for (int i = 0; i < 64; i++)
        {
            vars[i] = 0;
            fvars[i] = 0;
        }
    }

    unsigned U8()
    {
        if (pc >= size)
        {
            fault = true;
            return 0;
        }
        return code[pc++];
    }
    int I16()
    {
        unsigned lo = U8();
        unsigned hi = U8();
        return (short)(lo | (hi << 8));
    }
    int I32()
    {
        unsigned a = U8(), b = U8(), c = U8(), d = U8();
        return (int)(a | (b << 8) | (c << 16) | (d << 24));
    }
    // one operand as raw 32 bits
    int Raw(bool *isFloatVar)
    {
        *isFloatVar = false;
        unsigned type = U8();
        switch (type)
        {
        case 0x01:
            return I32();
        case 0x04:
            return (signed char)U8();
        case 0x05:
            return I16();
        case 0x06:
            return I32();
        case 0x02:
        case 0x03:
        {
            int index = I16();
            if (type == 0x02)
                index /= 4;
            *isFloatVar = true;
            return index >= 0 && index < 64 ? index : 0;
        }
        }
        fault = true;
        return 0;
    }
    int Int()
    {
        bool var;
        int v = Raw(&var);
        return var ? vars[v] : v;
    }
    float Float()
    {
        bool var;
        int v = Raw(&var);
        if (var)
            return fvars[v];
        float f;
        memcpy(&f, &v, sizeof(f));
        return f;
    }
    // StoreParameters(1): the output must be a variable
    void Store(int value)
    {
        unsigned type = U8();
        if (type != 0x02 && type != 0x03)
        {
            fault = true;  // what v55 did with 0AE2: the pass_wrecked immediate taken for the output
            storedType = (int)type;
            return;
        }
        storedType = (int)type;
        storedIndex = I16();
        storedValue = value;
    }
};

struct Slot
{
    bool present, player, fadeOut, dead, wrecked;
    float x, y, z;
};

struct FakePool
{
    std::vector<Slot> slots;
    int reads;
    FakePool() : reads(0) {}
    void Add(float x, float y, float z, bool wrecked = false, bool dead = false, bool player = false,
             bool fadeOut = false)
    {
        Slot s;
        s.present = true;
        s.player = player;
        s.fadeOut = fadeOut;
        s.dead = dead;
        s.wrecked = wrecked;
        s.x = x;
        s.y = y;
        s.z = z;
        slots.push_back(s);
    }
    void Hole()
    {
        Slot s;
        memset(&s, 0, sizeof(s));
        slots.push_back(s);
    }
    bool Get(int i, cleo_sphere::Candidate &c)
    {
        reads++;
        if (i < 0 || i >= (int)slots.size() || !slots[i].present)
            return false;
        const Slot &s = slots[i];
        c.present = true;
        c.player = s.player;
        c.fadeOut = s.fadeOut;
        c.dead = s.dead;
        c.wrecked = s.wrecked;
        c.x = s.x;
        c.y = s.y;
        c.z = s.z;
        return true;
    }
    int Size() const { return (int)slots.size(); }
};

void PutF(std::vector<unsigned char> &b, float f)
{
    unsigned char raw[4];
    memcpy(raw, &f, 4);
    b.push_back(0x06);
    b.insert(b.end(), raw, raw + 4);
}

void PutI8(std::vector<unsigned char> &b, int v)
{
    b.push_back(0x04);
    b.push_back((unsigned char)(signed char)v);
}

void PutLocal(std::vector<unsigned char> &b, int index)
{
    b.push_back(0x03);
    b.push_back((unsigned char)(index & 0xFF));
    b.push_back((unsigned char)((index >> 8) & 0xFF));
}

std::vector<unsigned char> Command(int opcode, float r, int next, int pass, int out)
{
    std::vector<unsigned char> b;
    b.push_back((unsigned char)(opcode & 0xFF));
    b.push_back((unsigned char)((opcode >> 8) & 0xFF));
    PutF(b, 1.0f);
    PutF(b, 2.0f);
    PutF(b, 3.0f);
    PutF(b, r);
    PutI8(b, next);
    if ((opcode & 0x7FFF) != 0x0AE3)
        PutI8(b, pass);
    PutLocal(b, out);
    // a marker command after it: 0001 WAIT 0
    b.push_back(0x01);
    b.push_back(0x00);
    PutI8(b, 0);
    return b;
}

size_t WalkerLength(const std::vector<unsigned char> &b, size_t at)
{
    cleo_walker::Instruction ins;
    const char *why = "";
    if (!cleo_walker::DecodeOne(&b[0], b.size(), at, ins, &why))
        return 0;
    return ins.length;
}

bool ReadFile(const std::string &path, std::vector<unsigned char> &out)
{
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return false;
    out.clear();
    unsigned char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        out.insert(out.end(), buf, buf + n);
    fclose(f);
    return true;
}

int Op(const std::vector<unsigned char> &b, size_t at)
{
    return at + 1 < b.size() ? (int)(b[at] | (b[at + 1] << 8)) : -1;
}

// the platform source the suite was built from (run_all.py: GTAIND_PLATFORM_SRC), \r dropped
std::string Source(const char *name)
{
    const char *root = getenv("GTAIND_PLATFORM_SRC");
    std::string path = std::string(root ? root : ".") + "/" + name, text;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return text;
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        for (size_t i = 0; i < n; i++)
            if (buf[i] != '\r')
                text += buf[i];
    fclose(f);
    return text;
}

// the text between two markers
std::string Between(const std::string &text, const std::string &from, const std::string &to)
{
    size_t a = text.find(from);
    if (a == std::string::npos)
        return "";
    size_t b = text.find(to, a + from.size());
    return b == std::string::npos ? "" : text.substr(a, b - a);
}

int Count(const std::string &text, const std::string &what)
{
    int n = 0;
    for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
        n++;
    return n;
}

const char *kGame = "C:/Program Files (x86)/GTAind Naufal/GTA Extreme Indonesia v7.1/";

}  // namespace

int main()
{
    CASE("every input operand is read and the output is a variable, for each opcode and its NOT form", "REG-201");
    {
        const int ops[] = {0x0AE1, 0x0AE2, 0x0AE3, 0x8AE1, 0x8AE2, 0x8AE3};
        for (int i = 0; i < 6; i++)
        {
            std::vector<unsigned char> b = Command(ops[i], 50.0f, 1, 1, 7);
            ByteScript s(&b[0], b.size(), 2);
            cleo_sphere::Query q = cleo_sphere::ReadQuery(ops[i], s);
            s.Store(123);
            CHECK(!s.fault);
            CHECK_EQ(s.storedType, 0x03);
            CHECK_EQ(s.storedIndex, 7);
            CHECK_EQ(s.pc, WalkerLength(b, 0));  // the PC lands on the next command, as the opcode table counts it
            CHECK_EQ(Op(b, s.pc), 0x0001);
            CHECK_NEAR(q.x, 1.0, 1e-6);
            CHECK_NEAR(q.z, 3.0, 1e-6);
            CHECK_NEAR(q.radius, 50.0, 1e-6);
            CHECK_EQ(q.next, 1);
            CHECK_EQ(q.pass, (ops[i] & 0x7FFF) == 0x0AE3 ? 0 : 1);
        }
        CHECK_EQ(cleo_sphere::InputOperands(0x0AE1), 6);
        CHECK_EQ(cleo_sphere::InputOperands(0x0AE2), 6);
        CHECK_EQ(cleo_sphere::InputOperands(0x8AE2), 6);
        CHECK_EQ(cleo_sphere::InputOperands(0x0AE3), 5);
        CHECK_EQ(cleo_sphere::KindOf(0x0AE4), (int)cleo_sphere::KIND_NONE);
        // the opcode table agrees: inputs + the output
        int n = 0;
        const cleo_walker::OpDef *d1 = cleo_walker::Defs(0x0AE1, &n);
        CHECK(d1 && d1->operands == 7);
        const cleo_walker::OpDef *d2 = cleo_walker::Defs(0x0AE2, &n);
        CHECK(d2 && d2->operands == 7);
        const cleo_walker::OpDef *d3 = cleo_walker::Defs(0x0AE3, &n);
        CHECK(d3 && d3->operands == 6);
    }

    CASE("0AE2: find_next walks the pool once and ends; find_next 0 restarts; a miss gives -1 and resets", "REG-202");
    {
        FakePool pool;
        pool.Add(1, 2, 3);
        pool.Hole();
        pool.Add(5, 2, 3);
        pool.Add(500, 500, 3);  // out of range
        pool.Add(1, 2, 4);
        cleo_sphere::Query q;
        q.kind = cleo_sphere::KIND_VEHICLE;
        q.x = 1;
        q.y = 2;
        q.z = 3;
        q.radius = 10;
        q.pass = 1;
        unsigned int cursor = 0;
        q.next = 0;
        int first = cleo_sphere::Find(q, &cursor, pool.Size(), pool);
        CHECK_EQ(first, 0);
        CHECK_EQ(cursor, 1u);
        q.next = 1;
        CHECK_EQ(cleo_sphere::Find(q, &cursor, pool.Size(), pool), 2);
        CHECK_EQ(cleo_sphere::Find(q, &cursor, pool.Size(), pool), 4);
        CHECK_EQ(cleo_sphere::Find(q, &cursor, pool.Size(), pool), -1);
        CHECK_EQ(cursor, 0u);
        // a loop `while 0AE2 find_next 1` ends within one pass of the pool
        int found = 0, calls = 0;
        cursor = 0;
        q.next = 1;
        while (calls < 100 && cleo_sphere::Find(q, &cursor, pool.Size(), pool) >= 0)
        {
            found++;
            calls++;
        }
        CHECK_EQ(found, 3);
        CHECK(calls < 100);
        // find_next 0 always starts again from slot 0 (no stale cursor)
        cursor = 3;
        q.next = 0;
        CHECK_EQ(cleo_sphere::Find(q, &cursor, pool.Size(), pool), 0);
        // an empty pool, a cursor past the end
        FakePool none;
        cursor = 9;
        q.next = 1;
        CHECK_EQ(cleo_sphere::Find(q, &cursor, none.Size(), none), -1);
        CHECK_EQ(cursor, 0u);
        CHECK_EQ(cleo_sphere::Find(q, &cursor, -5, none), -1);
    }

    CASE("filters: pass_wrecked, fading vehicles, pass_deads, the player, objects unfiltered, radius >= 1000",
         "REG-203");
    {
        FakePool cars;
        cars.Add(0, 0, 0, true);                       // wrecked
        cars.Add(0, 0, 0, false, false, false, true);  // fading out
        cars.Add(0, 0, 0);
        cleo_sphere::Query q;
        q.kind = cleo_sphere::KIND_VEHICLE;
        q.radius = 5;
        q.pass = 1;
        unsigned int cursor = 0;
        CHECK_EQ(cleo_sphere::Find(q, &cursor, cars.Size(), cars), 2);
        q.pass = 0;  // wrecked ones are taken, fading ones never
        cursor = 0;
        CHECK_EQ(cleo_sphere::Find(q, &cursor, cars.Size(), cars), 0);
        q.next = 1;
        CHECK_EQ(cleo_sphere::Find(q, &cursor, cars.Size(), cars), 2);

        FakePool peds;
        peds.Add(0, 0, 0, false, false, true);  // the player
        peds.Add(0, 0, 0, false, true);         // dead
        peds.Add(0, 0, 0);
        cleo_sphere::Query p;
        p.kind = cleo_sphere::KIND_PED;
        p.radius = 5;
        p.pass = 1;
        cursor = 0;
        CHECK_EQ(cleo_sphere::Find(p, &cursor, peds.Size(), peds), 2);
        p.pass = 0;  // the dead are taken, the player is not
        cursor = 0;
        CHECK_EQ(cleo_sphere::Find(p, &cursor, peds.Size(), peds), 1);
        p.pass = -1;  // no filter at all
        cursor = 0;
        CHECK_EQ(cleo_sphere::Find(p, &cursor, peds.Size(), peds), 0);

        FakePool objects;
        objects.Add(0, 0, 0, true, true, true, true);
        cleo_sphere::Query o;
        o.kind = cleo_sphere::KIND_OBJECT;
        o.radius = 5;
        o.pass = 1;
        cursor = 0;
        CHECK_EQ(cleo_sphere::Find(o, &cursor, objects.Size(), objects), 0);

        FakePool far;
        far.Add(9000, 9000, 9000);
        q.kind = cleo_sphere::KIND_VEHICLE;
        q.pass = 1;
        q.next = 0;
        q.radius = 1000;
        cursor = 0;
        CHECK_EQ(cleo_sphere::Find(q, &cursor, far.Size(), far), 0);
        q.radius = 999;
        cursor = 0;
        CHECK_EQ(cleo_sphere::Find(q, &cursor, far.Size(), far), -1);
        // 3D: a vehicle straight above is out of a 5 m sphere
        FakePool above;
        above.Add(0, 0, 6);
        q.radius = 5;
        cursor = 0;
        CHECK_EQ(cleo_sphere::Find(q, &cursor, above.Size(), above), -1);
    }

    CASE("turn_indicators2.1.cs: 0AE2 at +0x18A and 8AE2 at +0x2ED consume every operand", "REG-204");
    {
        std::vector<unsigned char> data;
        if (!ReadFile(std::string(kGame) + "CLEO/turn_indicators2.1.cs", data))
            printf("SKIP turn_indicators2.1.cs: not on this PC\n");
        else
        {
            CHECK_EQ(data.size(), (size_t)2998);
            CHECK_EQ(Op(data, 0x18A), 0x0AE2);
            ByteScript s(&data[0], data.size(), 0x18A + 2);
            s.fvars[12] = 10.0f;  // the camera's x, y, z in 12@ 13@ 14@
            s.fvars[13] = 20.0f;
            s.fvars[14] = 30.0f;
            cleo_sphere::Query q = cleo_sphere::ReadQuery(Op(data, 0x18A), s);
            CHECK_NEAR(q.x, 10.0, 1e-6);
            CHECK_NEAR(q.z, 30.0, 1e-6);
            CHECK_NEAR(q.radius, 200.0, 1e-6);
            CHECK_EQ(q.next, 0);
            CHECK_EQ(q.pass, 1);
            CHECK_EQ(s.pc, (size_t)0x19E);  // on the output operand
            s.Store(0x1234);
            CHECK(!s.fault);
            CHECK_EQ(s.storedType, 0x03);
            CHECK_EQ(s.storedIndex, 0);  // 0@
            CHECK_EQ(s.pc, (size_t)0x1A1);
            CHECK_EQ(WalkerLength(data, 0x18A), (size_t)(0x1A1 - 0x18A));
            // what follows, by the user's re-check (v56 correction 1): 004D at +0x1A1, 0A97 at +0x1A8,
            // 0A8D at +0x1BB, 8AE2 at +0x2ED
            CHECK_EQ(Op(data, 0x1A1), 0x004D);
            CHECK_EQ(WalkerLength(data, 0x1A1), (size_t)7);
            CHECK_EQ(Op(data, 0x1A8), 0x0A97);
            CHECK_EQ(Op(data, 0x1BB), 0x0A8D);
            CHECK_EQ(Op(data, 0x2ED), 0x8AE2);
            CHECK_EQ(Op(data, 0x2ED) & 0x7FFF, 0x0AE2);

            ByteScript n(&data[0], data.size(), 0x2ED + 2);
            cleo_sphere::Query qn = cleo_sphere::ReadQuery(Op(data, 0x2ED), n);
            CHECK_EQ(qn.kind, (int)cleo_sphere::KIND_VEHICLE);
            CHECK_EQ(qn.next, 1);
            CHECK_EQ(qn.pass, 1);
            n.Store(1);
            CHECK(!n.fault);
            CHECK_EQ(n.storedIndex, 0);
            CHECK_EQ(n.pc, (size_t)0x2ED + WalkerLength(data, 0x2ED));

            // v55's reading (no pass_wrecked for 0AE2) puts the output on the 04 01 immediate: the bug this fixes
            ByteScript old(&data[0], data.size(), 0x18A + 2);
            old.Float();
            old.Float();
            old.Float();
            old.Float();
            old.Int();
            old.Store(1);
            CHECK(old.fault);
            CHECK_EQ(old.storedType, 0x04);
        }
    }

    CASE("cleo.cpp's handler reads through ReadQuery, stores one result and keeps each pool's own cursor", "REG-201");
    {
        std::string cleo = Source("cleo.cpp");
        CHECK(!cleo.empty());
        std::string handler = Between(cleo, "    case 0x0AE1:\n    case 0x0AE2:\n    case 0x0AE3:", "    case 0x0AE4:");
        CHECK(!handler.empty());
        CHECK_EQ(Count(handler, "cleo_sphere::ReadQuery(opcode, reader)"), 1);
        CHECK_EQ(Count(handler, "ParamInt("), 0);    // no operand read beside ReadQuery
        CHECK_EQ(Count(handler, "ParamFloat("), 0);
        CHECK_EQ(Count(handler, "SetResult(script, handle)"), 1);
        CHECK_EQ(Count(handler, "SetCondition(script, slot >= 0)"), 1);
        CHECK_EQ(Count(handler, "*last = (UInt32)cursor;"), 1);
        CHECK(handler.find("KIND_PED       ? &ctx.state->lastPed") != std::string::npos);
        CHECK(handler.find("KIND_VEHICLE ? &ctx.state->lastVehicle") != std::string::npos);
        CHECK(handler.find("Int32 handle = -1;") != std::string::npos);
        std::string pools = Between(cleo, "struct SpherePedPool", "class ScriptExtIo");
        CHECK(pools.find("c.player = ped->IsPlayer();") != std::string::npos);
        CHECK(pools.find("c.fadeOut = ped->m_nPedFlags.bFadeOut;") != std::string::npos);
        CHECK(pools.find("c.dead = !ped->IsAlive()") != std::string::npos);
        CHECK(pools.find("c.fadeOut = vehicle->m_nVehicleFlags.bFadeOut;") != std::string::npos);
        CHECK(pools.find("c.wrecked = vehicle->GetStatus() == STATUS_WRECKED;") != std::string::npos);
    }

    return gtaind_test::Finish("cleo_sphere_enum");
}
