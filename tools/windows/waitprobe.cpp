// Throwaway: the fastest reliable way to wait and wake on memory that several processes share (docs/WINDOWS.md, the open questions)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <timeapi.h>
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>
using u32 = uint32_t; using u64 = uint64_t; using a32 = std::atomic<u32>;
static double now() { static LARGE_INTEGER f = [] { LARGE_INTEGER q; QueryPerformanceFrequency(&q); return q; }(); LARGE_INTEGER c; QueryPerformanceCounter(&c); return c.QuadPart * 1e6 / f.QuadPart; }
typedef LONG(NTAPI *KeyFn)(HANDLE, PVOID, BOOLEAN, PLARGE_INTEGER); typedef LONG(NTAPI *AlertFn)(HANDLE); typedef LONG(NTAPI *WaitAlertFn)(PVOID, PLARGE_INTEGER);
static KeyFn KWait, KWake; static AlertFn Alert; static WaitAlertFn WaitAlert;

// ---- the candidate: Linux's futex as a list in shared memory. One event for each waiting thread; every process inherits the handles, so their numbers mean the same everywhere.
constexpr u32 kSlots = 2048, kBuckets = 256;
// A slot's state says whether its thread was woken; the event only makes it look. So a wake cannot get lost with a waker that is killed before it sets the event, and an event that comes late does no harm.
enum : u32 { IDLE, QUEUED, WOKEN }; struct Slot { u32 next, prev, pid; a32 state; u64 key; u32 waker; };
struct alignas(64) Bucket { a32 lock, waiters; u32 head, tail; };                         // lock: the process that holds it
struct Shm { a32 nslot; HANDLE ev[kSlots]; Slot s[kSlots]; Bucket b[kBuckets]; HANDLE keyed, pp[4], sem[2]; alignas(64) a32 w1; alignas(64) a32 w2; alignas(64) a32 tid[2]; alignas(64) a32 go, ready; alignas(64) a32 mtx; alignas(64) u64 count; alignas(64) a32 tokens; a32 done, timeouts, eintr; };
static Shm *S; static int g_spin = 0;
static thread_local u32 t_slot = 0;
static u32 slot() { if (!t_slot) t_slot = ++S->nslot; return t_slot; }                    // 0: none
static Bucket &bucket(u64 k) { return S->b[(k >> 2) * 0x9E3779B97F4A7C15ull >> 56]; }
static void lock(Bucket &b) { for (int i = 0;; i++) { u32 z = 0; if (b.lock.compare_exchange_weak(z, GetCurrentProcessId())) return; if (i < 100) YieldProcessor(); else SwitchToThread(); } }
static void unlock(Bucket &b) { b.lock.store(0, std::memory_order_release); }
static void unlink(Bucket &b, u32 i) { Slot &s = S->s[i]; (s.prev ? S->s[s.prev].next : b.head) = s.next; (s.next ? S->s[s.next].prev : b.tail) = s.prev; b.waiters--; }
static int fwait(a32 *w, u32 v, DWORD ms = INFINITE) {                                    // 0 woken, 1 the value differs, 2 too late
    for (int i = 0; i < g_spin; i++) { if (w->load(std::memory_order_relaxed) != v) return 1; YieldProcessor(); }
    const u32 me = slot(); Bucket &b = bucket((u64)w); Slot &s = S->s[me]; lock(b); b.waiters++;       // counted before the value is read: a waker looks the other way round
    if (w->load() != v) { b.waiters--; unlock(b); return 1; }
    s.key = (u64)w; s.pid = GetCurrentProcessId(); s.next = 0; s.prev = b.tail; s.state = QUEUED; (b.tail ? S->s[b.tail].next : b.head) = me; b.tail = me; unlock(b);
    const double end = ms == INFINITE ? 0 : now() + ms * 1000.0;
    for (;;) { DWORD left = INFINITE; if (ms != INFINITE) { const double d = end - now(); left = d > 0 ? (DWORD)(d / 1000) + 1 : 0; } const DWORD r = WaitForSingleObject(S->ev[me], ms ? left : 0);
        if (s.state == WOKEN) { s.state = IDLE; return 0; } if (r == WAIT_OBJECT_0) continue;                 // an event left over from an earlier wait
        lock(b); if (s.state == WOKEN) { unlock(b); s.state = IDLE; return 0; } unlink(b, me); s.state = IDLE; unlock(b); return 2; }
}
static int fwake(a32 *w, int n = 1) {
    Bucket &b = bucket((u64)w); std::atomic_thread_fence(std::memory_order_seq_cst); if (!b.waiters.load()) return 0;
    HANDLE h[64]; int k = 0, all = 0; do { k = 0; lock(b); for (u32 i = b.head, nx; i && k < 64 && all + k < n; i = nx) { nx = S->s[i].next; if (S->s[i].key == (u64)w) { unlink(b, i); S->s[i].waker = GetCurrentProcessId(); S->s[i].state = WOKEN; h[k++] = S->ev[i]; } } unlock(b); for (int i = 0; i < k; i++) SetEvent(h[i]); all += k; } while (k == 64); return all;
}
// A process has ended (its number is not given out again while somebody holds its handle). A list that it was changing is made anew out of the slots; whom it had woken without saying so is told now.
static void bury(u32 pid) {
    for (u32 n = 0; n < kBuckets; n++) { Bucket &b = S->b[n]; u32 p = pid; const bool broken = b.lock.compare_exchange_strong(p, GetCurrentProcessId()); if (!broken) lock(b);
        if (broken) { b.head = b.tail = 0; u32 c = 0; for (u32 i = 1; i < kSlots; i++) { Slot &s = S->s[i]; if (s.state != QUEUED || &bucket(s.key) != &b) continue; if (s.pid == pid) { s.state = IDLE; continue; } s.next = 0; s.prev = b.tail; (b.tail ? S->s[b.tail].next : b.head) = i; b.tail = i; c++; } b.waiters = c; }
        else for (u32 i = b.head, nx; i; i = nx) { nx = S->s[i].next; if (S->s[i].pid == pid) { unlink(b, i); S->s[i].state = IDLE; } }
        unlock(b); }
    for (u32 i = 1; i < kSlots; i++) if (S->s[i].state == WOKEN && S->s[i].waker == pid) SetEvent(S->ev[i]); }

