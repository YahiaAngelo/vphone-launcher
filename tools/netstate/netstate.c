// netstate [set]: prints what configd knows about the network.
extern int printf(const char *, ...);
extern void *dlopen(const char *, int), *dlsym(void *, const char *);
typedef const void *R; typedef const struct __CFString *S;
extern R CFArrayCreate(R, R *, long, void *), CFStringCreateWithCString(R, const char *, unsigned); extern void CFShow(R); extern char kCFTypeArrayCallBacks[];
#define T(x) CFStringCreateWithCString(0, x, 0x8000100)
int main(void) { void *h = dlopen("/System/Library/Frameworks/SystemConfiguration.framework/SystemConfiguration", 2);
    R (*make)(R, R, void *, void *) = dlsym(h, "SCDynamicStoreCreate"), (*all)(R, R, R) = dlsym(h, "SCDynamicStoreCopyMultiple"); int (*err)(void) = dlsym(h, "SCError"); R s = make(0, T("netstate"), 0, 0); if (!s) { printf("no store: %d\n", err()); return 1; }
    R p[1] = {T(".*Network.*")}; R a = CFArrayCreate(0, p, 1, kCFTypeArrayCallBacks); R d = all(s, 0, a); if (d) CFShow(d); else printf("nothing: %d\n", err()); return 0; }
