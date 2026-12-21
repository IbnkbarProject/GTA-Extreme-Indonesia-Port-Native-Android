// EOL 73 P01: Transactional save game integrity, single-owner handle lifecycle, PC save format validation,
// and bounded work-buffer helpers. Pure C++98, zero game headers (host-testable with fault injection).
#pragma once

#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace gtaind_save
{

enum
{
    kPcSaveFileSize = 0x31800,     // 202752 bytes (198 KiB)
    kPcSaveBlockCount = 28,       // GenericGameStorage.h, eBlocks
    kPcSaveScriptsOffset = 5 + 0x138, // tag + CSimpleVariablesSaveStructure
    kPcSaveBlockTagLen = 5,        // "BLOCK"
    kPcSaveChecksumSize = 4,       // trailing little-endian sum of preceding bytes
    kPcSaveWorkBufferSize = 0xc800 // 51200 bytes
};

enum CommitError
{
    kCommitOk = 0,
    kCommitNotActive = 1,
    kCommitAlreadyFailed = 2,
    kCommitSyncCloseFailed = 3,
    kCommitValidateFailed = 4,
    kCommitRenameFailed = 5,
    kCommitRollbackFailedBackupKept = 6
};

enum ReplaceStatus
{
    kReplaceOk = 0,
    kReplaceFailedOriginalIntact = 1,
    kReplaceFailedRollbackFailedBackupKept = 2
};

// Streaming PC save validator used on load (CheckDataNotCorrupt) so write & load enforce identical rules:
// exact size 0x31800 (202752 bytes), leading 5-byte "BLOCK" tag, and trailing 32-bit LE checksum.
class PcSaveStreamValidator
{
public:
    PcSaveStreamValidator()
    {
        Reset(0);
    }

    void Reset(uint32_t expectedFileSize)
    {
        m_expectedSize = expectedFileSize;
        m_total = 0;
        m_sum = 0;
        m_headerCount = 0;
        m_match = m_followingBlocks = 0;
        m_failed = (expectedFileSize != (uint32_t)kPcSaveFileSize);
        memset(m_header, 0, sizeof(m_header));
        memset(m_tail, 0, sizeof(m_tail));
    }

    bool OkSoFar() const { return !m_failed; }

    bool Feed(const unsigned char *chunk, size_t len)
    {
        if (m_failed || !chunk || len == 0)
        {
            m_failed = true;
            return false;
        }
        if (len > (size_t)kPcSaveFileSize || m_total > (size_t)kPcSaveFileSize - len)
        {
            m_failed = true;
            return false;
        }
        const size_t payloadLimit = (size_t)kPcSaveFileSize - (size_t)kPcSaveChecksumSize;
        for (size_t i = 0; i < len; ++i)
        {
            const size_t pos = m_total + i;
            const unsigned char b = chunk[i];
            if (pos < (size_t)kPcSaveBlockTagLen)
            {
                m_header[pos] = b;
                m_headerCount++;
                if (m_headerCount == (size_t)kPcSaveBlockTagLen)
                {
                    if (m_header[0] != 'B' || m_header[1] != 'L' || m_header[2] != 'O' || m_header[3] != 'C' ||
                        m_header[4] != 'K')
                    {
                        m_failed = true;
                        return false;
                    }
                }
            }
            if (pos < payloadLimit)
            {
                m_sum += (uint32_t)b;
                // Block lengths after SIMPLE_VARIABLES are variable. Check the exact SCRIPTS
                // boundary and a minimum tag count across chunk splits. Padding can repeat
                // tags, so GenericLoad still validates each actual boundary on decode.
                if (pos >= kPcSaveScriptsOffset && m_followingBlocks < kPcSaveBlockCount - 1)
                {
                    if (b == "BLOCK"[m_match])
                    {
                        if (++m_match == kPcSaveBlockTagLen)
                        {
                            ++m_followingBlocks;
                            m_match = 0;
                        }
                    }
                    else if (pos < kPcSaveScriptsOffset + kPcSaveBlockTagLen)
                    {
                        m_failed = true;
                        return false;
                    }
                    else
                        m_match = b == 'B' ? 1u : 0u;
                }
            }
            else
                m_tail[pos - payloadLimit] = b;
        }
        m_total += len;
        return true;
    }

    bool Finalize() const
    {
        if (m_failed || m_expectedSize != (uint32_t)kPcSaveFileSize || m_total != (size_t)kPcSaveFileSize ||
            m_headerCount != (size_t)kPcSaveBlockTagLen)
        {
            return false;
        }
        if (m_header[0] != 'B' || m_header[1] != 'L' || m_header[2] != 'O' || m_header[3] != 'C' ||
            m_header[4] != 'K')
        {
            return false;
        }
        const uint32_t stored = (uint32_t)m_tail[0] | ((uint32_t)m_tail[1] << 8) | ((uint32_t)m_tail[2] << 16) |
                                ((uint32_t)m_tail[3] << 24);
        if (m_followingBlocks < kPcSaveBlockCount - 1)
            return false;
        return m_sum == stored;
    }

private:
    uint32_t m_expectedSize;
    size_t m_total;
    uint32_t m_sum;
    unsigned m_match, m_followingBlocks;
    size_t m_headerCount;
    unsigned char m_header[kPcSaveBlockTagLen];
    unsigned char m_tail[kPcSaveChecksumSize];
    bool m_failed;
};

static inline bool IsValidPcSaveMonth(unsigned month)
{
    return month >= 1u && month <= 12u;
}

static inline void CopySanitizedMissionName(char *dst, size_t dstCap, const unsigned char *src, size_t maxSrcLen)
{
    if (!dst || dstCap == 0)
        return;
    dst[0] = '\0';
    if (!src || maxSrcLen == 0)
        return;
    size_t limit = dstCap - 1;
    if (maxSrcLen < limit)
        limit = maxSrcLen;
    size_t i = 0;
    for (; i < limit && src[i] != 0; ++i)
    {
        const unsigned char c = src[i];
        dst[i] = (c >= 0x20u && c != 0x7fu) ? (char)c : ' ';
    }
    dst[i] = '\0';
}

static inline bool FormatSafePcSaveDateTime(char *out, size_t outCap, unsigned day, const char *monthName,
                                            unsigned year, unsigned hour, unsigned minute, unsigned second)
{
    if (!out || outCap == 0)
        return false;
    out[0] = '\0';
    const bool dateValid = (day >= 1u && day <= 31u && year >= 1970u && year <= 9999u && hour <= 23u &&
                            minute <= 59u && second <= 59u && monthName != NULL && monthName[0] != '\0');
    int written = 0;
    if (dateValid)
    {
        written = snprintf(out, outCap, "%02u %.16s %04u %02u:%02u:%02u", day, monthName, year, hour, minute, second);
    }
    else
    {
        const char *m = (monthName && monthName[0]) ? monthName : "???";
        written = snprintf(out, outCap, "%02u %.16s %04u %02u:%02u:%02u", day % 100u, m, year % 10000u, hour % 100u,
                           minute % 100u, second % 100u);
    }
    out[outCap - 1] = '\0';
    return dateValid && written > 0 && (size_t)written < outCap;
}

// Pure validation of a complete PC save buffer (exact size, "BLOCK" header, trailing 32-bit LE checksum).
static inline bool ValidatePcSaveBuffer(const unsigned char *data, size_t size)
{
    PcSaveStreamValidator validator;
    validator.Reset(kPcSaveFileSize);
    return validator.Feed(data, size) && validator.Finalize();
}

static inline bool VerifyPcSaveFileOnDisk(const char *path)
{
    if (!path || !path[0])
        return false;
    FILE *fp = fopen(path, "rb");
    if (!fp)
        return false;
    PcSaveStreamValidator validator;
    validator.Reset(kPcSaveFileSize);
    unsigned char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), fp)) != 0)
        if (!validator.Feed(buf, n))
            break;
    const bool valid = feof(fp) && !ferror(fp) && validator.Finalize();
    return fclose(fp) == 0 && valid;
}

