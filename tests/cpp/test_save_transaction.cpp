// EOL 73 P01: Host fault-injection & contract tests for port/linux/platform/save_transaction.h.
// Covers single-owner handle lifecycle (no double close), transactional write/commit/abort,
// disk-full / fsync / fclose / checksum failure preserving prior save, atomic rename fallback
// with backup rollback, interrupted backup recovery, bounded chunk math, and src/ wiring.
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

std::vector<unsigned char> MakeValidSaveBytes(unsigned char seed)
{
    std::vector<unsigned char> buf((size_t)kPcSaveFileSize, seed);
    buf[0] = 'B';
    buf[1] = 'L';
    buf[2] = 'O';
    buf[3] = 'C';
    buf[4] = 'K';
    for (int block = 1; block < 28; ++block)
        memcpy(&buf[5 + 0x138 + (block - 1) * 1000], "BLOCK", 5);
    uint32_t sum = 0;
    for (size_t i = 0; i < (size_t)kPcSaveFileSize - (size_t)kPcSaveChecksumSize; ++i)
        sum += (uint32_t)buf[i];
    const size_t tail = (size_t)kPcSaveFileSize - (size_t)kPcSaveChecksumSize;
    buf[tail + 0] = (unsigned char)(sum & 0xffu);
    buf[tail + 1] = (unsigned char)((sum >> 8) & 0xffu);
    buf[tail + 2] = (unsigned char)((sum >> 16) & 0xffu);
    buf[tail + 3] = (unsigned char)((sum >> 24) & 0xffu);
    return buf;
}

struct VirtualFs
{
    std::map<std::string, std::vector<unsigned char> > files;
    bool forbidOverwriteRename;
    bool failSecondRename;
    bool corruptAfterSwap;
    int renameCalls;
    int syncDirCalls;
    std::vector<std::string> logs;

    VirtualFs()
        : forbidOverwriteRename(false), failSecondRename(false), corruptAfterSwap(false), renameCalls(0),
          syncDirCalls(0)
    {
    }
};

VirtualFs *gFs = NULL;

bool VfsExists(const char *path)
{
    return gFs && path && gFs->files.find(path) != gFs->files.end();
}

int VfsRename(const char *from, const char *to)
{
    if (!gFs || !from || !to)
        return -1;
    gFs->renameCalls++;
    std::map<std::string, std::vector<unsigned char> >::iterator it = gFs->files.find(from);
    if (it == gFs->files.end())
        return -1;
    if (gFs->forbidOverwriteRename && gFs->files.find(to) != gFs->files.end())
        return -1;
    if (gFs->failSecondRename && std::string(from).find(".gtaind.tmp") != std::string::npos)
        return -1;
    std::vector<unsigned char> data = it->second;
    if (gFs->corruptAfterSwap && std::string(from).find(".gtaind.tmp") != std::string::npos)
        data[data.size() - 1] ^= 0xffu;
    gFs->files[to] = data;
    gFs->files.erase(it);
    return 0;
}

int VfsRemove(const char *path)
{
    if (!gFs || !path)
        return -1;
    return gFs->files.erase(path) > 0 ? 0 : -1;
}

bool VfsVerify(const char *path)
{
    if (!gFs || !path)
        return false;
    std::map<std::string, std::vector<unsigned char> >::const_iterator it = gFs->files.find(path);
    if (it == gFs->files.end())
        return false;
    return ValidatePcSaveBuffer(it->second.empty() ? NULL : &it->second[0], it->second.size());
}

void VfsSyncDir(const char *path)
{
    (void)path;
    if (gFs)
        gFs->syncDirCalls++;
}

void VfsLog(const char *msg)
{
    if (gFs && msg)
        gFs->logs.push_back(msg);
}

FsOps MakeVfsOps()
{
    FsOps ops;
    ops.exists = VfsExists;
    ops.renameFile = VfsRename;
    ops.removeFile = VfsRemove;
    ops.verifySave = VfsVerify;
    ops.syncParentDir = VfsSyncDir;
    ops.logLine = VfsLog;
    return ops;
}

