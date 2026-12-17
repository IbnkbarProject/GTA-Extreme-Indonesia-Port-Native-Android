// CLEO's file system commands (0AE4-0AE8, 0B00-0B05) on already resolved
// paths, each succeeding and failing as the Win32 call the CLEO plugin makes.
#pragma once

#include <string>
#include <vector>

bool PortCleoIsFolder(const std::string &path);
bool PortCleoCreateFolder(const std::string &path);   // one level; fails if it exists
// Only call on a write target already accepted by PortCleoResolvePath.
inline void PortCleoEnsureParents(const std::string &path)
{
    for (size_t end = path.find('/', 1); end != std::string::npos; end = path.find('/', end + 1)) {
        std::string parent = path.substr(0, end);
        if (!PortCleoIsFolder(parent)) PortCleoCreateFolder(parent);
    }
}

bool PortCleoDeleteFile(const std::string &path);
bool PortCleoDeleteFolder(const std::string &path, bool recursive);
bool PortCleoMoveFile(const std::string &from, const std::string &to);    // not over an existing one
bool PortCleoMoveFolder(const std::string &from, const std::string &to);
bool PortCleoCopyFile(const std::string &from, const std::string &to);    // replaces
bool PortCleoCopyFolder(const std::string &from, const std::string &to);  // the new one must not exist

// The names in folder that match mask (* and ?, without case), sorted.
void PortCleoFindFiles(const std::string &folder, const std::string &mask, std::vector<std::string> &names);
