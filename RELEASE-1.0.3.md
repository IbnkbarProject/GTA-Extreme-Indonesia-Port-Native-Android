# GTA SA Port 1.0.3 — mission retry and skip

**San Andreas has no mission checkpoints.** Fail a mission and the game puts
you back in the world; to try again you drive back to the marker. 1.0.3 adds
the two things GTA V does instead:

1. **Retry** — after a mission fails, a dialog offers to put you back on the
   mission's marker, and the main script launches the mission again.
2. **Skip mission** — once the *same* mission has failed three times, the same
   dialog also offers to skip it.

The APK still contains **no game assets**. You supply your own PC GTA San
Andreas 1.0 folder.

---

## What changed

### Retry

When a mission ends without a pass, the game reports it and the port shows an
Android dialog: **Retry**, **Not now**, and — after three failures — **Skip
mission**. Retry teleports the player back to where the mission was started and
lets the main script's own trigger launch it again, so the mission restarts
exactly as if you had walked back to the marker.

The marker position is taken at the moment the mission's intro turns your
controls off, which is the last moment you are still standing on it. Missions
that start without that intro fall back to your position when the mission
launched.

The dialog waits about two and a half seconds, so it does not cover the
mission's own fade and "Mission Failed" message, and it does not appear while
you are still in the wasted/busted fade, in a menu, or loading a save. If you
close it, nothing happens and you can walk back to the marker yourself.

### Skip

After the third failure of the same mission, the dialog gains **Skip mission**.
It retries the mission and then lets the mission script take the debug pass
branch Rockstar left in every mission script:

```
IF IS_PS2_KEYBOARD_KEY_PRESSED PS2_KEY_S
    GOTO mission_*_passed
```

The port makes that check report S for the mission script while a skip is
armed. The mission therefore runs its own pass path — its own rewards, its own
cleanup, its own `REGISTER_MISSION_PASSED` — instead of the port faking a
result. The failure count for a mission resets when it is passed.

### Everything from 1.0.2 and earlier

- Modloader stage 1: data-file merging, mod `.img` archives,
  `modloader.ini` priority/disable, binary-IPL safety.
- Folder picker: the game files can live in any folder.
- PlayStation-style touch pad, vehicle-camera fix, OpenAL/OpenSL ES sound with
  real Ogg Vorbis decoding, app icon, resolution/fullscreen/sensitivity
  settings.

Version `1.0.3` (versionCode 15), same signing key, so it installs over 1.0.2
and keeps saves and settings.

---

## Install

1. Install `GTA-SA-Port-1.0.3.apk` on an **arm64-v8a** phone running
   **Android 7.0 (API 24) or newer**.
2. Copy your PC GTA San Andreas 1.0 folder anywhere you like.
3. Open the app, grant **All files access**, pick the folder if needed, then
   **PLAY**.

The launcher shows `Build 1.0.3 (15)`. In game, the pad shows `PS PAD 1.0.3`
in the bottom-left corner.

---

## Test it

1. Start a mission and fail it three times (dying counts, as does the
   mission's own failure condition).
2. After each failure the dialog appears. The first two times it offers
   **Retry** and **Not now**.
3. The third time it also offers **Skip mission**. Tap it: the mission restarts
   and passes itself, with its normal rewards.
4. Tap **Retry** instead to restart from the marker normally.

---

## The honest part

This is still a vibecoded hobby port, not a commercial release. Back up your
saves.

- The skip uses the debug branch the scripts already contain. It is the path
  the game's own "complete current mission" cheat uses, but a mission whose
  pass label expects variables from the middle of the mission may still behave
  oddly. If one does, send the mission name.
- Retry restarts the whole mission; it is not a mid-mission checkpoint.
- `.asi` and CLEO plugins do not run; the modloader behaviour is reimplemented
  natively.
- There is no online multiplayer.

If a mission retry or skip misbehaves, open the launcher, tap **Copy log**, and
send the log with the mission name and your phone model. The log prints
`mission: <index> failed (n)`, `retry requested` and `skip armed` lines.
