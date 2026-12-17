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

    /** v1.0.2 (v49): whether any value has been applied yet (the first one always is, lower or not). */
    boolean anyApplied() {
        return anyApplied;
    }

    /**
     * v1.0.2 (v49): a diagnostic line for port.log, sent only when it changed, at most MAX a session. While the game
     * library is not loaded or port.log not open yet (the sink throws UnsatisfiedLinkError or returns false) the line
     * waits and flush() sends it later. Plain Java, tested on the host.
     */
    static final class Lines {
        interface Sink {
            /** True when the line is in port.log. May throw UnsatisfiedLinkError. */
            boolean log(String line);
        }

        static final int MAX = 64;
        private String last, pending;
        int sent;

        /** A line as it is now: true when it was sent now. The same line as the last one sent is not sent again. */
        boolean offer(String line, Sink sink) {
            if (line == null)
                return false;
            if (line.equals(last)) {
                pending = null;
                return false;
            }
            pending = line;
            return flush(sink);
        }

        /** Sends the waiting line, if any: true when it was sent now. */
        boolean flush(Sink sink) {
            if (pending == null || sink == null || sent >= MAX)
                return false;
            boolean ok;
            try {
                ok = sink.log(pending);
            } catch (UnsatisfiedLinkError e) {
                ok = false;
            }
            if (!ok)
                return false;
            last = pending;
            pending = null;
            sent++;
            return true;
        }

        String pending() {
            return pending;
        }
    }
}
