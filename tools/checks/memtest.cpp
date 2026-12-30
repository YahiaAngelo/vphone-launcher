// Is the platform layer's memory right (src/os.h)? The same test on Linux and Windows, without a phone: fixed cases, then random changes compared with a model of what should be there. memtest [seed] [steps]
#include "os.h"
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>
#ifdef _WIN32
#include <io.h>
#include <process.h>
#define getpid _getpid
#else
#include <unistd.h>
#define O_BINARY 0
#endif
#ifdef __linux__
constexpr bool kLinux = true;
#else
constexpr bool kLinux = false;
#endif
using u8 = uint8_t; using u64 = uint64_t; constexpr u64 P = 4096, kAt = 0x340000000, kReg = 0x500000000000, G = 1ull << 30;
static int bad; static void say(bool ok, const char *w) { printf("%-5s %s\n", ok ? "right" : "WRONG", w); fflush(stdout); bad += !ok; }
static double now() { return std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static u64 word(u64 a) { u64 v = 0; return os_peek(&v, a, 8) == 8 ? v : ~0ull; }

// A page: what is allowed, and where its bytes are: page k of a store (file, region) or our own
struct Page { bool there = false; int prot = 0; std::shared_ptr<std::vector<u64>> in; u64 k = 0; bool shared = false, copied = false; u64 own = 0, ver = 0; u64 value() const { return in && !copied ? (*in)[k] : own; } };
int main(int c, char **v) {
    const u64 seed = c > 1 ? strtoull(v[1], 0, 0) : 1, steps = c > 2 ? strtoull(v[2], 0, 0) : 20000; char b[300]; const std::string id = std::to_string(getpid());
#ifdef _WIN32
    const std::string reg = "/shm/memtest-" + id; char *t = getenv("TEMP"); const std::string dir = t ? t : ".";
#else
    const std::string reg = "/dev/shm/memtest-" + id, dir = "/tmp";
#endif
    say(os_region_open(reg.c_str(), kReg, 16 * G, false), "the shared region of 16 GB");
    const std::string fn = dir + "/memtest-" + id; int fd = open(fn.c_str(), O_RDWR | O_CREAT | O_TRUNC | O_BINARY, 0600); constexpr u64 kFile = 256; { std::vector<u64> d(kFile * P / 8); for (u64 i = 0; i < d.size(); i++) d[i] = i / 512 + 1000; if (write(fd, d.data(), d.size() * 8) != (long)(d.size() * 8)) return 2; }
    const std::string sn = fn + "s"; int sf = open(sn.c_str(), O_RDWR | O_CREAT | O_TRUNC | O_BINARY, 0600); { std::vector<char> d(5000, 7); if (write(sf, d.data(), 5000) != 5000) return 2; }

    { say(os_map(kAt, 4 * G, 3) && !word(kAt + 3 * G), "4 GB of empty memory"); *(u64 *)(kAt + 3 * G + 8) = 5; say(word(kAt + 3 * G + 8) == 5, "written in the middle");
      errno = 0; say(!os_map(kAt + G, P, 3) && errno == EEXIST, "not over what is there unless asked to"); say(os_zero(kAt + 3 * G, 16 * P) && !word(kAt + 3 * G + 8), "emptied"); say(os_unmap(kAt, 4 * G) && word(kAt) == ~0ull, "gone");
      errno = 0; say(!os_protect(kAt, P, 1) && errno == ENOMEM, "nothing to protect"); }
    { say(os_map_file(kAt, 4 * P, 3, sf, 0) && *(u8 *)(kAt + 4999) == 7 && !*(u8 *)(kAt + 5000), "a file of 5000 bytes: zeros after its end"); *(u8 *)(kAt + 5001) = 9; say(os_unmap(kAt, P) && *(u8 *)(kAt + 4999) == 7 && *(u8 *)(kAt + 5001) == 9, "cut in front, a written page stays"); os_unmap(kAt, 4 * P); }
    { const u64 a = os_map_any(5 * P, 1 << 20, 3); say(a && !(a & ((1 << 20) - 1)) && (*(u64 *)(a + 4 * P) = 1), "memory anywhere, on a whole MB"); os_unmap(a, 5 * P); }
    { *(u64 *)(kReg + 64 * P) = 11; const bool ok = os_map_region(kAt, 4 * P, 3, 64 * P, false) && os_map_region(kAt + 4 * P, 4 * P, 3, 64 * P, true); *(u64 *)kAt = 12; const bool seen = word(kReg + 64 * P) == 12 && word(kAt + 4 * P) == 12; *(u64 *)(kAt + 4 * P) = 13; say(ok && seen && word(kReg + 64 * P) == 12, "a piece of the region at another place, and a view of our own"); os_unmap(kAt, 8 * P); }
    {   // Windows maps the region in pieces of 64 MB
        const u64 seam = kReg + 5 * G; u64 w[2] = {9, 9}; say(os_peek(w, seam - 8, 16) == 16 && !w[0] && !w[1], "a look at the region where nobody was yet"); say(os_reachable(seam + G - 8 * P, 16 * P), "reachable across a seam"); lseek(fd, 0, SEEK_SET); say(read(fd, (void *)(seam + G - 8 * P), 16 * P) == (long)(16 * P) && word(seam + G - 8 * P) == 1000 && word(seam + G + 7 * P) == 1015, "the system writes across it");
        say(os_map_region(kAt, 2 * P, 3, 7 * G - P, false) && (*(u64 *)(kAt + P) = 21) && word(kReg + 7 * G) == 21, "a view across a seam"); os_unmap(kAt, 2 * P); static std::atomic<u64> *n; n = (std::atomic<u64> *)(kReg + 9 * G + 8); std::vector<std::thread> t; for (int i = 0; i < 8; i++) t.emplace_back([] { for (int k = 0; k < 10; k++) n[(u64)k << 23]++; }); for (auto &x : t) x.join(); bool ok = true; for (int k = 0; k < 10; k++) ok &= n[(u64)k << 23] == 8; say(ok, "eight threads at once where nobody was yet"); }
    {   // a large block, whose pages come when they are touched: seen from two places, one of them only to be read
        const u64 z = G / 2, at = 10 * G, two = kAt + G; bool ok = os_map_region(kAt, z, 3, at, false) && os_map_region(two, z, 1, at, false); ok &= !*(volatile u64 *)(two + 40 * P) && !word(kAt + 300 * P) && !*(volatile u64 *)(kReg + at + 900 * P); *(u64 *)(kAt + z / 2 + 8) = 31; ok &= *(u64 *)(two + z / 2 + 8) == 31 && word(two + z / 2 + 8) == 31 && word(kReg + at + z / 2 + 8) == 31;
        *(u64 *)(kReg + at + z - P) = 32; ok &= word(kAt + z - P) == 32 && *(u64 *)(two + z - P) == 32; say(ok, "a block of 512 MB seen from two places");
        lseek(fd, 0, SEEK_SET); say(os_reachable(kAt + 5000 * P, 64 * P) && read(fd, (void *)(kAt + 5000 * P), 64 * P) == (long)(64 * P) && *(u64 *)(two + 5063 * P) == 1063, "the system writes into it");
        say(os_zero(kAt, z) && !word(two + z / 2 + 8) && !*(u64 *)(two + 5063 * P) && !word(kReg + at + z - P), "emptied");
        *(u64 *)(kAt + 9 * P) = 33; ok = os_map(kAt + 8000 * P, 16 * P, 3, kOver) && !*(u64 *)(kAt + 8000 * P); *(u64 *)(kAt + 8000 * P) = 34; *(u64 *)(kAt + 9000 * P) = 35; ok &= !*(u64 *)(two + 8000 * P) && *(u64 *)(two + 9 * P) == 33 && *(u64 *)(two + 9000 * P) == 35; say(ok, "other memory in the middle of it, the rest as before");
        static u64 base; base = kAt; std::vector<std::thread> t; for (int i = 0; i < 8; i++) t.emplace_back([] { for (u64 k = 0; k < 400; k++) (*(std::atomic<u64> *)(base + (20000 + k * 16) * P))++; }); for (auto &x : t) x.join(); ok = true; for (u64 k = 0; k < 400; k++) ok &= *(u64 *)(two + (20000 + k * 16) * P) == 8; say(ok, "eight threads at once in it"); os_unmap(kAt, z); os_unmap(two, z);
        os_region_return(kReg + at, z); ok = os_map_region(kAt, z, 3, at, false); for (u64 k = 0; k < z / P; k++) ok &= !*(volatile u64 *)(kAt + k * P + (k == z / P / 2 ? 8 : 0)); say(ok, "given back and used again it is empty"); os_unmap(kAt, z); }
    { *(u64 *)(kReg + G) = 3; os_region_return(kReg + G, 64 * P); say(!*(u64 *)(kReg + G), "a part of the region given back is empty"); }
    { os_map(kAt, G, 3); say(os_reachable(kAt + 5, G / 2) && (kLinux || !os_reachable(kAt + G - 5, 10)), "reachable for a system call"); lseek(fd, 0, SEEK_SET); say(read(fd, (void *)(kAt + 3 * P), P) == (long)P && word(kAt + 3 * P) == 1000, "the system writes into it"); say(os_peek((void *)(kAt + G - 9 * P), kAt + 3 * P, 8 * P) == (long)(8 * P) && word(kAt + G - 9 * P) == 1000 && !word(kAt + G - 2 * P), "copied from there to where nothing was yet"); os_unmap(kAt, G); }
    { os_map(kAt, 16 * P, 3); os_protect(kAt + 4 * P, 4 * P, 1); OsPiece o; errno = 0; if (!os_piece(kAt, o) && errno == ENOTTY) puts("----- what lies where: not tested, this Linux is older than 6.11"); else { const bool x = os_piece(kAt + 5 * P, o) && o.at == kAt + 4 * P && o.size == 4 * P && o.prot == 1 && !o.shared; os_protect(kAt + 4 * P, 4 * P, 3); say(x && os_piece(kAt - 1, o) && o.at == kAt && o.size == 16 * P && o.prot == 3, "what lies where"); } os_unmap(kAt, 16 * P); }
    { os_map_file(kAt, 64 * P, 3, fd, 0); std::atomic<bool> stop{false}; std::atomic<u64> wrong{0}, n{0}; std::vector<std::thread> t;       // threads use both sides of a place that is changed all the time
      for (int i = 0; i < 4; i++) t.emplace_back([&, i] { volatile u64 *p = (u64 *)(kAt + (i < 2 ? i : 60 + i) * P + 64); u64 k = 0; *p = 0; while (!stop) { if (*p != k) wrong++; *p = ++k; n++; volatile u64 *m = (u64 *)(kAt + 32 * P); const u64 x = *m; if (x != 1032 && x != 1005 && x != 0) wrong++; } });
      const double q = now(); int r = 0; while (now() - q < 3e6) { switch (r++ % 3) { case 0: os_map_file(kAt + 32 * P, P, 1, fd, 5 * P, kOver); break; case 1: os_map(kAt + 32 * P, P, 1, kOver); break; case 2: os_map_file(kAt, 64 * P, 3, fd, 0, 0); os_map_file(kAt + 30 * P, 4 * P, 3, fd, 30 * P, kOver); } } stop = true; for (auto &x : t) x.join();
      snprintf(b, sizeof b, "%d changes in the middle, four threads at work around it %llu times", r, (unsigned long long)n); say(!wrong, b); os_unmap(kAt, 64 * P); }

    constexpr u64 N = 512; std::map<std::pair<void *, u64>, u64> vers; std::map<int, u64> did; auto file = std::make_shared<std::vector<u64>>(), region = std::make_shared<std::vector<u64>>(); for (u64 i = 0; i < kFile; i++) file->push_back(1000 + i), region->push_back(0); std::vector<Page> m(N); u64 r = seed * 0x9E3779B97F4A7C15ull + 1, val = 1 << 20; auto dice = [&](u64 n) { r ^= r << 13; r ^= r >> 7; r ^= r << 17; return (r >> 11) % n; };
    constexpr u64 kBase = kReg + 2 * G; auto same = [&](u64 i) { const Page &p = m[i]; u64 x[512]; const long g = os_peek(x, kAt + i * P, P); if (!p.there || !p.prot) return g == -1; if (g != (long)P) return false; if (!kLinux && p.in && !p.shared && !p.copied && p.ver != vers[{p.in.get(), p.k}]) return true; /* changed by others since: a private view may show either */ const u64 e = p.value(); return x[0] == e && x[1] == (p.in && !p.copied && p.in == file && e < 1 << 20 ? e : x[1]); };
    const double t0 = now(); u64 s = 0, wrong = 0; for (; s < steps && !wrong; s++) {
        const u64 g = dice(4) ? 4 : 1, n = std::min<u64>(g * (1 + dice(dice(4) ? 4 : 40)), N), i = dice((N - n) / g + 1) * g, off = dice((kFile - std::min(n, kFile)) / g + 1) * g; const int pr = (int[]){0, 1, 3, 3}[dice(4)], op = dice(10); bool ok = true; did[op]++; const u64 a = kAt + i * P;
        auto all = [&](auto f) { for (u64 k = i; k < i + n; k++) f(m[k], k - i); }; bool busy = false, holes = false; all([&](Page &p, u64) { busy |= p.there; holes |= !p.there; });
        switch (op) {
        case 0: ok = os_map(a, n * P, pr, kOver); all([&](Page &p, u64) { p = {true, pr}; }); break;
        case 1: ok = os_map(a, n * P, pr) == !busy; if (!busy) all([&](Page &p, u64) { p = {true, pr}; }); break;
        case 2: ok = os_map_file(a, n * P, pr, fd, off * P, kOver); all([&](Page &p, u64 k) { p = {true, pr, file, off + k}; p.ver = vers[{file.get(), p.k}]; }); break;
        case 3: ok = os_map_file(a, n * P, pr, fd, off * P, kOver | kSharedMap); all([&](Page &p, u64 k) { p = {true, pr, file, off + k, true}; }); break;
        case 4: case 5: ok = os_map_region(a, n * P, pr, kBase - kReg + off * P, op == 5); all([&](Page &p, u64 k) { p = {true, pr, region, off + k, op == 4}; p.ver = vers[{region.get(), p.k}]; }); break;
        case 6: ok = os_unmap(a, n * P); all([&](Page &p, u64) { p = {}; }); break;
        case 7: ok = os_protect(a, n * P, pr) == !holes; { bool go = true; all([&](Page &p, u64) { go &= p.there; if (go) p.prot = pr; }); } break;
        case 8: { bool can = true; all([&](Page &p, u64) { can &= p.there && p.prot == 3; }); if (can) { ok = os_zero(a, n * P); all([&](Page &p, u64) { if (p.in && p.shared) (*p.in)[p.k] = 0, vers[{p.in.get(), p.k}]++; else p.own = 0, p.copied = true; }); for (u64 k = i; k < i + n; k++) if (!same(k)) ok = false; all([&](Page &p, u64 k) { if (p.in && !p.shared) *(volatile u64 *)(a + k * P) = p.own = val++; }); break; } } [[fallthrough]];
        case 9: all([&](Page &p, u64 k) { if (!p.there || p.prot != 3) return; const u64 x = val++; if (p.in && !p.shared && !p.copied) p.copied = true; *(volatile u64 *)(a + k * P) = x; if (p.in && p.shared) (*p.in)[p.k] = x, vers[{p.in.get(), p.k}]++; else p.own = x; });
        }
        if (!ok) { printf("      step %llu: call %d gave another result (errno %d)\n", (unsigned long long)s, op, errno); wrong++; } const bool whole = s % 64 == 0 || s + 1 == steps; for (u64 k = whole ? 0 : i > 4 ? i - 4 : 0; k < (whole ? N : std::min(N, i + n + 4)); k++) if (!same(k)) { printf("      step %llu, call %d at page %llu+%llu: page %llu is wrong: %llx, not %llx (there %d, prot %d, shared %d, copied %d)\n", (unsigned long long)s, op, (unsigned long long)i, (unsigned long long)n, (unsigned long long)k, (unsigned long long)word(kAt + k * P), (unsigned long long)m[k].value(), m[k].there, m[k].prot, m[k].shared, m[k].copied); if (++wrong > 5) break; } }
    snprintf(b, sizeof b, "%llu random changes (seed %llu), compared with the model, %.1f us each", (unsigned long long)s, (unsigned long long)seed, (now() - t0) / s); say(!wrong, b);
    os_unmap(kAt, N * P); close(fd); close(sf); remove(fn.c_str()); remove(sn.c_str()); remove(reg.c_str()); printf("%s\n", bad ? "SOMETHING IS WRONG" : "all right"); return bad != 0;
}
