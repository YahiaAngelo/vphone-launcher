// Is waiting between processes right (src/os.h)? The same test on Linux and Windows, without a phone: tools/windows/linuxcheck.sh and tools/windows/build.sh run it.
#include "os.h"
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>
using a32 = std::atomic<uint32_t>; using Fn = void (*)();
struct Shm { OsLock l; alignas(64) a32 ping; alignas(64) a32 pong; alignas(64) a32 tokens, late, bell, stop, ready, gate; uint64_t count, rounds; };
constexpr uint64_t kAt = 0x500000000000; static Shm &S = *(Shm *)kAt;
constexpr int kProcs = 4, kThreads = 6, kRounds = 20000;
static double now() { return std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static timespec in(long ns) { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); t.tv_nsec += ns; t.tv_sec += t.tv_nsec / 1000000000; t.tv_nsec %= 1000000000; return t; }
static void threads(int n, void (*f)(uint32_t)) { static std::atomic<uint32_t> seed; std::vector<std::thread> t; for (int i = 0; i < n; i++) t.emplace_back(f, 7919 * ++seed + (uint32_t)now()); for (auto &x : t) x.join(); }
static uint32_t dice(uint32_t &r) { return (r = r * 1103515245 + 12345) >> 16; }

static void answer() { for (uint32_t i = 1; i <= 20001; i++) { uint32_t v; while ((v = S.ping) != i) os_wait(&S.ping, v, nullptr); S.pong = i; os_wake(&S.pong, 1); } }
static void work() { threads(kThreads, [](uint32_t r) { for (int i = 0; i < kRounds; i++) { os_lock(&S.l); S.count++; os_unlock(&S.l);
    S.tokens++; os_wake(&S.tokens, 1); for (;;) { uint32_t v = S.tokens; while (v && !S.tokens.compare_exchange_weak(v, v - 1)) {} if (v) break; const timespec t = in(dice(r) % 2 * 200000); if (os_wait(&S.tokens, 0, dice(r) % 4 ? nullptr : &t) && errno == ETIMEDOUT) S.late++; }
    if (uint32_t q = S.bell; dice(r) % 4) { S.bell++; os_wake(&S.bell, 2); } else { const timespec t = in(dice(r) % 300000); if (os_wait(&S.bell, q, &t) && errno == ETIMEDOUT) S.late++; } } }); }
static void churn() { threads(4, [](uint32_t r) { while (!S.stop) { const uint32_t q = S.bell; if (dice(r) % 2) { os_lock(&S.l); S.rounds++; os_unlock(&S.l); S.bell++; os_wake(&S.bell, 2); } else { const timespec t = in(1000000); os_wait(&S.bell, q, &t); } } }); }
static void hold() { os_lock(&S.l); S.ready = 1; os_wake(&S.ready); for (;;) std::this_thread::sleep_for(std::chrono::seconds(1)); }
static void sleeper() { S.ready++; while (!S.gate) os_wait(&S.gate, 0, nullptr); }
static const Fn kFns[] = {answer, work, churn, hold, sleeper};

