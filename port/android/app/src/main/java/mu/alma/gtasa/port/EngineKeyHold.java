package mu.alma.gtasa.port;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.HashSet;
import java.util.Map;
import java.util.Set;

/**
 * v1.0.3 (v51/v52): minimum hold floor for on-screen keyboard ENGINE_KEYS (SPACE, ENTER, F, SHIFT, TAB)
 * and keyboard pad buttons (ModToolbar Y -> DPAD_RIGHT, N -> DPAD_LEFT).
 *
 * Without a hold floor, a quick touch tap (~30-70 ms) releases before multi-WAIT CLEO loops
 * (Cheat Indonesia's 4x WAIT 0 weather/time selector) or DYOM's WAIT 100 animation browser (ANIMSEL)
 * poll 00E1(0, 10/11/15/16), or drains SDL_KEYDOWN+SDL_KEYUP inside a single frame (0 frames seen by CPad).
 *
 * Ref-counts scriptPad across ENGINE_KEYS (SPACE -> CROSS 16, ENTER/F -> TRIANGLE 15) and direct pad keys
 * (Y -> DPAD_RIGHT 11, N -> DPAD_LEFT 10). Also exposes reassertPads() so TouchControlsView.releaseTouches()
 * clearing orphaned native pad bits on ACTION_DOWN never clobbers an active tap hold floor.
 *
 * Plain Java (no Android imports) for host unit tests.
 */
final class EngineKeyHold {

    static final long MIN_HOLD_MS = 155;

    interface Sink {
        void nativeKey(int vk, boolean down);
        void scriptPad(int padButton, boolean down);
        void postDelayed(Runnable action, long delayMs);
    }

    private final Sink sink;
    private final Set<Integer> activeKeys = new HashSet<Integer>();
    private final Map<Integer, Long> keyDownAt = new HashMap<Integer, Long>();
    private final Map<Integer, Integer> keyGen = new HashMap<Integer, Integer>();

    private final Set<Integer> activePads = new HashSet<Integer>();
    private final Map<Integer, Long> padDownAt = new HashMap<Integer, Long>();
    private final Map<Integer, Integer> padGen = new HashMap<Integer, Integer>();

    private final Map<Integer, Integer> padRefs = new HashMap<Integer, Integer>();

    EngineKeyHold(Sink sink) {
        this.sink = sink;
    }

    /** Pad button (00E1 id) mirrored for an engine key, or -1 if none. */
    static int scriptPadFor(int vk) {
        if (vk == 0x60) return ModControls.CIRCLE;
        if (vk == ModControls.VK_SHIFT) return ModControls.SQUARE;
        if (vk == ModControls.VK_SPACE)
            return ModControls.CROSS;
        if (vk == ModControls.VK_RETURN || vk == 'F')
            return ModControls.TRIANGLE;
        return -1;
    }

    void press(int vk, long nowMs) {
        keyGen.put(vk, nextGen(keyGen, vk));
        keyDownAt.put(vk, nowMs);
        int pad = scriptPadFor(vk);
        if (activeKeys.add(vk)) {
            sink.nativeKey(vk, true);
            if (pad != -1)
                acquirePad(pad);
        } else {
            // Re-assert in case TouchControlsView.releaseTouches() cleared nativeScriptPad(-1, false) on ACTION_DOWN.
            sink.nativeKey(vk, true);
            if (pad != -1)
                sink.scriptPad(pad, true);
        }
    }

    void release(final int vk, long nowMs) {
        if (!activeKeys.contains(vk))
            return;
        final int token = nextGen(keyGen, vk);
        keyGen.put(vk, token);
        Long started = keyDownAt.get(vk);
        long elapsed = started == null ? MIN_HOLD_MS : Math.max(0L, nowMs - started);
        long left = MIN_HOLD_MS - elapsed;
        if (left > 0L) {
            sink.postDelayed(new Runnable() {
                @Override
                public void run() {
                    finishKeyRelease(vk, token);
                }
            }, left);
        } else {
            finishKeyRelease(vk, token);
        }
    }

    /** v1.0.3 (v52): minimum hold floor for ModToolbar pad keys (Y -> DPAD_RIGHT, N -> DPAD_LEFT). */
    void pressPad(int padButton, long nowMs) {
        padGen.put(padButton, nextGen(padGen, padButton));
        padDownAt.put(padButton, nowMs);
        if (activePads.add(padButton))
            acquirePad(padButton);
        else
            sink.scriptPad(padButton, true);
    }

    void releasePad(final int padButton, long nowMs) {
        if (!activePads.contains(padButton))
            return;
        final int token = nextGen(padGen, padButton);
        padGen.put(padButton, token);
        Long started = padDownAt.get(padButton);
        long elapsed = started == null ? MIN_HOLD_MS : Math.max(0L, nowMs - started);
        long left = MIN_HOLD_MS - elapsed;
        if (left > 0L) {
            sink.postDelayed(new Runnable() {
                @Override
                public void run() {
                    finishPadRelease(padButton, token);
                }
            }, left);
        } else {
            finishPadRelease(padButton, token);
        }
    }

    /** Re-asserts every currently active scriptPad hold (after TouchControlsView.releaseTouches clears native bits). */
    void reassertPads() {
        for (Map.Entry<Integer, Integer> entry : padRefs.entrySet()) {
            if (entry.getValue() != null && entry.getValue() > 0)
                sink.scriptPad(entry.getKey(), true);
        }
    }

    private void acquirePad(int pad) {
        int count = padRefs.containsKey(pad) ? padRefs.get(pad) : 0;
        padRefs.put(pad, count + 1);
        if (count == 0)
            sink.scriptPad(pad, true);
    }

    private void dropPad(int pad) {
        int count = padRefs.containsKey(pad) ? padRefs.get(pad) : 0;
        if (count <= 1) {
            padRefs.remove(pad);
            if (count == 1)
                sink.scriptPad(pad, false);
        } else {
            padRefs.put(pad, count - 1);
        }
    }

    private void finishKeyRelease(int vk, int token) {
        Integer cur = keyGen.get(vk);
        if (cur == null || cur != token || !activeKeys.remove(vk))
            return;
        keyDownAt.remove(vk);
        sink.nativeKey(vk, false);
        int pad = scriptPadFor(vk);
        if (pad != -1)
            dropPad(pad);
    }

    private void finishPadRelease(int padButton, int token) {
        Integer cur = padGen.get(padButton);
        if (cur == null || cur != token || !activePads.remove(padButton))
            return;
        padDownAt.remove(padButton);
        dropPad(padButton);
    }

    /** Immediately releases every held key and pad and cancels pending delayed releases (pause, focus loss, DYOM typing). */
    void releaseAllImmediate() {
        for (int vk : new ArrayList<Integer>(activeKeys)) {
            int token = nextGen(keyGen, vk);
            keyGen.put(vk, token);
            finishKeyRelease(vk, token);
        }
        activeKeys.clear();
        keyDownAt.clear();
        for (int pad : new ArrayList<Integer>(activePads)) {
            int token = nextGen(padGen, pad);
            padGen.put(pad, token);
            finishPadRelease(pad, token);
        }
        activePads.clear();
        padDownAt.clear();
        padRefs.clear();
    }

    boolean isActive(int vk) {
        return activeKeys.contains(vk);
    }

    boolean isPadActive(int padButton) {
        return activePads.contains(padButton);
    }

    private static int nextGen(Map<Integer, Integer> map, int id) {
        Integer cur = map.get(id);
        return cur == null ? 1 : cur + 1;
    }
}
