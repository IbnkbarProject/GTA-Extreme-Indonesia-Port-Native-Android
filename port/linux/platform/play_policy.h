#pragma once

inline bool PortTeleportWantsFullLoad(bool spawn, bool dark, bool fadeIn, bool resumed, bool cutFinished)
{
    return spawn || dark || fadeIn || resumed || cutFinished;
}

// Phase 7G: after a cutscene's tidy-up (CutsceneMgr_overlay.cpp's DrasticTidyUpMemory freed every RwObject of the
// scene) one full LoadScene is due, whatever the distance from the last one, once the game is back on the main map
// with streaming on and nothing over it
inline bool PortCleanupLoadDue(bool cleanupPending, bool mainMap, bool streamingOff, bool intro, bool menu, bool loading)
{
    return cleanupPending && mainMap && !streamingOff && !intro && !menu && !loading;
}

// Phase 7G: the touch overlay's context bits. 2048: on foot with a vehicle that is not wrecked within 8.5 m;
// 4096: the phone, while CJ is on a call (the ped's flag or task) or within 4 s of the ring (mission audio 23000) last
// playing
#define PORT_NEAR_VEHICLE_RANGE 8.5f
#define PORT_PHONE_RING_SOUND 23000
#define PORT_PHONE_RING_HOLD_MS 4000u

inline bool PortVehicleInReach(float dx, float dy, float dz, bool wrecked)
{
    return !wrecked && dx * dx + dy * dy + dz * dz <= PORT_NEAR_VEHICLE_RANGE * PORT_NEAR_VEHICLE_RANGE;
}

inline bool PortPhoneActive(bool onCall, unsigned lastRingMs, unsigned nowMs)
{
    return onCall || (lastRingMs != 0 && nowMs >= lastRingMs && nowMs - lastRingMs < PORT_PHONE_RING_HOLD_MS);
}

inline bool PortShouldReap(bool ended, bool looped, unsigned long long endedAtNs,
                           unsigned long long now, bool force, bool pressure)
{
    return ended && !looped && endedAtNs && (force || (pressure && now - endedAtNs > 15000000000ULL));
}

inline const char *PortPluginError(const unsigned char *h, unsigned n, bool wide, bool arm)
{
    if (n >= 2 && h[0] == 'M' && h[1] == 'Z') return "Windows PE (x86 .asi unsupported on Android)";
    if (n < 20 || h[0] != 127 || h[1] != 'E' || h[2] != 'L' || h[3] != 'F') return "invalid ELF header";
    if (h[4] != (wide ? 2 : 1) || (arm && (h[5] != 1 || h[18] != (wide ? 183 : 40) || h[19])))
        return wide ? "wrong ELF ABI (expected 64-bit)" : "wrong ELF ABI (expected 32-bit)";
    return 0;
}

// Phase 7H: a script's own screen with no menu (skin_o.cs's skin screen): the script took the player's controls
// (SET_PLAYER_CONTROL off: DisablePlayerControls' script bit, 0x20) and the camera, and no cutscene is on. The overlay
// then shows the whole PS pad, as for a script menu (state bit 16)
#define PORT_DISABLE_CONTROLS_SCRIPT 0x20u

inline bool PortScriptHoldsPlayer(unsigned disabledBits, bool scriptCamera, bool cutscene)
{
    return (disabledBits & PORT_DISABLE_CONTROLS_SCRIPT) && scriptCamera && !cutscene;
}

// Phase 7H: the joypad bindings after the start-up's gta_sa.set load: diPadInit's defaults stay unless the file was
// read and binds at least one joypad button (as ReloadSavedPadBindings decides on a re-enumeration)
inline bool PortKeepDefaultPadBindings(bool fileFound, bool loaded, int savedPadBindings)
{
    return !fileFound || !loaded || savedPadBindings <= 0;
}

// Phase 7H: the one LoadScene when the player first has control in a game (TeleportWatchTick): not yet done, on the
// main map with streaming on, no cutscene, menu or loading screen, a clear screen and the controls on
inline bool PortFirstControlLoadDue(bool done, bool intro, bool clearScreen, bool controlsOn, bool mainMap,
                                    bool streamingOff, bool menu, bool loading)
{
    return !done && !intro && clearScreen && controlsOn && mainMap && !streamingOff && !menu && !loading;
}

// v1.0.0 (v46): CHud::m_HelpMessage[] is never zeroed when a temporary PRINT_HELP (03E5, such as DYOM's welcome tips
// DYOMIN1/2/3) fades out to ZONE_OFF. Testing m_HelpMessage[0] != 0 falsely flagged every DYOM mission cutscene
// (SWITCH_WIDESCREEN 1 with no help box) as the DYOM camera editor (showing DYOM_CAM NAIK/TURUN/PILIH/BATAL instead
// of CUTSCENE SKIP). Only an active permanent help box (PRINT_HELP_FOREVER / 0512, which DYOM's widescreen editor
// screens CUTHLP and CACHLP use) or an open script menu counts as DYOM editor mode during widescreen.
inline bool PortDyomHelpActive(int helpState, int zoneOn, bool helpPermanent, const char *helpToPrint)
{
    return helpState == zoneOn && helpPermanent && helpToPrint != 0 && helpToPrint[0] != 0;
}

inline bool PortDyomEditorActive(bool playing, bool frontendMenu, bool missionPack, bool realCutscene, bool wideScreen,
                                 bool dyomHelpActive, int menusInUse)
{
    return playing && !frontendMenu && missionPack && !realCutscene && wideScreen &&
           (dyomHelpActive || menusInUse > 0);
}

