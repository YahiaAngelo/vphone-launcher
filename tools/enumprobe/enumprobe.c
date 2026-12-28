// enumprobe DIR: lists a folder the way iOS's NSFileManager does, with and without asked properties and options
typedef void *S; typedef unsigned long u64; typedef unsigned u32;
int printf(const char *, ...); void *dlopen(const char *, int); void *dlsym(void *, const char *); int fflush(void *);
static S (*cls)(const char *), (*sl)(const char *); static void *f;
#define M0(x, s) ((u64 (*)(u64, S))f)((u64)(x), sl(s))
#define M1(x, s, a) ((u64 (*)(u64, S, u64))f)((u64)(x), sl(s), (u64)(a))
#define TXT(x) ((x) ? (char *)M0(M0(x, "description"), "UTF8String") : "nothing")
struct Block { void *isa; int flags, reserved; void *call; void *desc; }; static struct { u64 r, size; } bd = {0, sizeof(struct Block)};
static int bad(void *b, u64 url, u64 err) { printf("  error at %s: %s\n", TXT(url), TXT(err)); return 1; }
int main(int c, char **v) {
    void *o = dlopen("/usr/lib/libobjc.A.dylib", 1), *F = dlopen("/System/Library/Frameworks/Foundation.framework/Foundation", 1); cls = dlsym(o, "objc_getClass"); sl = dlsym(o, "sel_registerName"); f = dlsym(o, "objc_msgSend");
    u64 path = M1(cls("NSString"), "stringWithUTF8String:", c > 1 ? v[1] : "/System/Library/ExtensionKit/ExtensionPoints"), url = M1(cls("NSURL"), "fileURLWithPath:", path), m = M0(cls("NSFileManager"), "defaultManager");
    u64 kinds = M0(cls("NSMutableArray"), "array"); const char *ks[] = {"NSURLIsDirectoryKey", "NSURLIsRegularFileKey", "NSURLNameKey"}; for (int i = 0; i < 2; i++) M1(kinds, "addObject:", *(u64 *)dlsym(F, ks[i]));
    const char *q[] = {"NSURLIsDirectoryKey", "NSURLIsRegularFileKey", "NSURLIsVolumeKey", "NSURLIsPackageKey", "NSURLIsSymbolicLinkKey", "NSURLFileResourceTypeKey", "NSURLNameKey", "NSURLParentDirectoryURLKey", "NSURLIsMountTriggerKey", "NSURLIsReadableKey", "NSURLCreationDateKey", "NSURLPathKey"};
    for (int i = 0; i < 12; i++) { u64 *k = dlsym(F, q[i]), v = 0, er = 0; if (!k) { printf("%s: no such key\n", q[i]); continue; } int r = ((u64 (*)(u64, S, void *, u64, void *))f)(url, sl("getResourceValue:forKey:error:"), &v, *k, &er) & 1; printf("%s: %d %s %s\n", q[i], r, TXT(v), er ? TXT(er) : ""); }
    { u64 er = 0, a = ((u64 (*)(u64, S, u64, u64, u64, void *))f)(m, sl("contentsOfDirectoryAtURL:includingPropertiesForKeys:options:error:"), url, 0, 0, &er); printf("contents by URL: %d %s\n", a ? (int)M0(a, "count") : -1, er ? TXT(er) : ""); er = 0; a = ((u64 (*)(u64, S, u64, void *))f)(m, sl("contentsOfDirectoryAtPath:error:"), path, &er); printf("contents by path: %d\n", a ? (int)M0(a, "count") : -1); a = M1(m, "enumeratorAtPath:", path); int n = 0; while (n < 100000 && M0(a, "nextObject")) n++; printf("walk by path: %d\n", n); }
    struct Block b = {dlsym(dlopen("/usr/lib/libSystem.B.dylib", 1), "_NSConcreteGlobalBlock"), 1 << 28, 0, (void *)bad, &bd};
    for (int k = 0; k < 2; k++) for (u64 opt = 0; opt < 8; opt++) { fflush(0); u64 e = ((u64 (*)(u64, S, u64, u64, u64, void *))f)(m, sl("enumeratorAtURL:includingPropertiesForKeys:options:errorHandler:"), url, k ? kinds : 0, opt, &b); int n = 0; u64 x, first = 0; while ((x = M0(e, "nextObject"))) { if (!n++) first = M0(x, "retain"); } printf("%s properties, options %d: %d entries, first %s\n", k ? "with" : "no", (int)opt, n, TXT(first)); }
    return 0; }
