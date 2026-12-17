#include "vault_core.h"

#include <stdlib.h>
#include <string.h>

namespace vault {

namespace {
#include "vault_blob.inc"

inline uint32_t Rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
inline uint32_t Rotl(uint32_t x, int n) { return (x << n) | (x >> (32 - n)); }

const uint32_t kK[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98,
    0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786,
    0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8,
    0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
    0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819,
    0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a,
    0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7,
    0xc67178f2};

void Sha256Block(uint32_t h[8], const uint8_t *p)
{
    uint32_t w[64];
    for (int i = 0; i < 16; i++)
        w[i] = (uint32_t)p[i * 4] << 24 | (uint32_t)p[i * 4 + 1] << 16 | (uint32_t)p[i * 4 + 2] << 8 | p[i * 4 + 3];
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = Rotr(w[i - 15], 7) ^ Rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = Rotr(w[i - 2], 17) ^ Rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 64; i++) {
        uint32_t t1 = hh + (Rotr(e, 6) ^ Rotr(e, 11) ^ Rotr(e, 25)) + ((e & f) ^ (~e & g)) + kK[i] + w[i];
        uint32_t t2 = (Rotr(a, 2) ^ Rotr(a, 13) ^ Rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        hh = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }
    h[0] += a;
    h[1] += b;
    h[2] += c;
    h[3] += d;
    h[4] += e;
    h[5] += f;
    h[6] += g;
    h[7] += hh;
    Wipe(w, sizeof(w));
}

inline void QuarterRound(uint32_t *x, int a, int b, int c, int d)
{
    x[a] += x[b];
    x[d] = Rotl(x[d] ^ x[a], 16);
    x[c] += x[d];
    x[b] = Rotl(x[b] ^ x[c], 12);
    x[a] += x[b];
    x[d] = Rotl(x[d] ^ x[a], 8);
    x[c] += x[d];
    x[b] = Rotl(x[b] ^ x[c], 7);
}

inline uint32_t Le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

// The salt, rebuilt from its two scattered, masked halves (gen_vault.py's salt_tables)
void Salt(uint8_t out[32])
{
    for (int i = 0; i < 32; i++) {
        int at = (i * 13 + 5) & 63;
        uint8_t v = at < 32 ? kSaltLo[at] : kSaltHi[at - 32];
        out[i] = v ^ (uint8_t)((i * 0x3B + 0xA7) ^ (i << 3));
    }
}

void Derive(const uint8_t salt[32], const uint8_t cert[32], const char *pkg, size_t pkgLen, uint8_t kind,
            uint8_t item, uint8_t out[32])
{
    Sha256 s;
    Sha256Init(s);
    Sha256Update(s, salt, 32);
    Sha256Update(s, cert, 32);
    Sha256Update(s, pkg, pkgLen);
    const uint8_t tag[2] = {kind, item};
    Sha256Update(s, tag, 2);
    Sha256Final(s, out);
    Wipe(&s, sizeof(s));
}

uint64_t Le64(const uint8_t *p) { return Le32(p) | (uint64_t)Le32(p + 4) << 32; }
}  // namespace

void Wipe(void *p, size_t n)
{
    volatile uint8_t *v = (volatile uint8_t *)p;
    while (n--)
        *v++ = 0;
}

void Sha256Init(Sha256 &s)
{
    static const uint32_t iv[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                   0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    memcpy(s.h, iv, sizeof(iv));
    s.len = 0;
    s.used = 0;
}

void Sha256Update(Sha256 &s, const void *data, size_t n)
{
    const uint8_t *p = (const uint8_t *)data;
    s.len += n;
    while (n) {
        size_t take = 64 - s.used;
        if (take > n)
            take = n;
        memcpy(s.buf + s.used, p, take);
        s.used += take;
        p += take;
        n -= take;
        if (s.used == 64) {
            Sha256Block(s.h, s.buf);
            s.used = 0;
        }
    }
}

void Sha256Final(Sha256 &s, uint8_t out[32])
{
    uint64_t bits = s.len * 8;
    uint8_t pad = 0x80;
    Sha256Update(s, &pad, 1);
    uint8_t zero = 0;
    while (s.used != 56)
        Sha256Update(s, &zero, 1);
    uint8_t lenBytes[8];
    for (int i = 0; i < 8; i++)
        lenBytes[i] = (uint8_t)(bits >> (56 - 8 * i));
    Sha256Update(s, lenBytes, 8);
    for (int i = 0; i < 8; i++) {
        out[i * 4] = (uint8_t)(s.h[i] >> 24);
        out[i * 4 + 1] = (uint8_t)(s.h[i] >> 16);
        out[i * 4 + 2] = (uint8_t)(s.h[i] >> 8);
        out[i * 4 + 3] = (uint8_t)s.h[i];
    }
}

void Sha256Of(const void *data, size_t n, uint8_t out[32])
{
    Sha256 s;
    Sha256Init(s);
    Sha256Update(s, data, n);
    Sha256Final(s, out);
}

void ChaCha20Xor(const uint8_t key[32], const uint8_t nonce[12], uint32_t counter, const uint8_t *in, uint8_t *out,
                 size_t n)
{
    uint32_t state[16] = {0x61707865, 0x3320646e, 0x79622d32, 0x6b206574};
    for (int i = 0; i < 8; i++)
        state[4 + i] = Le32(key + 4 * i);
    state[12] = counter;
    for (int i = 0; i < 3; i++)
        state[13 + i] = Le32(nonce + 4 * i);
    uint32_t x[16];
    uint8_t stream[64];
    while (n) {
        memcpy(x, state, sizeof(x));
        for (int r = 0; r < 10; r++) {
            QuarterRound(x, 0, 4, 8, 12);
            QuarterRound(x, 1, 5, 9, 13);
            QuarterRound(x, 2, 6, 10, 14);
            QuarterRound(x, 3, 7, 11, 15);
            QuarterRound(x, 0, 5, 10, 15);
            QuarterRound(x, 1, 6, 11, 12);
            QuarterRound(x, 2, 7, 8, 13);
            QuarterRound(x, 3, 4, 9, 14);
        }
        for (int i = 0; i < 16; i++) {
            uint32_t v = x[i] + state[i];
            stream[4 * i] = (uint8_t)v;
            stream[4 * i + 1] = (uint8_t)(v >> 8);
            stream[4 * i + 2] = (uint8_t)(v >> 16);
            stream[4 * i + 3] = (uint8_t)(v >> 24);
        }
        size_t take = n < 64 ? n : 64;
        for (size_t i = 0; i < take; i++)
            out[i] = in[i] ^ stream[i];
        in += take;
        out += take;
        n -= take;
        state[12]++;
    }
    Wipe(state, sizeof(state));
    Wipe(x, sizeof(x));
    Wipe(stream, sizeof(stream));
}

uint8_t *Open(Item item, const uint8_t certSha256[32], const char *package, size_t packageLen, size_t *outLen)
{
    const uint8_t *ct, *digest;
    size_t len;
    switch (item) {
    case kItemLink:
        ct = kCtLink, len = sizeof(kCtLink), digest = kDigestLink;
        break;
    case kItemQris:
        ct = kCtQris, len = sizeof(kCtQris), digest = kDigestQris;
        break;
    case kItemYoutube:
        ct = kCtYoutube, len = sizeof(kCtYoutube), digest = kDigestYoutube;
        break;
    case kItemReportBotToken:
        ct = kCtReportToken, len = sizeof(kCtReportToken), digest = kDigestReportToken;
        break;
    case kItemReportChatId:
        ct = kCtReportChat, len = sizeof(kCtReportChat), digest = kDigestReportChat;
        break;
    default:
        *outLen = 0;
        return NULL;
    }
    *outLen = 0;
    if (!certSha256 || !package)
        return NULL;

    uint8_t salt[32], key[32], nonce[32], got[32];
    Salt(salt);
    Derive(salt, certSha256, package, packageLen, 'K', (uint8_t)item, key);
    Derive(salt, certSha256, package, packageLen, 'N', (uint8_t)item, nonce);
    uint8_t *plain = (uint8_t *)malloc(len + 1);
    if (!plain) {
        Wipe(salt, 32);
        Wipe(key, 32);
        Wipe(nonce, 32);
        return NULL;
    }
    ChaCha20Xor(key, nonce, 1, ct, plain, len);
    plain[len] = 0;
    Sha256Of(plain, len, got);

    // constant time: every byte compared, the differences ORed
    uint8_t diff = 0;
    for (int i = 0; i < 32; i++)
        diff |= (uint8_t)(got[i] ^ digest[i] ^ salt[(i * 5 + 1) & 31] ^ (uint8_t)(0x5A + i * 0x11));
    Wipe(salt, 32);
    Wipe(key, 32);
    Wipe(nonce, 32);
    Wipe(got, 32);
    if (diff != 0) {
        Release(plain, len);
        return NULL;
    }
    *outLen = len;
    return plain;
}

void Release(uint8_t *data, size_t len)
{
    if (!data)
        return;
    Wipe(data, len);
    free(data);
}

// APK Signature Scheme v2/v3: the block sits right before the central directory, which the end of central directory
// record (within the file's last 64 KiB + 22 bytes) points at. Block: u64 size, pairs (u64 length, u32 id, value),
// u64 size, "APK Sig Block 42". v2/v3 value: signers (u32-length-prefixed sequence) -> signer -> signed data -> ...,
// digests (sequence), certificates (sequence of u32-length-prefixed DER)
size_t ApkSigningCert(ReadAt readAt, void *ctx, uint64_t fileSize, uint8_t *der, size_t cap)
{
    if (fileSize < 22)
        return 0;
    size_t tail = fileSize < 65557 ? (size_t)fileSize : 65557;
    uint8_t *buf = (uint8_t *)malloc(tail);
    if (!buf)
        return 0;
    size_t result = 0;
    uint64_t cdOffset = 0;
    bool found = false;
    if (readAt(ctx, fileSize - tail, buf, tail)) {
        for (size_t i = tail - 22 + 1; i-- > 0;) {
            if (Le32(buf + i) == 0x06054b50 && i + 22 + (buf[i + 20] | buf[i + 21] << 8) == tail) {
                cdOffset = Le32(buf + i + 16);
                found = true;
                break;
            }
        }
    }
    free(buf);
    if (!found || cdOffset < 32 || cdOffset > fileSize)
        return 0;

    uint8_t footer[24];
    if (!readAt(ctx, cdOffset - 24, footer, 24) || memcmp(footer + 8, "APK Sig Block 42", 16) != 0)
        return 0;
    uint64_t blockSize = Le64(footer);
    if (blockSize < 24 || blockSize > cdOffset - 8 || blockSize > (32u << 20))
        return 0;
    uint64_t start = cdOffset - blockSize - 8;
    size_t pairsLen = (size_t)(blockSize - 24);
    uint8_t *pairs = (uint8_t *)malloc(pairsLen ? pairsLen : 1);
    if (!pairs)
        return 0;
    if (!readAt(ctx, start + 8, pairs, pairsLen)) {
        free(pairs);
        return 0;
    }
    const uint32_t ids[2] = {0x7109871a, 0xf05368c0};
    for (int want = 0; want < 2 && !result; want++) {
        size_t at = 0;
        while (at + 12 <= pairsLen) {
            uint64_t len = Le64(pairs + at);
            if (len < 4 || len > pairsLen - at - 8)
                break;
            uint32_t id = Le32(pairs + at + 8);
            const uint8_t *v = pairs + at + 12;
            size_t vLen = (size_t)len - 4;
            at += 8 + (size_t)len;
            if (id != ids[want])
                continue;
            // signers sequence -> first signer -> signed data -> skip digests -> certificates -> first
            if (vLen < 4)
                break;
            size_t signersLen = Le32(v);
            if (signersLen > vLen - 4 || signersLen < 4)
                break;
            const uint8_t *signer = v + 4 + 4;
            size_t signerLen = Le32(v + 4);
            if (signerLen > signersLen - 4 || signerLen < 4)
                break;
            size_t sdLen = Le32(signer);
            if (sdLen > signerLen - 4 || sdLen < 8)
                break;
            const uint8_t *sd = signer + 4;
            size_t digestsLen = Le32(sd);
            if (digestsLen > sdLen - 8)
                break;
            const uint8_t *certs = sd + 4 + digestsLen;
            size_t certsLen = Le32(certs);
            if (certsLen > sdLen - 8 - digestsLen || certsLen < 4)
                break;
            size_t certLen = Le32(certs + 4);
            if (certLen > certsLen - 4 || certLen == 0)
                break;
            memcpy(der, certs + 8, certLen < cap ? certLen : cap);
            result = certLen;
            break;
        }
    }
    Wipe(pairs, pairsLen);
    free(pairs);
    return result;
}

}  // namespace vault
