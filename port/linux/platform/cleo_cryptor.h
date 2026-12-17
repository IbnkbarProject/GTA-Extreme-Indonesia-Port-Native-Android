// v1.0.3 (v51): fast native decryptor for scripts wrapped with CLEO Cryptor by FYP (BlastHack.Net).
//
// FYP wraps a compiled CLEO script with a 15-byte entry header (`0007: 0@ = -stubOff`, `0050: gosub 0@`),
// an XOR-16 encrypted body at [15 .. keyOff - 1], a 16-byte key at [keyOff .. stubOff - 1], and a 203-byte
// SCM decryptor stub at [stubOff .. stubOff + 202] (plus trailing 0662 banner strings). The stub executes
// 16 CLEO opcodes per byte; for a 531 KB script like SAITAMA.SAITAMA or DSAITAMA.SAITAMA that is ~8.49M
// VM commands, which took 55-136 seconds under cleo.cpp's kStepsPerThread = 2500 cap.
//
// Matching the exact header and all 203 executable stub bytes (including the 3 derived int32 constants:
// -keyOff, -(stubOff + 59), and bodyLen - 1) proves the stub's sole side effect is XORing [15 .. keyOff - 1]
// with the 16-byte key and returning to offset 15. We perform that XOR in memory and rewrite [0..14] to
// `0002: jump -15` + NOPs.
//
// Standard C++98 with no game headers, for host unit tests.
#ifndef PORT_CLEO_CRYPTOR_H
#define PORT_CLEO_CRYPTOR_H

#include <stddef.h>
#include <string.h>

