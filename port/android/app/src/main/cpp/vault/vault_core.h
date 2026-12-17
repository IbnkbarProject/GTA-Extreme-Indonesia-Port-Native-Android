// The launcher's vault (libgtaind_vault.so): the community link, the donation QRIS image and the YouTube link, encrypted at build time
// by port/android/tools/gen_vault.py with ChaCha20 (RFC 8439) under keys derived from the signing certificate's
// SHA-256 and the application id. A re-signed or renamed APK derives other keys, its plaintext fails the SHA-256
// check, and the vault gives nothing. Pure code (no JNI) so the host tests can link it.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace vault {

// v1.0.0: the Telegram bot token and chat id port.log reports go to (LogReporter.java)
enum Item { kItemLink = 0, kItemQris = 1, kItemYoutube = 2, kItemReportBotToken = 3, kItemReportChatId = 4 };

// SHA-256 (FIPS 180-4)
struct Sha256 {
    uint32_t h[8];
    uint64_t len;
    uint8_t buf[64];
    size_t used;
};
void Sha256Init(Sha256 &s);
void Sha256Update(Sha256 &s, const void *data, size_t n);
void Sha256Final(Sha256 &s, uint8_t out[32]);
void Sha256Of(const void *data, size_t n, uint8_t out[32]);

// ChaCha20 (RFC 8439 §2.4): XORs n bytes with the key stream from block counter `counter`
void ChaCha20Xor(const uint8_t key[32], const uint8_t nonce[12], uint32_t counter, const uint8_t *in, uint8_t *out,
                 size_t n);

// Decrypts one item for (cert_sha256, package). On success returns a malloc'd buffer of *outLen bytes (the caller
// zeroes and frees it with Release); NULL when the key is wrong or the data was changed
uint8_t *Open(Item item, const uint8_t certSha256[32], const char *package, size_t packageLen, size_t *outLen);
void Release(uint8_t *data, size_t len);

// Overwrites memory so the optimiser keeps the stores
void Wipe(void *p, size_t n);

// The APK Signing Block (v2 0x7109871a, else v3 0xf05368c0): the first signer's first certificate, DER. `readAt`
// reads n bytes at offset into dst and returns false past the end; fileSize is the APK's length. Returns the DER's
// length (0 if there is no such block) and copies at most cap bytes into der
typedef bool (*ReadAt)(void *ctx, uint64_t offset, void *dst, size_t n);
size_t ApkSigningCert(ReadAt readAt, void *ctx, uint64_t fileSize, uint8_t *der, size_t cap);

}  // namespace vault
