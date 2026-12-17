// The experimental limit adjuster: a small, safe subset of what Fastman92's
// Limit Adjuster does on the Windows game, built on the PS2 recompiled port's
// idea of raising the games' fixed caps from one config file.
//
// A Windows .asi cannot run here, so this is not FLA compatibility: it reads a
// plain key = value file and applies only the caps the port can change without
// rebuilding its tables:
//
//   PedPool = 200          peds and ped intelligences (default 140, max 240)
//   VehiclePool = 160      vehicles (default 110, max 200)
//   ObjectPool = 500       objects (default 350, max 700)
//   StreamingMemory = 96   streaming memory in MB (default: the game's)
//
// The file is limit_adjuster.ini in the game's folder (or in modloader/).
// Unknown keys and the ID limits that would need new streaming tables are
// logged and ignored.
#pragma once

// Reads the config and applies it. Called after PortSelectDataDirectory, before
// the game creates its pools.
void PortLimitsInitialise();

// Sets the ini's StreamingMemory again. The level load's CStreaming::Init resets
// the streaming memory after PortLimitsInitialise, so this is called after it.
extern "C" void PortLimitsApplyStreamingMemory(void);

// The ini's StreamingMemory in bytes, 0 when it keeps the game's value. CLEO's
// writes to the PC address of the streaming memory stay at or under it.
extern "C" unsigned int PortLimitStreamingMemory(void);

// v1.0.2 (v49): lowers the session's streaming budget (the game's cap and the
// ceiling above) under memory pressure; never raises it.
extern "C" void PortLimitsLowerStreamingMemory(unsigned int bytes);

// v1.0.2 (v49): 1 on Android Go (the launcher's low_ram), else 0.
extern "C" int PortLimitsLowRamDevice(void);

// The pool sizes CPools::Initialise uses. They return the game's own defaults
// until PortLimitsInitialise reads a config.
extern "C" int PortLimitPedPool(void);
extern "C" int PortLimitVehiclePool(void);
extern "C" int PortLimitObjectPool(void);
