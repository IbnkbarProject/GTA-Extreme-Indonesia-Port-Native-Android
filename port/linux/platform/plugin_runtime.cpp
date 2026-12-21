// v1.1.0 (55) P05: see plugin_runtime.h. The policy is read once per process (the game's process is a new one for
// every PLAY); the status file is written by a small worker thread, so a loader or a script on the game thread never
// waits for the storage, and a burst of notes becomes one write of the latest state.
#include "plugin_runtime.h"

#include "plugin_policy.h"
#include "runtime_status.h"
#include "session_stage.h"
#include "sha256.h"

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

namespace
{

pthread_mutex_t gLock = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t gWake = PTHREAD_COND_INITIALIZER;
bool gLoaded = false;
plugin_policy::Policy gPolicy;
std::string gRoot;
runtime_status::Collector gStatus;
std::string gPending;  // the latest JSON the worker has not written yet
bool gWorker = false;
int gRefusedLines = 0;
// P08: the session's stage
session_stage::Tracker gTracker;
std::string gPendingSession;     // the latest session.json the worker has not written yet
int gLastForeground = -1;        // atomics: the game thread's fast path
int gVisibleStage = -1;          // read by the crash handler
char gMarkerPath[1024];
char gMarkerPrefix[160];
int gMarkerReady = 0;

std::string Env(const char *name)
{
    const char *v = getenv(name);
    return v ? v : "";
}

std::string Root()
{
    std::string root = Env("GTASA_DATA");
    while (root.size() > 1 && (root[root.size() - 1] == '/' || root[root.size() - 1] == '\\'))
        root.erase(root.size() - 1);
    return root.empty() ? "." : root;
}

// once, under gLock
void LoadPolicy()
{
    if (gLoaded)
        return;
    gLoaded = true;
    gRoot = Root();
    std::string path = gRoot + "/.gtaind/plugins.conf";
    FILE *file = fopen(path.c_str(), "rb");
    std::string text;
    bool present = file != NULL;
    if (file) {
        char buffer[8192];
        size_t n;
        while ((n = fread(buffer, 1, sizeof(buffer), file)) > 0 && text.size() < (4u << 20))
            text.append(buffer, n);
        fclose(file);
    }
    // P08: the crash marker's path and its first lines, ready before any crash
    std::string marker = gRoot + "/.gtaind/crash.marker";
    if (marker.size() < sizeof(gMarkerPath)) {
        memcpy(gMarkerPath, marker.c_str(), marker.size() + 1);
        session_stage::MarkerPrefix(gMarkerPrefix, sizeof(gMarkerPrefix), Env("GTASA_PORT_SESSION"));
        __atomic_store_n(&gMarkerReady, 1, __ATOMIC_SEQ_CST);
    }
    gPolicy = plugin_policy::Parse(text.data(), text.size(), present);
    gPolicy.safeMode = Env("GTASA_PORT_SAFE_MODE") == "1";
    if (gPolicy.safeMode)
        fprintf(stderr, "plugins: SAFE MODE: no plugin, CLEO or Lua script of the installation runs this session\n");
    else if (!present)
        fprintf(stderr, "plugins: no .gtaind/plugins.conf: every plugin and script found runs (as v1.0.4)\n");
    else if (!gPolicy.valid)
        fprintf(stderr, "plugins: .gtaind/plugins.conf has no 'gtaind-plugins 1' header: nothing external runs; "
                        "open the launcher's Plugin Manager to rewrite it\n");
    else
        fprintf(stderr, "plugins: policy: %u approved, %u disabled%s\n", (unsigned)gPolicy.approved.size(),
                (unsigned)gPolicy.disabled.size(), gPolicy.ignoredLines ? ", some lines ignored" : "");
}

// <root>/.gtaind/<name>, through a temporary file and a rename
void WriteAtomic(const std::string &root, const char *name, const std::string &text)
{
    std::string folder = root + "/.gtaind";
    if (mkdir(folder.c_str(), 0775) != 0 && errno != EEXIST)
        return;
    std::string target = folder + "/" + name, temporary = target + ".tmp";
    FILE *file = fopen(temporary.c_str(), "wb");
    if (!file)
        return;
    bool ok = fwrite(text.data(), 1, text.size(), file) == text.size();
    ok = fclose(file) == 0 && ok;
    if (!ok || rename(temporary.c_str(), target.c_str()) != 0)
        remove(temporary.c_str());
}

void *Worker(void *)
{
    for (;;) {
        pthread_mutex_lock(&gLock);
        while (gPending.empty() && gPendingSession.empty())
            pthread_cond_wait(&gWake, &gLock);
        std::string json, session;
        json.swap(gPending);
        session.swap(gPendingSession);
        std::string root = gRoot;
        pthread_mutex_unlock(&gLock);

        if (!json.empty())
            WriteAtomic(root, "runtime_status.json", json);
        if (!session.empty())
            WriteAtomic(root, "session.json", session);
    }
    return NULL;
}

// under gLock: the worker started once
void StartWorker()
{
    if (!gWorker) {
        pthread_t thread;
        if (pthread_create(&thread, NULL, Worker, NULL) == 0) {
            pthread_detach(thread);
            gWorker = true;
        }
    }
    pthread_cond_signal(&gWake);
}

// under gLock: the visible stage changed
void SessionChanged()
{
    int visible = gTracker.Visible();
    __atomic_store_n(&gVisibleStage, visible, __ATOMIC_SEQ_CST);
    std::string json = session_stage::SessionJson(Env("GTASA_PORT_SESSION"), Env("GTASA_PORT_INSTALLATION"), visible,
                                                  (long long)time(NULL));
    if (visible == session_stage::EXIT) {
        // the process ends after this: written here, and the worker's older one dropped
        gPendingSession.clear();
        WriteAtomic(gRoot, "session.json", json);
        return;
    }
    gPendingSession = json;
    StartWorker();
}

}  // namespace

