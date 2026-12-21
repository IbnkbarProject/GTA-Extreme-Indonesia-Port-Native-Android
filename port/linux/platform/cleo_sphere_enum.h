// v1.1.0 (56) P04-Fix1: CLEO 4's 0AE1 / 0AE2 / 0AE3 (GET_RANDOM_CHAR / CAR / OBJECT_IN_SPHERE_NO_SAVE_RECURSIVE).
// Standard C++98 only (tests/cpp/test_cleo_sphere_enum.cpp runs it as it is).
//
// The operands, as cleo_opcode_table.inc counts them and CLEO 4 reads them (cleolibrary/CLEO4, MIT,
// source/CCustomOpcodeSystem.cpp: `*thread >> center >> radius >> next >> pass_deads / pass_wrecked`):
//   0AE1  x y z radius find_next pass_deads   -> handle   (7 operands)
//   0AE2  x y z radius find_next pass_wrecked -> handle   (7 operands)
//   0AE3  x y z radius find_next              -> handle   (6 operands)
// Up to v55 the shared handler read pass_wrecked only for 0AE1, so for 0AE2 the result was stored over the
// pass_wrecked immediate (`04 01`), the PC stopped 3 bytes short and turn_indicators2.1.cs read a vehicle handle that
// was not one (v55 log: "[pcbridge] unmapped READ 0x00000590", the vehicle's base 0 + 0x590). ReadQuery takes every
// input operand of the opcode, so the output is the next operand whatever the opcode.
//
// The filters, as CLEO 4 has them:
//   0AE1: when pass_deads != -1: never the player, never a ped fading out, and when pass_deads != 0 no dead ped
//         (CLEO 4's IsAvailable: here CPed::IsAlive and health > 0). pass_deads == -1: no filter at all.
//   0AE2: never a vehicle fading out; when pass_wrecked != 0 no wrecked one (STATUS_WRECKED).
//   0AE3: CLEO 4 skips its own object fade flag (plugin-sdk's bFadingIn); its bit in this engine's CObjectFlags is
//         not verified, so no object is filtered (as v55).
// Distance: 3D, radius >= 1000 takes any. Cursor: per script; find_next 0 starts at slot 0; a hit leaves it on the
// slot after; a miss writes -1 and resets it to 0, so a loop of find_next 1 always ends.
#pragma once

namespace cleo_sphere
{

enum Kind
{
    KIND_NONE = -1,
    KIND_PED = 0,
    KIND_VEHICLE = 1,
    KIND_OBJECT = 2
};

inline int KindOf(int opcode)
{
    switch (opcode & 0x7FFF)
    {
    case 0x0AE1:
        return KIND_PED;
    case 0x0AE2:
        return KIND_VEHICLE;
    case 0x0AE3:
        return KIND_OBJECT;
    }
    return KIND_NONE;
}

// operands read before the output (the output is the last one)
inline int InputOperands(int opcode)
{
    int kind = KindOf(opcode);
    if (kind == KIND_NONE)
        return 0;
    return kind == KIND_OBJECT ? 5 : 6;
}

struct Query
{
    Query() : kind(KIND_NONE), x(0), y(0), z(0), radius(0), next(0), pass(0) {}
    int kind;
    float x, y, z, radius;
    int next;
    int pass;  // pass_deads / pass_wrecked; 0 for objects
};

// Reader: int Int(), float Float() taking one operand each (cleo.cpp: CollectParameters(1))
template <class Reader>
Query ReadQuery(int opcode, Reader &reader)
{
    Query q;
    q.kind = KindOf(opcode);
    if (q.kind == KIND_NONE)
        return q;
    q.x = reader.Float();
    q.y = reader.Float();
    q.z = reader.Float();
    q.radius = reader.Float();
    q.next = reader.Int();
    if (q.kind != KIND_OBJECT)
        q.pass = reader.Int();
    return q;
}

// what the pool tells of one slot
struct Candidate
{
    Candidate() : present(false), player(false), fadeOut(false), dead(false), wrecked(false), x(0), y(0), z(0) {}
    bool present;
    bool player;   // a ped that is a player
    bool fadeOut;  // a ped or vehicle fading out
    bool dead;     // a ped not alive
    bool wrecked;  // a vehicle STATUS_WRECKED
    float x, y, z;
};

inline bool Skipped(const Query &q, const Candidate &c)
{
    if (!c.present)
        return true;
    if (q.kind == KIND_PED)
        return q.pass != -1 && (c.player || c.fadeOut || (q.pass != 0 && c.dead));
    if (q.kind == KIND_VEHICLE)
        return c.fadeOut || (q.pass != 0 && c.wrecked);
    return false;
}

inline bool InRange(const Query &q, const Candidate &c)
{
    if (q.radius >= 1000.0f)
        return true;
    float dx = c.x - q.x, dy = c.y - q.y, dz = c.z - q.z;
    return dx * dx + dy * dy + dz * dz <= q.radius * q.radius;
}

// Pool: bool Get(int slot, Candidate &out) for slots 0 .. size-1. Returns the slot found or -1; *cursor as CLEO 4.
template <class Pool>
int Find(const Query &q, unsigned int *cursor, int size, Pool &pool)
{
    if (!q.next)
        *cursor = 0;
    if (size < 0)
        size = 0;
    for (int i = (int)*cursor; i < size; i++)
    {
        Candidate c;
        if (!pool.Get(i, c))
            continue;
        if (Skipped(q, c) || !InRange(q, c))
            continue;
        *cursor = (unsigned int)(i + 1);
        return i;
    }
    *cursor = 0;
    return -1;
}

}  // namespace cleo_sphere
