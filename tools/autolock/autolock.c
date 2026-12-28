// autolock [SECONDS]: tells iOS when to lock by itself, as Settings does (ManagedConfiguration, "maxInactivity"); without a number: never.
// `ios set auto-lock` runs it inside a boot. After a change: tools/build.sh autolock, and copy build/autolock/autolock here. It needs the two profiled entitlements (tools/autolock/ent.plist).
typedef void *id; extern int printf(const char *, ...), atoi(const char *); extern int usleep(unsigned); extern void *dlopen(const char *, int), *dlsym(void *, const char *);
int main(int argc, char **argv) {
    const int want = argc > 1 ? atoi(argv[1]) : 0x7fffffff; void *rt = dlopen("/usr/lib/libobjc.A.dylib", 2); id (*cls)(const char *) = dlsym(rt, "objc_getClass"); void *(*sel)(const char *) = dlsym(rt, "sel_registerName"); void *send = dlsym(rt, "objc_msgSend");
    dlopen("/System/Library/PrivateFrameworks/ManagedConfiguration.framework/ManagedConfiguration", 2); void *cf = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", 2); id (*str)(id, const char *, unsigned) = dlsym(cf, "CFStringCreateWithCString"); id (*num)(id, long, const void *) = dlsym(cf, "CFNumberCreate"); int (*val)(id, long, void *) = dlsym(cf, "CFNumberGetValue");
    id c = ((id(*)(id, void *))send)(cls("MCProfileConnection"), sel("sharedConnection")), key = str(0, "maxInactivity", 0x08000100); ((void (*)(id, void *, id, id))send)(c, sel("setValue:forSetting:"), num(0, 3, &want), key);
    int now = 0; for (int i = 0; i < 40 && now != want; i++) { usleep(100000); id v = ((id(*)(id, void *, id))send)(c, sel("effectiveValueForSetting:"), key); if (v) val(v, 3, &now); } printf("auto-lock: %d s%s\n", now, now == want ? "" : " (NOT CHANGED)"); return now != want;
}
