#include "play_policy.h"
// Plugin loading, laid out as Ultimate ASI Loader lays out .asi loading (see
// asi_loader.h): the game folder plus scripts/, plugins/ and update/, the
// [GlobalSets] options of global.ini, and a plugin's InitializeASI export.
//
// A plugin is an arm64 shared library. `dlopen` with RTLD_GLOBAL makes the
// game's symbols (and the plugin's) visible to the plugins loaded after it, as
// Windows' LoadLibrary does.
#include "asi_loader.h"
#include "asi_visuals.h"
#include "modloader.h"
#include <set>
#include "plugin_runtime.h"  // v1.1.0 (55) P05: the launcher's policy before dlopen
#include "plugin_api.h"        // v1.1.0 (55) P11: the optional native plugin API (pc_plugin_api.h)
#include "plugin_api_state.h"

#include <dirent.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include <algorithm>
#include <string>
#include <vector>

#ifdef __ANDROID__
extern "C" int PortIsDyomTyping(void);
extern "C" int PortCleoIsVirtualKeyDown(int vk);
#endif
namespace asi_visuals {
Settings current;
bool LeftShoulder() {
    static bool left=false;
#ifdef __ANDROID__
    if (!PortIsDyomTyping()) {
        if (PortCleoIsVirtualKeyDown('Z')) left=true;
        if (PortCleoIsVirtualKeyDown('X')) left=false;
    }
#endif
    return left;
}
}

namespace
{

struct Settings
{
    bool load;
    bool scriptsOnly;
    bool recursive;
    bool debug;
    std::vector<std::string> extra;

    Settings() : load(true), scriptsOnly(false), recursive(true), debug(false) {}
};

bool EndsWith(const std::string &text, const char *suffix)
{
    size_t length = strlen(suffix);
    return text.size() >= length && strcasecmp(text.c_str() + text.size() - length, suffix) == 0;
}

bool IsDirectory(const std::string &path)
{
    struct stat info;
    return stat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
}

bool IsFile(const std::string &path)
{
    struct stat info;
    return stat(path.c_str(), &info) == 0 && S_ISREG(info.st_mode);
}

std::string Trim(const std::string &text)
{
    size_t begin = text.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos)
        return std::string();
    size_t end = text.find_last_not_of(" \t\r\n");
    return text.substr(begin, end - begin + 1);
}

// global.ini: `key=value` lines under `[GlobalSets]`, as Ultimate ASI Loader's
// own reader takes them. Only the options that mean something here are read;
// the rest of the file is left to plugins.
void ReadGlobalIni(const std::string &path, Settings &settings)
{
    FILE *file = fopen(path.c_str(), "r");
    if (!file)
        return;

    char line[1024];
    bool inGlobalSets = true;  // a key before any section counts, as there
    while (fgets(line, sizeof(line), file)) {
        std::string text = Trim(line);
        if (text.empty() || text[0] == ';' || text[0] == '#')
            continue;
        if (text[0] == '[') {
            size_t close = text.find(']');
            std::string section = text.substr(1, close == std::string::npos ? std::string::npos : close - 1);
            inGlobalSets = strcasecmp(section.c_str(), "GlobalSets") == 0;
            continue;
        }
        if (!inGlobalSets)
            continue;
        size_t equals = text.find('=');
        if (equals == std::string::npos)
            continue;
        std::string key = Trim(text.substr(0, equals));
        std::string value = Trim(text.substr(equals + 1));
        bool on = value != "0" && strcasecmp(value.c_str(), "false") != 0 && strcasecmp(value.c_str(), "no") != 0;

        if (strcasecmp(key.c_str(), "LoadPlugins") == 0)
            settings.load = on;
        else if (strcasecmp(key.c_str(), "LoadFromScriptsOnly") == 0)
            settings.scriptsOnly = on;
        else if (strcasecmp(key.c_str(), "LoadRecursively") == 0)
            settings.recursive = on;
        else if (strcasecmp(key.c_str(), "DebugLog") == 0)
            settings.debug = on;
        else if (strcasecmp(key.c_str(), "LoadExtraPlugins") == 0) {
            size_t start = 0;
            while (start <= value.size()) {
                size_t bar = value.find('|', start);
                std::string one = Trim(value.substr(start, bar == std::string::npos ? std::string::npos : bar - start));
                if (!one.empty())
                    settings.extra.push_back(one);
                if (bar == std::string::npos)
                    break;
                start = bar + 1;
            }
        }
    }
    fclose(file);
}