// Compute safe chunk length for bounded work-buffer writes/reads (zero overflow risk).
static inline int32_t ComputeSafeChunk(uint32_t pos, uint32_t limit, int32_t remaining)
{
    if (remaining <= 0 || pos > limit)
        return 0;
    const uint32_t avail = limit - pos;
    if ((uint32_t)remaining <= avail)
        return remaining;
    return (int32_t)avail;
}

// Check if an fsync errno indicates unsupported filesystem sync (non-fatal) vs real I/O, read-only, or bad-fd error.
static inline bool IsBenignFsyncErrno(int err)
{
    return err == EINVAL || err == ENOSYS || err == EOPNOTSUPP;
}

// Filesystem abstraction so transactional commit & recovery can be fault-injected deterministically on host.
struct FsOps
{
    bool (*exists)(const char *path);
    int (*renameFile)(const char *from, const char *to);
    int (*removeFile)(const char *path);
    bool (*verifySave)(const char *path);
    void (*syncParentDir)(const char *path);
    void (*logLine)(const char *msg);
};

static inline void CopyStr(char *dst, size_t cap, const char *src)
{
    if (!dst || cap == 0)
        return;
    if (!src)
    {
        dst[0] = '\0';
        return;
    }
    size_t i = 0;
    for (; i + 1 < cap && src[i] != '\0'; ++i)
        dst[i] = src[i];
    dst[i] = '\0';
}