// DYOM's CACHLP ("...select the actor to follow...") uses CONVERSATION_YES/NO (D-pad) rather than DYOM_CAM's camera
// controls, while CUTHLP (including translated text) keeps DYOM_CAM (NAIK/TURUN/PILIH/BATAL + stick/drag).
inline bool PortDyomIsActorFollowHelp(const char *helpToPrint)
{
    if (!helpToPrint)
        return false;
    const char *needle = "actor to follow";
    for (const char *p = helpToPrint; *p; ++p) {
        const char *a = p;
        const char *b = needle;
        while (*a && *b) {
            char ca = *a;
            if (ca >= 'A' && ca <= 'Z')
                ca = (char)(ca - 'A' + 'a');
            if (ca != *b)
                break;
            ++a;
            ++b;
        }
        if (!*b)
            return true;
    }
    return false;
}

inline bool PortDyomCamEditorActive(bool dyomEditorActive, int menusInUse, bool dyomTyping, const char *helpToPrint)
{
    return dyomEditorActive && menusInUse == 0 && !dyomTyping && !PortDyomIsActorFollowHelp(helpToPrint);
}

inline bool PortCutsceneActive(bool playing, bool frontendMenu, bool realCutscene, bool wideScreen,
                               bool dyomEditorActive)
{
    return playing && !frontendMenu && (realCutscene || wideScreen) && !dyomEditorActive;
}

// v1.0.1: the PS controller set for the rhythm and button minigames (the overlay's state bit 32768). Read from v7.1's
// own scripts (data/script, read-only):
// - main.scm's LOWGAME thread (0x19FEE, started by LOWR "Lowrider" and SWEET6 "Cesar Vialpando" with BDISPLY, the
//   LD_BEAT display at 0x1CDEA) reads only the right stick (0494 at 0x1C934 into $76/$80, tested at 0x1C9E8 on), and
//   BDISPLY draws its target ring at (265 + 53.6, 390) and the arrows from x 265 to 620 of 640 x 448: the bottom strip
//   from the middle to the right edge. main.scm never uses 09BD; the beat track (IsBeatInfoPresent) is the signal.
// - script.img's 09BD (SET_MINIGAME_IN_PROGRESS) scripts that are played with the D-pad and the face buttons, by
//   their 03A4 names: dance.scm DANCE (left stick, 0494 at +0x4248), basketb.scm BBALL, blackj.scm BLACKJ,
//   roulette.scm ROULETE, vidpok.scm VIDPOK, wheelo.scm WOF, slot_machine.scm BANDIT, gf_sex.scm GFSEX. The shops
//   (AMUNAT, BARB, CARMOD, CLOTH, TATTO, WARROBE, JFUD: their own script menus) and the cranes (CRANE1-3: both sticks)
//   set 09BD too and are left out. The gym scripts (GYMBENC, GYMBIKE, GYMDUMB, GYMTREA) never set 09BD and have no
//   other sure sign, so they keep the usual set
#define PORT_STATE_PS_MINIGAME 32768
// v1.0.4 (v54): Toggle Scope Sniper (SniperScopeToggle.java): the sniper rifle in hand, on foot, the player playing
// (not wasted, busted or restarting); and the camera in the sniper's scope mode, which only times how long the scope
// may be gone while the rifle is still in hand (a reload, a camera change)
#define PORT_STATE_SNIPER_EQUIPPED 65536
#define PORT_STATE_SNIPER_SCOPE 131072

inline bool PortPsMinigameScriptName(const char *name)
{
    static const char *const names[] = {"dance", "bball", "blackj", "roulete", "vidpok", "wof", "bandit", "gfsex"};
    if (!name)
        return false;
    for (unsigned i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        const char *a = name;
        const char *b = names[i];
        unsigned n = 0;
        // a script's name is 8 characters at most and not always terminated
        while (n < 8 && *a && *b) {
            char ca = *a;
            if (ca >= 'A' && ca <= 'Z')
                ca = (char)(ca - 'A' + 'a');
            if (ca != *b)
                break;
            ++a;
            ++b;
            ++n;
        }
        if (!*b && (n == 8 || !*a))
            return true;
    }
    return false;
}

inline bool PortPsMinigameActive(bool playing, bool frontendMenu, bool cutscene, int menusInUse, bool beatTrack,
                                 bool miniGameFlag, bool buttonGameRunning)
{
    return playing && !frontendMenu && !cutscene && menusInUse == 0 &&
           (beatTrack || (miniGameFlag && buttonGameRunning));
}

// v1.0.1: which stick the touch D-pad also pushes (window_sdl2.cpp): 2, the right stick, for a beat in a vehicle
// (LOWGAME's hydraulics); 1, the left stick, for the minigame flag (as before) or a beat on foot (DANCE); 0 none
#define PORT_DPAD_STICK_NONE 0
#define PORT_DPAD_STICK_LEFT 1
#define PORT_DPAD_STICK_RIGHT 2

inline int PortDpadStickTargetFor(bool miniGameFlag, bool beatTrack, bool inVehicle)
{
    if ((beatTrack || miniGameFlag) && inVehicle)
        return PORT_DPAD_STICK_RIGHT;
    if (miniGameFlag || beatTrack)
        return PORT_DPAD_STICK_LEFT;
    return PORT_DPAD_STICK_NONE;
}

// the D-pad's arrows as a stick at full deflection, two at once for a diagonal; an axis with no arrow keeps its value
inline void PortDpadToStick(bool up, bool down, bool left, bool right, int *x, int *y)
{
    if (right)
        *x = 32767;
    else if (left)
        *x = -32767;
    if (down)
        *y = 32767;
    else if (up)
        *y = -32767;
}
