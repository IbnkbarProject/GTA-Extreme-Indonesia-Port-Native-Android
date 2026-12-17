// Where a CLEO script's file name leads. 0A99 picks a script's current folder:
// the game's (GTASA_DATA), the user's (GTASA_USER_DIR) or one it names.
#pragma once

#include <string>

// currentDir: "" is the game's folder. scriptFolder: the folder of a .cs
// script, "" for a main.scm / mission pack script. A name may use backslashes
// and any case. write: the file is to be made or changed, so the fallback
// folders are not searched (a file of the script's own modloader pack is still
// taken when it exists). False for a name that leaves the folders (.., a drive
// or an absolute path) or names no file.
bool PortCleoResolvePath(const std::string &currentDir, const std::string &scriptFolder, const char *name, bool write,
                         std::string &out);

// The same, and whether the path found names something now. Read lookups (write false), found or not, are kept
// for 4 s: 0AAB polled every frame on a missing file no longer scans the folders each time. A write lookup clears
// the cache first, since the caller is about to change the file system.
bool PortCleoResolvePathEx(const std::string &currentDir, const std::string &scriptFolder, const char *name, bool write,
                           std::string &out, bool *exists);

// Forget every cached lookup: after a file is written, made, moved or deleted, and on PortCleoReset.
void PortCleoPathCacheInvalidate();
// Cached and uncached read lookups since the last reset, for the [perf] line.
void PortCleoPathCacheStats(unsigned long long *hits, unsigned long long *misses, bool reset);
// For tests: the clock the TTL is measured on (NULL: CLOCK_MONOTONIC). Clears the cache.
void PortCleoPathCacheSetClock(unsigned long long (*clock)());

// 0A99's two forms: a number (0 the game's folder, else the user's) and a path.
std::string PortCleoNumberDir(int number);
bool PortCleoNamedDir(const std::string &currentDir, const char *name, std::string &out);
