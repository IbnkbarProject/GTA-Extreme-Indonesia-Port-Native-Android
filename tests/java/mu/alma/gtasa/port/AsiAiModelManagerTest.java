// PRODUCTION: AtomicText.java MiniJson.java PluginPolicyFile.java RuntimeStatus.java AsiInspector.java AsiAiCatalog.java GgufHeaderValidator.java AsiAiStorage.java AsiModelDownloader.java AsiCapabilitiesGen.java AsiProfileSpec.java AsiCompatibilityCache.java
package mu.alma.gtasa.port;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;

/**
 * EOL (65) P17B: Host tests for model manager, shared storage across installations, deletion safety,
 * GGUF truncation checks, and zero auto-load at launcher startup / PLAY release gate contract.
 */
public final class AsiAiModelManagerTest {
    static final String JAVA_SRC = System.getProperty("gtaind.javasrc", "port/android/app/src/main/java");

    static byte[] validGguf(String arch) throws Exception {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        byte[] key = "general.architecture".getBytes(StandardCharsets.UTF_8);
        byte[] val = arch.getBytes(StandardCharsets.UTF_8);
        out.write(ByteBuffer.allocate(24).order(ByteOrder.LITTLE_ENDIAN)
                .putInt(GgufHeaderValidator.GGUF_MAGIC).putInt(3).putLong(8L).putLong(1L).array());
        out.write(ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putLong(key.length).array());
        out.write(key);
        out.write(ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(8).array());
        out.write(ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putLong(val.length).array());
        out.write(val);
        out.write(new byte[128]);
        return out.toByteArray();
    }