bool NameBefore(const std::string &a, const std::string &b)
{
    int order = strcasecmp(a.c_str(), b.c_str());
    return order != 0 ? order < 0 : a < b;
}

// The plugins in one folder, by name, so the load order is the same on every
// start and on every phone (readdir's order is neither).
void CollectFolder(const std::string &folder, bool recursive, std::vector<std::string> &files)
{
    DIR *dir = opendir(folder.c_str());
    if (!dir)
        return;

    std::vector<std::string> names;
    std::vector<std::string> folders;
    while (struct dirent *entry = readdir(dir)) {
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, ".."))
            continue;
        std::string path = folder + "/" + entry->d_name;
        if (IsDirectory(path)) {
            if (recursive)
                folders.push_back(path);
            continue;
        }
        if (!IsFile(path))
            continue;
        if (EndsWith(path, ".so") || EndsWith(path, ".asi"))
            names.push_back(path);
    }
    closedir(dir);

    std::sort(names.begin(), names.end(), NameBefore);
    files.insert(files.end(), names.begin(), names.end());

    std::sort(folders.begin(), folders.end());
    for (size_t i = 0; i < folders.size(); i++)
        CollectFolder(folders[i], false, files);
}

// Whether the file is an ELF shared library. A Windows .asi is a PE file: its
// first two bytes are "MZ".
const char *PluginError(const std::string &path)
{
    FILE *file = fopen(path.c_str(), "rb");
    if (!file) return "cannot read plugin";
    unsigned char header[20];
    size_t size = fread(header, 1, sizeof(header), file);
    fclose(file);
#if defined(__arm__) || defined(__aarch64__)
    const bool arm = true;
#else
    const bool arm = false;
#endif
    return PortPluginError(header, size, sizeof(void *) == 8, arm);
}

// v1.1.0 (55) P11: what a dlopen'ed plugin exports decides what is called (plugin_api_state.h PlanAsiLoad):
// InitializeASI exactly as before; the API path (GtaIndPluginGetApiVersion + GtaIndPluginInit) when its major
// version is this game's. A plugin with neither is noted "failed", as v1.0.x did.
bool StartPlugin(void *handle, const std::string &path, bool verbose)
{
    typedef void (*InitializeFunction)(void);
    InitializeFunction initialize = (InitializeFunction)dlsym(handle, "InitializeASI");
    GtaIndPluginGetApiVersionFunction getVersion =
        (GtaIndPluginGetApiVersionFunction)dlsym(handle, "GtaIndPluginGetApiVersion");
    GtaIndPluginInitFunction apiInit = (GtaIndPluginInitFunction)dlsym(handle, "GtaIndPluginInit");
    plugin_api::AsiExports e;
    e.initializeAsi = initialize != NULL;
    e.getApiVersion = getVersion != NULL;
    e.apiInit = apiInit != NULL;
    e.apiVersion = getVersion ? getVersion() : 0;
    plugin_api::AsiPlan plan = plugin_api::PlanAsiLoad(e);
    if (plan.failed) {
        fprintf(stderr, "asi: %s: %s, skipped\n", path.c_str(), plan.reason);
        PortRuntimeNote("asi", path, "failed", plan.reason);
        return false;
    }
    std::string how = plan.callInitialize ? "InitializeASI" : "";
    if (plan.callApi) {
        int index = -1;
        const GtaIndPluginApi *api = PortPluginApiRegister(path, &index);
        int refused = api ? apiInit(api) : -1;
        if (refused) {
            PortPluginApiUnregister(index);
            fprintf(stderr, "asi: %s: %s\n", path.c_str(), api ? "GtaIndPluginInit refused" : "plugin API tables full");
            if (!plan.callInitialize) {
                PortRuntimeNote("asi", path, "failed", api ? "GtaIndPluginInit refused" : "plugin API tables full");
                return false;
            }
        } else {
            char v[32];
            snprintf(v, sizeof(v), "api %u.%u", e.apiVersion >> 16, e.apiVersion & 0xFFFF);
            how = how.empty() ? std::string(v) : how + ", " + v;
        }
    } else if (*plan.reason) {
        fprintf(stderr, "asi: %s: %s (InitializeASI only)\n", path.c_str(), plan.reason);
    }
    if (plan.callInitialize) {
        if (verbose)
            fprintf(stderr, "asi: %s: InitializeASI\n", path.c_str());
        initialize();
    }
    fprintf(stderr, "asi: %s loaded (native ELF%u, %s)\n", path.c_str(), (unsigned)sizeof(void *) * 8, how.c_str());
    PortRuntimeNote("asi", path, "loaded", how);
    return true;
}

