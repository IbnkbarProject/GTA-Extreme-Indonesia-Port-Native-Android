// EOL 73 P01: Platform bridge connecting gtaind_save::SaveWriteTransaction with POSIX/Android filesystem & ResolvePath.
#include "save_transaction.h"

#include "platform.h"
#include "port_log.h"

#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <string>

#undef fopen
#undef chdir
#undef mkdir
#undef getcwd

namespace
{

static gtaind_save::SaveWriteTransaction gTxn;

bool PosixExists(const char *path)
{
    if (!path || !path[0])
        return false;
    struct stat st;
    return stat(path, &st) == 0;
}

int PosixRename(const char *from, const char *to)
{
    if (!from || !to)
        return -1;
    return rename(from, to);
}

int PosixRemove(const char *path)
{
    if (!path || !path[0])
        return -1;
    return unlink(path);
}

void PosixSyncParentDir(const char *path)
{
    if (!path || !path[0])
        return;
    const char *slash = strrchr(path, '/');
    char dirPath[512];
    if (!slash)
    {
        gtaind_save::CopyStr(dirPath, sizeof(dirPath), ".");
    }
    else if (slash == path)
    {
        gtaind_save::CopyStr(dirPath, sizeof(dirPath), "/");
    }
    else
    {
        const size_t len = (size_t)(slash - path);
        if (len + 1 > sizeof(dirPath))
            return;
        memcpy(dirPath, path, len);
        dirPath[len] = '\0';
    }
    int dfd = open(dirPath, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (dfd >= 0)
    {
        (void)fsync(dfd);
        close(dfd);
    }
}

void PosixLog(const char *msg)
{
    if (msg && msg[0])
        PortLogf("[save] ", "%s", msg);
}

gtaind_save::FsOps MakePosixOps()
{
    gtaind_save::FsOps ops;
    ops.exists = PosixExists;
    ops.renameFile = PosixRename;
    ops.removeFile = PosixRemove;
    ops.verifySave = gtaind_save::VerifyPcSaveFileOnDisk;
    ops.syncParentDir = PosixSyncParentDir;
    ops.logLine = PosixLog;
    return ops;
}

}  // namespace

extern "C" const char *PortSaveTxnBeginWrite(const char *gameSaveName)
{
    if (!gameSaveName || !gameSaveName[0])
        return NULL;
    std::string resolved = ResolvePath(gameSaveName);
    if (resolved.empty())
        return NULL;
    gtaind_save::FsOps ops = MakePosixOps();
    if (!gTxn.Begin(ops, resolved.c_str()))
        return NULL;
    return gTxn.TempPath();
}

extern "C" void PortSaveTxnMarkOpened(void)
{
    gTxn.MarkHandleOpened();
}

extern "C" void PortSaveTxnMarkFailed(void)
{
    gTxn.MarkFailed();
}

extern "C" int PortSaveTxnIsActive(void)
{
    return gTxn.IsActive() ? 1 : 0;
}

extern "C" int PortSaveTxnTakeHandle(void)
{
    return gTxn.TakeHandleForClose() ? 1 : 0;
}

extern "C" int PortSaveTxnFinish(int syncAndCloseOk, int abortRequested)
{
    gtaind_save::FsOps ops = MakePosixOps();
    char targetCopy[512];
    gtaind_save::CopyStr(targetCopy, sizeof(targetCopy), gTxn.TargetPath());
    gtaind_save::CommitError err = gTxn.FinishAfterClose(ops, syncAndCloseOk != 0, abortRequested != 0);
    if (err == gtaind_save::kCommitRollbackFailedBackupKept)
    {
        PortLogf("[save] ", "transactional save swap and rollback failed for '%s'; .gtaind.bak kept for recovery",
                 targetCopy);
    }
    else if (err != gtaind_save::kCommitOk && err != gtaind_save::kCommitNotActive)
    {
        PortLogf("[save] ", "transactional save aborted (err=%d) for '%s'; previous save preserved", (int)err,
                 targetCopy);
    }
    return err == gtaind_save::kCommitOk ? 1 : 0;
}

extern "C" void PortSaveTxnRecoverSlot(const char *gameSaveName)
{
    if (!gameSaveName || !gameSaveName[0])
        return;
    std::string resolved = ResolvePath(gameSaveName);
    if (resolved.empty())
        return;
    gtaind_save::FsOps ops = MakePosixOps();
    (void)gtaind_save::RecoverInterruptedBackup(ops, resolved.c_str());
}
