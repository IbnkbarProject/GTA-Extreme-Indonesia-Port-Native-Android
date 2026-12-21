#include "asi_ai_engine.h"

#include <jni.h>

#include <string>

namespace {

gtaind_ai::Engine &getEngine() {
    static gtaind_ai::Engine instance;
    return instance;
}

std::string toStdString(JNIEnv *env, jstring s) {
    if (!s) {
        return "";
    }
    const char *chars = env->GetStringUTFChars(s, nullptr);
    if (!chars) {
        return "";
    }
    std::string out(chars);
    env->ReleaseStringUTFChars(s, chars);
    return out;
}

std::string escapeJson(const std::string &in) {
    std::string out;
    out.reserve(in.size() + 16);
    for (unsigned char c : in) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    out += ' ';
                } else {
                    out += (char)c;
                }
        }
    }
    return out;
}

} // namespace

extern "C" {

JNIEXPORT jstring JNICALL
Java_mu_alma_gtasa_port_AsiAiNative_nativeRuntimeVersion(JNIEnv *env, jclass) {
    return env->NewStringUTF(gtaind_ai::Engine::runtimeVersion());
}

JNIEXPORT jstring JNICALL
Java_mu_alma_gtasa_port_AsiAiNative_nativeInspectGguf(JNIEnv *env, jclass, jstring path) {
    std::string info = gtaind_ai::Engine::inspectGgufHeader(toStdString(env, path));
    return env->NewStringUTF(info.c_str());
}

JNIEXPORT jstring JNICALL
Java_mu_alma_gtasa_port_AsiAiNative_nativeLoadModelJob(JNIEnv *env, jclass, jstring path,
                                                       jstring expectedArch, jint nThreads,
                                                       jint nCtx, jint nBatch, jlong jobId) {
    std::string err;
    bool ok = getEngine().loadModel(
            toStdString(env, path),
            toStdString(env, expectedArch),
            (int32_t)nThreads,
            (int32_t)nCtx,
            (int32_t)nBatch,
            err,
            (int64_t)jobId);
    if (ok) {
        return env->NewStringUTF("");
    }
    return env->NewStringUTF(err.empty() ? "Gagal memuat model." : err.c_str());
}

JNIEXPORT jstring JNICALL
Java_mu_alma_gtasa_port_AsiAiNative_nativeLoadModel(JNIEnv *env, jclass clazz, jstring path,
                                                    jstring expectedArch, jint nThreads,
                                                    jint nCtx, jint nBatch) {
    return Java_mu_alma_gtasa_port_AsiAiNative_nativeLoadModelJob(
            env, clazz, path, expectedArch, nThreads, nCtx, nBatch, 0);
}

JNIEXPORT jstring JNICALL
Java_mu_alma_gtasa_port_AsiAiNative_nativeInferJsonJob(JNIEnv *env, jclass,
                                                       jstring systemPrompt, jstring userPrompt,
                                                       jstring gbnfGrammar, jint maxOutputTokens,
                                                       jint timeoutMs, jboolean enableThinking,
                                                       jlong jobId) {
    gtaind_ai::InferRequest req;
    req.systemPrompt = toStdString(env, systemPrompt);
    req.userPrompt = toStdString(env, userPrompt);
    req.gbnfGrammar = toStdString(env, gbnfGrammar);
    req.maxOutputTokens = (int32_t)maxOutputTokens;
    req.timeoutMs = (int32_t)timeoutMs;
    req.enableThinking = enableThinking == JNI_TRUE;
    req.jobId = (int64_t)jobId;

    gtaind_ai::InferResult r = getEngine().inferJson(req);
    std::string meta = "{\"ok\":" + std::string(r.ok ? "true" : "false")
            + ",\"cancelled\":" + (r.cancelled ? "true" : "false")
            + ",\"timedOut\":" + (r.timedOut ? "true" : "false")
            + ",\"loadMs\":" + std::to_string(r.loadMs)
            + ",\"inferMs\":" + std::to_string(r.inferMs)
            + ",\"promptTokens\":" + std::to_string(r.promptTokens)
            + ",\"generatedTokens\":" + std::to_string(r.generatedTokens)
            + ",\"peakRssKb\":" + std::to_string(r.peakRssKb)
            + ",\"error\":\"" + escapeJson(r.error) + "\""
            + ",\"output\":\"" + escapeJson(r.outputJson) + "\"}";
    return env->NewStringUTF(meta.c_str());
}

JNIEXPORT jstring JNICALL
Java_mu_alma_gtasa_port_AsiAiNative_nativeInferJson(JNIEnv *env, jclass clazz,
                                                    jstring systemPrompt, jstring userPrompt,
                                                    jstring gbnfGrammar, jint maxOutputTokens,
                                                    jint timeoutMs, jboolean enableThinking) {
    return Java_mu_alma_gtasa_port_AsiAiNative_nativeInferJsonJob(
            env, clazz, systemPrompt, userPrompt, gbnfGrammar, maxOutputTokens, timeoutMs, enableThinking, 0);
}

JNIEXPORT void JNICALL
Java_mu_alma_gtasa_port_AsiAiNative_nativeCancel(JNIEnv *, jclass) {
    getEngine().requestCancel();
}

JNIEXPORT void JNICALL
Java_mu_alma_gtasa_port_AsiAiNative_nativeCancelJob(JNIEnv *, jclass, jlong jobId) {
    getEngine().requestCancelJob((int64_t)jobId);
}

JNIEXPORT void JNICALL
Java_mu_alma_gtasa_port_AsiAiNative_nativeUnloadModel(JNIEnv *, jclass) {
    getEngine().unloadModel();
}

JNIEXPORT jlong JNICALL
Java_mu_alma_gtasa_port_AsiAiNative_nativePeakRssKb(JNIEnv *, jclass) {
    return (jlong)gtaind_ai::Engine::readPeakRssKb();
}

} // extern "C"