// v1.1.0 (55) P11: the APK's own proof-of-concept plugin (libgtaind_poc.so, the API path only). EXPERIMENTAL: off
// unless the launcher's switch set GTASA_PORT_ASI_POC=1, never in Safe Mode; it is the APK's file, not the player's,
// so no approval applies (the switch is the player's choice).
void LoadBuiltInPoc(bool verbose)
{
    const char *on = getenv("GTASA_PORT_ASI_POC");
    if (!on || strcmp(on, "1") != 0)
        return;
    const char *safe = getenv("GTASA_PORT_SAFE_MODE");
    if (safe && !strcmp(safe, "1")) {
        PortRuntimeNote("asi", "libgtaind_poc.so", "skipped", "safe_mode");
        return;
    }
    void *handle = dlopen("libgtaind_poc.so", RTLD_NOW | RTLD_LOCAL);
    if (!handle) {
        const char *why = dlerror();
        PortRuntimeNote("asi", "libgtaind_poc.so", "failed", why ? why : "dlopen failed");
        return;
    }
    StartPlugin(handle, "plugins/gtaind_poc.so", verbose);
}

bool LoadPlugin(const std::string &path, bool verbose)
{
    // reading the header runs nothing: a Windows PE or another ABI is "unsupported", whatever the policy says
    if (const char *why = PluginError(path)) {
        fprintf(stderr, "asi: %s skipped: %s\n", path.c_str(), why);
        PortRuntimeNote("asi", path, "unsupported", why);
        return false;
    }
    // v1.1.0 (55) P05: disabled, unapproved, changed or Safe Mode: never dlopen'ed (plugin_policy.h)
    if (!PortPluginAllowed("asi", path))
        return false;
    void *handle = dlopen(path.c_str(), RTLD_NOW | RTLD_GLOBAL);
    if (!handle) {
        const char *why = dlerror();
        fprintf(stderr, "asi: %s: %s\n", path.c_str(), why);
        PortRuntimeNote("asi", path, "failed", why ? why : "dlopen failed");
        return false;
    }

    return StartPlugin(handle, path, verbose);
}

} // namespace

#ifdef __ANDROID__
extern "C" void PortAsiCompatInit(const char *, bool, bool);
#endif