namespace port_cleo_cryptor {

static const size_t kFypHeaderLen = 15;
static const size_t kFypKeyLen = 16;
static const size_t kFypExecStubLen = 204;

inline int ReadI32LE(const unsigned char *p)
{
    unsigned int u = (unsigned int)p[0] | ((unsigned int)p[1] << 8) |
                     ((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24);
    return (int)u;
}

/**
 * If [buf, buf + rawSize) is a verified FYP CLEO Cryptor payload, decrypts its body in-place,
 * replaces the 15-byte header with `0002: jump -15` + NOPs, and returns the decrypted body byte count.
 * Returns 0 without modifying buf if the payload does not match every fixed byte and offset.
 */
inline size_t TryDecryptFyp(unsigned char *buf, size_t rawSize)
{
    if (!buf || rawSize < kFypHeaderLen + 1 + kFypKeyLen + kFypExecStubLen)
        return 0;

    // Header [0..5]: 0007: 0@ = <int32>, [10..14]: 0050: gosub 0@
    static const unsigned char kHdrPrefix[6] = {0x07, 0x00, 0x03, 0x00, 0x00, 0x01};
    static const unsigned char kHdrSuffix[5] = {0x50, 0x00, 0x03, 0x00, 0x00};
    if (memcmp(buf, kHdrPrefix, sizeof(kHdrPrefix)) != 0)
        return 0;
    if (memcmp(buf + 10, kHdrSuffix, sizeof(kHdrSuffix)) != 0)
        return 0;

    int negStub = ReadI32LE(buf + 6);
    if (negStub >= 0)
        return 0;
    // Guard against INT_MIN negation overflow
    unsigned int stubOffU = (unsigned int)(-(long long)negStub);
    if (stubOffU < kFypHeaderLen + 1 + kFypKeyLen)
        return 0;
    size_t stubOff = (size_t)stubOffU;
    if (stubOff > rawSize || rawSize - stubOff < kFypExecStubLen)
        return 0;

    size_t keyOff = stubOff - kFypKeyLen;
    size_t bodyLen = keyOff - kFypHeaderLen;
    if (bodyLen == 0)
        return 0;

    const unsigned char *stub = buf + stubOff;

    // Fixed executable bytes of the FYP decryptor stub (203 bytes total, with 3 int32 slots verified below)
    static const unsigned char kStubPart0[48] = {
        0x9F, 0x0A, 0x03, 0x00, 0x00, 0x0A, 0x00, 0x03, 0x00, 0x00, 0x04, 0x10, 0x8D, 0x0A, 0x03, 0x00,
        0x00, 0x04, 0x04, 0x04, 0x00, 0x03, 0x00, 0x00, 0x85, 0x00, 0x03, 0x01, 0x00, 0x03, 0x00, 0x00,
        0x0E, 0x00, 0x03, 0x00, 0x00, 0x01, 0xF1, 0xFF, 0xFF, 0xFF, 0x0E, 0x00, 0x03, 0x01, 0x00, 0x01
    };
    static const unsigned char kStubPart1[124] = {
        0x06, 0x00, 0x03, 0x02, 0x00, 0x04, 0x00, 0x85, 0x00, 0x03, 0x03, 0x00,
        0x03, 0x02, 0x00, 0x16, 0x00, 0x03, 0x03, 0x00, 0x05, 0x10, 0x00, 0x12, 0x00, 0x03, 0x03, 0x00,
        0x05, 0x10, 0x00, 0x85, 0x00, 0x03, 0x04, 0x00, 0x03, 0x02, 0x00, 0x62, 0x00, 0x03, 0x04, 0x00,
        0x03, 0x03, 0x00, 0x5A, 0x00, 0x03, 0x04, 0x00, 0x03, 0x01, 0x00, 0x8D, 0x0A, 0x03, 0x04, 0x00,
        0x04, 0x01, 0x04, 0x00, 0x03, 0x04, 0x00, 0x85, 0x00, 0x03, 0x05, 0x00, 0x03, 0x00, 0x00, 0x5A,
        0x00, 0x03, 0x05, 0x00, 0x03, 0x02, 0x00, 0x8D, 0x0A, 0x03, 0x05, 0x00, 0x04, 0x01, 0x04, 0x00,
        0x03, 0x06, 0x00, 0x12, 0x0B, 0x03, 0x06, 0x00, 0x03, 0x04, 0x00, 0x03, 0x06, 0x00, 0x8C, 0x0A,
        0x03, 0x05, 0x00, 0x04, 0x01, 0x03, 0x06, 0x00, 0x04, 0x00, 0x06, 0x00, 0x03, 0x06, 0x00, 0x01
    };
    static const unsigned char kStubPart2[12] = {
        0x0A, 0x00, 0x03, 0x02, 0x00, 0x04, 0x01, 0x19, 0x00, 0x03, 0x02, 0x00
    };
    static const unsigned char kStubPart3[7] = {
        0x4D, 0x00, 0x03, 0x06, 0x00, 0x51, 0x00
    };

    if (memcmp(stub, kStubPart0, sizeof(kStubPart0)) != 0)
        return 0;
    if (ReadI32LE(stub + 48) != -(int)keyOff)
        return 0;
    if (memcmp(stub + 52, kStubPart1, sizeof(kStubPart1)) != 0)
        return 0;
    if (ReadI32LE(stub + 176) != -(int)(stubOff + 59))
        return 0;
    if (memcmp(stub + 180, kStubPart2, sizeof(kStubPart2)) != 0)
        return 0;
    if (stub[192] != 0x01)
        return 0;
    if (ReadI32LE(stub + 193) != (int)(bodyLen - 1))
        return 0;
    if (memcmp(stub + 197, kStubPart3, sizeof(kStubPart3)) != 0)
        return 0;

    unsigned char key[kFypKeyLen];
    memcpy(key, buf + keyOff, kFypKeyLen);
    for (size_t i = 0; i < bodyLen; i++)
        buf[kFypHeaderLen + i] ^= key[i & 15];

    // Replace [0..14] with `0002: jump -15` + 8 NOP bytes so execution lands cleanly at offset 15
    static const unsigned char kJumpToBody[kFypHeaderLen] = {
        0x02, 0x00, 0x01, 0xF1, 0xFF, 0xFF, 0xFF,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
    };
    memcpy(buf, kJumpToBody, kFypHeaderLen);
    return bodyLen;
}

}  // namespace port_cleo_cryptor

#endif
