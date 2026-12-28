// netprobe [HOST]: how far the phone's internet goes: a plain connection, name lookup, the interface list, Apple's reachability, and NSURLSession
typedef void *S; typedef unsigned char u8; typedef unsigned u32; typedef unsigned long u64;
int printf(const char *, ...); void *dlopen(const char *, int); void *dlsym(void *, const char *); int socket(int, int, int); int connect(int, void *, u32); long write(int, const void *, u64); long read(int, void *, u64); int close(int); int *__error(void); int sprintf(char *, const char *, ...); int usleep(u32); void *memset(void *, int, u64);
int getaddrinfo(const char *, const char *, const void *, void *); const char *gai_strerror(int); int getifaddrs(void *); u64 clock_gettime_nsec_np(int); u32 inet_addr(const char *); u32 if_nametoindex(const char *); int fflush(void *);
typedef struct AI { int flags, family, type, proto; u32 len; char *canon; u8 *addr; struct AI *next; } AI; typedef struct IA { struct IA *next; char *name; u32 flags; u8 *addr, *mask, *dst; void *data; } IA;
static u64 t0; static int ms(void) { return (clock_gettime_nsec_np(8) - t0) / 1000000; } static void go(void) { fflush(0); t0 = clock_gettime_nsec_np(8); }
static volatile int done; static S (*cls)(const char *), (*sl)(const char *); static void *f;
#define M0(x, s) ((u64 (*)(u64, S))f)((u64)(x), sl(s))
#define M1(x, s, a) ((u64 (*)(u64, S, u64))f)((u64)(x), sl(s), (u64)(a))
#define TXT(x) ((x) ? (char *)M0(M0(x, "description"), "UTF8String") : "nothing")
struct Block { void *isa; int flags, reserved; void *call; void *desc; }; static struct { u64 r, size; } bdesc = {0, sizeof(struct Block)};
static void answer(void *b, u64 data, u64 resp, u64 err) { printf("NSURLSession: status %d, %d bytes, error %.300s (%d ms)\n", resp ? (int)M0(resp, "statusCode") : 0, data ? (int)M0(data, "length") : 0, TXT(err), ms()); done = 1; }
int main(int c, char **v) {
    const char *host = c > 1 ? v[1] : "example.com"; go();
    { u8 a[16] = {16, 2, 0, 53}; *(u32 *)(a + 4) = inet_addr("1.1.1.1"); int s = socket(2, 1, 0), r = connect(s, a, 16); printf("plain connection to 1.1.1.1: %s (error %d, %d ms)\n", r ? "failed" : "works", r ? *__error() : 0, ms()); close(s); } go();
    { IA *l = 0; int r = getifaddrs(&l); printf("interfaces (%d):", r); for (; l; l = l->next) if (l->addr && l->addr[1] == 2) printf(" %s %d.%d.%d.%d flags %x index %u", l->name, l->addr[4], l->addr[5], l->addr[6], l->addr[7], l->flags, if_nametoindex(l->name)); printf("\n"); } go();
    { AI *l = 0; int r = getaddrinfo(host, "80", 0, &l); printf("name lookup of %s: %s", host, r ? gai_strerror(r) : "works"); if (l && l->family == 2) printf(" %d.%d.%d.%d", l->addr[4], l->addr[5], l->addr[6], l->addr[7]); printf(" (%d ms)\n", ms()); } go();
    void *sc = dlopen("/System/Library/Frameworks/SystemConfiguration.framework/SystemConfiguration", 1), *o = dlopen("/usr/lib/libobjc.A.dylib", 1); dlopen("/System/Library/Frameworks/Foundation.framework/Foundation", 1); dlopen("/System/Library/Frameworks/CFNetwork.framework/CFNetwork", 1); cls = dlsym(o, "objc_getClass"); sl = dlsym(o, "sel_registerName"); f = dlsym(o, "objc_msgSend");
    { void *(*mk)(void *, const char *) = dlsym(sc, "SCNetworkReachabilityCreateWithName"); int (*fl)(void *, u32 *) = dlsym(sc, "SCNetworkReachabilityGetFlags"); u32 x = 0; int ok = fl(mk(0, host), &x); printf("reachability: ok %d, flags %x (2 = reachable) (%d ms)\n", ok, x, ms()); } go();
    char url[300]; sprintf(url, "https://%s/", host); struct Block b = {dlsym(dlopen("/usr/lib/libSystem.B.dylib", 1), "_NSConcreteGlobalBlock"), 1 << 28, 0, (void *)answer, &bdesc};
    u64 u = M1(cls("NSURL"), "URLWithString:", M1(cls("NSString"), "stringWithUTF8String:", url)), t = ((u64 (*)(u64, S, u64, void *))f)(M0(cls("NSURLSession"), "sharedSession"), sl("dataTaskWithURL:completionHandler:"), u, &b); M0(t, "resume");
    for (int i = 0; i < 100 && !done; i++) usleep(100000); if (!done) printf("NSURLSession: no answer in 10 s\n"); return 0;
}
