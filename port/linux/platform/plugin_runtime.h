// v1.1.0 (55) P05: the loaders' side of the Plugin Manager (plugin_runtime.cpp): the policy check before a plugin is
// dlopen'ed or a CLEO/Lua script starts (plugin_policy.h), and the session's runtime_status.json (runtime_status.h).
#ifndef GTAIND_PLUGIN_RUNTIME_H
#define GTAIND_PLUGIN_RUNTIME_H

#include <string>

// kind: "asi", "cleo" or "lua"; path as the loader opens it. True: run it (noted "allowed"); false: noted with the
// reason (disabled, pending_approval, changed_since_approval, safe_mode, invalid_policy, unreadable) and logged.
bool PortPluginAllowed(const char *kind, const std::string &path);

// what became of it: "loaded", "running", "failed", ... (reason may be empty)
void PortRuntimeNote(const char *kind, const std::string &path, const char *state, const std::string &reason);

// hands the current status to the writer thread (never blocks on storage); stage names the startup step done
void PortRuntimeFlush(const char *stage);

// v1.1.0 (55) P08: the session's stage (session_stage.h) in .gtaind/session.json, for the launcher's SessionTracker.
// PortSessionStage is cheap when the stage is unchanged (one atomic load) and never blocks on storage, but EXIT,
// written on the caller's thread because the process ends after it. PortSessionBackground: Android's pause/resume.
void PortSessionStage(int stage);
void PortSessionBackground(int paused);
// from the crash handler: async-signal-safe (open/write/close of a path and a text prepared while healthy)
void PortSessionCrashMarker(int signal);

#endif