void PortAsiLoaderInitialise()
{
    Settings settings;
    ReadGlobalIni("global.ini", settings);

    static const char *const pluginFolders[] = {"scripts", "plugins", "update"};
    // global.ini may also sit in the plugin folders; later files win
    for (size_t i = 0; i < sizeof(pluginFolders) / sizeof(pluginFolders[0]); i++)
        ReadGlobalIni(std::string(pluginFolders[i]) + "/global.ini", settings);

    LoadBuiltInPoc(settings.debug);  // v1.1.0 (55) P11: off unless the launcher's switch is on

    if (!settings.load) {
        fprintf(stderr, "asi: plugin loading is off (global.ini LoadPlugins=0)\n");
#ifdef __ANDROID__
        PortAsiCompatInit(NULL, true, false);
#endif
        PortRuntimeFlush("asi");
        return;
    }

    const char *bullet = getenv("GTASA_PORT_ASI_BULLET_TIME");
    const char *safeMode = getenv("GTASA_PORT_SAFE_MODE");
    const char *profile = getenv("GTASA_PORT_ASI_VISUALS");
    if (asi_visuals::Parse(profile, safeMode && !strcmp(safeMode,"1"), asi_visuals::current))
        fprintf(stderr,"[asi-compat] native visual profile: radar bars=%d shoulder aim=%d (no Windows DLL calls)\n",
                asi_visuals::current.hud,asi_visuals::current.aim);
    else if (profile && *profile)
        fprintf(stderr,"[asi-compat] profile skipped (invalid data or safe mode)\n");
#ifdef __ANDROID__
    PortAsiCompatInit(getenv("GTASA_PORT_ASI_PROFILES"), safeMode && !strcmp(safeMode, "1"), settings.load);
#endif
    if (bullet && !strcmp(bullet, "1") && !(safeMode && !strcmp(safeMode, "1"))) {
        void *module = dlopen("libgtaind_bullet_time.so", RTLD_NOW | RTLD_LOCAL);
        if (module) StartPlugin(module, "plugins/gtaind_bullet_time.so", settings.debug);
        else {
            const char *why = dlerror();
            PortRuntimeNote("asi", "plugins/gtaind_bullet_time.so", "failed", why ? why : "dlopen failed");
        }
    }
    std::vector<std::string> files;

    // LoadExtraPlugins: loaded first, as there
    for (size_t i = 0; i < settings.extra.size(); i++) {
        std::string path = settings.extra[i];
        for (size_t j = 0; j < path.size(); j++)
            if (path[j] == '\\')
                path[j] = '/';
        if (IsFile(path))
            files.push_back(path);
        else if (settings.debug)
            fprintf(stderr, "asi: LoadExtraPlugins: %s: not found\n", path.c_str());
    }

    // the loader's own folder: the game's, unless LoadFromScriptsOnly
    if (!settings.scriptsOnly)
        CollectFolder(".", false, files);

    for (size_t i = 0; i < sizeof(pluginFolders) / sizeof(pluginFolders[0]); i++) {
        if (!IsDirectory(pluginFolders[i]))
            continue;
        CollectFolder(pluginFolders[i], settings.recursive, files);
    }

    if (!settings.scriptsOnly) {
        for (int i = 0; ; ++i) {
            const char *path = PortModLoaderPlugin(i);
            if (!path) break;
            files.push_back(path);
        }
    }
    if (files.empty()) {
        if (settings.debug)
            fprintf(stderr, "asi: no plugins\n");
        PortRuntimeFlush("asi");
        return;
    }

    int loaded = 0;
    // global.ini can name a plugin that discovery also found. Initialise once.
    std::set<std::pair<dev_t, ino_t> > seen;
    for (size_t i = 0; i < files.size(); i++) {
        struct stat st;
        if (stat(files[i].c_str(), &st)==0 && st.st_ino &&
            !seen.insert(std::make_pair(st.st_dev,st.st_ino)).second) continue;
        if (LoadPlugin(files[i], settings.debug))
            loaded++;
    }
    fprintf(stderr, "asi: %d plugin%s loaded of %d found\n", loaded, loaded == 1 ? "" : "s", (int)files.size());
    PortRuntimeFlush("asi");
}
