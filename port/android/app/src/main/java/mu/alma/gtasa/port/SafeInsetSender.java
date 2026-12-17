package mu.alma.gtasa.port;

import java.util.Arrays;

/**
 * v1.0.1: where the safe insets have got to. v1.0.0 kept one copy for both the overlay and the game: a value was
 * stored before nativeSetSafeInsets ran, so an UnsatisfiedLinkError (the game library not loaded yet) left it marked
 * sent and the game never had it. Here the overlay's copy (applied) and what native has (sent) are apart, and sent
 * changes only after the call returned; retry() sends what native lacks, from wherever the activity can (focus, resume,
 * a display change). Plain Java, tested on the host.
 */
final class SafeInsetSender {
    interface Native {
        /** May throw UnsatisfiedLinkError. */
        void send(float left, float right, float top, float bottom);
    }

    private final float[] applied = new float[4];
    private final float[] sent = new float[4];
    private boolean anyApplied;
    private boolean nativeSent;
    int sends;  // the calls that reached native, for the log and the tests

    /** A new value: true when it differs from the overlay's (the overlay is then given it). Native is tried too. */
    boolean update(float[] next, Native target) {
        boolean changed = !anyApplied || !Arrays.equals(next, applied);
        System.arraycopy(next, 0, applied, 0, 4);
        anyApplied = true;
        retry(target);
        return changed;
    }

    /** Sends the overlay's value when native lacks it; true when it was sent now. */
    boolean retry(Native target) {
        if (!anyApplied || target == null || (nativeSent && Arrays.equals(sent, applied)))
            return false;
        try {
            target.send(applied[0], applied[1], applied[2], applied[3]);
        } catch (UnsatisfiedLinkError e) {
            nativeSent = false;
            return false;
        }
        System.arraycopy(applied, 0, sent, 0, 4);
        nativeSent = true;
        sends++;
        return true;
    }

    boolean nativeSent() {
        return nativeSent && Arrays.equals(sent, applied);
    }

    float[] applied() {
        return applied.clone();
    }
}
