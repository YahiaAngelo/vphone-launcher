// modeprobe: the framebuffer driver's answers to the calls backboardd makes for the display's mode. Run on the phone for the truth.
typedef unsigned char u8; typedef unsigned int u32; typedef unsigned long long u64; typedef const void *CF;
int printf(const char *, ...); void *memset(void *, int, u64); extern u32 mach_task_self_;
u32 IOServiceGetMatchingService(u32, CF, CF); CF IOServiceMatching(const char *); int IOServiceOpen(u32, u32, u32, u32 *); int IOConnectCallMethod(u32, u32, const u64 *, u32, const void *, u64, u64 *, u32 *, void *, u64 *);
static u32 c; static u8 b[4096];
static void call(u32 sel, u32 ni, u64 a, u64 d, u32 no, u64 cap) { u64 in[4] = {a, d, 0, 0}, out[8] = {0}; u32 n = no; u64 z = cap; memset(b, 0, sizeof b); int r = IOConnectCallMethod(c, sel, in, ni, 0, 0, no ? out : 0, no ? &n : 0, cap ? b : 0, cap ? &z : 0);
    printf("%#x(%llu %llu) want %u %llu: %#x, %u:", sel, a, d, no, cap, r, no ? n : 0); for (u32 i = 0; i < no && i < n && !r; i++) printf(" %#llx", out[i]); if (cap && !r) { printf(" bytes %llu:", z); for (u64 i = 0; i < z && i < 512; i += 4) printf(" %x", *(u32 *)(b + i)); } printf("\n"); }
int main(void) { int r = IOServiceOpen(IOServiceGetMatchingService(0, IOServiceMatching("AppleParavirtDisplay"), 0), mach_task_self_, 0, &c); printf("open %#x\n", r); if (r) return 1;
    for (u64 i = 0; i < 4; i++) call(0x4a, 1, i, 0, 2, 64); call(0x4f, 2, 0x41, 0, 0, 44); call(0x4f, 2, 0x40, 0, 0, 44); call(0x4f, 2, 0x41, 1, 0, 44); call(0xf, 2, 0, 0x10, 1, 0); call(0xf, 2, 0, 0, 1, 0); call(0x52, 0, 0, 0, 1, 0); call(0x12, 0, 0, 0, 1, 0); call(0x39, 0, 0, 0, 1, 0); call(0x19, 0, 0, 0, 1, 0); call(0x50, 0, 0, 0, 1, 0); call(0x43, 0, 0, 0, 1, 0); call(0x5b, 0, 0, 0, 1, 0); return 0; }
