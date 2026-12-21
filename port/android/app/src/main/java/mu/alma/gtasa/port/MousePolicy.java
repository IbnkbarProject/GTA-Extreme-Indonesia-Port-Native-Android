package mu.alma.gtasa.port;

/** Single owner of mouse routing. Android owns visible cursors, never the PC sprite. */
final class MousePolicy {
    enum Mode { TOUCH, MOUSE_FRONTEND, MOUSE_OVERLAY, MOUSE_FREE, MOUSE_CAPTURED_PLAY }
    private boolean physical, free;
    private Mode mode = Mode.TOUCH;

    Mode mode() { return mode; }
    boolean free() { return free; }
    boolean capture() { return mode == Mode.MOUSE_CAPTURED_PLAY; }
    boolean arrow() { return mode != Mode.TOUCH && !capture(); }

    void reset() {
        physical = free = false;
        mode = Mode.TOUCH;
    }
    void toggle() { free = !free; }
    void physicalEvent() { physical = true; }

    Mode update(boolean focused, boolean frontend, boolean overlay) {
        if (!focused) reset();
        if (!physical) return mode = Mode.TOUCH;
        if (overlay) return mode = Mode.MOUSE_OVERLAY;
        if (frontend) return mode = Mode.MOUSE_FRONTEND;
        return mode = free ? Mode.MOUSE_FREE : Mode.MOUSE_CAPTURED_PLAY;
    }
}
