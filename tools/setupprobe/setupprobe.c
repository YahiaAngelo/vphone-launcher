// setupprobe: asks iOS each question that decides whether Setup runs (SetupAssistant, BYSetupAssistantNeedsToRun). Run it inside a boot.
typedef unsigned long u64; typedef void *id;
extern int printf(const char *, ...); extern void *dlopen(const char *, int); extern void *dlsym(void *, const char *); extern int setvbuf(void *, char *, int, u64); extern int getuid(void); extern int setuid(int); extern int setenv(const char *, const char *, int); extern int fflush(void *);
static id (*cls)(const char *); static void *(*sel)(const char *); static void *send;
static id get(id o, const char *s) { return ((id(*)(id, void *))send)(o, sel(s)); }
static int yes(id o, const char *s) { return o ? ((int (*)(id, void *))send)(o, sel(s)) & 1 : -1; }
int main(int argc, char **argv) {
    if (argc > 1) printf("setuid %d\n", setuid(501));
    void *rt = dlopen("/usr/lib/libobjc.A.dylib", 2); cls = dlsym(rt, "objc_getClass"); sel = dlsym(rt, "sel_registerName"); send = dlsym(rt, "objc_msgSend");
    void *sa = dlopen("/System/Library/PrivateFrameworks/SetupAssistant.framework/SetupAssistant", 2); dlopen("/System/Library/PrivateFrameworks/ManagedConfiguration.framework/ManagedConfiguration", 2); dlopen("/System/Library/PrivateFrameworks/UserManagement.framework/UserManagement", 2);
    printf("uid %d, SetupAssistant %s\n", getuid(), sa ? "loaded" : "MISSING"); fflush(0);
    int (*need)(void) = dlsym(sa, "BYSetupAssistantNeedsToRun"), (*done)(void) = dlsym(sa, "BYSetupAssistantHasCompletedInitialRun");
    id mc = get(cls("MCProfileConnection"), "sharedConnection"); printf("ManagedConfiguration shouldShowSetupAssistant %d\n", yes(mc, "shouldShowSetupAssistant")); fflush(0);
    id b = get(cls("BYManagedAppleIDBootstrap"), "sharedManager"); printf("multi-user %d, login user %d, password change %d\n", yes(cls("BYManagedAppleIDBootstrap"), "isMultiUser"), yes(b, "isLoginUser"), yes(b, "passwordChangeFlowNeedsToRun")); fflush(0);
    void *cf = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", 2); id (*str)(id, const char *, unsigned) = dlsym(cf, "CFStringCreateWithCString"); id (*val)(id, id) = dlsym(cf, "CFPreferencesCopyAppValue"); void (*show)(id) = dlsym(cf, "CFShow");
    const char *keys[] = {"SetupDone", "SetupFinishedAllSteps", "SetupVersion", "UserChoseLanguage"}; for (int i = 0; i < 4; i++) { id v = val(str(0, keys[i], 0x08000100), str(0, "com.apple.purplebuddy", 0x08000100)); printf("%s: %s\n", keys[i], v ? ((char *(*)(id, void *))send)(get(v, "description"), sel("UTF8String")) : "nothing"); fflush(0); }
    int (*flag)(u64, u64) = (void *)0x1ca62c34c, (*number)(u64) = (void *)0x1ca62d020;   // iOS 27.1 (24A94425): its own helpers, with its own strings
    printf("SetupDone as it reads it %d, SetupVersion %d\n", flag(0x1ee4f11c8, 0x1ee4f0228) & 1, number(0x1ee4f1208)); fflush(0);
    static const struct { const char *n; u64 k; } mini[] = {{"keychain", 0x1ee4f1248}, {"mesa", 0x1ee4f1268}, {"payment", 0x1ee4f1288}, {"diagnostics", 0x1ee4f12a8}}; for (int i = 0; i < 4; i++) printf("mini setup %s %d\n", mini[i].n, flag(mini[i].k, 0x1ee4f11e8) & 1); fflush(0);
    int (*inner)(void) = (void *)0x1ca62b1e0; printf("inner answer %d\n", inner() & 1); fflush(0);
    printf("completed initial run %d\n", done ? done() & 1 : -1); fflush(0); printf("needs to run %d\n", need ? need() & 1 : -1); fflush(0); return 0;
}
