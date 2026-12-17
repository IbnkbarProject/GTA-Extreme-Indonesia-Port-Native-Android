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
