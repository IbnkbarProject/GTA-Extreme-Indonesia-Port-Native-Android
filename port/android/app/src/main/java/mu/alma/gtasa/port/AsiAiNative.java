package mu.alma.gtasa.port;

/**
 * EOL (65) P04: Lazy JNI bridge to libgtaind_asi_ai.so (ARM64-only CPU inference runtime).
 * Never loaded on launcher startup, Settings open, or ARMv7 devices.
 * Intended to be loaded exclusively inside the isolated :asi_ai service process.
 */
final class AsiAiNative {
    private static volatile boolean loaded;
    private static volatile String loadError = "";

    private AsiAiNative() {
    }

    static boolean isSupportedAbi() {
        return android.os.Process.is64Bit();
    }

    static synchronized boolean ensureLoaded() {
        if (loaded) {
            return true;
        }
        if (!isSupportedAbi()) {
            loadError = "Runtime AI hanya tersedia untuk ARM64 (arm64-v8a).";
            return false;
        }
        try {
            System.loadLibrary("gtaind_asi_ai");
            loaded = true;
            loadError = "";
            return true;
        } catch (UnsatisfiedLinkError | SecurityException e) {
            loadError = "Library AI tidak tersedia: " + e.getMessage();
            return false;
        }
    }

    static boolean isLoaded() {
        return loaded;
    }

    static String lastLoadError() {
        return loadError;
    }

    static native String nativeRuntimeVersion();
    static native String nativeInspectGguf(String path);
    static native String nativeLoadModel(String path, String expectedArch, int nThreads, int nCtx, int nBatch);
    static native String nativeLoadModelJob(String path, String expectedArch, int nThreads, int nCtx, int nBatch, long jobId);
    static native String nativeInferJson(String systemPrompt, String userPrompt, String gbnfGrammar,
                                         int maxOutputTokens, int timeoutMs, boolean enableThinking);
    static native String nativeInferJsonJob(String systemPrompt, String userPrompt, String gbnfGrammar,
                                            int maxOutputTokens, int timeoutMs, boolean enableThinking, long jobId);
    static native void nativeCancel();
    static native void nativeCancelJob(long jobId);
    static native void nativeUnloadModel();
    static native long nativePeakRssKb();
}
