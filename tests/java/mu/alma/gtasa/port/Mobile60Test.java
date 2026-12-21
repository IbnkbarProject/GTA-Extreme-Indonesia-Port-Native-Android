// PRODUCTION: NativeControls.java HudLayoutManager.java RadarScale.java InputContract.java LauncherSettings.java EngineKeyHold.java ModControls.java
package mu.alma.gtasa.port;

import java.util.List;

public final class Mobile60Test {
    public static void main(String[] args) {
        Check.begin("Original aspect fit without touch cropping", "REG-296");
        for (String ratio: LauncherSettings.ASPECTS) {
            for (int w: new int[]{1024,1280,1920,2400}) {
                int[] frame=LauncherSettings.frame(ratio,w,1080);
                Check.that(frame[0]<=w && frame[1]<=1080 && (frame[0]==w || frame[1]==1080),"inside");
                if (!ratio.equals("full")) {
                    String[] parts=ratio.split(":");
                    Check.that(Math.abs(frame[0]*Integer.parseInt(parts[1])-frame[1]*Integer.parseInt(parts[0]))<=11,"ratio");
                }
            }
        }
        Check.begin("Keyboard and 00E1", "REG-297");
        Check.eq(EngineKeyHold.scriptPadFor(0x60),17,"NUM0");
        Check.eq(EngineKeyHold.scriptPadFor('0'),-1,"top row");
        Check.eq(EngineKeyHold.scriptPadFor(16),14,"shift");
        Check.eq(EngineKeyHold.scriptPadFor(32),16,"space");
        Check.eq(EngineKeyHold.scriptPadFor(13),15,"return");
        Check.begin("Jetpack replaces shoes in the same slots", "REG-298");
        for(int w:new int[]{1280,1600,1920}) {
            List<HudLayoutManager.Slot> slots=HudLayoutManager.layout(0,w,720,1,false,true,false,"");
            int before=slots.size();
            List<HudLayoutManager.Slot> extra=NativeControls.compose(NativeControls.SUB_CONTEXTS[1].snapshot(),
                    true,0,false,slots,HudLayoutManager.zones(false,w,720),w,720,1,0,0,"");
            Check.eq(slots.size(),before-4,"no duplicate or crouch");
            int jets=0;
            for(HudLayoutManager.Slot b:extra)
                if(b.id.startsWith("jetpack_")) jets++;
            Check.eq(jets,3,"all jet buttons");
        }
        Check.finish("Mobile60Test");
    }
}
