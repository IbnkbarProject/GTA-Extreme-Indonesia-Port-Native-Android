package mu.alma.gtasa.port;

import java.util.Random;

/** Synthetic recording badge only. Never feed this into frame pacing or telemetry. */
final class CreatorBadge {
    private final Random rng = new Random();
    private int value = 96, target = 96;

    int next() {
        if (value == target)
            target = 70 + rng.nextInt(51);
        int step = 1 + rng.nextInt(5);
        value += Math.max(-step, Math.min(step, target - value));
        return value;
    }
}
