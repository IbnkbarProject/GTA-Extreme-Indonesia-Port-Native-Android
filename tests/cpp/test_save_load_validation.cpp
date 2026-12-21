// EOL 74 P02: Comprehensive behavioral tests for unified save load/write/metadata validation and rollback failure reporting.
#include "harness.h"
#include "save_transaction.h"

#include <errno.h>
#include <map>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

using namespace gtaind_save;

namespace
{

std::vector<unsigned char> MakeValidSave(unsigned char fill)
{
    std::vector<unsigned char> buf((size_t)kPcSaveFileSize, fill);
    buf[0] = 'B';
    buf[1] = 'L';
    buf[2] = 'O';
    buf[3] = 'C';
    buf[4] = 'K';
    for (int block = 1; block < 28; ++block)
        memcpy(&buf[5 + 0x138 + (block - 1) * 1000], "BLOCK", 5);
    uint32_t sum = 0;
    const size_t payload = (size_t)kPcSaveFileSize - (size_t)kPcSaveChecksumSize;
    for (size_t i = 0; i < payload; ++i)
        sum += (uint32_t)buf[i];
    buf[payload + 0] = (unsigned char)(sum & 0xffu);
    buf[payload + 1] = (unsigned char)((sum >> 8) & 0xffu);
    buf[payload + 2] = (unsigned char)((sum >> 16) & 0xffu);
    buf[payload + 3] = (unsigned char)((sum >> 24) & 0xffu);
    return buf;
}

bool RunStreamValidator(const unsigned char *data, size_t size, size_t chunkSize)
{
    PcSaveStreamValidator v;
    v.Reset((uint32_t)size);
    if (!v.OkSoFar())
        return false;
    size_t pos = 0;
    while (pos < size)
    {
        size_t n = size - pos;
        if (n > chunkSize)
            n = chunkSize;
        if (!v.Feed(data + pos, n))
            return false;
        pos += n;
    }
    return v.Finalize();
}

struct RollbackVfs
{
    std::map<std::string, std::vector<unsigned char> > files;
    bool forbidOverwrite;
    bool failTmpToTarget;
    bool failRollback;
    std::vector<std::string> logs;

