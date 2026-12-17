// libgtaind_vault.so's JNI side: LauncherVault.a(Context) -> the community link, b(Context) -> the QRIS JPEG,
// c(Context) -> the YouTube channel link (Phase 7E), d(Context) and e(Context) -> the Telegram bot token and chat id
// port.log reports go to (v1.0.0, LogReporter.java; loaded in the game's process only when a report is sent).
// The key input is the SHA-256 of the signing certificate read from the APK file's own signing block (not
// only from PackageManager, which a "signature killer" can proxy), and PackageManager's must agree with it.
// The methods are bound with RegisterNatives from JNI_OnLoad (the only exported symbol), and every class, method
// and signature name is XOR-encoded in the library and decoded on the stack.
#include <fcntl.h>
#include <jni.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "vault_core.h"

namespace {

// A string stored XORed with a position-dependent key; decoded into a caller's stack buffer. The volatile key
// keeps the optimiser from folding the decode back into a plain literal
template <size_t N>
struct XStr {
    char d[N];
    constexpr XStr(const char (&s)[N], unsigned char k) : d()
    {
        for (size_t i = 0; i < N; i++)
            d[i] = (char)(s[i] ^ (unsigned char)(k + i * 29));
    }
};

template <size_t N>
void Decode(const XStr<N> &x, unsigned char k, char (&out)[N])
{
    volatile unsigned char key = k;
    for (size_t i = 0; i < N; i++)
        out[i] = (char)(x.d[i] ^ (unsigned char)(key + i * 29));
}

#define XS(name, text, k)                              \
    static constexpr XStr<sizeof(text)> name##_x(text, k); \
    char name[sizeof(text)];                           \
    Decode(name##_x, k, name)

bool Clear(JNIEnv *env)
{
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        return true;
    }
    return false;
}

// reads through raw syscalls: an in-process hook on libc's open/read can't hand back another file
struct ApkFile {
    int fd;
};

bool ReadAtFd(void *ctx, uint64_t offset, void *dst, size_t n)
{
    int fd = ((ApkFile *)ctx)->fd;
    uint8_t *p = (uint8_t *)dst;
    while (n) {
#if defined(__arm__)
        // ARM EABI: a 64-bit argument goes in an even register pair, so pread64 takes a pad word and the offset's
        // two halves (little endian: low first)
        long got = syscall(SYS_pread64, fd, p, n, 0, (unsigned long)(offset & 0xFFFFFFFFu),
                           (unsigned long)(offset >> 32));
#else
        long got = syscall(SYS_pread64, fd, p, n, (off_t)offset);
#endif
        if (got <= 0)
            return false;
        p += got;
        n -= (size_t)got;
        offset += (uint64_t)got;
    }
    return true;
}

bool FileCertSha(const char *path, uint8_t out[32])
{
    int fd = (int)syscall(SYS_openat, AT_FDCWD, path, O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return false;
    struct stat st;
    bool ok = false;
#if defined(__arm__)
    // 32-bit ARM's fstat is the old kernel struct; bionic's struct stat is the kernel's stat64, which fstat64 fills
    const long fstatCall = SYS_fstat64;
#else
    const long fstatCall = SYS_fstat;
#endif
    if (syscall(fstatCall, fd, &st) == 0 && st.st_size > 0) {
        static uint8_t der[16384];
        ApkFile f = {fd};
        size_t len = vault::ApkSigningCert(ReadAtFd, &f, (uint64_t)st.st_size, der, sizeof(der));
        if (len > 0 && len <= sizeof(der)) {
            vault::Sha256Of(der, len, out);
            ok = true;
        }
        vault::Wipe(der, sizeof(der));
    }
    syscall(SYS_close, fd);
    return ok;
}

// PackageManager's single signer, SHA-256 of Signature.toByteArray()
bool ManagerCertSha(JNIEnv *env, jobject ctx, jstring pkg, uint8_t out[32])
{
    XS(cContext, "android/content/Context", 0x31);
    XS(mGetPm, "getPackageManager", 0x52);
    XS(sGetPm, "()Landroid/content/pm/PackageManager;", 0x17);
    XS(cPm, "android/content/pm/PackageManager", 0x66);
    XS(mInfo, "getPackageInfo", 0x2B);
    XS(sInfo, "(Ljava/lang/String;I)Landroid/content/pm/PackageInfo;", 0x74);
    XS(cBuild, "android/os/Build$VERSION", 0x45);
    XS(fSdk, "SDK_INT", 0x19);
    XS(sInt, "I", 0x6A);
    XS(cInfo, "android/content/pm/PackageInfo", 0x3E);
    XS(fSigning, "signingInfo", 0x27);
    XS(sSigning, "Landroid/content/pm/SigningInfo;", 0x58);
    XS(cSigning, "android/content/pm/SigningInfo", 0x13);
    XS(mSigners, "getApkContentsSigners", 0x4D);
    XS(sSigners, "()[Landroid/content/pm/Signature;", 0x2F);
    XS(fSigs, "signatures", 0x61);
    XS(sSigs, "[Landroid/content/pm/Signature;", 0x0B);
    XS(cSig, "android/content/pm/Signature", 0x36);
    XS(mBytes, "toByteArray", 0x7C);
    XS(sBytes, "()[B", 0x21);

    jclass context = env->FindClass(cContext);
    if (Clear(env) || !context)
        return false;
    jmethodID getPm = env->GetMethodID(context, mGetPm, sGetPm);
    if (Clear(env) || !getPm)
        return false;
    jobject pm = env->CallObjectMethod(ctx, getPm);
    if (Clear(env) || !pm)
        return false;
    jclass pmClass = env->FindClass(cPm);
    if (Clear(env) || !pmClass)
        return false;
    jmethodID getInfo = env->GetMethodID(pmClass, mInfo, sInfo);
    jclass build = env->FindClass(cBuild);
    if (Clear(env) || !getInfo || !build)
        return false;
    jfieldID sdkField = env->GetStaticFieldID(build, fSdk, sInt);
    if (Clear(env) || !sdkField)
        return false;
    jint sdk = env->GetStaticIntField(build, sdkField);

    jobjectArray sigs = NULL;
    jclass infoClass = env->FindClass(cInfo);
    if (Clear(env) || !infoClass)
        return false;
    if (sdk >= 28) {
        jobject info = env->CallObjectMethod(pm, getInfo, pkg, (jint)0x08000000);  // GET_SIGNING_CERTIFICATES
        if (Clear(env) || !info)
            return false;
        jfieldID signingField = env->GetFieldID(infoClass, fSigning, sSigning);
        if (Clear(env) || !signingField)
            return false;
        jobject signing = env->GetObjectField(info, signingField);
        jclass signingClass = env->FindClass(cSigning);
        if (Clear(env) || !signing || !signingClass)
            return false;
        jmethodID signers = env->GetMethodID(signingClass, mSigners, sSigners);
        if (Clear(env) || !signers)
            return false;
        sigs = (jobjectArray)env->CallObjectMethod(signing, signers);
    } else {
        jobject info = env->CallObjectMethod(pm, getInfo, pkg, (jint)0x40);  // GET_SIGNATURES
        if (Clear(env) || !info)
            return false;
        jfieldID sigsField = env->GetFieldID(infoClass, fSigs, sSigs);
        if (Clear(env) || !sigsField)
            return false;
        sigs = (jobjectArray)env->GetObjectField(info, sigsField);
    }
    if (Clear(env) || !sigs || env->GetArrayLength(sigs) != 1)
        return false;
    jobject sig = env->GetObjectArrayElement(sigs, 0);
    jclass sigClass = env->FindClass(cSig);
    if (Clear(env) || !sig || !sigClass)
        return false;
    jmethodID toBytes = env->GetMethodID(sigClass, mBytes, sBytes);
    if (Clear(env) || !toBytes)
        return false;
    jbyteArray der = (jbyteArray)env->CallObjectMethod(sig, toBytes);
    if (Clear(env) || !der)
        return false;
    jsize len = env->GetArrayLength(der);
    jbyte *bytes = env->GetByteArrayElements(der, NULL);
    if (!bytes)
        return false;
    vault::Sha256Of(bytes, (size_t)len, out);
    env->ReleaseByteArrayElements(der, bytes, JNI_ABORT);
    return true;
}

// The package name and the verified certificate hash; false on any doubt
bool Identity(JNIEnv *env, jobject ctx, uint8_t cert[32], char *pkg, size_t cap, size_t *pkgLen)
{
    if (!ctx)
        return false;
    XS(cContext, "android/content/Context", 0x31);
    XS(mName, "getPackageName", 0x44);
    XS(sName, "()Ljava/lang/String;", 0x3A);
    XS(mApp, "getApplicationInfo", 0x29);
    XS(sApp, "()Landroid/content/pm/ApplicationInfo;", 0x5E);
    XS(cApp, "android/content/pm/ApplicationInfo", 0x1C);
    XS(fSource, "sourceDir", 0x73);
    XS(sString, "Ljava/lang/String;", 0x48);

    jclass context = env->FindClass(cContext);
    if (Clear(env) || !context)
        return false;
    jmethodID getName = env->GetMethodID(context, mName, sName);
    jmethodID getApp = env->GetMethodID(context, mApp, sApp);
    if (Clear(env) || !getName || !getApp)
        return false;
    jstring name = (jstring)env->CallObjectMethod(ctx, getName);
    if (Clear(env) || !name)
        return false;
    const char *utf = env->GetStringUTFChars(name, NULL);
    if (!utf)
        return false;
    size_t n = strlen(utf);
    bool fits = n < cap;
    if (fits) {
        memcpy(pkg, utf, n + 1);
        *pkgLen = n;
    }
    env->ReleaseStringUTFChars(name, utf);
    if (!fits)
        return false;

    jobject app = env->CallObjectMethod(ctx, getApp);
    jclass appClass = env->FindClass(cApp);
    if (Clear(env) || !app || !appClass)
        return false;
    jfieldID sourceField = env->GetFieldID(appClass, fSource, sString);
    if (Clear(env) || !sourceField)
        return false;
    jstring source = (jstring)env->GetObjectField(app, sourceField);
    if (Clear(env) || !source)
        return false;
    const char *path = env->GetStringUTFChars(source, NULL);
    if (!path)
        return false;
    uint8_t fileSha[32], pmSha[32];
    bool ok = FileCertSha(path, fileSha);
    env->ReleaseStringUTFChars(source, path);
    ok = ok && ManagerCertSha(env, ctx, name, pmSha);
    uint8_t diff = 0;
    for (int i = 0; i < 32; i++)
        diff |= (uint8_t)(fileSha[i] ^ pmSha[i]);
    if (ok && diff == 0)
        memcpy(cert, fileSha, 32);
    vault::Wipe(fileSha, 32);
    vault::Wipe(pmSha, 32);
    return ok && diff == 0;
}

uint8_t *OpenFor(JNIEnv *env, jobject ctx, vault::Item item, size_t *len)
{
    uint8_t cert[32];
    char pkg[256];
    size_t pkgLen = 0;
    uint8_t *plain = NULL;
    *len = 0;
    if (Identity(env, ctx, cert, pkg, sizeof(pkg), &pkgLen))
        plain = vault::Open(item, cert, pkg, pkgLen, len);
    vault::Wipe(cert, sizeof(cert));
    vault::Wipe(pkg, sizeof(pkg));
    return plain;
}

jstring NativeText(JNIEnv *env, jobject ctx, vault::Item item)
{
    size_t len;
    uint8_t *plain = OpenFor(env, ctx, item, &len);
    if (!plain)
        return NULL;
    jstring s = env->NewStringUTF((const char *)plain);  // Open terminates it
    vault::Release(plain, len);
    if (Clear(env))
        return NULL;
    return s;
}

jstring NativeLink(JNIEnv *env, jclass, jobject ctx) { return NativeText(env, ctx, vault::kItemLink); }

jstring NativeYoutube(JNIEnv *env, jclass, jobject ctx) { return NativeText(env, ctx, vault::kItemYoutube); }

jstring NativeReportToken(JNIEnv *env, jclass, jobject ctx) { return NativeText(env, ctx, vault::kItemReportBotToken); }

jstring NativeReportChat(JNIEnv *env, jclass, jobject ctx) { return NativeText(env, ctx, vault::kItemReportChatId); }

jbyteArray NativeQris(JNIEnv *env, jclass, jobject ctx)
{
    size_t len;
    uint8_t *plain = OpenFor(env, ctx, vault::kItemQris, &len);
    if (!plain)
        return NULL;
    jbyteArray out = env->NewByteArray((jsize)len);
    if (out && !Clear(env))
        env->SetByteArrayRegion(out, 0, (jsize)len, (const jbyte *)plain);
    vault::Release(plain, len);
    if (Clear(env))
        return NULL;
    return out;
}

}  // namespace

extern "C" __attribute__((visibility("default"))) jint JNI_OnLoad(JavaVM *vm, void *)
{
    JNIEnv *env = NULL;
    if (vm->GetEnv((void **)&env, JNI_VERSION_1_6) != JNI_OK || !env)
        return JNI_ERR;
    XS(cVault, "mu/alma/gtasa/port/LauncherVault", 0x5B);
    XS(mA, "a", 0x12);
    XS(mB, "b", 0x6E);
    XS(mC, "c", 0x3D);
    XS(mD, "d", 0x52);
    XS(mE, "e", 0x6B);
    XS(sA, "(Landroid/content/Context;)Ljava/lang/String;", 0x27);
    XS(sB, "(Landroid/content/Context;)[B", 0x49);
    jclass cls = env->FindClass(cVault);
    if (Clear(env) || !cls)
        return JNI_ERR;
    const JNINativeMethod methods[5] = {
        {mA, sA, (void *)NativeLink},
        {mB, sB, (void *)NativeQris},
        {mC, sA, (void *)NativeYoutube},
        {mD, sA, (void *)NativeReportToken},
        {mE, sA, (void *)NativeReportChat},
    };
    if (env->RegisterNatives(cls, methods, 5) != 0) {
        Clear(env);
        return JNI_ERR;
    }
    return JNI_VERSION_1_6;
}
