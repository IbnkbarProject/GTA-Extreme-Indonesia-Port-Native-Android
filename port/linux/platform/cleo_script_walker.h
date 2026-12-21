// v1.1.0 (55) P05b: the CLEO dependency scanner's walker (C++98, no game header). It decodes a custom script (.cs)
// instruction by instruction from the operand counts of cleo_opcode_table.inc and the type byte of every operand, the
// way CRunningScript::CollectParameters reads them, following the jump targets from offset 0: code behind a GOTO is
// reached through its label, and bytes nothing jumps to (data, a Sanny footer) are never read as commands. It never
// searches raw bytes for an opcode and never guesses a length: an unknown command, an unknown operand type, a jump
// into the middle of a command or a file that ends inside one stops it with ANALYSIS INCOMPLETE and the reason.
// CleoDependencyScanner.java is the launcher's copy; tests/fixtures/cleo_walker_cases.txt holds both to one answer.
#ifndef GTAIND_CLEO_SCRIPT_WALKER_H
#define GTAIND_CLEO_SCRIPT_WALKER_H

#include <stddef.h>
#include <string.h>

#include <map>
#include <string>
#include <vector>

#include "cleo_cryptor.h"

namespace cleo_walker
{

enum Ext
{
#define CLEO_EXT(e, n) e,
#define CLEO_OP(id, ext, operands, args, labels, cond, name)
#include "cleo_opcode_table.inc"
#undef CLEO_OP
#undef CLEO_EXT
    EXT_COUNT
};

struct OpDef
{
    int id;
    int ext;
    int operands;
    int argsAt;             // the operand that is a 0-ended list, -1 for none
    unsigned int labels;    // bit i: operand i is a jump target
    int condition;
    const char *name;
};

inline const OpDef *Table(int *count)
{
    static const OpDef kTable[] = {
#define CLEO_EXT(e, n)
#define CLEO_OP(id, ext, operands, args, labels, cond, name) {id, ext, operands, args, labels, cond, name},
#include "cleo_opcode_table.inc"
#undef CLEO_OP
#undef CLEO_EXT
    };
    *count = (int)(sizeof(kTable) / sizeof(kTable[0]));
    return kTable;
}

inline const char *ExtName(int ext)
{
    static const char *const kNames[] = {
#define CLEO_EXT(e, n) n,
#define CLEO_OP(id, ext, operands, args, labels, cond, name)
#include "cleo_opcode_table.inc"
#undef CLEO_OP
#undef CLEO_EXT
    };
    return ext >= 0 && ext < EXT_COUNT ? kNames[ext] : "?";
}

// the definitions of one ID (several extensions may define it), sorted by ID in the table
inline const OpDef *Defs(int id, int *count)
{
    int n = 0;
    const OpDef *t = Table(&n);
    int lo = 0, hi = n;
    while (lo < hi)
    {
        int mid = (lo + hi) / 2;
        if (t[mid].id < id)
            lo = mid + 1;
        else
            hi = mid;
    }
    int k = 0;
    while (lo + k < n && t[lo + k].id == id)
        k++;
    *count = k;
    return k ? t + lo : NULL;
}

const size_t kMaxBytes = 4u << 20;
const int kMaxInstructions = 400000;
const int kMaxListOperands = 64;

// bytes an operand takes after its type byte, -1 for a type CollectParameters does not know; 0x0E is counted apart
inline int OperandBytes(int type)
{
    static const signed char kBytes[20] = {0, 4, 2, 2, 1, 2, 4, 6, 6, 8, 2, 2, 6, 6, -2, 16, 2, 2, 6, 6};
    return type >= 0 && type < 20 ? kBytes[type] : -1;
}

inline bool IsImmediateNumber(int type)
{
    return type == 0x01 || type == 0x04 || type == 0x05;
}

struct Use
{
    int id;
    int count;
    int first;  // offset of the first use
};

struct Result
{
    Result() : complete(false), offset(-1), instructions(0), decrypted(false) {}
    bool complete;
    std::string reason;  // "" when complete
    int offset;          // where the walk stopped, -1 when complete
    int instructions;
    bool decrypted;      // an FYP-encrypted script, read after cleo_cryptor.h decoded it
    std::vector<Use> uses;  // by ID
};

struct Instruction
{
    int id;
    size_t length;
    std::vector<long> targets;  // label operands (the value as written)
};

// one command at pc; false with why set when it cannot be decoded without a guess
inline bool DecodeOne(const unsigned char *code, size_t size, size_t pc, Instruction &out, const char **why)
{
    out.targets.clear();
    if (pc + 2 > size)
    {
        *why = "truncated";
        return false;
    }
    int raw = code[pc] | (code[pc + 1] << 8);
    out.id = raw & 0x7FFF;  // the NOT flag
    int n = 0;
    const OpDef *defs = Defs(out.id, &n);
    if (!defs)
    {
        *why = "unknown_opcode";
        return false;
    }
    for (int i = 1; i < n; i++)
        if (defs[i].operands != defs[0].operands || defs[i].argsAt != defs[0].argsAt || defs[i].labels != defs[0].labels)
        {
            *why = "ambiguous_layout";  // e.g. 0B21: CLEO+ 2 operands, SAMPFUNCS none
            return false;
        }
    const OpDef &def = defs[0];
    size_t at = pc + 2;
    for (int operand = 0; operand < def.operands; operand++)
    {
        bool list = operand == def.argsAt;
        for (int item = 0;; item++)
        {
            if (at >= size)
            {
                *why = "truncated";
                return false;
            }
            int type = code[at];
            if (list && type == 0)
            {
                at++;  // the list's end
                break;
            }
            if (list && item >= kMaxListOperands)
            {
                *why = "bad_operand";
                return false;
            }
            int bytes = OperandBytes(type);
            if (bytes == -2)
            {
                if (at + 1 >= size)
                {
                    *why = "truncated";
                    return false;
                }
                bytes = 1 + code[at + 1];
            }
            if (bytes <= 0)
            {
                *why = "bad_operand";  // 0 outside a list, or a type the game does not read
                return false;
            }
            if (at + 1 + (size_t)bytes > size)
            {
                *why = "truncated";
                return false;
            }
            if (!list && operand < 32 && (def.labels >> operand) & 1)
            {
                if (!IsImmediateNumber(type))
                {
                    *why = "computed_jump";
                    return false;
                }
                long value;
                if (type == 0x01)
                    value = (long)(int)((unsigned)code[at + 1] | ((unsigned)code[at + 2] << 8) |
                                        ((unsigned)code[at + 3] << 16) | ((unsigned)code[at + 4] << 24));
                else if (type == 0x05)
                    value = (long)(short)(code[at + 1] | (code[at + 2] << 8));
                else
                    value = (long)(signed char)code[at + 1];
                out.targets.push_back(value);
            }
            at += 1 + (size_t)bytes;
            if (!list)
                break;
        }
    }
    out.length = at - pc;
    return true;
}

// GET_LABEL_POINTER: its label is the address of DATA (turn_indicators2.1.cs keeps x86 bytes there), never code
inline bool DataLabel(int id)
{
    return id == 0x0AC6;
}

// commands after which the next bytes are not reached by falling through
inline bool EndsFlow(int id)
{
    return id == 0x0002 || id == 0x004E || id == 0x0051 || id == 0x0A93 || id == 0x0AB2 || id == 0x2002 ||
           id == 0x2003;
}

inline Result Walk(const unsigned char *data, size_t size)
{
    Result r;
    if (size == 0)
    {
        r.reason = "empty";
        r.offset = 0;
        return r;
    }
    if (size > kMaxBytes)
    {
        r.reason = "too_large";
        r.offset = 0;
        return r;
    }
    std::vector<unsigned char> code(data, data + size);
    r.decrypted = port_cleo_cryptor::TryDecryptFyp(&code[0], size) > 0;

    std::vector<unsigned char> mark(size, 0);  // 1 the first byte of a command, 2 the rest
    std::vector<size_t> todo;
    std::map<int, Use> uses;
    todo.push_back(0);
    while (!todo.empty())
    {
        size_t pc = todo.back();
        todo.pop_back();
        while (pc < size)
        {
            if (mark[pc] == 1)
                break;  // walked already
            if (mark[pc] == 2)
            {
                r.reason = "jump_into_instruction";
                r.offset = (int)pc;
                return r;
            }
            if (++r.instructions > kMaxInstructions)
            {
                r.reason = "too_many_instructions";
                r.offset = (int)pc;
                return r;
            }
            Instruction in;
            const char *why = "";
            if (!DecodeOne(&code[0], size, pc, in, &why))
            {
                r.reason = why;
                r.offset = (int)pc;
                return r;
            }
            for (size_t i = pc; i < pc + in.length; i++)
                if (mark[i])
                {
                    r.reason = "jump_into_instruction";
                    r.offset = (int)i;
                    return r;
                }
            mark[pc] = 1;
            for (size_t i = pc + 1; i < pc + in.length; i++)
                mark[i] = 2;
            std::map<int, Use>::iterator u = uses.find(in.id);
            if (u == uses.end())
            {
                Use first = {in.id, 1, (int)pc};
                uses[in.id] = first;
            }
            else
                u->second.count++;
            for (size_t t = 0; t < in.targets.size(); t++)
            {
                // a custom script's label is its own offset, written negative (cleo.cpp ScriptJump takes either sign)
                long target = in.targets[t] < 0 ? -in.targets[t] : in.targets[t];
                if (target >= (long)size)
                {
                    r.reason = "jump_outside";
                    r.offset = (int)pc;
                    return r;
                }
                if (!DataLabel(in.id))
                    todo.push_back((size_t)target);
            }
            if (EndsFlow(in.id))
                break;
            pc += in.length;
        }
    }
    r.complete = true;
    for (std::map<int, Use>::iterator it = uses.begin(); it != uses.end(); ++it)
        r.uses.push_back(it->second);
    return r;
}

}  // namespace cleo_walker

#endif
