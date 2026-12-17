// .ini files for CLEO's IniFiles commands (0AF0-0AF5), with the rules of
// Windows' GetPrivateProfileString / WritePrivateProfileString: sections and
// keys without case, the first match wins, and a write keeps every other line.
// Standard C++ and stdio only.
#pragma once

#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#endif

#include <string>
#include <vector>

namespace cleoini {

const size_t MAX_BYTES = 4 * 1024 * 1024;

inline std::string Trim(const std::string &text)
{
    size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return std::string();
    size_t last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

inline bool Read(const std::string &path, std::string &out)
{
    FILE *file = fopen(path.c_str(), "rb");
    if (!file)
        return false;
    out.clear();
    char buffer[4096];
    size_t n;
    while ((n = fread(buffer, 1, sizeof(buffer), file)) > 0 && out.size() < MAX_BYTES)
        out.append(buffer, n);
    fclose(file);
    return true;
}

// lines without their ends; end receives "\r\n" or "\n"
inline std::vector<std::string> Lines(const std::string &contents, std::string &end)
{
    end = contents.empty() || contents.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    std::vector<std::string> lines;
    size_t start = 0;
    while (start < contents.size())
    {
        size_t stop = contents.find('\n', start);
        if (stop == std::string::npos)
            stop = contents.size();
        std::string line = contents.substr(start, stop - start);
        if (!line.empty() && line[line.size() - 1] == '\r')
            line.erase(line.size() - 1);
        lines.push_back(line);
        start = stop + 1;
    }
    return lines;
}

// the section a line opens, or false
inline bool SectionName(const std::string &line, std::string &name)
{
    std::string text = Trim(line);
    if (text.size() > 3 && text.compare(0, 3, "\xef\xbb\xbf") == 0)
        text = Trim(text.substr(3));
    if (text.empty() || text[0] != '[')
        return false;
    size_t close = text.find(']');
    if (close == std::string::npos)
        return false;
    name = Trim(text.substr(1, close - 1));
    return true;
}

inline bool KeyValue(const std::string &line, std::string &key, std::string &value)
{
    std::string text = Trim(line);
    if (text.empty() || text[0] == ';' || text[0] == '[')
        return false;
    size_t equals = text.find('=');
    if (equals == std::string::npos)
        return false;
    key = Trim(text.substr(0, equals));
    value = Trim(text.substr(equals + 1));
    if (value.size() >= 2 && (value[0] == '"' || value[0] == '\'') && value[value.size() - 1] == value[0])
        value = value.substr(1, value.size() - 2);
    return !key.empty();
}

inline bool Get(const std::string &path, const char *section, const char *key, std::string &value)
{
    std::string contents;
    if (!Read(path, contents))
        return false;
    std::string end;
    std::vector<std::string> lines = Lines(contents, end);
    bool inside = false;
    for (size_t i = 0; i < lines.size(); i++)
    {
        std::string name;
        if (SectionName(lines[i], name))
        {
            if (inside)
                return false;  // only the first section of that name is read
            inside = strcasecmp(name.c_str(), section) == 0;
            continue;
        }
        std::string k, v;
        if (inside && KeyValue(lines[i], k, v) && strcasecmp(k.c_str(), key) == 0)
        {
            value = v;
            return true;
        }
    }
    return false;
}

inline void MakeFolders(const std::string &path)
{
    for (size_t slash = path.find('/', 1); slash != std::string::npos; slash = path.find('/', slash + 1))
    {
        std::string folder = path.substr(0, slash);
#ifdef _WIN32
        _mkdir(folder.c_str());
#else
        mkdir(folder.c_str(), 0775);
#endif
    }
}

inline bool Set(const std::string &path, const char *section, const char *key, const std::string &value)
{
    std::string contents;
    Read(path, contents);
    std::string end;
    std::vector<std::string> lines = Lines(contents, end);

    std::string entry = std::string(key) + "=" + value;
    bool inside = false, found = false, done = false;
    size_t insertAt = 0;
    for (size_t i = 0; i < lines.size() && !done; i++)
    {
        std::string name;
        if (SectionName(lines[i], name))
        {
            if (inside)
                break;
            inside = strcasecmp(name.c_str(), section) == 0;
            if (inside)
            {
                found = true;
                insertAt = i + 1;
            }
            continue;
        }
        if (!inside)
            continue;
        std::string k, v;
        if (KeyValue(lines[i], k, v) && strcasecmp(k.c_str(), key) == 0)
        {
            lines[i] = entry;
            done = true;
        }
        else if (!Trim(lines[i]).empty())
        {
            insertAt = i + 1;
        }
    }
    if (!done)
    {
        if (!found)
        {
            lines.push_back(std::string("[") + section + "]");
            insertAt = lines.size();
        }
        lines.insert(lines.begin() + insertAt, entry);
    }

    MakeFolders(path);
    std::string temporary = path + ".tmp";
    FILE *file = fopen(temporary.c_str(), "wb");
    if (!file)
        return false;
    bool ok = true;
    for (size_t i = 0; i < lines.size(); i++)
    {
        std::string line = lines[i] + end;
        ok = ok && fwrite(line.data(), 1, line.size(), file) == line.size();
    }
    ok = fclose(file) == 0 && ok;
#ifdef _WIN32
    if (ok)
        ::remove(path.c_str());
#endif
    if (ok)
        ok = rename(temporary.c_str(), path.c_str()) == 0;
    if (!ok)
        ::remove(temporary.c_str());
    return ok;
}

}  // namespace cleoini