    RollbackVfs() : forbidOverwrite(true), failTmpToTarget(true), failRollback(true) {}
};

RollbackVfs *gRvfs = NULL;

bool RvExists(const char *p) { return gRvfs && p && gRvfs->files.find(p) != gRvfs->files.end(); }
int RvRemove(const char *p) { return (gRvfs && p && gRvfs->files.erase(p) > 0) ? 0 : -1; }
bool RvVerify(const char *p)
{
    if (!gRvfs || !p)
        return false;
    std::map<std::string, std::vector<unsigned char> >::const_iterator it = gRvfs->files.find(p);
    if (it == gRvfs->files.end())
        return false;
    return ValidatePcSaveBuffer(it->second.empty() ? NULL : &it->second[0], it->second.size());
}
void RvLog(const char *m)
{
    if (gRvfs && m)
        gRvfs->logs.push_back(m);
}
int RvRename(const char *from, const char *to)
{
    if (!gRvfs || !from || !to)
        return -1;
    std::map<std::string, std::vector<unsigned char> >::iterator it = gRvfs->files.find(from);
    if (it == gRvfs->files.end())
        return -1;
    if (gRvfs->forbidOverwrite && gRvfs->files.find(to) != gRvfs->files.end())
        return -1;
    const std::string f(from);
    if (gRvfs->failTmpToTarget && f.find(".gtaind.tmp") != std::string::npos)
        return -1;
    if (gRvfs->failRollback && f.find(".gtaind.bak") != std::string::npos)
        return -1;
    std::vector<unsigned char> data = it->second;
    gRvfs->files[to] = data;
    gRvfs->files.erase(it);
    return 0;
}

FsOps MakeRvOps()
{
    FsOps ops;
    ops.exists = RvExists;
    ops.renameFile = RvRename;
    ops.removeFile = RvRemove;
    ops.verifySave = RvVerify;
    ops.syncParentDir = NULL;
    ops.logLine = RvLog;
    return ops;
}

std::string ReadFileAt(const char *envKey, const char *fallbackPrefix, const char *rel)
{
    const char *base = getenv(envKey);
    std::string path = (base && base[0]) ? std::string(base) + "/" + rel : std::string(fallbackPrefix) + rel;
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
    CASE("Reproducer: 0B, 1B, 3B, 4B zero/non-zero, 8B, 202752B all-zero all rejected identically", "SAVE74-01");
    {
        std::vector<unsigned char> z1(1, 0);
        std::vector<unsigned char> z3(3, 0);
        std::vector<unsigned char> z4(4, 0);
        std::vector<unsigned char> nz4(4, 0x42);
        std::vector<unsigned char> z8(8, 0);
        std::vector<unsigned char> z202k((size_t)kPcSaveFileSize, 0);

        const size_t chunks[] = {1, 3, 5, 4096, (size_t)kPcSaveWorkBufferSize};
        for (size_t c = 0; c < sizeof(chunks) / sizeof(chunks[0]); ++c)
        {
            CHECK(!RunStreamValidator(NULL, 0, chunks[c]));
            CHECK(!RunStreamValidator(&z1[0], z1.size(), chunks[c]));
            CHECK(!RunStreamValidator(&z3[0], z3.size(), chunks[c]));
            CHECK(!RunStreamValidator(&z4[0], z4.size(), chunks[c]));
            CHECK(!RunStreamValidator(&nz4[0], nz4.size(), chunks[c]));
            CHECK(!RunStreamValidator(&z8[0], z8.size(), chunks[c]));
            CHECK(!RunStreamValidator(&z202k[0], z202k.size(), chunks[c]));
        }
        CHECK(!ValidatePcSaveBuffer(NULL, 0));
        CHECK(!ValidatePcSaveBuffer(&z4[0], z4.size()));
        CHECK(!ValidatePcSaveBuffer(&z202k[0], z202k.size()));

        // Fail-fast on invalid file size before reading any chunk
        PcSaveStreamValidator vfSize;
        vfSize.Reset(4);
        CHECK(!vfSize.OkSoFar());
        vfSize.Reset(0);
        CHECK(!vfSize.OkSoFar());
    }

    CASE("Valid PC save accepted across arbitrary chunk splits; bad header/checksum/trunc/oversize rejected", "SAVE74-02");
    {
        std::vector<unsigned char> valid = MakeValidSave(0x17);
        const size_t chunks[] = {1, 2, 3, 5, 7, 1024, 4096, (size_t)kPcSaveWorkBufferSize};
        for (size_t c = 0; c < sizeof(chunks) / sizeof(chunks[0]); ++c)
            CHECK(RunStreamValidator(&valid[0], valid.size(), chunks[c]));
        CHECK(ValidatePcSaveBuffer(&valid[0], valid.size()));

        // Valid checksum but wrong header ("XLOCk")
        std::vector<unsigned char> badHdr = MakeValidSave(0x17);
        badHdr[0] = 'X';
        uint32_t sum = 0;
        const size_t payload = (size_t)kPcSaveFileSize - (size_t)kPcSaveChecksumSize;
        for (size_t i = 0; i < payload; ++i)
            sum += (uint32_t)badHdr[i];
        badHdr[payload + 0] = (unsigned char)(sum & 0xffu);
        badHdr[payload + 1] = (unsigned char)((sum >> 8) & 0xffu);
        badHdr[payload + 2] = (unsigned char)((sum >> 16) & 0xffu);
        badHdr[payload + 3] = (unsigned char)((sum >> 24) & 0xffu);
        CHECK(!ValidatePcSaveBuffer(&badHdr[0], badHdr.size()));
        CHECK(!RunStreamValidator(&badHdr[0], badHdr.size(), (size_t)kPcSaveWorkBufferSize));
        // Fail-fast on first chunk with bad header without reading the rest of the save
        {
            PcSaveStreamValidator vfHdr;
            vfHdr.Reset((uint32_t)kPcSaveFileSize);
            CHECK(vfHdr.OkSoFar());
            CHECK(!vfHdr.Feed(&badHdr[0], (size_t)kPcSaveWorkBufferSize));
        }

        // Valid header but flipped payload byte (bad checksum)
        std::vector<unsigned char> badSum = MakeValidSave(0x17);
        badSum[12345] ^= 0x01u;
        CHECK(!ValidatePcSaveBuffer(&badSum[0], badSum.size()));
        CHECK(!RunStreamValidator(&badSum[0], badSum.size(), (size_t)kPcSaveWorkBufferSize));

        // Truncated 202751 bytes
        std::vector<unsigned char> trunc(valid.begin(), valid.end() - 1);
        CHECK(!ValidatePcSaveBuffer(&trunc[0], trunc.size()));
        CHECK(!RunStreamValidator(&trunc[0], trunc.size(), (size_t)kPcSaveWorkBufferSize));

        // Oversized 202753 bytes
        std::vector<unsigned char> over = valid;
        over.push_back(0);
        CHECK(!ValidatePcSaveBuffer(&over[0], over.size()));
        CHECK(!RunStreamValidator(&over[0], over.size(), (size_t)kPcSaveWorkBufferSize));

        // Feed mismatch: expectedSize valid, actual fed truncated
        PcSaveStreamValidator v;
        v.Reset((uint32_t)kPcSaveFileSize);
        CHECK(v.Feed(&valid[0], (size_t)kPcSaveWorkBufferSize));
        CHECK(!v.Finalize());
    }

    CASE("Disk verification matches streaming validator on scratch files and read-only reference save", "SAVE74-03");
    {
        std::vector<unsigned char> zero202k((size_t)kPcSaveFileSize, 0);
        const char *zeroPath = "save74_zero202k.b";
        FILE *fp = fopen(zeroPath, "wb");
        CHECK(fp != NULL);
        if (fp)
        {
            CHECK_EQ(fwrite(&zero202k[0], 1, zero202k.size(), fp), zero202k.size());
            fclose(fp);
        }
        CHECK(!VerifyPcSaveFileOnDisk(zeroPath));
        remove(zeroPath);

        // Read-only check against real reference PC save if present on this machine.
        const char *refPath = "C:/Users/Administrator/Documents/GTA San Andreas User Files/GTASAsf2.b";
        FILE *rf = fopen(refPath, "rb");
        if (rf)
        {
            fclose(rf);
            CHECK(VerifyPcSaveFileOnDisk(refPath));
        }
    }

    CASE("Slot metadata validation: invalid month, NULL month, extreme values, unterminated mission name", "SAVE74-04");
    {
        CHECK(!IsValidPcSaveMonth(0));
        CHECK(IsValidPcSaveMonth(1));
        CHECK(IsValidPcSaveMonth(12));
        CHECK(!IsValidPcSaveMonth(13));
        CHECK(!IsValidPcSaveMonth(65535));

        char dateBuf[70];
        CHECK(FormatSafePcSaveDateTime(dateBuf, sizeof(dateBuf), 19, "Dec", 2026, 21, 30, 5));
        CHECK(std::string(dateBuf) == "19 Dec 2026 21:30:05");

        // NULL month & extreme fields must NOT crash and must stay null-terminated within buffer
        CHECK(!FormatSafePcSaveDateTime(dateBuf, sizeof(dateBuf), 65535, NULL, 65535, 99, 99, 99));
        CHECK(dateBuf[0] != '\0');
        CHECK(strlen(dateBuf) < sizeof(dateBuf));

        // Tiny output buffer remains bounded and null-terminated
        char tiny[8];
        FormatSafePcSaveDateTime(tiny, sizeof(tiny), 1, "January", 2026, 12, 0, 0);
        CHECK(strlen(tiny) < sizeof(tiny));

        // Unterminated mission name with control bytes
        unsigned char rawName[24];
        memset(rawName, 'A', sizeof(rawName));
        rawName[3] = 0x07;
        char cleanName[25];
        CopySanitizedMissionName(cleanName, sizeof(cleanName), rawName, sizeof(rawName));
        CHECK_EQ(strlen(cleanName), (size_t)24);
        CHECK_EQ(cleanName[3], ' ');
        CHECK_EQ(cleanName[24], '\0');
    }

    CASE("IsBenignFsyncErrno rejects EROFS and EBADF; rollback failure keeps .gtaind.bak and reports honestly", "SAVE74-05");
    {
        CHECK(IsBenignFsyncErrno(EINVAL));
        CHECK(IsBenignFsyncErrno(ENOSYS));
        CHECK(IsBenignFsyncErrno(EOPNOTSUPP));
        CHECK(!IsBenignFsyncErrno(EROFS));
        CHECK(!IsBenignFsyncErrno(EBADF));
        CHECK(!IsBenignFsyncErrno(ENOSPC));
        CHECK(!IsBenignFsyncErrno(EIO));

        RollbackVfs rvfs;
        gRvfs = &rvfs;
        FsOps ops = MakeRvOps();
        rvfs.files["/user/GTASAsf1.b"] = MakeValidSave(0x11);

        SaveWriteTransaction txn;
        CHECK(txn.Begin(ops, "/user/GTASAsf1.b"));
        txn.MarkHandleOpened();
        rvfs.files[txn.TempPath()] = MakeValidSave(0x22);
        CHECK(txn.TakeHandleForClose());
        CommitError err = txn.FinishAfterClose(ops, true, false);
        CHECK_EQ((int)err, (int)kCommitRollbackFailedBackupKept);
        CHECK(!RvExists("/user/GTASAsf1.b"));
        CHECK(RvExists("/user/GTASAsf1.b.gtaind.bak"));
        CHECK_EQ(rvfs.files["/user/GTASAsf1.b.gtaind.bak"][10], (unsigned char)0x11);
        CHECK(!rvfs.logs.empty());

        // Subsequent recovery restores .gtaind.bak once rename succeeds again
        rvfs.failRollback = false;
        CHECK(RecoverInterruptedBackup(ops, "/user/GTASAsf1.b"));
        CHECK(RvExists("/user/GTASAsf1.b"));
        CHECK_EQ(rvfs.files["/user/GTASAsf1.b"][10], (unsigned char)0x11);
        gRvfs = NULL;
    }

    CASE("Single tag and missing second block rejected with recomputed checksum", "SAVE75-04");
    {
        for (int n = 0; n < 3; ++n) {
            std::vector<unsigned char> bytes = MakeValidSave(0);
            if (n == 0) memset(&bytes[5], 0, bytes.size() - 5);
            if (n == 1) bytes[317] = 0;
            if (n == 2) bytes[317 + 26000] = 0;
            unsigned sum = 0;
            for (size_t i = 0; i < bytes.size() - 4; ++i) sum += bytes[i];
            for (int i = 0; i < 4; ++i) bytes[bytes.size() - 4 + i] = (unsigned char)(sum >> (i * 8));
            CHECK(!ValidatePcSaveBuffer(&bytes[0], bytes.size()));
            CHECK(!RunStreamValidator(&bytes[0], bytes.size(), 318));
        }
    }
    CASE("Repeated failures never rotate an invalid target over the last good backup", "SAVE75-05");
    {
        RollbackVfs disk;
        gRvfs = &disk;
        FsOps ops = MakeRvOps();
        const char *path = "slot", *bak = "slot.gtaind.bak";
        disk.files[path] = std::vector<unsigned char>(4, 0);
        disk.files[bak] = MakeValidSave(55);
        CHECK(!RecoverInterruptedBackup(ops, path));
        CHECK(RvVerify(bak) && RvExists(path));
        for (int i = 0; i < 2; ++i) {
            disk.files["slot.gtaind.tmp"] = MakeValidSave(12);
            CHECK(ReplaceFileSafelyEx(ops, "slot.gtaind.tmp", path) != kReplaceOk);
            CHECK(RvVerify(bak) && disk.files[bak][10] == 55);
        }
        disk.failRollback = false;
        CHECK(RecoverInterruptedBackup(ops, path));
        CHECK(RvVerify(path) && disk.files[path][10] == 55);
        CHECK(RvExists("slot.gtaind.rejected"));
        gRvfs = NULL;
    }

    CASE("Production wiring: GenericGameStorage_overlap, PCSave, save_transaction use unified validators", "SAVE74-06");
    {
        const std::string ggs = ReadFileAt("GTAIND_GAME_SRC", "src/", "Game/SaveLoad/GenericGameStorage_overlap.cpp");
        const std::string pc = ReadFileAt("GTAIND_GAME_SRC", "src/", "Game/SaveLoad/PCSave.cpp");
        const std::string txnCpp = ReadFileAt("GTAIND_GAME_SRC", "src/", "../port/linux/platform/save_transaction.cpp");

        CHECK(ggs.find("PcSaveStreamValidator") != std::string::npos);
        CHECK(ggs.find("SlotNumber < 0 || SlotNumber >= NUM_SAVE_SLOTS") != std::string::npos);
        CHECK(pc.find("CopySanitizedMissionName") != std::string::npos);
        CHECK(pc.find("FormatSafePcSaveDateTime") != std::string::npos);
        CHECK(pc.find("IsValidPcSaveMonth") != std::string::npos);
        CHECK(txnCpp.find("kCommitRollbackFailedBackupKept") != std::string::npos);
    }

    return gtaind_test::Finish("save_load_validation");
}
