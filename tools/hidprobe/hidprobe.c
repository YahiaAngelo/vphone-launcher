// hidprobe [seconds]: an event system of its own, like backboardd's: lists its services and prints the events they deliver
typedef void *id; extern int printf(const char *, ...); extern int fflush(void *); extern void *dlopen(const char *, int), *dlsym(void *, const char *); extern int atoi(const char *);
extern id IOHIDEventSystemCreate(id); extern int IOHIDEventSystemOpen(id, void (*)(id, id, id, id), id, id, id); extern id IOHIDEventSystemCopyServices(id, id); extern long CFArrayGetCount(id); extern id CFArrayGetValueAtIndex(id, long); extern id IOHIDServiceGetProperty(id, id); extern id CFStringCreateWithCString(id, const char *, unsigned); extern int CFRunLoopRunInMode(id, double, int); extern id kCFRunLoopDefaultMode; extern void CFShow(id); extern unsigned IOHIDEventGetType(id); extern id CFCopyDescription(id); extern int CFStringGetCString(id, char *, long, unsigned);
extern id IOHIDEventCreateDigitizerEvent(id, unsigned long, unsigned, unsigned, unsigned, unsigned, unsigned, double, double, double, double, double, int, int, unsigned), IOHIDEventCreateDigitizerFingerEvent(id, unsigned long, unsigned, unsigned, unsigned, double, double, double, double, double, int, int, unsigned), IOHIDEventCreateKeyboardEvent(id, unsigned long, unsigned, unsigned, int, unsigned); extern void IOHIDEventAppendEvent(id, id, unsigned), IOHIDEventSetIntegerValue(id, unsigned, int), IOHIDEventSetSenderID(id, unsigned long); extern id IOHIDEventCreateDataInternal(id, id); extern const unsigned char *CFDataGetBytePtr(id); extern long CFDataGetLength(id);
static void show(const char *w, id o);
static void bytes(const char *w, id e) { id d = IOHIDEventCreateDataInternal(0, e); const unsigned char *b = CFDataGetBytePtr(d); long n = CFDataGetLength(d); printf("%s %ld:", w, n); for (long i = 0; i < n; i++) printf(i % 4 ? "%02x" : " %02x", b[i]); printf("\n"); fflush(0); }
static void sample(void) {   // the reference for the driver in src/hid.cpp
    id h = IOHIDEventCreateDigitizerEvent(0, 0x1122334455667788, 1, 1, 7, 0x23, 9, 0.25, 0.75, 0, 0.5, 0, 1, 1, 0), f = IOHIDEventCreateDigitizerFingerEvent(0, 0x1122334455667788, 1, 2, 0x23, 0.25, 0.75, 0, 0.5, 0, 1, 1, 0);
    IOHIDEventSetIntegerValue(f, (11u << 16) | 25, 1); IOHIDEventAppendEvent(h, f, 0); IOHIDEventSetIntegerValue(h, (11u << 16) | 25, 1); IOHIDEventSetIntegerValue(h, 4, 1); IOHIDEventSetIntegerValue(f, 4, 1); IOHIDEventSetSenderID(h, 0x99aabbccddeeff00); bytes("hand+finger", h); show("is", h);
    id k = IOHIDEventCreateKeyboardEvent(0, 0x1122334455667788, 7, 4, 1, 0); bytes("key", k); }
static void show(const char *w, id o) { static char b[20000] = "nothing"; if (o) { id s = CFCopyDescription(o); CFStringGetCString(s, b, sizeof b, 0x08000100); } printf("%s %s\n", w, b); fflush(0); }
static void got(id t, id r, id s, id e) { (void)t; (void)r; (void)s; show("event", e); }
int main(int argc, char **argv) {
    sample();
    id s = IOHIDEventSystemCreate(0); printf("system %s\n", s ? "made" : "MISSING"); fflush(0); int ok = IOHIDEventSystemOpen(s, got, 0, 0, 0); printf("open %d\n", ok); fflush(0);
    id a = IOHIDEventSystemCopyServices(s, 0); long n = a ? CFArrayGetCount(a) : 0; printf("%ld services\n", n); fflush(0); for (long i = 0; i < n; i++) show("service", IOHIDServiceGetProperty(CFArrayGetValueAtIndex(a, i), CFStringCreateWithCString(0, "Product", 0x08000100)));
    CFRunLoopRunInMode(kCFRunLoopDefaultMode, argc > 1 ? atoi(argv[1]) : 1, 0); printf("end\n"); return 0;
}
