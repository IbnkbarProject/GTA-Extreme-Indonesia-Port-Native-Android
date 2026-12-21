// v1.1.0 (55) P06: see mod_archive.h.
#include "mod_archive.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

#include <algorithm>

#if defined(_WIN32)
#include <io.h>
#define GTAIND_OPEN_FLAGS (O_BINARY)
#define GTAIND_NOFOLLOW 0
#else
#include <unistd.h>
#define GTAIND_OPEN_FLAGS (O_CLOEXEC)
#define GTAIND_NOFOLLOW (O_NOFOLLOW)
#endif

extern "C" {
#include "archive.h"
#include "archive_entry.h"
}

namespace mod_archive {

static const size_t kBlock = 64 * 1024;

const char *ErrorName(int error)
{
    switch (error)
    {
    case OK: return "ok";
    case ERR_OPEN: return "open";
    case ERR_FORMAT: return "format";
    case ERR_CORRUPT: return "corrupt";
    case ERR_PASSWORD: return "password";
    case ERR_METHOD: return "method";
    case ERR_MULTIVOLUME: return "multivolume";
    case ERR_TOO_MANY_ENTRIES: return "too_many_entries";
    case ERR_TOO_LARGE: return "too_large";
    case ERR_SIZE_MISMATCH: return "size_mismatch";
    case ERR_BAD_REQUEST: return "bad_request";
    case ERR_WRITE: return "write";
    case ERR_CANCELLED: return "cancelled";
    }
    return "unknown";
}

Limits DefaultLimits()
{
    Limits l;
    l.maxEntries = 20000;
    l.maxEntryBytes = 1024LL * 1024 * 1024;
    l.maxTotalBytes = 4LL * 1024 * 1024 * 1024;
    return l;
}

// libarchive's own words are the only evidence of why a read failed; the order matters (an "Unsupported
// encryption format" is about a password, a truncated RAR5 "continues in a subsequent volume")
static int Classify(struct archive *a, int fallback)
{
    const char *text = archive_error_string(a);
    if (!text)
        return fallback;
    if (strstr(text, "ncrypt") || strstr(text, "assphrase"))
        return ERR_PASSWORD;
    if (strstr(text, "olume"))
        return ERR_MULTIVOLUME;
    if (strstr(text, "nsupported") || strstr(text, "Unknown codec") || strstr(text, "Unknown compression"))
        return ERR_METHOD;
    if (strstr(text, "Unrecognized archive format"))
        return ERR_FORMAT;
    return fallback;
}

static Result Fail(struct archive *a, int error, int index)
{
    Result r;
    r.error = error;
    r.index = index;
    r.bytes = 0;
    if (a)
    {
        const char *text = archive_error_string(a);
        r.message = text ? text : "";
        const char *format = archive_format_name(a);
        r.format = format ? format : "";
    }
    return r;
}

// RAR keeps "this is one volume of a set" in its main header, before any file; libarchive's text for a lone
// volume ("Too small block encountered") does not say so. RAR4: signature, then the main header's
// HEAD_FLAGS & MHD_VOLUME (0x0001). RAR5: signature, then CRC32, vint size, vint type (1 = main), vint flags,
// optional vint extra-area size (flag 0x1) and data size (flag 0x2), then vint archive flags & 0x0001 (volume).
static bool ReadVint(const unsigned char *p, size_t n, size_t &at, unsigned long long &v)
{
    v = 0;
    for (int shift = 0; at < n && shift < 63; shift += 7)
    {
        unsigned char b = p[at++];
        v |= (unsigned long long)(b & 0x7F) << shift;
        if (!(b & 0x80))
            return true;
    }
    return false;
}

bool IsRarVolume(const unsigned char *p, size_t n)
{
    static const unsigned char kRar4[7] = {'R', 'a', 'r', '!', 0x1A, 0x07, 0x00};
    static const unsigned char kRar5[8] = {'R', 'a', 'r', '!', 0x1A, 0x07, 0x01, 0x00};
    if (n >= 7 + 7 && memcmp(p, kRar4, 7) == 0)
        return p[7 + 2] == 0x73 && (p[7 + 3] & 0x01) != 0;  // CRC16, type 0x73 (main), flags low byte
    if (n < 8 + 4 || memcmp(p, kRar5, 8) != 0)
        return false;
    size_t at = 8 + 4;
    unsigned long long size, type, flags, skip, archiveFlags;
    if (!ReadVint(p, n, at, size) || !ReadVint(p, n, at, type) || type != 1 || !ReadVint(p, n, at, flags))
        return false;
    if ((flags & 0x1) && !ReadVint(p, n, at, skip))
        return false;
    if ((flags & 0x2) && !ReadVint(p, n, at, skip))
        return false;
    return ReadVint(p, n, at, archiveFlags) && (archiveFlags & 0x1) != 0;
}

namespace {

class Reader
{
public:
    Reader() : a_(NULL), fd_(-1) {}
    ~Reader()
    {
        if (a_)
            archive_read_free(a_);
        if (fd_ >= 0)
            close(fd_);
    }