bool PortPluginAllowed(const char *kind, const std::string &path)
{
    pthread_mutex_lock(&gLock);
    LoadPolicy();
    std::string rel = plugin_policy::RelativeTo(gRoot, path);
    if (rel.empty())
        rel = plugin_policy::NormalizeRel(path);  // outside the folder: never approved by path, shown as it is
    char sha[65];
    const char *hash = NULL;
    if (plugin_policy::NeedsHash(gPolicy) && gtaind_sha256::FileHex(path.c_str(), sha, 64ul << 20))
        hash = sha;
    plugin_policy::Decision d = plugin_policy::Decide(gPolicy, rel, hash);
    // The legacy no-policy exception predates native pack discovery. Never
    // expand it to native or Lua code in a newly discovered modloader pack.
    if (d == plugin_policy::LOAD && !gPolicy.present && (!strcmp(kind,"asi") || !strcmp(kind,"lua")) &&
        plugin_policy::NormalizeRel(rel).compare(0,10,"modloader/")==0)
        d = plugin_policy::PENDING;
    gStatus.Note(kind, rel, plugin_policy::DecisionName(d), d == plugin_policy::LOAD ? "" : "launcher policy");
    bool allowed = d == plugin_policy::LOAD;
    bool log = !allowed && gRefusedLines < 64;
    if (log)
        gRefusedLines++;
    pthread_mutex_unlock(&gLock);
    if (log)
        fprintf(stderr, "plugins: %s %s not run: %s\n", kind, rel.c_str(), plugin_policy::DecisionName(d));
    return allowed;
}

void PortRuntimeNote(const char *kind, const std::string &path, const char *state, const std::string &reason)
{
    pthread_mutex_lock(&gLock);
    LoadPolicy();
    std::string rel = plugin_policy::RelativeTo(gRoot, path);
    gStatus.Note(kind, rel.empty() ? plugin_policy::NormalizeRel(path) : rel, state, reason);
    pthread_mutex_unlock(&gLock);
}

void PortRuntimeFlush(const char *stage)
{
    pthread_mutex_lock(&gLock);
    LoadPolicy();
    gPending = gStatus.Json(Env("GTASA_PORT_SESSION"), Env("GTASA_PORT_INSTALLATION"),
                            atoi(Env("GTASA_PORT_VERSION_CODE").c_str()), Env("GTASA_PORT_BUILD_ID"),
                            gPolicy.safeMode, stage ? stage : "", (long long)time(NULL));
    StartWorker();
    pthread_mutex_unlock(&gLock);
}

void PortSessionStage(int stage)
{
    if (__atomic_load_n(&gLastForeground, __ATOMIC_RELAXED) == stage)
        return;
    pthread_mutex_lock(&gLock);
    LoadPolicy();
    __atomic_store_n(&gLastForeground, stage, __ATOMIC_RELAXED);
    if (gTracker.Set(stage))
        SessionChanged();
    pthread_mutex_unlock(&gLock);
}

void PortSessionBackground(int paused)
{
    pthread_mutex_lock(&gLock);
    LoadPolicy();
    if (gTracker.Background(paused != 0))
        SessionChanged();
    pthread_mutex_unlock(&gLock);
}

void PortSessionCrashMarker(int signal)
{
    if (!__atomic_load_n(&gMarkerReady, __ATOMIC_SEQ_CST))
        return;
    char text[256];
    size_t n = session_stage::FormatMarker(text, sizeof(text), gMarkerPrefix,
                                           __atomic_load_n(&gVisibleStage, __ATOMIC_SEQ_CST), signal);
    int fd = open(gMarkerPath, O_WRONLY | O_CREAT | O_TRUNC, 0664);
    if (fd < 0)
        return;
    if (write(fd, text, n) < 0) {
    }
    close(fd);
}
