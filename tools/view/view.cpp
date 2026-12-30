// view: small commands for a phone that runs, which the `ios` command uses. (The app, app/, is the window.)
// view FILE.ppm: a picture of what the display shows.
// view touch X Y [X2 Y2 [MS]]: a tap or a drag, in parts of the screen from 0 to 1. view key PAGE USAGE: a key (12 0x40 is Home).
// view logs [NAME,NAME+]: whose system log messages go to run.log from now on (+: its libraries' too; nothing: nobody's).
// Only on Windows, where a phone's programs and sockets are not the system's: view ps: its programs, with their paths. view in NAME PROGRAM [ARGUMENTS]: starts a program inside the phone with the services and the user of
// its program NAME, and ends with its code (or 20 seconds later, 124). view relay SOCKET: standard input and output for a socket of the phone's. view link TARGET PATH: a link as the phone's disk has them. view links PATH: where one leads. view join PROCESS TABLE: a debugger wants to join it.
// view copy FROM TO [open|say] and view erase FOLDER, view case FOLDER: a phone's files (tools/windows/disk.cpp).
// Looks at the phone whose folder IOSRUN_DEVICE names (or IOSRUN_SHM: a shared region).
#include "../../src/ipc.h"
#include "../../src/screen.h"
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <string>
// ---- fingers and keys, straight to the input drivers (src/hid.cpp) ---------------------------------------------------------
#ifdef _WIN32
int disk_copy(const char *from, const char *to, bool open, bool say); int disk_erase(const char *at); int disk_case(const char *at);   // disk.cpp
int inside(const char *boot, int c, char **v); void outside_wake(const char *boot, uint64_t at);   // inside.cpp
static std::string newest(); static void wake(uint32_t *w) { outside_wake(newest().c_str(), (uint64_t)w); }
static void lock() {} static void unlock() {}        // not from outside: whoever waits for the lock sleeps in the phone's own list, which this program does not serve
#else
#include <linux/futex.h>
#include <sys/syscall.h>
static void wake(uint32_t *w) { syscall(SYS_futex, w, FUTEX_WAKE, 0x7fffffff, nullptr, nullptr, 0); }
static void lock() { if (pthread_mutex_lock(&SH->lock) == EOWNERDEAD) pthread_mutex_consistent(&SH->lock); } static void unlock() { pthread_mutex_unlock(&SH->lock); }
#endif
#include <time.h>
static void put(uint32_t kind, uint32_t a, uint32_t b, uint32_t flags, float x, float y) {
    Input *in = SH->input; if (!in) return; timespec t; clock_gettime(CLOCK_MONOTONIC, &t); const uint32_t w = in->wr; in->ev[w % Input::N] = {t.tv_sec * 24000000ull + t.tv_nsec * 24ull / 1000, kind, a, b, flags, x, y};
    __atomic_store_n(&in->wr, w + 1, 5); wake(&in->wr); }
static void near() { __atomic_add_fetch(&SH->near, 1, 5); }              // the pointer moves over the window: a touch may follow
static float unit(float v) { return v < 0 ? 0 : v > 0.9999f ? 0.9999f : v; }
static int edge_of(float x, float y) { return y > 0.965 ? 2 : y < 0.02 ? 1 : x < 0.02 ? 8 : x > 0.98 ? 4 : 0; }
static void finger(uint32_t phase, float x, float y, int edge) { put(1, phase, 0, edge, unit(x), unit(y)); }
static void key(uint32_t page, uint32_t usage, bool down) { put(2, page << 16 | usage, down, 0, 0, 0); }
static std::string newest() {                                         // the shared region of the phone's boot, if one runs
    if (const char *e = getenv("IOSRUN_SHM")) return e; const char *d = getenv("IOSRUN_DEVICE"); const char *h = getenv("HOME"); std::string p = d ? d : std::string(h ? h : "") + "/ios-native/devices/duo", r;
    if (FILE *f = fopen((p + "/boot").c_str(), "r")) { char b[200] = ""; if (fgets(b, sizeof b, f)) r = std::string(b, strcspn(b, "\n")); fclose(f); } return r.empty()
#ifndef _WIN32
        || access(r.c_str(), F_OK)
#endif
        ? std::string() : r; }
