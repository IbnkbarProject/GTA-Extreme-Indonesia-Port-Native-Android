// CLEO .cs scripts for the port, experimental.
//
// A CLEO script is the game's own script bytecode (the format of main.scm) with
// a set of extra commands the Windows CLEO library adds. The port does not
// convert anything: every .cs / .cs3 / .cs4 file under modloader/ (or CLEO/),
// is a thread of its own. Game commands (0x0000-0x0A8B) run through the game's
// CRunningScript::ProcessOneCommand on that private thread; CLEO's own commands
// (0x0A8C and up) run here. The thread is never put in the game's script list,
// so it cannot take a mission's slot or disturb a save.
//
// No PC .asi / .dll / CLEO plugin is executed: those are x86 Windows code.
// Scripts that call one stop with a log line; the game and the other scripts
// keep running.
//
// The game's own scripts (main.scm, a mission pack's scr.scm, such as DYOM's)
// may use CLEO's commands too. They are run here with their own open files and
// folder; a command that needs the PC's memory is skipped with a log line.
#pragma once

// Scans the game's modloader and CLEO folders once and logs what it found.
// Called after PortSelectDataDirectory and PortModLoaderInitialise, before the
// game reads anything; scripts start when the player ped exists.
extern "C" void PortCleoInitialise();

// One frame of the scripts. Called from CGame::Process, as co-op's tick is.
extern "C" void PortCleoTick();

// Called by CRunningScript::ProcessOneCommand for a command at or above
// 0x0A8C. Returns the same value ProcessOneCommand does: 0 continue, 1 stop.
class CRunningScript;
extern "C" signed char PortCleoProcessOpcode(CRunningScript *script, int command);

// Nonzero when the script is one of ours. ProcessOneCommand uses it to send
// the game's jump commands to the CLEO handler too, whose offsets are relative
// to the script's own bytes rather than to main.scm's ScriptSpace.
extern "C" int PortCleoIsScript(CRunningScript *script);

// Every frame of CGame::Process, paused or not: holds the audio streams while
// the game is paused, and moves the listener and the followed streams.
extern "C" void PortCleoFrame();

// Holds back (or lets go) streams and keys for one of cleo_audio.h's reasons:
// the activity is in the background, or the window lost the focus.
extern "C" void PortCleoHold(int reason, int held);

// v1.0.0: Madara's high jump (salto.cs), off at each start; switched for the session from the overlay (JNI)
extern "C" int PortMadaraJumpEnabled();
extern "C" void PortSetMadaraJumpEnabled(int on);

// v1.0.0 (v41): DYOM (a mission pack's script) is in its text input loop, or the Android keyboard dialog's text is
// still being typed into it: the CLEO scripts' 0AB0 and 0ADC see no key and no word meanwhile (dyom_typing.h)
extern "C" int PortIsDyomTyping(void);

// CTheScripts::Init: a new or loaded game, so every script, stream and key goes.
extern "C" void PortCleoReset();

// CRunningScript::Init: the slot is taken by another script.
extern "C" void PortCleoScriptReset(CRunningScript *script);