// ---- one side of a ping-pong. ret: false when this way does not work at all
static double g_t0;                                                                       // when the first round was over: the other side has started
static bool side(const std::string &how, int me, int n) {
    a32 &mine = me ? S->w2 : S->w1, &his = me ? S->w1 : S->w2; LARGE_INTEGER lim; lim.QuadPart = -20000000;      // 2 s
    if (how == "alert") { S->tid[me] = GetCurrentThreadId(); while (!S->tid[!me]) SwitchToThread(); }
    auto wake = [&](u32 v) { his = v; if (how == "event") SetEvent(S->pp[!me]); else if (how == "sem") ReleaseSemaphore(S->sem[!me], 1, nullptr); else if (how == "keyed") return KWake(S->keyed, &his, FALSE, &lim) == 0; else if (how == "alert") return Alert((HANDLE)(u64)S->tid[!me].load()) == 0; else if (how == "woa") WakeByAddressSingle(&his); else fwake(&his); return true; };
    auto wait = [&](u32 v) { if (how == "event") return WaitForSingleObject(S->pp[me], 2000) == 0; if (how == "sem") return WaitForSingleObject(S->sem[me], 2000) == 0; if (how == "keyed") return KWait(S->keyed, &mine, FALSE, &lim) == 0; 
        for (u32 q; (q = mine.load()) != v;) { if (how == "alert") { if (WaitAlert(nullptr, &lim) == 0x102) return false; } else if (how == "woa") { if (!WaitOnAddress(&mine, &q, 4, 2000)) return false; } else if (fwait(&mine, q, 2000) == 2) return false; } return true; };
    for (int i = 1; i <= n; i++) { if (i == 2 && !me) g_t0 = now(); if (me == 0) { if (!wake(i) || !wait(i)) return false; } else { if (!wait(i) || !wake(i)) return false; } } return true;
}
static void take() { u32 c = 0; if (S->mtx.compare_exchange_strong(c, 1)) return; if (c != 2) c = S->mtx.exchange(2); while (c) { fwait(&S->mtx, 2); c = S->mtx.exchange(2); } }
static void give() { if (S->mtx.exchange(0) == 2) fwake(&S->mtx); }
constexpr int kThreads = 6, kRounds = 40000;
static void stress(int id) { std::vector<std::thread> t; for (int k = 0; k < kThreads; k++) t.emplace_back([=] { u32 r = id * 100 + k + 1; for (int i = 0; i < kRounds; i++) { take(); S->count++; give(); r = r * 1103515245 + 12345;
        // tokens: hand one on, take one, sometimes with a short limit: a wake that is lost would hang this
        if (i % 512 == 0) SwitchToThread(); S->tokens++; fwake(&S->tokens); for (;;) { u32 v = S->tokens.load(); while (v && !S->tokens.compare_exchange_weak(v, v - 1)) {} if (v) break; if (fwait(&S->tokens, 0, (r >> 16) % 4 ? INFINITE : (r >> 20) % 2) == 2) S->timeouts++; r = r * 1103515245 + 12345; }
        { u32 q = S->eintr.load(); r = r * 1103515245 + 12345; if ((r >> 16) % 4 == 0) { S->eintr++; fwake(&S->eintr, 2); } else if (fwait(&S->eintr, q, (r >> 20) % 2) == 2) S->timeouts++; } } }); for (auto &x : t) x.join(); }

