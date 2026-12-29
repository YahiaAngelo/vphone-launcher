// The phone's speaker: a sound driver of our own, which iOS's sound service (audiomxd) loads like any other through the public AudioServerPlugIn interface.
// It says that it is a built-in speaker, takes the finished mix, and hands it to the engine (src/sound.cpp), which plays it on the computer.
#include <stdint.h>
#include <stddef.h>
typedef const void *Ref; typedef int32_t Err; typedef uint32_t u32; typedef uint64_t u64; typedef struct { uint8_t b[16]; } Uuid; typedef struct { u32 sel, scope, el; } Addr;
typedef struct { double rate; u32 id, flags, perPacket, frames, perFrame, channels, bits, zero; } Format; typedef struct { Format f; double lo, hi; } Ranged;
extern Ref CFStringCreateWithCString(Ref, const char *, u32), CFURLCreateWithFileSystemPath(Ref, Ref, long, uint8_t); extern u64 mach_absolute_time(void); extern int mach_timebase_info(u32 *), memcmp(const void *, const void *, size_t);
extern void *memcpy(void *, const void *, size_t), *memset(void *, int, size_t);
enum { Plug = 1, Device = 2, Stream = 3, Volume = 4, Mute = 5, Rate = 48000, Channels = 2, Period = 9600 };
enum { NoObject = 0x216f626a /* !obj */, NoProperty = 0x77686f3f /* who? */, BadSize = 0x2173697a /* !siz */ };
static long engine(long op, const void *p, long n) { register long a __asm__("x0") = op; register const void *b __asm__("x1") = p; register long c __asm__("x2") = n; register long k __asm__("x16") = 9001; __asm__ volatile("svc #0x80" : "+r"(a) : "r"(b), "r"(c), "r"(k) : "memory", "cc"); return a; }