#ifdef _WIN32
#include <windows.h>
using Proc = HANDLE; static HANDLE g_sec; static std::string g_self;
static Proc start(int f) { char b[600]; snprintf(b, sizeof b, "\"%s\" %d %llx", g_self.c_str(), f, (unsigned long long)g_sec); STARTUPINFOA si{sizeof si}; PROCESS_INFORMATION p; if (!CreateProcessA(nullptr, b, nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &p)) exit(9); CloseHandle(p.hThread); return p.hProcess; }
static bool ends(Proc p, int s) { const bool r = !WaitForSingleObject(p, s * 1000); if (!r) TerminateProcess(p, 9), WaitForSingleObject(p, 5000); DWORD x; GetExitCodeProcess(p, &x); os_process_gone(GetProcessId(p)); CloseHandle(p); return r && !x; }
static void murder(Proc p) { TerminateProcess(p, 9); WaitForSingleObject(p, 5000); os_process_gone(GetProcessId(p)); CloseHandle(p); }
static bool map(int c, char **v) { g_self = v[0]; SECURITY_ATTRIBUTES a{sizeof a, nullptr, TRUE}; g_sec = c > 2 ? (HANDLE)strtoull(v[2], 0, 16) : CreateFileMappingA(INVALID_HANDLE_VALUE, &a, PAGE_READWRITE, 0, sizeof(Shm), nullptr); return MapViewOfFileEx(g_sec, FILE_MAP_WRITE, 0, 0, 0, (void *)kAt); }
#else
#include <signal.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
using Proc = pid_t;
static Proc start(int f) { fflush(stdout); const pid_t p = fork(); if (!p) { kFns[f](); _exit(0); } return p; }
static bool ends(Proc p, int s) { int st; for (int i = 0; i < s * 1000; i++) { if (waitpid(p, &st, WNOHANG) == p) return !st; usleep(1000); } kill(p, SIGKILL); waitpid(p, &st, 0); return false; }
static void murder(Proc p) { int st; kill(p, SIGKILL); waitpid(p, &st, 0); os_process_gone(p); }
static bool map(int, char **) { return mmap((void *)kAt, sizeof(Shm), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == (void *)kAt; }
#endif

static int bad; static void say(bool ok, const char *what) { printf("%-5s %s\n", ok ? "right" : "WRONG", what); fflush(stdout); bad += !ok; }
int main(int c, char **v) {
    if (!map(c, v)) { puts("no shared memory"); return 2; } if (c > 2) { kFns[atoi(v[1])](); return 0; } os_lock_init(&S.l); char b[200];
    { a32 w{5}; errno = 0; say(os_wait(&w, 4, nullptr) == -1 && errno == EAGAIN, "a value that differs"); say(os_wake(&w) == 0, "a wake that nobody waits for");
      double sum = 0, least = 1e9; for (int i = 0; i < 50; i++) { const timespec t = in(2000000); const double q = now(); const long r = os_wait(&w, 5, &t); const double d = now() - q; if (r != -1 || errno != ETIMEDOUT) sum = 1e9; sum += d; least = std::min(least, d); }
      snprintf(b, sizeof b, "a limit of 2 ms: %.2f ms on average, %.2f at least", sum / 50000, least / 1000); say(least >= 1990 && sum / 50000 < 4, b);
      for (int k = 0; k < 2; k++) { a32 n{0}; std::vector<std::thread> t; for (int i = 0; i < 100; i++) t.emplace_back([&] { n++; while (w == 5u + k) os_wait(&w, 5 + k, nullptr, k); }); while (n < 100) std::this_thread::yield(); std::this_thread::sleep_for(std::chrono::milliseconds(50)); w = 6 + k; const long a = os_wake(&w, 30, k), z = os_wake(&w, 0x7fffffff, k); for (auto &x : t) x.join(); snprintf(b, sizeof b, "100 threads, %s: 30 woken, then the other 70", k ? "shared" : "private"); say(a == 30 && z == 70, b); } }
    { std::vector<double> t; bool ok = true; for (int k = 0; k < 3; k++) { S.ping = S.pong = 0; Proc p = start(0); double q = 0; for (uint32_t i = 1; i <= 20001; i++) { if (i == 2) q = now(); S.ping = i; os_wake(&S.ping, 1); uint32_t v; while ((v = S.pong) != i) os_wait(&S.pong, v, nullptr); } t.push_back((now() - q) / 20000); ok &= ends(p, 5); } std::sort(t.begin(), t.end()); snprintf(b, sizeof b, "there and back between two processes: %.2f us", t[1]); say(ok, b); }
    { const double q = now(); std::vector<Proc> p; for (int i = 0; i < kProcs; i++) p.push_back(start(1)); bool ok = true; for (Proc x : p) ok &= ends(x, 40); snprintf(b, sizeof b, "%d processes of %d threads: counted %llu of %d, %u tokens left, %u limits ran out, %.1f s", kProcs, kThreads, (unsigned long long)S.count, kProcs * kThreads * kRounds, S.tokens.load(), S.late.load(), (now() - q) / 1e6); say(ok && S.count == (uint64_t)kProcs * kThreads * kRounds && !S.tokens && S.late, b); }
    { S.ready = 0; Proc p = start(3); while (!S.ready) os_wait(&S.ready, 0, nullptr); murder(p); const double q = now(); os_lock(&S.l); os_unlock(&S.l); snprintf(b, sizeof b, "the lock of a killed process is free again after %.1f ms", (now() - q) / 1000); say(now() - q < 1e6, b); }
    { S.ready = 0; Proc dead = start(4); while (S.ready < 1) std::this_thread::yield(); std::this_thread::sleep_for(std::chrono::milliseconds(50)); Proc live = start(4); while (S.ready < 2) std::this_thread::yield(); std::this_thread::sleep_for(std::chrono::milliseconds(50)); murder(dead); S.gate = 1; const long n = os_wake(&S.gate, 1); const bool e = ends(live, 5); say(n == 1 && e, "a wake does not go to a killed process"); }
    { std::vector<Proc> p; for (int i = 0; i < 3; i++) p.push_back(start(2)); for (int i = 0; i < 150; i++) { Proc k = start(2); std::this_thread::sleep_for(std::chrono::milliseconds(12 + i % 7)); murder(k); } S.stop = 1; bool ok = true; for (Proc x : p) ok &= ends(x, 5); snprintf(b, sizeof b, "150 processes killed at work, three others go on (%llu rounds)", (unsigned long long)S.rounds); say(ok, b); }
    printf("%s\n", bad ? "SOMETHING IS WRONG" : "all right"); return bad != 0;
}