static PROCESS_INFORMATION run(const char *self, const std::string &args) { STARTUPINFOA si{sizeof si}; PROCESS_INFORMATION pi{}; std::string c = "\"" + std::string(self) + "\" " + args; CreateProcessA(nullptr, c.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi); return pi; }
static DWORD finish(PROCESS_INFORMATION &p, DWORD ms) { DWORD x = 999; if (WaitForSingleObject(p.hProcess, ms)) TerminateProcess(p.hProcess, 998); GetExitCodeProcess(p.hProcess, &x); CloseHandle(p.hProcess); CloseHandle(p.hThread); return x; }

int main(int c, char **v) {
    HMODULE nt = GetModuleHandleA("ntdll"); KWait = (KeyFn)GetProcAddress(nt, "NtWaitForKeyedEvent"); KWake = (KeyFn)GetProcAddress(nt, "NtReleaseKeyedEvent"); Alert = (AlertFn)GetProcAddress(nt, "NtAlertThreadByThreadId"); WaitAlert = (WaitAlertFn)GetProcAddress(nt, "NtWaitForAlertByThreadId");
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE}; const bool child = c > 2; HANDLE sec = child ? (HANDLE)strtoull(v[2], 0, 16) : CreateFileMappingA(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, sizeof(Shm), nullptr);
    S = (Shm *)MapViewOfFileEx(sec, FILE_MAP_WRITE, 0, 0, 0, (void *)0x500000000000); if (!S) return 1;
    if (child) { std::string w = v[1]; if (w == "nop") return 0; if (w == "stress") { stress(atoi(v[3])); return 0; } if (w == "churn") { std::vector<std::thread> t; for (int k = 0; k < 4; k++) t.emplace_back([&] { while (!S->done) { u32 q = S->eintr.load(); if ((q ^ GetCurrentThreadId() >> 2) & 1) { S->eintr++; fwake(&S->eintr, 2); S->count++; } else fwait(&S->eintr, q, 1); } }); for (auto &x : t) x.join(); return 0; }
        if (w == "sleep") { S->ready++; fwait(&S->go, 0); return 0; } if (w == "spin") { g_spin = 2000; w = "futex"; } return side(w, 1, atoi(v[3])) ? 0 : 5; }
    char hs[32]; snprintf(hs, sizeof hs, "%llx", (u64)sec); auto start = [&](const std::string &w, const std::string &x) { return run(v[0], w + " " + hs + " " + x); };
    auto spawn = [&] { double q = now(); for (int i = 0; i < 20; i++) { auto p = start("nop", "0"); finish(p, 5000); } return (now() - q) / 20000; }; const double before = spawn();
    for (u32 i = 1; i < kSlots; i++) S->ev[i] = CreateEventA(&sa, FALSE, FALSE, nullptr); for (auto &e : S->pp) e = CreateEventA(&sa, FALSE, FALSE, nullptr); for (auto &e : S->sem) e = CreateSemaphoreA(&sa, 0, 1 << 30, nullptr); ((LONG(NTAPI *)(PHANDLE, ACCESS_MASK, void *, ULONG))GetProcAddress(nt, "NtCreateKeyedEvent"))(&S->keyed, GENERIC_ALL, nullptr, 0); SetHandleInformation(S->keyed, 1, 1);

    puts("-- there and back, between two processes / between two threads of one (us, the median of 5 runs of 5000)");
    auto reset = [&] { g_spin = 0; S->w1 = S->w2 = 0; S->tid[0] = S->tid[1] = 0; for (auto e : S->pp) ResetEvent(e); for (auto e : S->sem) while (!WaitForSingleObject(e, 0)) {} for (Bucket &x : S->b) { x.lock = 0; x.waiters = 0; x.head = x.tail = 0; } for (u32 i = 1; i < kSlots; i++) { ResetEvent(S->ev[i]); S->s[i].state = IDLE; } };
    struct { const char *how, *what; } ways[] = {{"event", "events"}, {"sem", "semaphores"}, {"keyed", "keyed events"}, {"alert", "NtAlertThreadByThreadId"}, {"woa", "WaitOnAddress"}, {"futex", "waiting list + events"}, {"spin", "the same, looking 2000 times first"}};
    for (auto &w : ways) { printf("%-36s", w.what); for (int in = 0; in < 2; in++) { std::vector<double> r; bool ok = true; const int n = 5000; g_spin = 0;
        for (int k = 0; ok && k < 5; k++) { reset(); if (!strcmp(w.how, "spin")) g_spin = 2000; const std::string how = g_spin ? "futex" : w.how; bool a, b = true; double q;
            if (in) { std::thread t([&] { b = side(how, 1, n + 1); }); a = side(how, 0, n + 1); q = now() - g_t0; t.join(); } else { auto p = start(w.how, std::to_string(n + 1)); a = side(how, 0, n + 1); q = now() - g_t0; const DWORD x = finish(p, 4000); b = x == 0; if (!a || !b) printf("[ended %lu] ", x); }
            ok = a && b; r.push_back(q / n); }
        if (ok) { std::sort(r.begin(), r.end()); printf("%10.2f", r[3]); } else printf("%10s", "fails"); fflush(stdout); } puts(""); }
    reset();

    puts("-- a wake when nobody waits (ns)"); { a32 &w = S->go; const int n = 2000000; double q = now(); for (int i = 0; i < n; i++) fwake(&w); double a = (now() - q) * 1000 / n; HANDLE e = S->pp[3]; q = now(); for (int i = 0; i < 200000; i++) SetEvent(e); printf("waiting list %.1f, SetEvent %.0f\n", a, (now() - q) * 1000 / 200000); }
    puts("-- waiting for 2 ms: how long it takes (ms, mean of 40)"); { auto f = [&] { double q = now(); for (int i = 0; i < 40; i++) WaitForSingleObject(S->pp[2], 2); return (now() - q) / 40000; }; ResetEvent(S->pp[2]); double a = f(); timeBeginPeriod(1); double b = f(); timeEndPeriod(1);
        HANDLE t = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS), h[2] = {S->pp[2], t}; double q = now(); for (int i = 0; i < 40; i++) { LARGE_INTEGER d; d.QuadPart = -20000; SetWaitableTimer(t, &d, 0, 0, 0, 0); WaitForMultipleObjects(2, h, FALSE, INFINITE); } printf("as Windows is %.2f, timeBeginPeriod(1) %.2f, a high-resolution timer beside the event %.2f\n", a, b, (now() - q) / 40000); }
    puts("-- starting a program (ms)"); printf("without %.1f, with %u inherited events %.1f\n", before, kSlots, spawn());

    printf("-- stress: 4 processes x %d threads, one lock and tokens, some waits with a limit\n", kThreads); int bad = 0; double q = now();
    { std::vector<PROCESS_INFORMATION> p; for (int i = 0; i < 4; i++) p.push_back(start("stress", std::to_string(i))); for (auto &x : p) bad += finish(x, 40000) != 0; const u64 want = 4ull * kThreads * kRounds; bad += S->count != want || S->tokens != 0; u32 left = 0; for (Bucket &b : S->b) left += b.waiters; bad += left != 0;
      printf("%s: counted %llu of %llu, %u tokens left, %u waiters left, %u waits ran out, %.1f s\n", bad ? "WRONG" : "right", S->count, want, S->tokens.load(), left, S->timeouts.load(), (now() - q) / 1e6); }
    puts("-- a process that is killed while it waits"); { S->go = 0; S->ready = 0; auto dead = start("sleep", "0"); while (S->ready < 1) Sleep(1); Sleep(50); auto live = start("sleep", "0"); while (S->ready < 2) Sleep(1); Sleep(50); const DWORD pid = dead.dwProcessId; TerminateProcess(dead.hProcess, 9); finish(dead, 1000);
        bury(pid); S->go = 1; const int n = fwake(&S->go, 1); const DWORD x = finish(live, 3000); printf("%s: one wake reached %d, the living process ended with %lu\n", n == 1 && x == 0 ? "right" : "WRONG", n, x); bad += x != 0; }
    puts("-- 150 processes killed in the middle of waiting and waking, three others go on"); { S->done = 0; S->tokens = 0; const u32 was = S->timeouts; std::vector<PROCESS_INFORMATION> live; for (int i = 0; i < 3; i++) live.push_back(start("churn", "0")); 
        for (int i = 0; i < 150; i++) { auto k = start("churn", "0"); Sleep(15 + i % 7); const DWORD pid = k.dwProcessId; TerminateProcess(k.hProcess, 9); WaitForSingleObject(k.hProcess, 1000); finish(k, 1000); bury(pid); } S->done = 1; int stuck = 0; for (auto &x : live) stuck += finish(x, 5000) != 0; u32 left = 0; for (Bucket &b : S->b) left += b.waiters + (b.lock != 0); printf("%s: %d of 3 stuck, %u entries left, %llu rounds\n", stuck || left ? "WRONG" : "right", stuck, left, S->count); bad += stuck || left; }
    return bad;
}
