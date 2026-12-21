package mu.alma.gtasa.port;

import android.content.Context;
import android.graphics.*;
import java.io.InputStream;
import java.io.IOException;
import java.util.HashMap;

/** Decoded once per view. Lookups and drawing reuse the same Paint and destination. */
final class TouchIconAtlas {
    static final String[] NAMES = {
        "melee","fire","aim","sprint","jump","crouch","enter","phone",
        "gas","brake","handbrake","horn","radio","lights","behind","submission",
        "steer_left","steer_right","weapon_prev","weapon_next","throttle_up","throttle_down","yaw_left","yaw_right",
        "view","pause","gear","eye","cleo","cheat","keyboard","bell","pedal",
        // v1.1.0 (56) P07: the contextual buttons (NativeControls.NEW_ICONS; look behind on foot is behind)
        "alt_fire","camera_zoom_in","camera_zoom_out","conv_no","conv_yes","dive","gang_follow","gang_stay",
        "jetpack_down","jetpack_drop","jetpack_up","kick","lean_down","look_left","look_right","nitro",
        "parachute_brake","parachute_open","sniper_zoom_in","sniper_zoom_out","special_down","special_up",
        "turret_left","turret_right","wheelie_up",
        "hydraulics_jump","interact","crane_magnet","gang_recruit","gang_disband"
    };
    private final HashMap<String, Bitmap> images = new HashMap<>();
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final RectF dst = new RectF();

    TouchIconAtlas(Context context) {
        for (String name : NAMES) {
            try (InputStream in = context.getAssets().open("touch/" + name + ".png")) {
                Bitmap bitmap = BitmapFactory.decodeStream(in);
                if (bitmap != null) images.put(name, bitmap);
            } catch (IOException ignored) { }
        }
        android.util.Log.i("TouchIcons", "Loaded " + images.size() + "/" + NAMES.length);
    }

    /**
     * Phase 7G: a GTA Mobile icon's alpha for the player's opacity setting: never under 0.80, so the white and black
     * art stays crisp instead of washed-out grey, rising to 1 at full opacity.
     */
    static float spriteAlpha(float opacity) {
        float o = Math.max(0f, Math.min(1f, opacity));
        return 0.80f + 0.20f * o;
    }

    boolean draw(Canvas canvas, String name, float x, float y, float r, float opacity, int ring) {
        Bitmap bitmap = images.get(name);
        if (bitmap == null) return false;
        paint.setStyle(Paint.Style.FILL);
        paint.setColor(0x5A10141A);
        paint.setAlpha(Math.round(110 * opacity));
        canvas.drawCircle(x, y, r, paint);
        paint.setAlpha(Math.round(255 * opacity));
        dst.set(x-r, y-r, x+r, y+r);
        canvas.drawBitmap(bitmap, null, dst, paint);
        if (ring != 0) {
            paint.setColor(ring);
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(Math.max(2, r * .055f));
            canvas.drawCircle(x,y,r,paint);
        }
        return true;
    }
}