static std::string g_at; static Screen *g_screen; static size_t g_len;
#ifdef _WIN32
static Screen *look() {
    if (g_len) return g_screen; g_at = newest(); if (g_at.empty() || !os_region_open(g_at.c_str(), kShared, kSharedSize, true)) return nullptr; g_len = kSharedSize;
    Screen *s = SH->screen; return g_screen = s && s->magic == kScreenMagic ? s : nullptr; }
void posix_outside(int root); bool posix_signal_from_outside(int win, u64 table, int s);
static int relay(const char *to) {
    if (const std::string b = newest(); b.empty()) return 1; else posix_outside(atoi(b.c_str() + b.rfind('-') + 1));
    const int s = socket(AF_UNIX, SOCK_STREAM, 0); sockaddr_un a{AF_UNIX, {}}; snprintf(a.sun_path, sizeof a.sun_path, "%s", to); if (s < 0 || connect(s, (sockaddr *)&a, sizeof a)) { perror(to); return 1; }
    pthread_t t; pthread_create(&t, nullptr, [](void *p) -> void * { static char b[65536]; for (ssize_t n; (n = read(0, b, sizeof b)) > 0;) for (ssize_t k = 0, m; k < n; k += m) if ((m = send((int)(intptr_t)p, b + k, n - k, 0)) <= 0) return nullptr; return nullptr; }, (void *)(intptr_t)s);
    static char b[65536]; for (ssize_t n; (n = recv(s, b, sizeof b, 0)) > 0;) for (ssize_t k = 0, m; k < n; k += m) if ((m = write(1, b + k, n - k)) <= 0) return 1; return 0; }
#else
static Screen *look() {
    std::string p = newest(); if (p.empty()) return g_screen; if (p != g_at) { if (g_len) munmap((void *)kShared, g_len); g_len = 0; g_screen = nullptr; int f = open(p.c_str(), O_RDWR | O_CLOEXEC); struct stat s; if (f < 0) return nullptr; if (fstat(f, &s) || !s.st_size || mmap((void *)kShared, s.st_size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED_NOREPLACE | MAP_NORESERVE, f, 0) == MAP_FAILED) { close(f); return nullptr; } close(f); g_len = s.st_size; g_at = p; }
    Screen *s = SH->screen; return g_screen = s && s->magic == kScreenMagic ? s : nullptr; }
