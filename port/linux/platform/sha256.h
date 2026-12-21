// v1.1.0 (55) P05: SHA-256 (FIPS 180-4), for the plugin approvals (plugin_policy.h): a plugin or script is run
// only when its bytes are the ones the player approved. C++98, no game headers: host-tested with the standard
// vectors (tests/cpp/test_plugin_policy.cpp).
#ifndef GTAIND_SHA256_H
#define GTAIND_SHA256_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace gtaind_sha256
{

class Hasher
{
  public:
    Hasher() { Reset(); }

    void Reset()
    {
        static const uint32_t init[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                                         0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
        memcpy(h_, init, sizeof(h_));
        bits_ = 0;
        used_ = 0;
    }

    void Update(const void *data, size_t size)
    {
        const unsigned char *p = (const unsigned char *)data;
        bits_ += (uint64_t)size * 8u;
        while (size > 0) {
            size_t take = 64 - used_;
            if (take > size)
                take = size;
            memcpy(block_ + used_, p, take);
            used_ += take;
            p += take;
            size -= take;
            if (used_ == 64) {
                Block(block_);
                used_ = 0;
            }
        }
    }

    // 64 lowercase hex characters and a terminator into out[65]
    void FinishHex(char out[65])
    {
        unsigned char digest[32];
        Finish(digest);
        static const char hex[] = "0123456789abcdef";
        for (int i = 0; i < 32; i++) {
            out[i * 2] = hex[digest[i] >> 4];
            out[i * 2 + 1] = hex[digest[i] & 15];
        }
        out[64] = 0;
    }

    void Finish(unsigned char digest[32])
    {
        uint64_t bits = bits_;
        unsigned char pad = 0x80;
        UpdateNoCount(&pad, 1);
        unsigned char zero = 0;
        while (used_ != 56)
            UpdateNoCount(&zero, 1);
        unsigned char length[8];
        for (int i = 0; i < 8; i++)
            length[i] = (unsigned char)(bits >> (56 - 8 * i));
        UpdateNoCount(length, 8);
        for (int i = 0; i < 8; i++) {
            digest[i * 4] = (unsigned char)(h_[i] >> 24);
            digest[i * 4 + 1] = (unsigned char)(h_[i] >> 16);
            digest[i * 4 + 2] = (unsigned char)(h_[i] >> 8);
            digest[i * 4 + 3] = (unsigned char)h_[i];
        }
        Reset();
    }

  private:
    uint32_t h_[8];
    uint64_t bits_;
    unsigned char block_[64];
    size_t used_;

    void UpdateNoCount(const unsigned char *p, size_t size)
    {
        for (size_t i = 0; i < size; i++) {
            block_[used_++] = p[i];
            if (used_ == 64) {
                Block(block_);
                used_ = 0;
            }
        }
    }

    static uint32_t Rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

    void Block(const unsigned char *b)
    {
        static const uint32_t k[64] = {
            0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
            0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
            0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
            0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
            0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
            0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
            0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
            0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};
        uint32_t w[64];
        for (int i = 0; i < 16; i++)
            w[i] = ((uint32_t)b[i * 4] << 24) | ((uint32_t)b[i * 4 + 1] << 16) | ((uint32_t)b[i * 4 + 2] << 8) |
                   (uint32_t)b[i * 4 + 3];
        for (int i = 16; i < 64; i++) {
            uint32_t s0 = Rotr(w[i - 15], 7) ^ Rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            uint32_t s1 = Rotr(w[i - 2], 17) ^ Rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h_[0], bb = h_[1], c = h_[2], d = h_[3], e = h_[4], f = h_[5], g = h_[6], h = h_[7];
        for (int i = 0; i < 64; i++) {
            uint32_t S1 = Rotr(e, 6) ^ Rotr(e, 11) ^ Rotr(e, 25);
            uint32_t ch = (e & f) ^ (~e & g);
            uint32_t t1 = h + S1 + ch + k[i] + w[i];
            uint32_t S0 = Rotr(a, 2) ^ Rotr(a, 13) ^ Rotr(a, 22);
            uint32_t maj = (a & bb) ^ (a & c) ^ (bb & c);
            uint32_t t2 = S0 + maj;
            h = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = bb;
            bb = a;
            a = t1 + t2;
        }
        h_[0] += a;
        h_[1] += bb;
        h_[2] += c;
        h_[3] += d;
        h_[4] += e;
        h_[5] += f;
        h_[6] += g;
        h_[7] += h;
    }
};

// A file's SHA-256 (hex), read in 64 KiB pieces; false when it cannot be read or is past maxBytes.
inline bool FileHex(const char *path, char out[65], unsigned long maxBytes)
{
    FILE *file = fopen(path, "rb");
    if (!file)
        return false;
    Hasher h;
    unsigned char buffer[65536];
    unsigned long total = 0;
    size_t n;
    bool ok = true;
    while ((n = fread(buffer, 1, sizeof(buffer), file)) > 0) {
        total += (unsigned long)n;
        if (total > maxBytes) {
            ok = false;
            break;
        }
        h.Update(buffer, n);
    }
    if (ferror(file))
        ok = false;
    fclose(file);
    if (ok)
        h.FinishHex(out);
    return ok;
}

}  // namespace gtaind_sha256

#endif