    int Open(const char *path)
    {
        fd_ = open(path, O_RDONLY | GTAIND_OPEN_FLAGS);
        if (fd_ < 0)
            return ERR_OPEN;
        unsigned char head[64];
        int got = (int)read(fd_, head, sizeof(head));
        if (got > 0 && IsRarVolume(head, (size_t)got))
            return ERR_MULTIVOLUME;
        if (lseek(fd_, 0, SEEK_SET) != 0)
            return ERR_OPEN;
        a_ = archive_read_new();
        if (!a_)
            return ERR_OPEN;
        archive_read_support_format_zip(a_);
        archive_read_support_format_rar(a_);
        archive_read_support_format_rar5(a_);
        archive_read_support_format_7zip(a_);
        if (archive_read_open_fd(a_, fd_, kBlock) != ARCHIVE_OK)
            return Classify(a_, ERR_FORMAT);
        return OK;
    }

    struct archive *a_;

private:
    int fd_;
};

static int TypeOf(struct archive_entry *e)
{
    if (archive_entry_hardlink(e) || archive_entry_symlink(e))
        return ENTRY_LINK;
    switch (archive_entry_filetype(e))
    {
    case AE_IFREG: return ENTRY_FILE;
    case AE_IFDIR: return ENTRY_DIR;
    case AE_IFLNK: return ENTRY_LINK;
    }
    return ENTRY_OTHER;
}

static std::string NameOf(struct archive_entry *e)
{
    const char *utf8 = archive_entry_pathname_utf8(e);
    if (utf8)
        return utf8;
    const char *raw = archive_entry_pathname(e);
    return raw ? raw : "";
}

}  // namespace

Result List(const char *path, const Limits &limits, std::vector<Entry> &out, const Control &control)
{
    out.clear();
    Reader r;
    int opened = r.Open(path);
    if (opened != OK)
        return Fail(r.a_, opened, -1);
    for (;;)
    {
        if (control.cancel && *control.cancel)
            return Fail(r.a_, ERR_CANCELLED, (int)out.size());
        struct archive_entry *e = NULL;
        int rc = archive_read_next_header(r.a_, &e);
        if (rc == ARCHIVE_EOF)
            break;
        if (rc < ARCHIVE_WARN)
            return Fail(r.a_, Classify(r.a_, ERR_CORRUPT), (int)out.size());
        if ((long long)out.size() >= limits.maxEntries)
            return Fail(r.a_, ERR_TOO_MANY_ENTRIES, (int)out.size());
        Entry entry;
        entry.name = NameOf(e);
        entry.type = TypeOf(e);
        entry.size = archive_entry_size_is_set(e) ? (long long)archive_entry_size(e) : -1;
        entry.encrypted = archive_entry_is_encrypted(e) != 0;
        out.push_back(entry);
    }
    Result ok = Fail(r.a_, OK, -1);
    ok.message.clear();
    return ok;
}

Result Extract(const char *path, const std::vector<int> &indexes, Sink &sink, const Limits &limits,
               const Control &control)
{
    std::vector<int> wanted(indexes);
    std::sort(wanted.begin(), wanted.end());
    for (size_t i = 0; i < wanted.size(); i++)
        if (wanted[i] < 0 || (i > 0 && wanted[i] == wanted[i - 1]))
            return Fail(NULL, ERR_BAD_REQUEST, wanted[i]);
    Reader r;
    int opened = r.Open(path);
    if (opened != OK)
        return Fail(r.a_, opened, -1);
    std::vector<unsigned char> buffer(kBlock);
    long long total = 0;
    size_t done = 0;
    for (int index = 0; done < wanted.size(); index++)
    {
        struct archive_entry *e = NULL;
        int rc = archive_read_next_header(r.a_, &e);
        if (rc == ARCHIVE_EOF)
            return Fail(r.a_, ERR_BAD_REQUEST, wanted[done]);  // asked for an entry the archive does not have
        if (rc < ARCHIVE_WARN)
            return Fail(r.a_, Classify(r.a_, ERR_CORRUPT), index);
        if (index != wanted[done])
            continue;  // libarchive skips the data
        if (TypeOf(e) != ENTRY_FILE)
            return Fail(r.a_, ERR_BAD_REQUEST, index);
        if (archive_entry_is_encrypted(e))
            return Fail(r.a_, ERR_PASSWORD, index);
        long long declared = archive_entry_size_is_set(e) ? (long long)archive_entry_size(e) : -1;
        if (!sink.Begin(index))
            return Fail(r.a_, ERR_WRITE, index);
        long long count = 0;
        int error = OK;
        for (;;)
        {
            if (control.cancel && *control.cancel)
            {
                error = ERR_CANCELLED;
                break;
            }
            la_ssize_t n = archive_read_data(r.a_, &buffer[0], buffer.size());
            if (n == 0)
                break;
            if (n < 0)
            {
                error = Classify(r.a_, ERR_CORRUPT);
                break;
            }
            count += n;
            total += n;
            if (count > limits.maxEntryBytes || total > limits.maxTotalBytes)
            {
                error = ERR_TOO_LARGE;
                break;
            }
            if (!sink.Write(&buffer[0], (size_t)n))
            {
                error = ERR_WRITE;
                break;
            }
            if (control.progress)
                *control.progress = *control.progress + n;
        }
        if (error == OK && declared >= 0 && count != declared)
            error = ERR_SIZE_MISMATCH;
        if (!sink.End(index, error == OK) && error == OK)
            error = ERR_WRITE;
        if (error != OK)
        {
            Result bad = Fail(r.a_, error, index);
            bad.bytes = total;
            return bad;
        }
        done++;
    }
    Result ok = Fail(r.a_, OK, -1);
    ok.message.clear();
    ok.bytes = total;
    return ok;
}

FileSink::FileSink(const std::vector<int> &indexes, const std::vector<std::string> &paths)
    : indexes_(indexes), paths_(paths), fd_(-1), current_(0)
{
}

FileSink::~FileSink()
{
    if (fd_ >= 0)
    {
        close(fd_);
        unlink(paths_[current_].c_str());
    }
}

bool FileSink::Begin(int index)
{
    current_ = indexes_.size();
    for (size_t i = 0; i < indexes_.size() && i < paths_.size(); i++)
        if (indexes_[i] == index)
            current_ = i;
    if (current_ == indexes_.size() || fd_ >= 0)
        return false;
    // a new file only: an existing name (or a link planted in its place) is an error, never overwritten
    fd_ = open(paths_[current_].c_str(), O_WRONLY | O_CREAT | O_EXCL | GTAIND_NOFOLLOW | GTAIND_OPEN_FLAGS, 0600);
    return fd_ >= 0;
}

bool FileSink::Write(const void *data, size_t size)
{
    const char *p = (const char *)data;
    while (size > 0)
    {
        int chunk = size > (1u << 20) ? (1 << 20) : (int)size;
        int n = (int)write(fd_, p, chunk);
        if (n <= 0)
        {
            if (n < 0 && errno == EINTR)
                continue;
            return false;
        }
        p += n;
        size -= (size_t)n;
    }
    return true;
}

bool FileSink::End(int, bool ok)
{
    if (fd_ < 0)
        return false;
    bool closed = close(fd_) == 0;
    fd_ = -1;
    if (!ok || !closed)
        unlink(paths_[current_].c_str());
    return ok && closed;
}

bool MemorySink::Write(const void *p, size_t n)
{
    if (data.size() + n > cap_)
    {
        overflow_ = true;
        return false;
    }
    const unsigned char *b = (const unsigned char *)p;
    data.insert(data.end(), b, b + n);
    return true;
}

}  // namespace mod_archive
