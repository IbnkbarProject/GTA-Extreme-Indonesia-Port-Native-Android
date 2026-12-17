// See cleo_fs.h.
#include "cleo_fs.h"

#include "mod_formats.h"

#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>

namespace {

const int MAX_DEPTH = 16;

bool Exists(const std::string &path)
{
    struct stat info;
    return lstat(path.c_str(), &info) == 0;
}

bool IsRegular(const std::string &path)
{
    struct stat info;
    return stat(path.c_str(), &info) == 0 && S_ISREG(info.st_mode);
}

std::vector<std::string> Entries(const std::string &folder)
{
    std::vector<std::string> names;
    DIR *dir = opendir(folder.empty() ? "." : folder.c_str());
    if (!dir)
        return names;
    while (struct dirent *entry = readdir(dir))
        names.push_back(entry->d_name);
    closedir(dir);
    return names;
}

bool Dots(const std::string &name)
{
    return name == "." || name == "..";
}

bool DeleteTree(const std::string &path, int depth)
{
    struct stat info;
    if (depth > MAX_DEPTH || lstat(path.c_str(), &info) != 0)
        return false;
    // a link is removed, never followed
    if (!S_ISDIR(info.st_mode))
        return unlink(path.c_str()) == 0;
    std::vector<std::string> names = Entries(path);
    for (size_t i = 0; i < names.size(); i++)
        if (!Dots(names[i]) && !DeleteTree(path + "/" + names[i], depth + 1))
            return false;
    return rmdir(path.c_str()) == 0;
}

bool CopyTree(const std::string &from, const std::string &to, int depth)
{
    if (depth > MAX_DEPTH || !PortCleoCreateFolder(to))
        return false;
    std::vector<std::string> names = Entries(from);
    for (size_t i = 0; i < names.size(); i++)
    {
        if (Dots(names[i]))
            continue;
        std::string source = from + "/" + names[i], target = to + "/" + names[i];
        if (PortCleoIsFolder(source) ? !CopyTree(source, target, depth + 1) : !PortCleoCopyFile(source, target))
            return false;
    }
    return true;
}

}  // namespace

bool PortCleoIsFolder(const std::string &path)
{
    struct stat info;
    return stat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
}

bool PortCleoCreateFolder(const std::string &path)
{
    return mkdir(path.c_str(), 0775) == 0;
}

bool PortCleoDeleteFile(const std::string &path)
{
    return IsRegular(path) && unlink(path.c_str()) == 0;
}

bool PortCleoDeleteFolder(const std::string &path, bool recursive)
{
    if (!PortCleoIsFolder(path))
        return false;
    return recursive ? DeleteTree(path, 0) : rmdir(path.c_str()) == 0;
}

bool PortCleoMoveFile(const std::string &from, const std::string &to)
{
    return IsRegular(from) && !Exists(to) && rename(from.c_str(), to.c_str()) == 0;
}

bool PortCleoMoveFolder(const std::string &from, const std::string &to)
{
    return PortCleoIsFolder(from) && !Exists(to) && rename(from.c_str(), to.c_str()) == 0;
}

bool PortCleoCopyFile(const std::string &from, const std::string &to)
{
    if (!IsRegular(from))
        return false;
    struct stat source, target;
    // a file copied onto itself would be emptied
    if (stat(from.c_str(), &source) == 0 && stat(to.c_str(), &target) == 0 && source.st_ino != 0 &&
        source.st_dev == target.st_dev && source.st_ino == target.st_ino)
        return false;
    FILE *in = fopen(from.c_str(), "rb");
    if (!in)
        return false;
    FILE *out = fopen(to.c_str(), "wb");
    if (!out)
    {
        fclose(in);
        return false;
    }
    char buffer[16384];
    size_t n;
    bool ok = true;
    while (ok && (n = fread(buffer, 1, sizeof(buffer), in)) > 0)
        ok = fwrite(buffer, 1, n, out) == n;
    ok = !ferror(in) && ok;
    fclose(in);
    return fclose(out) == 0 && ok;
}

bool PortCleoCopyFolder(const std::string &from, const std::string &to)
{
    // copying a folder into itself would never end
    if (!PortCleoIsFolder(from) || (to + "/").compare(0, from.size() + 1, from + "/") == 0)
        return false;
    return CopyTree(from, to, 0);
}

void PortCleoFindFiles(const std::string &folder, const std::string &mask, std::vector<std::string> &names)
{
    // Windows' "*.*" also matches names with no dot
    std::string pattern = modformats::Lower(mask == "*.*" ? std::string("*") : mask);
    names.clear();
    std::vector<std::string> all = Entries(folder);
    for (size_t i = 0; i < all.size(); i++)
        if (modformats::Glob(pattern, modformats::Lower(all[i])))
            names.push_back(all[i]);
    std::sort(names.begin(), names.end());
}