std::string ReadGameFile(const char *rel)
{
    const char *base = getenv("GTAIND_GAME_SRC");
    std::string path = (base && base[0]) ? std::string(base) + "/" + rel : std::string("src/") + rel;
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
    CASE("ValidatePcSaveBuffer accepts valid 198KB save and rejects bad size/tag/checksum", "SAVE-01");
    {
        std::vector<unsigned char> valid = MakeValidSaveBytes(0x41);
        CHECK(ValidatePcSaveBuffer(&valid[0], valid.size()));

        std::vector<unsigned char> badTag = valid;
        badTag[0] = 'X';
        CHECK(!ValidatePcSaveBuffer(&badTag[0], badTag.size()));

        std::vector<unsigned char> badSum = valid;
        badSum[badSum.size() - 1] ^= 0x01;
        CHECK(!ValidatePcSaveBuffer(&badSum[0], badSum.size()));

        CHECK(!ValidatePcSaveBuffer(&valid[0], valid.size() - 4));
        CHECK(!ValidatePcSaveBuffer(NULL, kPcSaveFileSize));
    }

    CASE("Single-owner handle TakeHandleForClose prevents double fclose on nested error paths", "SAVE-02");
    {
        VirtualFs vfs;
        gFs = &vfs;
        FsOps ops = MakeVfsOps();
        vfs.files["/user/GTASAsf1.b"] = MakeValidSaveBytes(0x11);

        SaveWriteTransaction txn;
        CHECK(txn.Begin(ops, "/user/GTASAsf1.b"));
        txn.MarkHandleOpened();
        CHECK(txn.IsHandleOpen());

        // First close (e.g. inside SaveWorkBuffer write error) takes ownership once
        CHECK(txn.TakeHandleForClose());
        CHECK(!txn.IsHandleOpen());
        // Second close (e.g. GenericSave error exit) must NOT close handle again!
        CHECK(!txn.TakeHandleForClose());

        txn.MarkFailed();
        CommitError err = txn.FinishAfterClose(ops, false, true);
        CHECK(err != kCommitOk);
        CHECK(!txn.IsActive());
        // Original save preserved intact
        CHECK(vfs.files["/user/GTASAsf1.b"][10] == 0x11);
        gFs = NULL;
    }

    CASE("Successful transactional commit atomically replaces previous save and cleans temp", "SAVE-03");
    {
        VirtualFs vfs;
        gFs = &vfs;
        FsOps ops = MakeVfsOps();
        vfs.files["/user/GTASAsf2.b"] = MakeValidSaveBytes(0x22);

        SaveWriteTransaction txn;
        CHECK(txn.Begin(ops, "/user/GTASAsf2.b"));
        txn.MarkHandleOpened();
        vfs.files[txn.TempPath()] = MakeValidSaveBytes(0x77);
        CHECK(txn.TakeHandleForClose());
        CHECK_EQ((int)txn.FinishAfterClose(ops, true, false), (int)kCommitOk);

        CHECK(vfs.files["/user/GTASAsf2.b"][10] == 0x77);
        CHECK(!VfsExists("/user/GTASAsf2.b.gtaind.tmp"));
        CHECK(vfs.syncDirCalls == 1);
        gFs = NULL;
    }

    CASE("Write failure / disk full / corrupt temp preserves existing valid save", "SAVE-04");
    {
        VirtualFs vfs;
        gFs = &vfs;
        FsOps ops = MakeVfsOps();
        vfs.files["/user/GTASAsf3.b"] = MakeValidSaveBytes(0x33);

        // Case A: sync/close failed (e.g. ENOSPC on flush/fsync)
        SaveWriteTransaction txn;
        CHECK(txn.Begin(ops, "/user/GTASAsf3.b"));
        txn.MarkHandleOpened();
        vfs.files[txn.TempPath()] = MakeValidSaveBytes(0x99);
        CHECK(txn.TakeHandleForClose());
        CHECK_EQ((int)txn.FinishAfterClose(ops, false, false), (int)kCommitSyncCloseFailed);
        CHECK(vfs.files["/user/GTASAsf3.b"][10] == 0x33);
        CHECK(!VfsExists("/user/GTASAsf3.b.gtaind.tmp"));

        // Case B: temp file truncated/corrupt checksum
        CHECK(txn.Begin(ops, "/user/GTASAsf3.b"));
        txn.MarkHandleOpened();
        std::vector<unsigned char> trunc(1024, 0x55);
        vfs.files[txn.TempPath()] = trunc;
        CHECK(txn.TakeHandleForClose());
        CHECK_EQ((int)txn.FinishAfterClose(ops, true, false), (int)kCommitValidateFailed);
        CHECK(vfs.files["/user/GTASAsf3.b"][10] == 0x33);
        CHECK(!VfsExists("/user/GTASAsf3.b.gtaind.tmp"));
        gFs = NULL;
    }

    CASE("Fallback rename over existing file via .gtaind.bak succeeds and rolls back on failure", "SAVE-05");
    {
        VirtualFs vfs;
        gFs = &vfs;
        FsOps ops = MakeVfsOps();
        vfs.forbidOverwriteRename = true;
        vfs.files["/user/GTASAsf4.b"] = MakeValidSaveBytes(0x44);

        // Fallback swap succeeds
        SaveWriteTransaction txn;
        CHECK(txn.Begin(ops, "/user/GTASAsf4.b"));
        txn.MarkHandleOpened();
        vfs.files[txn.TempPath()] = MakeValidSaveBytes(0x88);
        CHECK(txn.TakeHandleForClose());
        CHECK_EQ((int)txn.FinishAfterClose(ops, true, false), (int)kCommitOk);
        CHECK(vfs.files["/user/GTASAsf4.b"][10] == 0x88);
        CHECK(!VfsExists("/user/GTASAsf4.b.gtaind.bak"));

        // Fallback swap fails at second rename -> must roll back to 0x88!
        vfs.failSecondRename = true;
        CHECK(txn.Begin(ops, "/user/GTASAsf4.b"));
        txn.MarkHandleOpened();
        vfs.files[txn.TempPath()] = MakeValidSaveBytes(0xAA);
        CHECK(txn.TakeHandleForClose());
        CHECK_EQ((int)txn.FinishAfterClose(ops, true, false), (int)kCommitRenameFailed);
        CHECK(VfsExists("/user/GTASAsf4.b"));
        CHECK(vfs.files["/user/GTASAsf4.b"][10] == 0x88);
        CHECK(!VfsExists("/user/GTASAsf4.b.gtaind.tmp"));

        // Fallback swap produces corrupt target -> must roll back to 0x88!
        vfs.failSecondRename = false;
        vfs.corruptAfterSwap = true;
        CHECK(txn.Begin(ops, "/user/GTASAsf4.b"));
        txn.MarkHandleOpened();
        vfs.files[txn.TempPath()] = MakeValidSaveBytes(0xBB);
        CHECK(txn.TakeHandleForClose());
        CHECK_EQ((int)txn.FinishAfterClose(ops, true, false), (int)kCommitRenameFailed);
        CHECK(VfsExists("/user/GTASAsf4.b"));
        CHECK(vfs.files["/user/GTASAsf4.b"][10] == 0x88);
        gFs = NULL;
    }

    CASE("RecoverInterruptedBackup restores valid .gtaind.bak when target is missing", "SAVE-06");
    {
        VirtualFs vfs;
        gFs = &vfs;
        FsOps ops = MakeVfsOps();
        vfs.files["/user/GTASAsf5.b.gtaind.bak"] = MakeValidSaveBytes(0x55);

        CHECK(RecoverInterruptedBackup(ops, "/user/GTASAsf5.b"));
        CHECK(VfsExists("/user/GTASAsf5.b"));
        CHECK(vfs.files["/user/GTASAsf5.b"][10] == 0x55);
        CHECK(!VfsExists("/user/GTASAsf5.b.gtaind.bak"));

        // Does NOT overwrite existing target
        vfs.files["/user/GTASAsf5.b.gtaind.bak"] = MakeValidSaveBytes(0x66);
        CHECK(!RecoverInterruptedBackup(ops, "/user/GTASAsf5.b"));
        CHECK(vfs.files["/user/GTASAsf5.b"][10] == 0x55);
        gFs = NULL;
    }

    CASE("VerifyPcSaveFileOnDisk works on real temp file in scratch directory", "SAVE-07");
    {
        std::vector<unsigned char> good = MakeValidSaveBytes(0x2A);
        const char *goodPath = "save_txn_good_test.b";
        FILE *fp = fopen(goodPath, "wb");
        CHECK(fp != NULL);
        if (fp)
        {
            CHECK_EQ(fwrite(&good[0], 1, good.size(), fp), good.size());
            fclose(fp);
        }
        CHECK(VerifyPcSaveFileOnDisk(goodPath));
        remove(goodPath);

        const char *badPath = "save_txn_bad_test.b";
        good[1234] ^= 0x55;
        fp = fopen(badPath, "wb");
        CHECK(fp != NULL);
        if (fp)
        {
            CHECK_EQ(fwrite(&good[0], 1, good.size(), fp), good.size());
            fclose(fp);
        }
        CHECK(!VerifyPcSaveFileOnDisk(badPath));
        remove(badPath);
    }

    CASE("Bounded chunk arithmetic and benign fsync errno classification", "SAVE-08");
    {
        CHECK_EQ(ComputeSafeChunk(0, kPcSaveWorkBufferSize, 100), 100);
        CHECK_EQ(ComputeSafeChunk(kPcSaveWorkBufferSize - 10, kPcSaveWorkBufferSize, 100), 10);
        CHECK_EQ(ComputeSafeChunk(kPcSaveWorkBufferSize, kPcSaveWorkBufferSize, 100), 0);
        CHECK_EQ(ComputeSafeChunk(kPcSaveWorkBufferSize + 1, kPcSaveWorkBufferSize, 100), 0);
        CHECK_EQ(ComputeSafeChunk(0, kPcSaveWorkBufferSize, -5), 0);
        CHECK_EQ(ComputeSafeChunk(0, 1000, 2000), 1000);

        CHECK(IsBenignFsyncErrno(EINVAL));
        CHECK(IsBenignFsyncErrno(ENOSYS));
        CHECK(IsBenignFsyncErrno(EOPNOTSUPP));
        CHECK(!IsBenignFsyncErrno(EROFS));
        CHECK(!IsBenignFsyncErrno(EBADF));
        CHECK(!IsBenignFsyncErrno(ENOSPC));
        CHECK(!IsBenignFsyncErrno(EIO));
    }

    CASE("Production src/ wiring contract for transactional save & single-owner close", "SAVE-09");
    {
        const std::string ggs = ReadGameFile("Game/SaveLoad/GenericGameStorage_overlap.cpp");
        const std::string fmgr = ReadGameFile("Game/Core/FileMgr.cpp");
        const std::string pcsave = ReadGameFile("Game/SaveLoad/PCSave.cpp");

        CHECK(ggs.find("PortSaveTxnBeginWrite") != std::string::npos);
        CHECK(ggs.find("PortSaveTxnTakeHandle") != std::string::npos);
        CHECK(ggs.find("PortSaveTxnFinish") != std::string::npos);
        CHECK(ggs.find("PortFileMgrSyncAndClose") != std::string::npos);
        CHECK(ggs.find("ComputeSafeChunk") != std::string::npos);
        CHECK(ggs.find("if (!SaveWorkBuffer(false))") != std::string::npos);
        CHECK(fmgr.find("PortFileMgrSyncAndClose") != std::string::npos);
        CHECK(fmgr.find("if (id == 0)") != std::string::npos);
        CHECK(pcsave.find("PortSaveTxnRecoverSlot") != std::string::npos);
    }

    return gtaind_test::Finish("save_transaction");
}