static inline bool BuildSiblingPath(char *out, size_t outCap, const char *targetPath, const char *suffix)
{
    if (!out || outCap == 0 || !targetPath || !targetPath[0] || !suffix)
        return false;
    const size_t tLen = strlen(targetPath);
    const size_t sLen = strlen(suffix);
    if (tLen + sLen + 1 > outCap)
        return false;
    memcpy(out, targetPath, tLen);
    memcpy(out + tLen, suffix, sLen);
    out[tLen + sLen] = '\0';
    return true;
}

// Safe atomic replacement with fallback when a filesystem refuses rename() over an existing destination.
// Never deletes targetPath before tmpPath has already been verified valid; restores backup if swap fails.
// Reports rollback failure explicitly and preserves .gtaind.bak for recovery instead of claiming in-place preservation.
static inline ReplaceStatus ReplaceFileSafelyEx(const FsOps &ops, const char *tmpPath, const char *targetPath)
{
    if (!ops.renameFile || !ops.removeFile || !ops.verifySave || !tmpPath || !targetPath)
        return kReplaceFailedOriginalIntact;

    if (!ops.verifySave(tmpPath))
    {
        ops.removeFile(tmpPath);
        return kReplaceFailedOriginalIntact;
    }

    // Fast path: POSIX atomic rename in the same directory.
    if (ops.renameFile(tmpPath, targetPath) == 0)
    {
        if (ops.syncParentDir)
            ops.syncParentDir(targetPath);
        return kReplaceOk;
    }

    // Fallback path: some Android FUSE/SDCardFS layers reject rename onto an existing target.
    // Move existing target -> .gtaind.bak, move tmp -> target, verify target, then delete .bak.
    const bool targetExisted = ops.exists ? ops.exists(targetPath) : false;
    if (!targetExisted)
    {
        ops.removeFile(tmpPath);
        return kReplaceFailedOriginalIntact;
    }

    char bakPath[512];
    if (!BuildSiblingPath(bakPath, sizeof(bakPath), targetPath, ".gtaind.bak"))
    {
        ops.removeFile(tmpPath);
        return kReplaceFailedOriginalIntact;
    }

    // Never rotate an unverified target over a possibly last good backup.
    if (ops.exists(bakPath) && (!ops.verifySave(targetPath) || ops.removeFile(bakPath) != 0))
    {
        ops.removeFile(tmpPath);
        return kReplaceFailedOriginalIntact;
    }

    if (ops.renameFile(targetPath, bakPath) != 0)
    {
        ops.removeFile(tmpPath);
        return kReplaceFailedOriginalIntact;
    }

    if (ops.renameFile(tmpPath, targetPath) != 0)
    {
        // Rollback: put user's previous save back immediately!
        ops.removeFile(tmpPath);
        if (ops.renameFile(bakPath, targetPath) == 0)
        {
            if (ops.syncParentDir)
                ops.syncParentDir(targetPath);
            return kReplaceFailedOriginalIntact;
        }
        if (ops.logLine)
            ops.logLine("save swap and rollback failed; .gtaind.bak preserved for recovery");
        return kReplaceFailedRollbackFailedBackupKept;
    }

    if (!ops.verifySave(targetPath))
    {
        // Target failed post-swap verification: roll back to previous valid save.
        ops.removeFile(targetPath);
        if (ops.renameFile(bakPath, targetPath) == 0)
        {
            if (ops.syncParentDir)
                ops.syncParentDir(targetPath);
            return kReplaceFailedOriginalIntact;
        }
        if (ops.logLine)
            ops.logLine("post-swap verify and rollback failed; .gtaind.bak preserved for recovery");
        return kReplaceFailedRollbackFailedBackupKept;
    }

    ops.removeFile(bakPath);
    if (ops.syncParentDir)
        ops.syncParentDir(targetPath);
    return kReplaceOk;
}

static inline bool ReplaceFileSafely(const FsOps &ops, const char *tmpPath, const char *targetPath)
{
    return ReplaceFileSafelyEx(ops, tmpPath, targetPath) == kReplaceOk;
}