    public static void main(String[] args) throws Exception {
        File tmp = Files.createTempDirectory("gtaind-ai-mm-test").toFile();
        try {
            AsiAiStorage storage = new AsiAiStorage(tmp);
            storage.ensureDirs();

            // 1. Default mode is NONE (0 MB) and ARMv7 recommends NONE
            Check.begin("Default mode, device eligibility, and shared storage layout", "EOL65-MM-REC");
            Check.eq(AsiAiCatalog.normalizeMode(null), AsiAiCatalog.MODE_NONE, "null -> NONE");
            Check.eq(AsiAiCatalog.normalizeMode("unknown"), AsiAiCatalog.MODE_NONE, "unknown -> NONE");
            AsiAiCatalog.Recommendation armv7 = AsiAiCatalog.recommend(false, 8L * AsiAiCatalog.GIB,
                    8L * AsiAiCatalog.GIB, 32L * AsiAiCatalog.GIB);
            Check.eq(armv7.recommendedMode, AsiAiCatalog.MODE_NONE, "ARMv7 recommends NONE");
            Check.that(!armv7.liteEligible && !armv7.proEligible, "ARMv7 ineligible");

            AsiAiCatalog.Recommendation lowMem = AsiAiCatalog.recommend(true, 900L * AsiAiCatalog.MIB,
                    6L * AsiAiCatalog.GIB, 32L * AsiAiCatalog.GIB);
            Check.eq(lowMem.recommendedMode, AsiAiCatalog.MODE_NONE, "low avail RAM overrides total RAM");

            AsiAiCatalog.Recommendation mid = AsiAiCatalog.recommend(true, 2200L * AsiAiCatalog.MIB,
                    6L * AsiAiCatalog.GIB, 8L * AsiAiCatalog.GIB);
            Check.eq(mid.recommendedMode, AsiAiCatalog.MODE_LITE, "6GB mid recommends LITE");

            AsiAiCatalog.Recommendation high = AsiAiCatalog.recommend(true, 5L * AsiAiCatalog.GIB,
                    8L * AsiAiCatalog.GIB, 16L * AsiAiCatalog.GIB);
            Check.eq(high.recommendedMode, AsiAiCatalog.MODE_PRO, "8GB high recommends PRO");

            // 2. Model deletion never deletes user ASI, saves, or deterministic profiles
            Check.begin("Deleting model keeps user ASI, saves, and deterministic profiles intact", "EOL65-MM-DEL");
            File gameA = new File(tmp, "gameA");
            File gameB = new File(tmp, "gameB");
            File asiA = new File(gameA, "hud.asi");
            File saveA = new File(new File(gameA, "user"), "GTASAsf1.b");
            saveA.getParentFile().mkdirs();
            AtomicText.write(asiA, "dummy-asi");
            AtomicText.write(saveA, "dummy-save");

            AsiCompatibilityCache cache = new AsiCompatibilityCache(storage);
            AsiProfileSpec prof = new AsiProfileSpec();
            prof.profileId = "prof_keep";
            prof.installationId = "instA";
            prof.pluginRelPath = "hud.asi";
            prof.approved = true;
            prof.status = AsiProfileSpec.Status.PROFILE_APPROVED;
            prof.bindings.add(new AsiProfileSpec.FeatureBinding("hud.fps.display", "HUD_FPS_DISPLAY",
                    "E01", "hud.ini", "bool_0_1", "1"));
            Check.that(cache.upsertApprovedProfile(gameA, "instA", prof), "profile saved in gameA");
            // Shared model path does not duplicate between gameA and gameB
            Check.that(storage.modelFile(AsiAiCatalog.MODEL_LITE).getParentFile().equals(storage.modelsDir),
                    "model stored once in app-private models/");
            Check.that(!storage.modelFile(AsiAiCatalog.MODEL_LITE).getAbsolutePath().contains(gameA.getName()),
                    "model outside gameA");
            Check.that(!storage.modelFile(AsiAiCatalog.MODEL_LITE).getAbsolutePath().contains(gameB.getName()),
                    "model outside gameB");
            AtomicText.write(storage.modelFile(AsiAiCatalog.MODEL_LITE), "pretend-model");
            Check.that(storage.deleteModel(AsiAiCatalog.MODEL_LITE), "deleteModel ok");
            Check.that(!storage.modelFile(AsiAiCatalog.MODEL_LITE).exists(), "model removed");
            Check.that(asiA.isFile() && saveA.isFile(), "ASI and save preserved");
            Check.eq(cache.loadApprovedProfiles(gameA, "instA").size(), 1, "deterministic profile preserved");

            // 3. GGUF validator rejects truncated files and wrong architectures
            Check.begin("GGUF validator rejects truncated and mismatched architecture headers", "EOL65-MM-GGUF");
            byte[] qwen2 = validGguf("qwen2");
            File fOk = new File(tmp, "ok.gguf");
            Files.write(fOk.toPath(), qwen2);
            Check.that(GgufHeaderValidator.validate(fOk, "qwen2").valid, "valid qwen2 accepted");
            Check.that(!GgufHeaderValidator.validate(fOk, "qwen3").valid, "qwen2 rejected for qwen3");
            File fTrunc = new File(tmp, "trunc.gguf");
            Files.write(fTrunc.toPath(), java.util.Arrays.copyOf(qwen2, 20));
            Check.that(!GgufHeaderValidator.validate(fTrunc, "qwen2").valid, "truncated GGUF rejected");

            // 4. Zero auto-load on startup and PLAY-release gate contract in GateActivity
            Check.begin("GateActivity never auto-loads AI at startup and releases before PLAY", "EOL65-MM-GATE");
            String gate = new String(Files.readAllBytes(new File(JAVA_SRC + "/mu/alma/gtasa/port/GateActivity.java").toPath()),
                    StandardCharsets.UTF_8);
            int onCreateStart = gate.indexOf("protected void onCreate(");
            int onCreateEnd = gate.indexOf("protected void onResume(");
            String onCreateBody = onCreateStart >= 0 && onCreateEnd > onCreateStart
                    ? gate.substring(onCreateStart, onCreateEnd) : "";
            Check.that(!onCreateBody.contains("AsiAiNative"), "onCreate never loads AsiAiNative");
            Check.that(!onCreateBody.contains("startDownload("), "onCreate never auto-downloads AI");
            Check.that(!onCreateBody.contains("asiAiClient.analyze("), "onCreate never auto-infers");

            int checkStart = gate.indexOf("private void checkPluginsThenLaunch(");
            int checkEnd = gate.indexOf("private void askApproval(");
            String checkBody = checkStart >= 0 && checkEnd > checkStart
                    ? gate.substring(checkStart, checkEnd) : "";
            Check.that(checkBody.contains("ASK_STOP_BUSY_AI")
                    && checkBody.contains("asiAiClient.releaseBeforePlay(")
                    && checkBody.contains("playReleaseGate.completeRelease() && !isFinishing() && !isDestroyed()"),
                    "checkPluginsThenLaunch stops busy :asi_ai and waits for release before PLAY");
            Check.that(checkBody.contains("WAIT_IDLE_AI_RELEASE")
                    && checkBody.contains("needsReleaseBeforePlay()")
                    && !checkBody.contains("releaseBeforePlay(null)"),
                    "checkPluginsThenLaunch waits for idle-resident :asi_ai release before PLAY");

            Check.finish("AsiAiModelManagerTest");
        } finally {
            deleteTree(tmp);
        }
    }

    private static void deleteTree(File f) {
        if (f.isDirectory()) {
            File[] kids = f.listFiles();
            if (kids != null) {
                for (File k : kids) deleteTree(k);
            }
        }
        f.delete();
    }
}
