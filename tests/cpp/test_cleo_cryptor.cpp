// REG-002 CLEO FYP XOR-16 decryption. Production header: port/linux/platform/cleo_cryptor.h.
//
// The fixture is synthetic: an FYP-shaped payload is built here from the documented layout (15-byte header, XOR-16
// body, 16-byte key, 204-byte stub with three derived int32 constants). No third-party script is stored.
#include "harness.h"
#include "cleo_cryptor.h"

#include <vector>

namespace {

const unsigned char kStubPart0[48] = {
    0x9F, 0x0A, 0x03, 0x00, 0x00, 0x0A, 0x00, 0x03, 0x00, 0x00, 0x04, 0x10, 0x8D, 0x0A, 0x03, 0x00,
    0x00, 0x04, 0x04, 0x04, 0x00, 0x03, 0x00, 0x00, 0x85, 0x00, 0x03, 0x01, 0x00, 0x03, 0x00, 0x00,
    0x0E, 0x00, 0x03, 0x00, 0x00, 0x01, 0xF1, 0xFF, 0xFF, 0xFF, 0x0E, 0x00, 0x03, 0x01, 0x00, 0x01};
const unsigned char kStubPart1[124] = {
    0x06, 0x00, 0x03, 0x02, 0x00, 0x04, 0x00, 0x85, 0x00, 0x03, 0x03, 0x00, 0x03, 0x02, 0x00, 0x16, 0x00, 0x03,
    0x03, 0x00, 0x05, 0x10, 0x00, 0x12, 0x00, 0x03, 0x03, 0x00, 0x05, 0x10, 0x00, 0x85, 0x00, 0x03, 0x04, 0x00,
    0x03, 0x02, 0x00, 0x62, 0x00, 0x03, 0x04, 0x00, 0x03, 0x03, 0x00, 0x5A, 0x00, 0x03, 0x04, 0x00, 0x03, 0x01,
    0x00, 0x8D, 0x0A, 0x03, 0x04, 0x00, 0x04, 0x01, 0x04, 0x00, 0x03, 0x04, 0x00, 0x85, 0x00, 0x03, 0x05, 0x00,
    0x03, 0x00, 0x00, 0x5A, 0x00, 0x03, 0x05, 0x00, 0x03, 0x02, 0x00, 0x8D, 0x0A, 0x03, 0x05, 0x00, 0x04, 0x01,
    0x04, 0x00, 0x03, 0x06, 0x00, 0x12, 0x0B, 0x03, 0x06, 0x00, 0x03, 0x04, 0x00, 0x03, 0x06, 0x00, 0x8C, 0x0A,
    0x03, 0x05, 0x00, 0x04, 0x01, 0x03, 0x06, 0x00, 0x04, 0x00, 0x06, 0x00, 0x03, 0x06, 0x00, 0x01};
const unsigned char kStubPart2[12] = {0x0A, 0x00, 0x03, 0x02, 0x00, 0x04, 0x01, 0x19, 0x00, 0x03, 0x02, 0x00};
const unsigned char kStubPart3[7] = {0x4D, 0x00, 0x03, 0x06, 0x00, 0x51, 0x00};

void PutI32(std::vector<unsigned char> &b, size_t at, int v)
{
    unsigned int u = (unsigned int)v;
    b[at] = (unsigned char)(u & 0xFF);
    b[at + 1] = (unsigned char)((u >> 8) & 0xFF);
    b[at + 2] = (unsigned char)((u >> 16) & 0xFF);
    b[at + 3] = (unsigned char)((u >> 24) & 0xFF);
}

// plain: the decrypted body; returns a full FYP file (header + encrypted body + key + stub + a trailing banner)
std::vector<unsigned char> MakeFyp(const std::vector<unsigned char> &plain, const unsigned char key[16])
{
    const size_t bodyLen = plain.size();
    const size_t keyOff = 15 + bodyLen;
    const size_t stubOff = keyOff + 16;
    std::vector<unsigned char> b(stubOff + 204 + 6, 0);
    const unsigned char hdrPrefix[6] = {0x07, 0x00, 0x03, 0x00, 0x00, 0x01};
    const unsigned char hdrSuffix[5] = {0x50, 0x00, 0x03, 0x00, 0x00};
    memcpy(&b[0], hdrPrefix, 6);
    PutI32(b, 6, -(int)stubOff);
    memcpy(&b[10], hdrSuffix, 5);
    for (size_t i = 0; i < bodyLen; i++)
        b[15 + i] = (unsigned char)(plain[i] ^ key[i & 15]);
    memcpy(&b[keyOff], key, 16);
    unsigned char *s = &b[stubOff];
    memcpy(s, kStubPart0, 48);
    PutI32(b, stubOff + 48, -(int)keyOff);
    memcpy(s + 52, kStubPart1, 124);
    PutI32(b, stubOff + 176, -(int)(stubOff + 59));
    memcpy(s + 180, kStubPart2, 12);
    s[192] = 0x01;
    PutI32(b, stubOff + 193, (int)(bodyLen - 1));
    memcpy(s + 197, kStubPart3, 7);
    return b;
}

}  // namespace

