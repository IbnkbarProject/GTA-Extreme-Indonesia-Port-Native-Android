// v1.1.0 (55) P01 FIX 2 (REG-105): a CLEO text file with no script of its name.
// V2507's port.log never listed turn_indicators2.1.cs in 10 sessions; the archive the tester was given extracts (on
// this PC) to cleo/cleo_text/turn_indicators2.1.txt only, without the .cs. So the scan now says when a cleo_text/<x>.txt
// has no <x>.cs / .cs3 / .cs4 / .cm among the scripts it found: "installed half" instead of silence. Static: what the
// folders hold, not whether anything ran (C++98, no game headers).
#pragma once

#include <ctype.h>
#include <set>
#include <string>
#include <vector>

namespace cleo_text
{

inline std::string LowerCopy(const std::string &s)
{
    std::string out(s);
    for (size_t i = 0; i < out.size(); ++i)
        out[i] = (char)tolower((unsigned char)out[i]);
    return out;
}

// the lower-case stem of ".../cleo_text/<stem>.txt" (any case, either slash), "" for any other path
inline std::string TextStem(const std::string &path)
{
    std::string p = LowerCopy(path);
    for (size_t i = 0; i < p.size(); ++i)
        if (p[i] == '\\')
            p[i] = '/';
    size_t slash = p.rfind('/');
    if (slash == std::string::npos || slash < 10)
        return std::string();
    if (p.compare(slash - 10, 10, "/cleo_text") != 0)
        return std::string();
    std::string file = p.substr(slash + 1);
    if (file.size() <= 4 || file.compare(file.size() - 4, 4, ".txt") != 0)
        return std::string();
    return file.substr(0, file.size() - 4);
}

// the text files whose stem no script has (scriptStems: lower-case script names without extension), in order
inline std::vector<std::string> Orphans(const std::vector<std::string> &textPaths,
                                        const std::set<std::string> &scriptStems)
{
    std::vector<std::string> out;
    for (size_t i = 0; i < textPaths.size(); ++i)
    {
        std::string stem = TextStem(textPaths[i]);
        if (!stem.empty() && scriptStems.find(stem) == scriptStems.end())
            out.push_back(textPaths[i]);
    }
    return out;
}

}  // namespace cleo_text
