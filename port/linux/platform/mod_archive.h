// v1.1.0 (55) P06: the mod installer's archive reader (ZIP, RAR, RAR5, 7z) over libarchive 3.8.11 + liblzma 5.8.5.
//
// Reads only; never writes outside the files the caller names, never follows or creates links, never trusts a
// size it has not counted. Every limit is enforced while decoding (a header may lie). The launcher's JNI
// (port/android/app/src/main/cpp/archive/archive_jni.cpp) and the host suite test_mod_archive use this file.
// C++98, no exceptions.
#ifndef GTAIND_MOD_ARCHIVE_H
#define GTAIND_MOD_ARCHIVE_H

#include <string>
#include <vector>

namespace mod_archive {

enum EntryType
{
    ENTRY_FILE = 0,
    ENTRY_DIR = 1,
    ENTRY_LINK = 2,   // symbolic or hard link: listed so the installer can refuse it, never extracted
    ENTRY_OTHER = 3   // device, fifo, socket
};

struct Entry
{
    std::string name;      // the stored path, as bytes (UTF-8 when the archive says so)
    int type;
    long long size;        // declared size, -1 when the format does not say
    bool encrypted;
};

enum Error
{
    OK = 0,
    ERR_OPEN,              // the file could not be opened
    ERR_FORMAT,            // not a ZIP / RAR / RAR5 / 7z archive
    ERR_CORRUPT,           // damaged or truncated
    ERR_PASSWORD,          // encrypted entries or headers: passwords are not supported
    ERR_METHOD,            // a compression method this build does not decode
    ERR_MULTIVOLUME,       // part of a multi-volume set
    ERR_TOO_MANY_ENTRIES,
    ERR_TOO_LARGE,         // an entry or the whole archive decodes past its limit
    ERR_SIZE_MISMATCH,     // decoded size differs from the declared one
    ERR_BAD_REQUEST,       // index out of range / not a file / listed twice
    ERR_WRITE,             // the destination could not be created or written
    ERR_CANCELLED
};

const char *ErrorName(int error);

struct Limits
{
    long long maxEntries;
    long long maxEntryBytes;
    long long maxTotalBytes;
};

Limits DefaultLimits();  // 20000 entries, 1 GiB an entry, 4 GiB in all

// a RAR / RAR5 archive's main header marks it as one volume of a split set (read from its first bytes)
bool IsRarVolume(const unsigned char *head, size_t size);

struct Result
{
    int error;
    int index;             // the entry an error belongs to, -1 for the archive
    std::string format;    // libarchive's format name ("RAR", "RAR5", "7-Zip", "ZIP 2.0 (deflation)", ...)
    std::string message;   // libarchive's text, for the log only
    long long bytes;       // bytes decoded
};

// where extracted data goes; return false to stop with ERR_WRITE
class Sink
{
public:
    virtual ~Sink() {}
    virtual bool Begin(int index) = 0;
    virtual bool Write(const void *data, size_t size) = 0;
    virtual bool End(int index, bool ok) = 0;
};

// the destination files of an extraction, created exclusively (O_EXCL, no-follow) and removed on failure
class FileSink : public Sink
{
public:
    // paths[i] is where index indexes[i] goes
    FileSink(const std::vector<int> &indexes, const std::vector<std::string> &paths);
    ~FileSink();
    bool Begin(int index);
    bool Write(const void *data, size_t size);
    bool End(int index, bool ok);

private:
    std::vector<int> indexes_;
    std::vector<std::string> paths_;
    int fd_;
    size_t current_;
};

// one entry into memory, up to a cap
class MemorySink : public Sink
{
public:
    explicit MemorySink(size_t cap) : cap_(cap), overflow_(false) {}
    bool Begin(int) { data.clear(); overflow_ = false; return true; }
    bool Write(const void *p, size_t n);
    bool End(int, bool) { return true; }
    bool Overflow() const { return overflow_; }
    std::vector<unsigned char> data;

private:
    size_t cap_;
    bool overflow_;
};

// shared with the caller's thread: set *cancel to stop between buffers; *progress counts decoded bytes
struct Control
{
    volatile int *cancel;
    volatile long long *progress;
};

Result List(const char *path, const Limits &limits, std::vector<Entry> &out, const Control &control);

// one pass over the archive (solid 7z / RAR need it); every index must be a FILE entry listed once
Result Extract(const char *path, const std::vector<int> &indexes, Sink &sink, const Limits &limits,
               const Control &control);

}  // namespace mod_archive

#endif
