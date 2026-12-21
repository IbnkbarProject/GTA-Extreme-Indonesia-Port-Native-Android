// P05 (REG-122,REG-123): the loaders ask the policy BEFORE anything of a plugin or script runs, and the status file is
// written off the game thread. Reads the platform sources the suite was built from (GTAIND_PLATFORM_SRC, run_all.py).
#include "harness.h"

#include <stdio.h>
#include <stdlib.h>

#include <string>

static std::string Source(const char *name)
{
    const char *root = getenv("GTAIND_PLATFORM_SRC");
    std::string path = std::string(root ? root : ".") + "/" + name, text;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return text;
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        text.append(buf, n);
    fclose(f);
    std::string out;
    for (size_t i = 0; i < text.size(); i++)
        if (text[i] != '\r')
            out += text[i];
    return out;
}

// the text of the function that starts with head, to its first "\n}\n"
static std::string Body(const std::string &src, const char *head)
{
    size_t a = src.find(head);
    if (a == std::string::npos)
        return "";
    size_t b = src.find("\n}\n", a);
    return src.substr(a, b == std::string::npos ? std::string::npos : b - a);
}

static size_t At(const std::string &s, const char *what)
{
    return s.find(what);
}

int main()
{
    const size_t npos = std::string::npos;
    CASE("ASI: header check, then the policy, then dlopen", "REG-122");
    {
        std::string asi = Source("asi_loader.cpp");
        CHECK(!asi.empty());
        std::string load = Body(asi, "bool LoadPlugin(const std::string &path, bool verbose)");
        size_t header = At(load, "PluginError(path)"), policy = At(load, "PortPluginAllowed(\"asi\", path)"),
               open = At(load, "dlopen(");
        CHECK(header != npos && policy != npos && open != npos);
        CHECK(header < policy && policy < open);
        CHECK(load.find("return false;", policy) < open);
        // v1.1.0 (55) P11: what follows dlopen (the entry points, the "loaded" note) is StartPlugin's, called only there
        CHECK(load.find("return StartPlugin(handle, path, verbose);", open) != npos);
        std::string start = Body(asi, "bool StartPlugin(void *handle, const std::string &path, bool verbose)");
        CHECK(At(start, "PortRuntimeNote(\"asi\", path, \"loaded\"") != npos);
        std::string init = Body(asi, "void PortAsiLoaderInitialise()");
        CHECK(At(init, "PortRuntimeFlush(\"asi\")") != npos);
    }
    CASE("CLEO: a script the policy refuses is never listed (neither started nor found by name)", "REG-122");
    {
        std::string cleo = Source("cleo.cpp");
        std::string add = Body(cleo, "void AddScriptFile(const std::string &path)");
        size_t policy = At(add, "PortPluginAllowed(\"cleo\", path)"), push = At(add, "gScripts.push_back"),
               byName = At(add, "gByName[");
        CHECK(policy != npos && push != npos && byName != npos);
        CHECK(policy < push && policy < byName);
        CHECK(add.find("return;", policy) < push);
        std::string start = Body(cleo, "void StartAll()");
        CHECK(At(start, "\"running\"") != npos && At(start, "PortRuntimeFlush(") != npos);
        size_t def = At(cleo, "is not implemented; script stopped");
        std::string tail = cleo.substr(def, 600);
        CHECK(At(tail, "if (ctx.thread)") != npos);
        CHECK(At(tail, "if (ctx.thread)") < At(tail, "ctx.thread->path"));
    }
    CASE("Lua: the policy before a script is read or run; 32 scripts at most", "REG-122");
    {
        std::string moon = Source("moonloader.cpp");
        std::string reset = Body(moon, "void PortMoonLoaderReset()");
        size_t game = At(reset, "#ifndef MOON_HOST");
        size_t policy = reset.find("PortPluginAllowed(\"lua\", path)", game), load = reset.find("Load(path);");
        CHECK(At(reset, "PortModLoaderLua(i)") < game && At(reset, "paths.push_back(pack)") < game);
        CHECK(At(reset, "const std::string &path = paths[i]") < policy);
        CHECK(load != npos && reset.find("Load(", load + 1) == npos && reset.find("Load(") == load);
        CHECK(At(reset, "started >= (size_t)MAX_SCRIPTS") < load);
        CHECK(game != npos && policy != npos && load != npos && policy < load);
        CHECK(reset.find("continue;", policy) < load);
        // v1.1.0 (55) P10: the cap is MAX_SCRIPTS (script ids 1..32, shared with the render and touch owners)
        CHECK(At(reset, "started >= (size_t)MAX_SCRIPTS") != npos && At(moon, "const int MAX_SCRIPTS = 32,") != npos);
    }
    CASE("runtime_status.json: written by the worker thread, never by the caller", "REG-123");
    {
        std::string rt = Source("plugin_runtime.cpp");
        std::string flush = Body(rt, "void PortRuntimeFlush(const char *stage)");
        CHECK(!flush.empty());
        CHECK(At(flush, "fopen") == npos && At(flush, "fwrite") == npos && At(flush, "rename") == npos);
        // v1.1.0 (55) P08: the signal and the atomic write moved into helpers the session file shares
        std::string start = Body(rt, "void StartWorker()");
        CHECK(At(flush, "StartWorker();") != npos && At(start, "pthread_cond_signal(&gWake)") != npos);
        CHECK(!start.empty() && At(start, "fopen") == npos && At(start, "fwrite") == npos && At(start, "rename") == npos);
        std::string worker = Body(rt, "void *Worker(void *)");
        CHECK(At(worker, "WriteAtomic(root, \"runtime_status.json\", json)") != npos);
        CHECK(At(worker, "fopen") == npos && At(worker, "pthread_mutex_unlock(&gLock)") < At(worker, "WriteAtomic("));
        std::string atomic = Body(rt, "void WriteAtomic(const std::string &root, const char *name, const std::string &text)");
        CHECK(At(atomic, ".tmp") != npos && At(atomic, "rename(temporary.c_str(), target.c_str())") != npos);
        std::string policy = Body(rt, "void LoadPolicy()");
        CHECK(At(policy, "/.gtaind/plugins.conf") != npos);
        CHECK(At(policy, "GTASA_PORT_SAFE_MODE") != npos);
        std::string allowed = Body(rt, "bool PortPluginAllowed(const char *kind, const std::string &path)");
        CHECK(At(allowed, "plugin_policy::NeedsHash(gPolicy)") != npos);
        CHECK(At(allowed, "d == plugin_policy::LOAD") != npos);
        CHECK(At(allowed, "!strcmp(kind,\"lua\")") < At(allowed, "d = plugin_policy::PENDING"));
        CHECK(At(allowed, "d = plugin_policy::PENDING") < At(allowed, "bool allowed ="));
    }
    return gtaind_test::Finish("plugin_wiring");
}