int main()
{
    using port_cleo_cryptor::TryDecryptFyp;
    const unsigned char key[16] = {0x13, 0x37, 0xA5, 0x5A, 0x01, 0x02, 0x03, 0x04,
                                   0xF0, 0x0F, 0x99, 0x66, 0x42, 0x24, 0x7E, 0xE7};

    CASE("a valid FYP payload decrypts in place and jumps to the body", "REG-002");
    {
        std::vector<unsigned char> plain;
        for (int i = 0; i < 77; i++)
            plain.push_back((unsigned char)(i * 7 + 3));
        std::vector<unsigned char> f = MakeFyp(plain, key);
        size_t n = TryDecryptFyp(&f[0], f.size());
        CHECK_EQ(n, plain.size());
        bool same = memcmp(&f[15], &plain[0], plain.size()) == 0;
        CHECK(same);
        // 0002: jump -15 then NOPs
        CHECK(f[0] == 0x02 && f[1] == 0x00 && f[2] == 0x01 && f[3] == 0xF1 && f[4] == 0xFF && f[5] == 0xFF &&
              f[6] == 0xFF);
        bool nops = true;
        for (int i = 7; i < 15; i++)
            nops &= f[i] == 0;
        CHECK(nops);
    }

    CASE("one changed stub byte: not touched", "REG-002");
    {
        std::vector<unsigned char> plain(40, 0x55);
        std::vector<unsigned char> f = MakeFyp(plain, key);
        f[15 + 40 + 16 + 100] ^= 1;
        std::vector<unsigned char> before = f;
        CHECK_EQ(TryDecryptFyp(&f[0], f.size()), (size_t)0);
        CHECK(f == before);
    }

    CASE("wrong derived constant (body length - 1): not touched", "REG-002");
    {
        std::vector<unsigned char> plain(40, 0x11);
        std::vector<unsigned char> f = MakeFyp(plain, key);
        size_t stubOff = 15 + 40 + 16;
        PutI32(f, stubOff + 193, 41);
        std::vector<unsigned char> before = f;
        CHECK_EQ(TryDecryptFyp(&f[0], f.size()), (size_t)0);
        CHECK(f == before);
    }

    CASE("truncated, null, non-negative and INT_MIN stub offsets are refused", "REG-002");
    {
        std::vector<unsigned char> plain(20, 0x22);
        std::vector<unsigned char> f = MakeFyp(plain, key);
        CHECK_EQ(TryDecryptFyp(&f[0], f.size() - 210), (size_t)0);
        CHECK_EQ(TryDecryptFyp(0, 1000), (size_t)0);
        std::vector<unsigned char> g = f;
        PutI32(g, 6, 5);
        CHECK_EQ(TryDecryptFyp(&g[0], g.size()), (size_t)0);
        PutI32(g, 6, (int)0x80000000u);
        CHECK_EQ(TryDecryptFyp(&g[0], g.size()), (size_t)0);
        PutI32(g, 6, -(int)(g.size() + 50));
        CHECK_EQ(TryDecryptFyp(&g[0], g.size()), (size_t)0);
    }

    CASE("an ordinary CLEO script is not mistaken for FYP", "REG-002");
    {
        std::vector<unsigned char> s(400, 0);
        s[0] = 0xA4;
        s[1] = 0x03;  // 03A4 script_name
        CHECK_EQ(TryDecryptFyp(&s[0], s.size()), (size_t)0);
    }

    return gtaind_test::Finish("cleo_cryptor");
}