#endif
int main(int c, char **v) {
#ifdef _WIN32
    if (c > 2 && !strcmp(v[1], "relay")) return relay(v[2]);
    if (c > 3 && !strcmp(v[1], "join")) return !posix_signal_from_outside(atoi(v[2]), strtoull(v[3], nullptr, 16), SIGRTMIN + 10);      // PROCESS TABLE: a running program lets a debugger in (src/debug.cpp)
    if (c > 3 && !strcmp(v[1], "link")) { const std::string n = std::string(v[3]) + ".new"; unlink(n.c_str()); if (symlink(v[2], n.c_str()) || rename(n.c_str(), v[3])) { perror(v[3]); return 1; } return 0; }
    if (c > 3 && !strcmp(v[1], "copy")) return disk_copy(v[2], v[3], c > 4 && !strcmp(v[4], "open"), c > 4 && !strcmp(v[4], "say")); if (c > 2 && !strcmp(v[1], "erase")) return disk_erase(v[2]); if (c > 2 && !strcmp(v[1], "case")) return disk_case(v[2]);
    if (c > 2 && !strcmp(v[1], "links")) { char b[4096]; const ssize_t n = readlink(v[2], b, sizeof b); if (n < 0) return 1; printf("%.*s\n", (int)n, b); return 0; }
    if (c > 1 && !strcmp(v[1], "ps")) { if (look(); !g_len) { fprintf(stderr, "no phone runs there\n"); return 1; } for (auto &[p, s] : *SH->spaces) if (!s->dead) printf("%d %s %s\n", p, s->name, s->path); return 0; }
    if (c > 3 && !strcmp(v[1], "in")) { const std::string b = newest(); if (b.empty()) { fprintf(stderr, "no phone runs there\n"); return 1; } return inside(b.c_str(), c - 2, v + 2); }
#endif
    if (c > 3 && !strcmp(v[1], "key")) { if (look(); !g_len || !SH->input) { fprintf(stderr, "no boot that takes input\n"); return 1; } const int p = strtol(v[2], 0, 0), u = strtol(v[3], 0, 0); key(p, u, true); usleep(60000); key(p, u, false); return 0; }
    if (c > 3 && !strcmp(v[1], "debug")) { if (look(); !g_len) { fprintf(stderr, "no boot\n"); return 1; } snprintf(SH->debugsock, sizeof SH->debugsock, "%s", v[3]); snprintf(SH->debug, sizeof SH->debug, "%s", v[2]); return 0; }     // the next program of that name waits for a debugger there
    if (c > 2 && !strcmp(v[1], "memory")) { if (look(); !g_len) { fprintf(stderr, "no boot\n"); return 1; } lock(); SH->memlevel = atoi(v[2]); SH->memseq++; for (auto &[p, s] : *SH->spaces) if (!s->dead) { s->evseq++; wake(&s->evseq); } unlock(); return 0; }
    if (c > 1 && !strcmp(v[1], "near")) { if (look(); g_len) near(); return !g_len; }                 // as if the pointer moved over the window
    if (c > 1 && !strcmp(v[1], "logs")) { if (look(); !g_len) { fprintf(stderr, "no boot\n"); return 1; } snprintf(SH->logs, sizeof SH->logs, "%s", c > 2 ? v[2] : ""); __atomic_add_fetch(&SH->logsv, 1, __ATOMIC_RELEASE); return 0; }
    if (c > 3 && !strcmp(v[1], "touch")) { if (look(); !g_len || !SH->input) { fprintf(stderr, "no boot that takes input\n"); return 1; } const float x = atof(v[2]), y = atof(v[3]); const bool drag = c > 5; const float x2 = drag ? atof(v[4]) : x, y2 = drag ? atof(v[5]) : y; const int ms = c > 6 ? atoi(v[6]) : drag ? 250 : 60, n = drag ? ms / 8 : 1, e = drag ? edge_of(x, y) : 0;
        finger(0, x, y, e); for (int i = 1; i <= n; i++) { usleep(ms * 1000 / n); if (drag) finger(1, x + (x2 - x) * i / n, y + (y2 - y) * i / n, e); } finger(2, x2, y2, e); return 0; }
    if (c > 1) { for (int i = 0; i < 100; i++, usleep(50000)) if (Screen *s = look(); s && s->seq) { const uint8_t *p = (uint8_t *)s->px[s->slot]; FILE *f = fopen(v[1], "wb"); fprintf(f, "P6\n%u %u\n255\n", s->w, s->h); for (uint32_t y = 0; y < s->h; y++) for (uint32_t x = 0; x < s->w; x++) { const uint8_t *q = p + y * (size_t)s->stride + x * 4; fputc(q[2], f); fputc(q[1], f); fputc(q[0], f); } fclose(f); printf("frame %lu, %u x %u\n", s->seq, s->w, s->h); return 0; } puts("no picture"); return 1; }
    fprintf(stderr, "view FILE.ppm | touch X Y [X2 Y2 [MS]] | key PAGE USAGE | logs [NAMES] | debug NAME SOCKET | memory LEVEL | near\n"); return 64;
}
