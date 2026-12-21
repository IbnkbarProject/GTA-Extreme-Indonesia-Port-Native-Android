package mu.alma.gtasa.port;

/**
 * v1.0.4 (v54): Toggle Scope Sniper (the launcher's CAMERA card, beside Auto Aim; off by default). With the sniper
 * rifle in hand a tap on the aim button (R1) raises the scope and keeps it up when the finger lifts; the next tap
 * lowers it. Pure Java, no Android class: host-tested.
 *
 * Every DOWN it sends has exactly one UP:
 * <ul>
 * <li>off, or no sniper rifle in hand: {@link #onPress} returns false and the button is v53's (held to aim);</li>
 * <li>tap one: DOWN once, latched; its finger's lift sends nothing and frees the owner pointer;</li>
 * <li>tap two: UP once on the press; its lift sends nothing;</li>
 * <li>another finger while the owner still holds the button: nothing (no double toggle);</li>
 * <li>{@link #hardReset}: UP once if a DOWN is out, then unlatched; the next press is the normal path again.</li>
 * </ul>
 * The game's state (osw_linux.cpp's 0x8001 bits) resets it at once when the rifle is no longer in hand on foot
 * (another weapon, wasted, busted, a restart, a vehicle) or a menu, a cutscene, a script's screen, DYOM's camera or
 * typing, a minigame or the overlay's release takes over. Only the scope's own bit (the sniper camera) may be missing
 * for a while with the rifle still in hand, a reload or a camera change: after an entry window from the latch, the
 * scope gone for longer than {@link #SCOPE_DEBOUNCE_MS} resets it too, and it is never raised again on its own.
 * TouchControlsView's {@code releaseTouches} (each new gesture's ACTION_DOWN) does not reset it: {@link #reassert}
 * puts the script pad's R1 back after that clears every script button.
 */
final class SniperScopeToggle {

    /** osw_linux.cpp's PORT_STATE_SNIPER_EQUIPPED and PORT_STATE_SNIPER_SCOPE (play_policy.h). */
    static final int SNIPER_EQUIPPED_BIT = 65536;
    static final int SNIPER_SCOPE_BIT = 131072;

    /** The 0x8001 bits that end the toggle at once: a vehicle, the menus, the map, a script's menu or hold, a
     *  cutscene, not in play, DYOM's camera and typing, a minigame. */
    static final int HARD_CONTEXT_BITS = 1 | 2 | 4 | 16 | 32 | 64 | 8192 | 16384 | 32768;

    /** From the latch, how long the sniper camera may take to come up before its absence counts. */
    static final long SCOPE_ENTRY_MS = 1000;
    /** With the rifle still in hand, how long the sniper camera may be gone (a reload, a camera change). */
    static final long SCOPE_DEBOUNCE_MS = 1000;

    /** Where the aim goes: TouchControlsView's R1 (the pad button and the scripts' R1 together). */
    interface Sink {
        void aim(boolean down);

        /** the scripts' R1 again, after releaseTouches cleared every script button (the pad button is still down) */
        void reassertScript();
    }

    private final Sink sink;
    private boolean enabled;
    private boolean eligible;
    private boolean latched;
    private boolean outputDown;
    private int ownerPointer = -1;
    private long latchedAt;
    private long scopeLostFrom;  // when the scope's absence started to count, 0: it has not
    private String lastReset = "";

    SniperScopeToggle(Sink sink) {
        this.sink = sink;
    }

    boolean enabled() {
        return enabled;
    }

    boolean latched() {
        return latched;
    }

    boolean outputDown() {
        return outputDown;
    }

    int ownerPointer() {
        return ownerPointer;
    }

    boolean eligible() {
        return eligible;
    }

    String lastReset() {
        return lastReset;
    }

    /** The launcher's switch. Off while latched lets go at once. */
    void setEnabled(boolean on) {
        if (!on)
            hardReset("setting off");
        enabled = on;
    }

    /**
     * The aim button pressed by pointer. true: the toggle took the press (send nothing else for it, and nothing on its
     * release); false: the button's own v53 path.
     */
    boolean onPress(int pointer, long now) {
        if (!enabled || !eligible)
            return false;
        if (ownerPointer != -1 && ownerPointer != pointer)
            return true;  // another finger while the owner still holds it: no double toggle
        ownerPointer = pointer;
        if (!latched) {
            latched = true;
            latchedAt = now;
            scopeLostFrom = 0;
            if (!outputDown) {
                outputDown = true;
                sink.aim(true);
            }
        } else {
            latched = false;
            scopeLostFrom = 0;
            if (outputDown) {
                outputDown = false;
                sink.aim(false);
            }
        }
        return true;
    }

    /** A finger lifted from the aim button (or was lost): the owner is free again, the latch stays. */
    void onRelease(int pointer) {
        if (pointer == ownerPointer || pointer == -1)
            ownerPointer = -1;
    }

    /**
     * The game's 0x8001 bits at time now. true: call {@link #tick} again later (the scope is gone and may reset it).
     */
    boolean onState(int bits, long now) {
        eligible = (bits & SNIPER_EQUIPPED_BIT) != 0 && (bits & HARD_CONTEXT_BITS) == 0;
        if (!eligible) {
            if ((bits & SNIPER_EQUIPPED_BIT) == 0)
                hardReset("sniper rifle no longer in hand on foot");
            else
                hardReset("another screen took over");
            return false;
        }
        if (!latched)
            return false;
        if ((bits & SNIPER_SCOPE_BIT) != 0) {
            scopeLostFrom = 0;
            return false;
        }
        if (scopeLostFrom == 0)
            scopeLostFrom = Math.max(now, latchedAt + SCOPE_ENTRY_MS);
        return true;
    }

    /** The scope's absence has lasted: reset. true: call again later. */
    boolean tick(long now) {
        if (!latched || scopeLostFrom == 0)
            return false;
        if (now - scopeLostFrom >= SCOPE_DEBOUNCE_MS) {
            hardReset("scope gone with the rifle in hand");
            return false;
        }
        return true;
    }

    /** How long until {@link #tick} can reset, for a delayed call. */
    long tickDelay(long now) {
        if (!latched || scopeLostFrom == 0)
            return -1;
        long left = scopeLostFrom + SCOPE_DEBOUNCE_MS - now;
        return left > 0 ? left + 1 : 1;
    }

    /** After releaseTouches cleared every script button: the scripts' R1 again if the scope is held. */
    void reassert() {
        if (outputDown)
            sink.reassertScript();
    }

    /** Ends it now: UP once if a DOWN is out. The owner pointer is kept until its finger lifts (it sends nothing). */
    void hardReset(String why) {
        boolean was = latched || outputDown;
        latched = false;
        scopeLostFrom = 0;
        if (outputDown) {
            outputDown = false;
            sink.aim(false);
        }
        if (was)
            lastReset = why;
    }
}