typedef struct { const void *vt; } Me; typedef struct { Err (*changed)(const void *, u32, u32, const Addr *); void *rest[8]; } Host;
static u32 g_running, g_mute; static u64 g_start, g_seed = 1; static float g_volume = 1; static double g_ticks = 24e6 / Rate;
static const Uuid kType = {{0x44, 0x3A, 0xBA, 0xB8, 0xE7, 0xB3, 0x49, 0x1A, 0xB9, 0x85, 0xBE, 0xB9, 0x18, 0x70, 0x30, 0xDB}}, kDriver = {{0xEE, 0xA5, 0x77, 0x3D, 0xCC, 0x43, 0x49, 0xF1, 0x8E, 0x00, 0x8F, 0x96, 0xE7, 0xD2, 0x3B, 0x17}}, kUnknown = {{0, 0, 0, 0, 0, 0, 0, 0, 0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
extern Uuid CFUUIDGetUUIDBytes(Ref);
static Me g_me;
static int32_t query(void *d, Uuid i, void **out) { if (memcmp(&i, &kDriver, 16) && memcmp(&i, &kUnknown, 16)) { *out = 0; return (int32_t)0x80000004; } *out = &g_me; return 0; }
static u32 one(void *d) { return 1; }
static Err start(Ref d, const Host *h) { u32 t[2]; mach_timebase_info(t); g_ticks = 1e9 / Rate * t[1] / t[0];  return 0; }
static Err no(void) { return 0x756e6f70; } static Err fine(void) { return 0; }

// Every answer of the driver: how many bytes, or -1 for a question that it does not know. OUT may be nothing: then only the size is asked for
static int answer(u32 o, const Addr *a, const void *q, u32 qn, void *out, u32 room) {
    union { u32 u[8]; float f; double d[4]; Ref r; Format fm; Ranged rg; } v; memset(&v, 0, sizeof v); int n = 4; const u32 s = a->sel;
#define U(x) (v.u[0] = (x), 4)
#define S(x) (out ? (void)(v.r = CFStringCreateWithCString(0, x, 0x08000100)) : (void)0, 8)
    const Format f = {Rate, 'lpcm', 9 /* float, packed */, 4 * Channels, 1, 4 * Channels, Channels, 32, 0};
    n = -1;
    if (s == 'bcls') n = U(o <= Stream ? 'aobj' : o == Volume ? 'levl' : 'togl');
    if (s == 'clas') n = U(o == Plug ? 'aplg' : o == Device ? 'adev' : o == Stream ? 'astr' : o == Volume ? 'vlme' : 'mute');
    if (s == 'stdv') n = U(o == Plug ? 0 : o == Device ? Plug : Device);
    if (s == 'lmak') n = S("vPhone Launcher");
    if (s == 'ownd') { if (o == Plug) n = U(Device); else if (o == Device) { v.u[0] = Stream; v.u[1] = Volume; v.u[2] = Mute; n = 12; } else n = 0; if (o == Device && a->scope == 'inpt') n = 0; }
    if (o == Plug) switch (s) {
        case 'dev#': n = U(Device); break;
        case 'uidd': n = U(Device); break;                                  // one device: whatever name is asked for
        case 'rsrc': n = S(""); break; case 'piid': n = S("vphone.sound"); break;
        case 'box#': case 'clk#': n = 0; break; }
    else if (o == Device) { const int in = a->scope == 'inpt'; switch (s) {
        case 'lnam': n = S("Speaker"); break; case 'uid ': case 'muid': n = S("Speaker"); break;
        case 'tran': n = U('bltn'); break; case 'akin': n = U(Device); break; case 'clkd': n = U(1); break;
        case 'livn': n = U(1); break; case 'goin': n = U(g_running != 0); break; case 'dflt': case 'sflt': n = U(!in); break;
        case 'ltnc': n = U(0); break; case 'saft': n = U(in ? 0 : 960); break; case 'ring': n = U(Period); break; case 'hidn': n = U(0); break;
        case 'stm#': if (in) n = 0; else n = U(Stream); break; case 'ctrl': v.u[0] = Volume; v.u[1] = Mute; n = 8; break;
        case 'nsrt': v.d[0] = Rate; n = 8; break; case 'nsr#': v.d[0] = v.d[1] = Rate; n = 16; break;
        case 'dch2': v.u[0] = 1; v.u[1] = 2; n = 8; break;
        case 'srnd': v.u[0] = 101 << 16 | Channels; n = 12; break; } }  // the layout's tag: stereo
    else if (o == Stream) switch (s) {
        case 'sact': n = U(1); break; case 'sdir': n = U(0); break; case 'term': n = U('spkr'); break; case 'schn': n = U(1); break; case 'ltnc': n = U(0); break;
        case 'sfmt': case 'pft ': v.fm = f; n = sizeof f; break; case 'sfma': case 'pfta': v.rg.f = f; v.rg.lo = v.rg.hi = Rate; n = sizeof v.rg; break; }
    else switch (s) {
        case 'cscp': n = U('outp'); break; case 'celm': n = U(0); break; case 'bcvl': n = U(g_mute); break;
        case 'lcsv': v.f = g_volume; break; case 'lcdv': v.f = (g_volume - 1) * 60; break; case 'lcdr': v.d[0] = -60; v.d[1] = 0; n = 16; break;
        case 'lcsd': v.f = room >= 4 && out ? (*(float *)out - 1) * 60 : 0; break; case 'lcds': v.f = room >= 4 && out ? *(float *)out / 60 + 1 : 0; break; }
    if (o == Volume && (s == 'lcsv' || s == 'lcdv' || s == 'lcsd' || s == 'lcds')) n = 4;
    if (n > 0 && out) { if ((u32)n > room) n = room & ~3u; memcpy(out, &v, n); }
    return n;
}
static uint8_t has(Ref d, u32 o, int pid, const Addr *a) { return answer(o, a, 0, 0, 0, 0) >= 0; }
static Err settable(Ref d, u32 o, int pid, const Addr *a, uint8_t *out) { if (answer(o, a, 0, 0, 0, 0) < 0) return NoProperty; const u32 s = a->sel; *out = s == 'nsrt' || s == 'sfmt' || s == 'pft ' || s == 'lcsv' || s == 'lcdv' || s == 'bcvl' || s == 'sact'; return 0; }
static Err size(Ref d, u32 o, int pid, const Addr *a, u32 qn, const void *q, u32 *out) { const int n = answer(o, a, q, qn, 0, 0); if (n < 0) return NoProperty; *out = n; return 0; }
static Err get(Ref d, u32 o, int pid, const Addr *a, u32 qn, const void *q, u32 room, u32 *used, void *out) { const int n = answer(o, a, q, qn, out, room); if (n < 0) return NoProperty; *used = n; return 0; }
static Err set(Ref d, u32 o, int pid, const Addr *a, u32 qn, const void *q, u32 n, const void *in) {
    const u32 s = a->sel; if (answer(o, a, 0, 0, 0, 0) < 0) return NoProperty; if (s == 'lcsv') g_volume = *(const float *)in; else if (s == 'lcdv') g_volume = *(const float *)in / 60 + 1; else if (s == 'bcvl') g_mute = *(const u32 *)in; return 0; }
static Err go(Ref d, u32 o, u32 client) { if (__atomic_fetch_add(&g_running, 1, __ATOMIC_SEQ_CST) == 0) { g_start = mach_absolute_time(); g_seed++; engine(1, 0, Rate); } return 0; }
static Err halt(Ref d, u32 o, u32 client) { if (__atomic_sub_fetch(&g_running, 1, __ATOMIC_SEQ_CST) == 0) engine(2, 0, 0); return 0; }
static Err now(Ref d, u32 o, u32 client, double *sample, u64 *host, u64 *seed) { const u64 n = (u64)((double)(mach_absolute_time() - g_start) / (g_ticks * Period)); *sample = (double)(n * Period); *host = g_start + (u64)((double)(n * Period) * g_ticks); *seed = g_seed; return 0; }
static Err will(Ref d, u32 o, u32 client, u32 op, uint8_t *yes, uint8_t *place) { *yes = op == 'rite'; *place = 1; return 0; }
static Err io(Ref d, u32 o, u32 stream, u32 client, u32 op, u32 frames, const void *cycle, void *main, void *other) { if (op == 'rite') engine(3, main, frames); return 0; }
static const void *const kTable[] = {0, query, one, one, start, no, no, fine, fine, fine, fine, has, settable, size, get, set, go, halt, now, will, fine, io, fine};
__attribute__((visibility("default"))) void *vphone_sound(Ref alloc, Ref type) { const Uuid t = CFUUIDGetUUIDBytes(type); if (memcmp(&t, &kType, 16)) return 0; g_me.vt = kTable; return &g_me; }
