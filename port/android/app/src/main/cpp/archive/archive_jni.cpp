// v1.1.0 (55) P06: libgtaind_archive.so, the mod installer's archive reader for the launcher's process
// (ModArchiveNative.java). Loaded only by the launcher, never with libmain.so. The methods are bound with
// RegisterNatives from JNI_OnLoad, the only exported symbol.
//
// Text results, so no Java object is built here:
//   list    -> "ok\t<format>\n" then "<type>\t<size>\t<encrypted>\t<name as hex>\n" per entry,
//              or "err\t<code>\t<index>\t<message>\n"
//   extract -> "ok\t<bytes>\n" or "err\t<code>\t<index>\t<message>\n"
// Names travel as hex: an archive's bytes need not be valid (modified) UTF-8.
#include <jni.h>
#include <stdio.h>

#include <string>
#include <vector>

#include "mod_archive.h"

namespace {

volatile int gCancel = 0;
volatile long long gProgress = 0;

std::string Utf(JNIEnv *env, jstring s)
{
    std::string out;
    if (!s)
        return out;
    const char *c = env->GetStringUTFChars(s, NULL);
    if (c)
    {
        out = c;
        env->ReleaseStringUTFChars(s, c);
    }
    return out;
}

std::string Hex(const std::string &bytes)
{
    static const char *kDigits = "0123456789abcdef";
    std::string out;
    out.reserve(bytes.size() * 2);
    for (size_t i = 0; i < bytes.size(); i++)
    {
        unsigned char b = (unsigned char)bytes[i];
        out += kDigits[b >> 4];
        out += kDigits[b & 15];
    }
    return out;
}

// a message for the log: printable ASCII only, no tab or line break
std::string Clean(const std::string &text)
{
    std::string out;
    for (size_t i = 0; i < text.size() && out.size() < 200; i++)
        out += (text[i] >= 32 && text[i] < 127) ? text[i] : '?';
    return out;
}

std::string Error(const mod_archive::Result &r)
{
    char head[64];
    snprintf(head, sizeof(head), "err\t%s\t%d\t", mod_archive::ErrorName(r.error), r.index);
    return std::string(head) + Clean(r.message) + "\n";
}

mod_archive::Control Live()
{
    mod_archive::Control c = {&gCancel, &gProgress};
    return c;
}

jstring Text(JNIEnv *env, const std::string &s)
{
    return env->NewStringUTF(s.c_str());  // ASCII only by construction
}

jstring JniList(JNIEnv *env, jclass, jstring path, jlong maxEntries)
{
    mod_archive::Limits limits = mod_archive::DefaultLimits();
    if (maxEntries > 0 && maxEntries < limits.maxEntries)
        limits.maxEntries = maxEntries;
    std::vector<mod_archive::Entry> entries;
    gProgress = 0;
    mod_archive::Result r = mod_archive::List(Utf(env, path).c_str(), limits, entries, Live());
    if (r.error != mod_archive::OK)
        return Text(env, Error(r));
    std::string out = "ok\t" + Clean(r.format) + "\n";
    for (size_t i = 0; i < entries.size(); i++)
    {
        char head[64];
        snprintf(head, sizeof(head), "%d\t%lld\t%d\t", entries[i].type, entries[i].size, entries[i].encrypted ? 1 : 0);
        out += head;
        out += Hex(entries[i].name);
        out += '\n';
    }
    return Text(env, out);
}

jstring JniExtract(JNIEnv *env, jclass, jstring path, jintArray indexes, jobjectArray dests, jlong maxEntryBytes,
                   jlong maxTotalBytes)
{
    mod_archive::Result bad;
    bad.error = mod_archive::ERR_BAD_REQUEST;
    bad.index = -1;
    bad.bytes = 0;
    if (!indexes || !dests || env->GetArrayLength(indexes) != env->GetArrayLength(dests))
        return Text(env, Error(bad));
    jsize n = env->GetArrayLength(indexes);
    std::vector<int> idx(n);
    if (n > 0)
        env->GetIntArrayRegion(indexes, 0, n, (jint *)&idx[0]);
    std::vector<std::string> to(n);
    for (jsize i = 0; i < n; i++)
    {
        jstring s = (jstring)env->GetObjectArrayElement(dests, i);
        to[i] = Utf(env, s);
        env->DeleteLocalRef(s);
        if (to[i].empty())
            return Text(env, Error(bad));
    }
    mod_archive::Limits limits = mod_archive::DefaultLimits();
    if (maxEntryBytes > 0 && maxEntryBytes < limits.maxEntryBytes)
        limits.maxEntryBytes = maxEntryBytes;
    if (maxTotalBytes > 0 && maxTotalBytes < limits.maxTotalBytes)
        limits.maxTotalBytes = maxTotalBytes;
    gProgress = 0;
    mod_archive::FileSink sink(idx, to);
    mod_archive::Result r = mod_archive::Extract(Utf(env, path).c_str(), idx, sink, limits, Live());
    if (r.error != mod_archive::OK)
        return Text(env, Error(r));
    char line[64];
    snprintf(line, sizeof(line), "ok\t%lld\n", r.bytes);
    return Text(env, line);
}

// one entry into memory (a CLEO script for the dependency scan), null when it cannot be read whole
jbyteArray JniRead(JNIEnv *env, jclass, jstring path, jint index, jint max)
{
    if (max <= 0)
        return NULL;
    mod_archive::MemorySink sink((size_t)max);
    mod_archive::Result r = mod_archive::Extract(Utf(env, path).c_str(), std::vector<int>(1, index), sink,
                                                 mod_archive::DefaultLimits(), Live());
    if (r.error != mod_archive::OK)
        return NULL;
    jbyteArray out = env->NewByteArray((jsize)sink.data.size());
    if (out && !sink.data.empty())
        env->SetByteArrayRegion(out, 0, (jsize)sink.data.size(), (const jbyte *)&sink.data[0]);
    return out;
}

void JniCancel(JNIEnv *, jclass, jboolean on)
{
    gCancel = on ? 1 : 0;
}

jlong JniProgress(JNIEnv *, jclass)
{
    return (jlong)gProgress;
}

}  // namespace

extern "C" JNIEXPORT jint JNI_OnLoad(JavaVM *vm, void *)
{
    JNIEnv *env = NULL;
    if (vm->GetEnv((void **)&env, JNI_VERSION_1_6) != JNI_OK)
        return JNI_ERR;
    jclass cls = env->FindClass("mu/alma/gtasa/port/ModArchiveNative");
    if (!cls)
        return JNI_ERR;
    static const JNINativeMethod kMethods[] = {
        {"list", "(Ljava/lang/String;J)Ljava/lang/String;", (void *)JniList},
        {"extract", "(Ljava/lang/String;[I[Ljava/lang/String;JJ)Ljava/lang/String;", (void *)JniExtract},
        {"read", "(Ljava/lang/String;II)[B", (void *)JniRead},
        {"cancel", "(Z)V", (void *)JniCancel},
        {"progress", "()J", (void *)JniProgress},
    };
    if (env->RegisterNatives(cls, kMethods, sizeof(kMethods) / sizeof(kMethods[0])) != JNI_OK)
        return JNI_ERR;
    return JNI_VERSION_1_6;
}
