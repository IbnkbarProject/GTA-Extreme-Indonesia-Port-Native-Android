package mu.alma.gtasa.port;

/**
 * v1.1.0 (56) P06: the input numbers Java shares with native (docs/INPUT_CONTRACT_v56.md). The native side is the
 * source: port/linux/platform/native_state.h (snapshot, capabilities, categories), native_actions.h (contextual
 * actions), pad_owner.h (the scripts' pad buttons by source). tests/java InputContractTest parses those headers and
 * checks every number here against them.
 *
 * Plain Java (no Android imports) for host unit tests.
 */
final class InputContract {

    private InputContract() {
    }

    // ---- messages (SDL_AndroidSendMessage, COMMAND_USER 0x8000) ----
    static final int MSG_LEGACY_STATE = 0x8001;
    static final int MSG_NATIVE_STATE = 0x8006;

    // ---- the snapshot (GameActivity.nativeStateSnapshot) ----
    static final int SNAPSHOT_VERSION = 1;
    static final int SNAPSHOT_FIELDS = 6;
    static final int F_VERSION = 0, F_SEQ = 1, F_LEGACY = 2, F_CAPS = 3, F_CATEGORY = 4, F_MODEL = 5;

    /** osw_linux.cpp's legacy word: bits 0-17, never reused. */
    static final int LEGACY_MASK = (1 << 18) - 1;

    // ---- capabilities (native_state.h Cap) ----
    static final int CAP_JETPACK = 1 << 0;
    static final int CAP_JETPACK_CAN_DROP = 1 << 1;
    static final int CAP_PARACHUTE_EQUIPPED = 1 << 2;
    static final int CAP_FREEFALL = 1 << 3;
    static final int CAP_PARACHUTE_OPEN_ALLOWED = 1 << 4;
    static final int CAP_PARACHUTE_CANOPY = 1 << 5;
    static final int CAP_PARACHUTE_LANDING = 1 << 6;
    static final int CAP_SNIPER_ZOOM = 1 << 7;
    static final int CAP_CAMERA_ZOOM = 1 << 8;
    static final int CAP_SWIMMING = 1 << 9;
    static final int CAP_CAN_DIVE = 1 << 10;
    static final int CAP_MELEE = 1 << 11;
    static final int CAP_LOCK_ON = 1 << 12;
    static final int CAP_GANG_COMMAND = 1 << 13;
    static final int CAP_DRIVER = 1 << 14;
    static final int CAP_PASSENGER = 1 << 15;
    static final int CAP_VEHICLE_ARMED = 1 << 16;
    static final int CAP_VEHICLE_SECONDARY = 1 << 17;
    static final int CAP_NOS = 1 << 18;
    static final int CAP_HYDRAULICS = 1 << 19;
    static final int CAP_SPECIAL_VERTICAL = 1 << 20;
    static final int CAP_TURRET_HORIZONTAL = 1 << 21;
    static final int CAP_LOOK_SIDEWAYS = 1 << 22;
    static final int CAP_CONTROLS_DISABLED = 1 << 23;
    static final int CAP_ON_FOOT = 1 << 24;
    static final int CAP_POOL = 1 << 25;
    static final int CAP_INTERACT = 1 << 26;
    static final int CAP_CRANE = 1 << 27;
    static final int CAP_GANG_RECRUIT = 1 << 28;
    static final int CAP_GANG_DISBAND = 1 << 29;

    // ---- vehicle categories (native_state.h Category) ----
    static final int CAT_NONE = 0, CAT_CAR = 1, CAT_MOTORBIKE = 2, CAT_BICYCLE = 3, CAT_HELI = 4, CAT_PLANE = 5,
            CAT_BOAT = 6, CAT_TRAIN = 7, CAT_QUAD = 8, CAT_OTHER = 9;

    // ---- the scripts' pad buttons by source (pad_owner.h Owner) ----
    static final int OWNER_OVERLAY = 0, OWNER_KEYBOARD = 1, OWNER_SNIPER = 2, OWNER_GAMEPAD = 3, OWNER_SHORTCUT = 4,
            OWNER_LUA = 5, OWNER_COUNT = 6;
    /** nativeScriptPadOwner(OWNER_ALL, -1, false): every source lets go. */
    static final int OWNER_ALL = -1;

    // ---- contextual actions (native_actions.h Action) ----
    static final int ACT_JETPACK_DROP = 0, ACT_JETPACK_UP = 1, ACT_JETPACK_DOWN = 2, ACT_PARACHUTE_OPEN = 3,
            ACT_PARACHUTE_BRAKE = 4, ACT_SNIPER_ZOOM_IN = 5, ACT_SNIPER_ZOOM_OUT = 6, ACT_CAMERA_ZOOM_IN = 7,
            ACT_CAMERA_ZOOM_OUT = 8, ACT_SPECIAL_UP = 9, ACT_SPECIAL_DOWN = 10, ACT_TURRET_LEFT = 11,
            ACT_TURRET_RIGHT = 12, ACT_LOOK_LEFT = 13, ACT_LOOK_RIGHT = 14, ACT_ALT_FIRE = 15, ACT_NITRO = 16,
            ACT_GANG_FOLLOW = 17, ACT_GANG_STAY = 18, ACT_DIVE = 19, ACT_KICK = 20, ACT_CONV_YES = 21,
            ACT_CONV_NO = 22, ACT_WHEELIE_UP = 23, ACT_LEAN_DOWN = 24, ACT_FOOT_BEHIND = 25,
            ACT_HYDRAULICS_JUMP = 26, ACT_INTERACT = 27, ACT_CRANE_MAGNET = 28,
            ACT_GANG_RECRUIT = 29, ACT_GANG_DISBAND = 30, ACT_COUNT = 31;

    /** One frame's state, the four values together (v56 correction 4). */
    static final class Snapshot {
        final int seq;
        final int legacy;
        final int caps;
        final int category;
        final int model;

        Snapshot(int seq, int legacy, int caps, int category, int model) {
            this.seq = seq;
            this.legacy = legacy;
            this.caps = caps;
            this.category = category;
            this.model = model;
        }

        boolean has(int cap) {
            return (caps & cap) == cap;
        }

        /** The fields nativeStateSnapshot filled, or null for an array that is not a version-1 snapshot. */
        static Snapshot parse(int[] f) {
            if (f == null || f.length < SNAPSHOT_FIELDS || f[F_VERSION] != SNAPSHOT_VERSION)
                return null;
            return new Snapshot(f[F_SEQ], f[F_LEGACY] & LEGACY_MASK, f[F_CAPS], f[F_CATEGORY], f[F_MODEL]);
        }

        /** No snapshot to read (the library not ready): the message's legacy word, nothing contextual. */
        static Snapshot legacyOnly(int legacy) {
            return new Snapshot(-1, legacy & LEGACY_MASK, 0, CAT_NONE, -1);
        }
    }

    /**
     * Which snapshots to apply: a newer sequence number than the last applied, so a message handled late never
     * brings back an older frame. A snapshot without a number (legacyOnly) always applies, and the next one after it.
     */
    static final class SnapshotGate {
        private int applied = Integer.MIN_VALUE;

        boolean accept(Snapshot s) {
            if (s == null)
                return false;
            if (s.seq < 0) {
                applied = Integer.MIN_VALUE;  // the next real snapshot applies whatever its number
                return true;
            }
            if (applied != Integer.MIN_VALUE && s.seq - applied <= 0)
                return false;
            applied = s.seq;
            return true;
        }

        /** A new game process / surface: any number applies again. */
        void reset() {
            applied = Integer.MIN_VALUE;
        }
    }
}
