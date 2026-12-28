// kindprobe PATH...: which kind of folder Apple's app database thinks an app is in (1 = cryptex, 3 = system, 0 = user, ff = unknown), and each step of that decision. The addresses are CoreServices' own in this iOS build.
typedef void *S; typedef unsigned long u64;
int printf(const char *, ...); void *dlopen(const char *, int); void *dlsym(void *, const char *);
int main(int c, char **v) {
    dlopen("/System/Library/Frameworks/CoreServices.framework/CoreServices", 1); void *o = dlopen("/usr/lib/libobjc.A.dylib", 1); dlopen("/System/Library/Frameworks/Foundation.framework/Foundation", 1);
    S (*cls)(const char *) = dlsym(o, "objc_getClass"), (*sl)(const char *) = dlsym(o, "sel_registerName"); void *f = dlsym(o, "objc_msgSend");
    #define M0(x, s) ((u64 (*)(u64, S))f)((u64)(x), sl(s))
    #define M1(x, s, a) ((u64 (*)(u64, S, u64))f)((u64)(x), sl(s), (u64)(a))
    #define TXT(x) ((x) ? (char *)M0(M0(x, "description"), "UTF8String") : "nothing")
    for (int i = 1; i < c; i++) {
        u64 p = M1(cls("NSString"), "stringWithUTF8String:", v[i]), url = M1(cls("NSURL"), "fileURLWithPath:", p), err = 0;
        u64 n = ((u64 (*)(u64, S, u64, u64, u64 *))f)(M0(cls("FSNode"), "alloc"), sl("initWithURL:flags:error:"), url, 0, &err);
        printf("%s: node %s, error %s\n", v[i], n ? "made" : "none", TXT(err)); if (!n) continue;
        printf("  on a local disk: %d; kind %#x\n", (int)(M0(n, "isOnLocalVolume") & 1), ((unsigned (*)(u64))0x186eac680)(n));
        const char *k[] = {"NSURLVolumeIsLocalKey", "NSURLVolumeURLKey", "NSURLVolumeIsRootFileSystemKey", "NSURLVolumeIdentifierKey", "NSURLFileResourceIdentifierKey", "NSURLIsDirectoryKey", "NSURLParentDirectoryURLKey", "NSURLCanonicalPathKey", "_NSURLFileIDKey", "_NSURLParentDirectoryIDKey", 0};
        for (int j = 0; k[j]; j++) { u64 val = 0, e = 0; int ok = ((char (*)(u64, S, u64 *, u64, u64 *))f)(url, sl("getResourceValue:forKey:error:"), &val, M1(cls("NSString"), "stringWithUTF8String:", k[j]), &e); printf("  %s: %d %s %s\n", k[j], ok, TXT(val), e ? TXT(e) : ""); }
        int dom[][2] = {{5, 8}, {1, 2}, {5, 2}, {1, 1}, {5, 1}};
        for (int j = 0; j < 5; j++) { u64 l = ((u64 (*)(u64, S, u64, u64))f)(M0(cls("NSFileManager"), "defaultManager"), sl("URLsForDirectory:inDomains:"), dom[j][0], dom[j][1]); u64 u = M0(l, "firstObject"); printf("  folder %d of %d: %s, inside: %d\n", dom[j][0], dom[j][1], TXT(u), ((int (*)(u64, int, int))0x186eac854)(n, dom[j][0], dom[j][1]) & 1); }
    }
    return 0;
}