// Restore a verified backup to a missing or invalid slot.
// Preserve both copies if recovery fails.
static inline bool RecoverInterruptedBackup(const FsOps &ops, const char *targetPath)
{
    if (!ops.exists || !ops.verifySave || !ops.renameFile || !targetPath || !targetPath[0])
        return false;

    char bakPath[512];
    if (!BuildSiblingPath(bakPath, sizeof(bakPath), targetPath, ".gtaind.bak"))
        return false;
    if (!ops.exists(bakPath))
        return false;
    if (!ops.verifySave(bakPath))
        return false;

    const bool hadTarget = ops.exists(targetPath);
    char rejected[512];
    if (hadTarget)
    {
        // A read failure can be transient. Keep the original bytes, even on
        // volumes that cannot atomically replace an existing destination.
        if (ops.verifySave(targetPath) ||
            !BuildSiblingPath(rejected, sizeof(rejected), targetPath, ".gtaind.rejected") ||
            ops.exists(rejected) || ops.renameFile(targetPath, rejected) != 0)
            return false;
    }
    if (ops.renameFile(bakPath, targetPath) == 0)
    {
        if (ops.syncParentDir)
            ops.syncParentDir(targetPath);
        if (ops.logLine)
            ops.logLine("recovered interrupted save backup to target slot");
        return true;
    }
    if (hadTarget && ops.renameFile(rejected, targetPath) != 0 && ops.logLine)
        ops.logLine("slot unavailable; preserved .gtaind.bak and .gtaind.rejected for recovery");
    return false;
}

// Single-owner transactional write state machine tracking active handle & temp file.
class SaveWriteTransaction
{
public:
    SaveWriteTransaction()
    {
        Reset();
    }

    void Reset()
    {
        m_active = false;
        m_failed = false;
        m_handleOpen = false;
        m_targetPath[0] = '\0';
        m_tempPath[0] = '\0';
    }

    bool IsActive() const { return m_active; }
    bool IsHandleOpen() const { return m_handleOpen; }
    bool HasFailed() const { return m_failed; }
    const char *TargetPath() const { return m_targetPath; }
    const char *TempPath() const { return m_tempPath; }

    // Prepares sibling temp path and removes stale temp artifact before opening.
    bool Begin(const FsOps &ops, const char *resolvedTargetPath)
    {
        Reset();
        if (!resolvedTargetPath || !resolvedTargetPath[0])
            return false;
        if (!BuildSiblingPath(m_tempPath, sizeof(m_tempPath), resolvedTargetPath, ".gtaind.tmp"))
            return false;
        CopyStr(m_targetPath, sizeof(m_targetPath), resolvedTargetPath);
        if (ops.exists && ops.exists(m_tempPath) && ops.removeFile)
            ops.removeFile(m_tempPath);
        m_active = true;
        return true;
    }

    void MarkHandleOpened()
    {
        if (m_active)
            m_handleOpen = true;
    }

    void MarkFailed()
    {
        m_failed = true;
    }

    // Takes ownership of handle closing; returns true only if the caller must now close the underlying FILE*.
    // Guarantees at-most-once close even when CloseFile() is invoked on nested error paths.
    bool TakeHandleForClose()
    {
        if (!m_handleOpen)
            return false;
        m_handleOpen = false;
        return true;
    }

    // Completes or aborts the transaction after the handle has been closed/synced.
    CommitError FinishAfterClose(const FsOps &ops, bool syncAndCloseOk, bool abortRequested)
    {
        if (!m_active)
            return kCommitNotActive;

        const bool shouldAbort = abortRequested || m_failed || !syncAndCloseOk;
        CommitError result = kCommitOk;

        if (shouldAbort)
        {
            if (ops.removeFile && m_tempPath[0])
                ops.removeFile(m_tempPath);
            result = !syncAndCloseOk ? kCommitSyncCloseFailed : kCommitAlreadyFailed;
        }
        else if (!ops.verifySave || !ops.verifySave(m_tempPath))
        {
            if (ops.removeFile && m_tempPath[0])
                ops.removeFile(m_tempPath);
            result = kCommitValidateFailed;
        }
        else
        {
            const ReplaceStatus rstat = ReplaceFileSafelyEx(ops, m_tempPath, m_targetPath);
            if (rstat == kReplaceFailedRollbackFailedBackupKept)
                result = kCommitRollbackFailedBackupKept;
            else if (rstat != kReplaceOk)
                result = kCommitRenameFailed;
        }

        Reset();
        return result;
    }

private:
    bool m_active;
    bool m_failed;
    bool m_handleOpen;
    char m_targetPath[512];
    char m_tempPath[512];
};

}  // namespace gtaind_save

#ifdef __cplusplus
extern "C" {
#endif

// Game bridge functions implemented in port/linux/platform/save_transaction.cpp
const char *PortSaveTxnBeginWrite(const char *gameSaveName);
void PortSaveTxnMarkOpened(void);
void PortSaveTxnMarkFailed(void);
int PortSaveTxnIsActive(void);
int PortSaveTxnTakeHandle(void);
int PortSaveTxnFinish(int syncAndCloseOk, int abortRequested);
void PortSaveTxnRecoverSlot(const char *gameSaveName);

#ifdef __cplusplus
}
#endif
