// appprobe BUNDLE_ID...: what the app database holds about each app (LSApplicationRecord), as numbers
typedef void *S; typedef unsigned long u64;
int printf(const char *, ...); void *dlopen(const char *, int); void *dlsym(void *, const char *);
static S (*cls)(const char *), (*sl)(const char *);
int main(int c, char **v) {
    dlopen("/System/Library/Frameworks/CoreServices.framework/CoreServices", 1); void *o = dlopen("/usr/lib/libobjc.A.dylib", 1); dlopen("/System/Library/Frameworks/Foundation.framework/Foundation", 1); void *f = dlsym(o, "objc_msgSend"); cls = dlsym(o, "objc_getClass"); sl = dlsym(o, "sel_registerName");
    #define M0(x, s) ((u64 (*)(u64, S))f)((u64)(x), sl(s))
    #define M1(x, s, a) ((u64 (*)(u64, S, u64))f)((u64)(x), sl(s), (u64)(a))
    const char *q[] = {"codeSignatureVersion", "isLaunchProhibited", "platform", "isAppStoreVendable", "supportsDocumentBrowser", 0};
    for (int i = 1; i < c; i++) { u64 id = M1(cls("NSString"), "stringWithUTF8String:", v[i]), err = 0; u64 r = ((u64 (*)(u64, S, u64, int, u64 *))f)(M0(cls("LSApplicationRecord"), "alloc"), sl("initWithBundleIdentifier:allowPlaceholder:error:"), id, 1, &err);
        printf("%s: %s", v[i], r ? "" : "no record"); if (r) for (int k = 0; q[k]; k++) if ((char)((u64 (*)(u64, S, S))f)(r, sl("respondsToSelector:"), sl(q[k]))) printf(" %s=0x%x", q[k], (unsigned)M0(r, q[k])); printf("\n"); }
    return 0;
}
