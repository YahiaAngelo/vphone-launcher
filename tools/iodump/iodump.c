// iodump: the phone's whole device registry, exactly. One line per fact, tab-separated:
//   E id class name-in-IOService location bundle state   P plane parent-id   N plane name location   V key-length key xml-length xml
//   C class superclass bundle (for every class named on stdin)
typedef unsigned int u32; typedef unsigned long long u64; typedef const void *CF; typedef long idx;
int printf(const char *, ...); u64 fwrite(const void *, u64, u64, void *); char *fgets(char *, int, void *); extern void *__stdoutp, *__stdinp; u64 strlen(const char *); void *malloc(u64); int strcmp(const char *, const char *); int fflush(void *);
int IORegistryCreateIterator(u32, const char *, u32, u32 *); u32 IOIteratorNext(u32); int IOObjectRelease(u32); int IORegistryEntryGetRegistryEntryID(u32, u64 *); int IOObjectGetClass(u32, char *);
int IORegistryEntryGetNameInPlane(u32, const char *, char *); int IORegistryEntryGetLocationInPlane(u32, const char *, char *); int IORegistryEntryGetParentIterator(u32, const char *, u32 *);
int IORegistryEntryCreateCFProperties(u32, CF *, CF, u32); CF IOCFSerialize(CF, u32); CF IOObjectCopySuperclassForClass(CF); CF IOObjectCopyBundleIdentifierForClass(CF); u32 IORegistryGetRootEntry(u32); int IOServiceGetState(u32, u64 *, u32 *, u64 *);
idx CFDictionaryGetCount(CF); void CFDictionaryGetKeysAndValues(CF, CF *, CF *); const unsigned char *CFDataGetBytePtr(CF); idx CFDataGetLength(CF); _Bool CFStringGetCString(CF, char *, idx, u32); CF CFStringCreateWithCString(CF, const char *, u32); void CFRelease(CF);
#define U 0x08000100
static const char *planes[] = {"IOService", "IODeviceTree", "IOPower", "IOUSB", "IOAccessory", "IOPort"};
static char *cs(CF s, char *b, idx n) { if (!s || !CFStringGetCString(s, b, n, U)) { b[0] = '-'; b[1] = 0; } return b; }
static void entry(u32 e) {
    u64 id = 0; char c[128] = "?", n[128] = "?", l[128] = ""; IORegistryEntryGetRegistryEntryID(e, &id); IOObjectGetClass(e, c); IORegistryEntryGetNameInPlane(e, "IOService", n); if (IORegistryEntryGetLocationInPlane(e, "IOService", l)) l[0] = 0;
    u64 st = 0, t = 0; u32 busy = 0; IOServiceGetState(e, &st, &busy, &t); printf("E\t%llu\t%s\t%s\t%s\t%llu\n", id, c, n, l, st);
    for (int i = 0; i < 6; i++) { u32 it, p; int any = 0; if (IORegistryEntryGetParentIterator(e, planes[i], &it) == 0) { while ((p = IOIteratorNext(it))) { u64 pi = 0; IORegistryEntryGetRegistryEntryID(p, &pi); printf("P\t%s\t%llu\n", planes[i], pi); any = 1; IOObjectRelease(p); } IOObjectRelease(it); }
        if (any && i) { n[0] = l[0] = 0; IORegistryEntryGetNameInPlane(e, planes[i], n); if (IORegistryEntryGetLocationInPlane(e, planes[i], l)) l[0] = 0; printf("N\t%s\t%s\t%s\n", planes[i], n, l); } }
    CF d = 0; if (IORegistryEntryCreateCFProperties(e, &d, 0, 0) || !d) return; idx k = CFDictionaryGetCount(d); CF *ks = malloc(8 * k + 8), *vs = malloc(8 * k + 8); CFDictionaryGetKeysAndValues(d, ks, vs);
    for (idx i = 0; i < k; i++) { char kb[512]; cs(ks[i], kb, 512); if (!strcmp(kb, "IOKitDiagnostics")) continue; CF x = IOCFSerialize(vs[i], 0); if (!x) { printf("X\t%s\n", kb); continue; } idx z = CFDataGetLength(x); const char *b = (const char *)CFDataGetBytePtr(x); while (z && !b[z - 1]) z--; printf("V\t%s\t%ld\t", kb, z); fwrite(b, 1, z, __stdoutp); printf("\n"); CFRelease(x); }
    CFRelease(d);
}
int main(void) {
    entry(IORegistryGetRootEntry(0)); static u64 seen[65536]; int ns = 0;
    for (int i = 0; i < 6; i++) { u32 it, e; if (IORegistryCreateIterator(0, planes[i], 1, &it)) continue; while ((e = IOIteratorNext(it))) { u64 id = 0; IORegistryEntryGetRegistryEntryID(e, &id); int k = 0; while (k < ns && seen[k] != id) k++; if (k == ns && ns < 65536) { seen[ns++] = id; entry(e); } IOObjectRelease(e); } }
    char b[256], s[256], u[256]; void *open_(void); extern void *fopen(const char *, const char *); void *f = fopen("/private/var/tmp/classes", "r");
    while (f && fgets(b, 256, f)) { u64 n = strlen(b); if (n && b[n - 1] == '\n') b[n - 1] = 0; CF k = CFStringCreateWithCString(0, b, U); printf("C\t%s\t%s\t%s\n", b, cs(IOObjectCopySuperclassForClass(k), s, 256), cs(IOObjectCopyBundleIdentifierForClass(k), u, 256)); }
    fflush(__stdoutp); return 0;
}
