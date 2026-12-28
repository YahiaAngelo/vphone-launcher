// fjcvtzs against the rule written out in integers: every exponent, both signs, edge fractions and a random run.
extern int printf(const char *, ...); typedef unsigned long u64; typedef unsigned u32;
static u32 cpu(u64 b, u32 *eq) { u32 w, z; __asm__ volatile("fmov d0, %2\n.inst 0x1e7e0000\nmov %w0, w0\ncset %w1, eq" : "=r"(w), "=r"(z) : "r"(b) : "x0", "d0", "cc"); *eq = z; return w; }
static u32 rule(u64 b, u32 *eq) {
    int e = (int)(b >> 52 & 2047) - 1075, neg = b >> 63; u64 m = (b & 0xfffffffffffffull) | 1ull << 52, v; int lost = 0; *eq = 0;
    if ((b & 0x7fffffffffffffffull) == 0) { *eq = !neg; return 0; } if (e == 2047 - 1075 || e < -1074) return 0;
    if (e >= 0) { v = e > 63 ? 0 : m << e; lost = e > 10; } else { int s = -e; v = s > 63 ? 0 : m >> s; lost = s > 63 || (m & ((1ull << s) - 1)); }
    if (!lost) *eq = neg ? v <= 0x80000000ull : v <= 0x7fffffffull; return neg ? (u32)(0 - v) : (u32)v; }
int main(void) { u64 n = 0, bad = 0, r = 88172645463325252ull; u64 f[] = {0, 1, 1ull << 51, (1ull << 52) - 1, 0x8000000000000ull >> 20, 0xfffff00000000ull, 0xffffffe000000ull, 0xffffffc000000ull};
    for (int t = 0; t < 2; t++) for (u64 k = 0; k < (t ? 200000 : 2 * 2048 * 8); k++) { u64 b; if (t) { r ^= r << 13; r ^= r >> 7; r ^= r << 17; b = (r & ~(0x7ffull << 52)) | (u64)(1015 + r % 80) << 52; if (r & 64) b &= ~0ull << (r >> 8 & 51); } else b = (k & 1) << 63 | (k >> 1 & 2047) << 52 | f[k >> 12];
        u32 a, c, x = cpu(b, &a), y = rule(b, &c); n++; if (x != y || a != c) if (bad++ < 8) printf("  %016lx: %08x %u, should be %08x %u\n", b, x, a, y, c); }
    printf("fjcvtzs: %lu checked, %lu wrong\n", n, bad); return bad != 0; }
