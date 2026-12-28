// sigprobe APP...: what Apple's validator (libmis) says about each app: the result, and everything it reports (signature version included)
typedef const void *T; typedef unsigned u32; typedef unsigned char u8; typedef long i64;
int printf(const char *, ...); void *dlopen(const char *, int); void *dlsym(void *, const char *); int fflush(void *);
T CFStringCreateWithCString(T, const char *, u32); int CFStringGetCString(T, char *, i64, u32); T CFCopyDescription(T); T CFDictionaryCreate(T, T *, T *, i64, T, T); extern char kCFTypeDictionaryKeyCallBacks[], kCFTypeDictionaryValueCallBacks[]; extern T kCFBooleanTrue;
static char b[4000000];
static void show(const char *n, T v) { if (!v) { printf("  %s: none\n", n); return; } T s = CFCopyDescription(v); if (CFStringGetCString(s, b, sizeof b, 0x8000100)) printf("  %s: %s\n", n, b); }
int main(int c, char **v) {
    void *h = dlopen("/usr/lib/libmis.dylib", 1); int (*val)(T, T, T *) = dlsym(h, "MISValidateSignatureAndCopyInfo"); T *mn = dlsym(h, "kMISMinSupportedSignatureVersion"); T (*err)(int) = dlsym(h, "MISCopyErrorStringForErrorCode");
    printf("lowest signature version supported: 0x%x\n", mn ? *(u32 *)mn : 0);
    const char *keys[] = {"kMISValidationOptionAllowAdHocSigning", "kMISValidationOptionTrustCacheOnly"}, *say[] = {"no options", "own signing allowed", "trusted list only", "both"};
    for (int i = 1; i < c; i++) for (int adhoc = 0; adhoc < 4; adhoc++) { T p = CFStringCreateWithCString(0, v[i], 0x8000100), info = 0, k[2], w[2]; int n = 0; for (int j = 0; j < 2; j++) if (adhoc >> j & 1) { T *kp = dlsym(h, keys[j]); if (!kp) { printf("no %s\n", keys[j]); continue; } k[n] = *kp; w[n++] = kCFBooleanTrue; } T opt = 0; if (n) { opt = CFDictionaryCreate(0, k, w, n, kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks); }
        int r = val(p, opt, &info); printf("%s (%s): 0x%x\n", v[i], say[adhoc], r); if (r && err) show("error", err(r)); show("info", info); fflush(0); }
    return 0;
}
