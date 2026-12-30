// Text, time, signals and the small questions about processes, as Linux answers them.
#include "win.h"
#include <psapi.h>
#include <io.h>
#undef vsnprintf
#undef snprintf
#undef fprintf
#undef printf
#undef sscanf
#undef fscanf

// ---- text: "l" means 64 bits, and %m is the text of errno
static S format(const char *f, bool scan) { S o; const int e = errno; for (const char *p = f; *p; p++) { if (*p != '%') { o += *p; continue; } o += *p++; if (*p == '%') { o += '%'; continue; } while (*p && strchr(scan ? "*0123456789" : "-+ #0123456789.*", *p)) o += *p++;
        if (scan && *p == '[') { do o += *p++; while (*p && *p != ']'); if (!*p) break; o += ']'; continue; } if (*p == 'l' && p[1] != 'l' && strchr("diouxX", p[1])) { o += "ll"; continue; } if (*p == 'm' && !scan) { o.pop_back(); for (const char *t = strerror(e); *t; t++) { o += *t; if (*t == '%') o += '%'; } continue; } if (!*p) break; if (*p == 'l' && p[1] == 'l') o += *p++; o += *p; } return o; }
int posix_vsnprintf(char *b, size_t n, const char *f, va_list a) { return vsnprintf(b, n, format(f, false).c_str(), a); }
int posix_snprintf(char *b, size_t n, const char *f, ...) { const S t = format(f, false); va_list a; va_start(a, f); const int r = vsnprintf(b, n, t.c_str(), a); va_end(a); return r; }
int posix_fprintf(FILE *o, const char *f, ...) { const S t = format(f, false); va_list a; va_start(a, f); const int r = vfprintf(o, t.c_str(), a); va_end(a); return r; }
int posix_printf(const char *f, ...) { const S t = format(f, false); va_list a; va_start(a, f); const int r = vprintf(t.c_str(), a); va_end(a); return r; }
int posix_sscanf(const char *s, const char *f, ...) { const S t = format(f, true); va_list a; va_start(a, f); const int r = vsscanf(s, t.c_str(), a); va_end(a); return r; }
int posix_fscanf(FILE *i, const char *f, ...) { const S t = format(f, true); va_list a; va_start(a, f); const int r = vfscanf(i, t.c_str(), a); va_end(a); return r; }

// ---- signals: faults come from Windows; what a program sends itself is delivered at once. Between processes: not there yet
static struct sigaction g_act[65]; static thread_local sigset_t t_mask; static thread_local stack_t t_alt{nullptr, SS_DISABLE, 0};
static int deliver(int s, siginfo_t *i, ucontext_t *u) {
    const struct sigaction a = g_act[s]; if (a.sa_handler == SIG_IGN) return 0; if (a.sa_handler == SIG_DFL) { if (s == SIGCHLD || s == SIGCONT || s == SIGURG || s == SIGWINCH) return 0; if (s == SIGSTOP || s == SIGTSTP) { posix_stop(); return 0; } posix_end_by(s); }
    if (a.sa_flags & SA_SIGINFO) a.sa_sigaction(s, i, u); else a.sa_handler(s); return 0;
}
// setjmp: where it returns to, the stack behind that, and the registers a function must keep
asm(".text\n.globl posix_setjmp\nposix_setjmp:\nmovq (%rsp), %rax\nmovq %rax, (%rcx)\nleaq 8(%rsp), %rax\nmovq %rax, 8(%rcx)\n"
    "movq %rbx, 16(%rcx)\nmovq %rbp, 24(%rcx)\nmovq %rsi, 32(%rcx)\nmovq %rdi, 40(%rcx)\nmovq %r12, 48(%rcx)\nmovq %r13, 56(%rcx)\nmovq %r14, 64(%rcx)\nmovq %r15, 72(%rcx)\n"
    "movups %xmm6, 80(%rcx)\nmovups %xmm7, 96(%rcx)\nmovups %xmm8, 112(%rcx)\nmovups %xmm9, 128(%rcx)\nmovups %xmm10, 144(%rcx)\nmovups %xmm11, 160(%rcx)\nmovups %xmm12, 176(%rcx)\nmovups %xmm13, 192(%rcx)\nmovups %xmm14, 208(%rcx)\nmovups %xmm15, 224(%rcx)\nxorl %eax, %eax\nret\n"
    ".globl posix_longjmp\nposix_longjmp:\nmovq 16(%rcx), %rbx\nmovq 24(%rcx), %rbp\nmovq 32(%rcx), %rsi\nmovq 40(%rcx), %rdi\nmovq 48(%rcx), %r12\nmovq 56(%rcx), %r13\nmovq 64(%rcx), %r14\nmovq 72(%rcx), %r15\n"
    "movups 80(%rcx), %xmm6\nmovups 96(%rcx), %xmm7\nmovups 112(%rcx), %xmm8\nmovups 128(%rcx), %xmm9\nmovups 144(%rcx), %xmm10\nmovups 160(%rcx), %xmm11\nmovups 176(%rcx), %xmm12\nmovups 192(%rcx), %xmm13\nmovups 208(%rcx), %xmm14\nmovups 224(%rcx), %xmm15\nmovl %edx, %eax\ntestl %eax, %eax\njnz 1f\nincl %eax\n1: movq 8(%rcx), %rsp\njmpq *(%rcx)\n");
// A handler may put up to three words on the stack of the code it interrupted, as dynarmic's does for a call. Windows keeps the saved vector registers right there until that code goes on, so the words wait in
// the thread's own slots, and a few instructions push them afterwards: these change no register and no flag.
static DWORD g_slot[4]; static u8 *g_push[4];
static bool make_push() { for (DWORD &i : g_slot) if ((i = TlsAlloc()) >= 64) return false; u8 *p = (u8 *)VirtualAlloc(nullptr, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); if (!p) return false; auto op = [&](u8 m, int k) { const u8 b[] = {0x65, 0xff, m, 0x25}; memcpy(p, b, 4); *(u32 *)(p + 4) = 0x1480 + g_slot[k] * 8; p += 8; };   // push or jmp qword gs:[slot]
    u8 *const at = p; for (int n = 1; n < 4; n++) { g_push[n] = p; for (int i = n; i--;) op(0x34, i); op(0x24, 3); } DWORD o; return VirtualProtect(at, 4096, PAGE_EXECUTE_READ, &o); }
static LONG CALLBACK on_exception(EXCEPTION_POINTERS *x) {
    const auto &r = *x->ExceptionRecord; int s; switch (r.ExceptionCode) { case EXCEPTION_ACCESS_VIOLATION: case EXCEPTION_GUARD_PAGE: case EXCEPTION_STACK_OVERFLOW: s = SIGSEGV; break; case EXCEPTION_IN_PAGE_ERROR: s = SIGBUS; break; case EXCEPTION_ILLEGAL_INSTRUCTION: case EXCEPTION_PRIV_INSTRUCTION: s = SIGILL; break; case EXCEPTION_INT_DIVIDE_BY_ZERO: s = SIGFPE; break; case EXCEPTION_BREAKPOINT: s = SIGTRAP; break; default: return EXCEPTION_CONTINUE_SEARCH; }
    if (g_act[s].sa_handler == SIG_DFL) return EXCEPTION_CONTINUE_SEARCH; CONTEXT &c = *x->ContextRecord; ucontext_t u{}; auto *g = u.uc_mcontext.gregs; const std::pair<int, DWORD64 *> m[] = {{REG_R8, &c.R8}, {REG_R9, &c.R9}, {REG_R10, &c.R10}, {REG_R11, &c.R11}, {REG_R12, &c.R12}, {REG_R13, &c.R13}, {REG_R14, &c.R14}, {REG_R15, &c.R15}, {REG_RDI, &c.Rdi}, {REG_RSI, &c.Rsi}, {REG_RBP, &c.Rbp}, {REG_RBX, &c.Rbx}, {REG_RDX, &c.Rdx}, {REG_RAX, &c.Rax}, {REG_RCX, &c.Rcx}, {REG_RSP, &c.Rsp}, {REG_RIP, &c.Rip}};
    for (auto [i, p] : m) g[i] = *p; siginfo_t i{}; i.si_signo = s; i.si_code = 1; i.si_addr = r.ExceptionCode == EXCEPTION_ACCESS_VIOLATION || r.ExceptionCode == EXCEPTION_IN_PAGE_ERROR ? (void *)r.ExceptionInformation[1] : r.ExceptionAddress; u64 *const sp = (u64 *)c.Rsp; u64 was[3], now[3]; memcpy(was, sp - 3, 24); deliver(s, &i, &u); for (auto [k, p] : m) *p = g[k];
    if (const u64 n = sp - (u64 *)c.Rsp; n && n < 4) { memcpy(now, sp - 3, 24); memcpy(sp - 3, was, 24); for (u64 k = 0; k < n; k++) TlsSetValue(g_slot[k], (void *)now[3 - n + k]); TlsSetValue(g_slot[3], (void *)c.Rip); c.Rsp = (u64)sp; c.Rip = (u64)g_push[n]; } return EXCEPTION_CONTINUE_EXECUTION;
}
// To one thread: Windows interrupts it wherever it is and runs this there, as Linux does with a signal. Held back by its mask, it comes when the mask is lifted.
static thread_local u64 t_held; static thread_local siginfo_t t_info[65];
static thread_local u32 t_seen;
static void now(int s) { t_seen++;  siginfo_t i = t_info[s]; ucontext_t u{}; const int e = errno; deliver(s, &i, &u); errno = e; }
static void WINAPI arrive(ULONG_PTR p) { auto *i = (siginfo_t *)p; const int s = i->si_signo; t_info[s] = *i; delete i; if (t_mask.v >> (s - 1) & 1) t_held |= 1ull << (s - 1); else now(s); }
static int to_thread(int tid, int s, const siginfo_t &i) {
    if (!s) { const HANDLE h = OpenThread(THREAD_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, tid); const bool here = h && GetProcessIdOfThread(h) == GetCurrentProcessId() && WaitForSingleObject(h, 0) == WAIT_TIMEOUT; if (h) CloseHandle(h); return here ? 0 : bad(ESRCH); }      // no signal: only asks whether the thread is there
    if ((DWORD)tid == GetCurrentThreadId()) { arrive((ULONG_PTR)new siginfo_t(i)); return 0; } using Fn = BOOL(WINAPI *)(PAPCFUNC, HANDLE, ULONG_PTR, int); static const Fn queue = (Fn)(void *)GetProcAddress(GetModuleHandleW(L"kernelbase.dll"), "QueueUserAPC2");
    const HANDLE h = OpenThread(THREAD_SET_CONTEXT, FALSE, tid); if (!h || !queue) return bad(ESRCH); auto *c = new siginfo_t(i); const bool ok = queue(arrive, h, (ULONG_PTR)c, 1); CloseHandle(h); if (!ok) { delete c; return bad(ESRCH); } return 0;      // 1: also a thread that does not wait
}
void posix_deliver(int s) { siginfo_t i{}; i.si_signo = s; i.si_code = SI_USER; ucontext_t u{}; deliver(s, &i, &u); }        // from outside: on a thread of the layer's own
extern "C" {
int sigaction(int s, const struct sigaction *a, struct sigaction *o) { if (s < 1 || s > 64) return bad(EINVAL); if (o) *o = g_act[s]; if (a) { g_act[s] = *a; static const bool on = (make_push() && AddVectoredExceptionHandler(0, on_exception)); (void)on; } return 0; }   // last: src/os_windows.cpp looks at a fault first
sighandler_t posix_signal(int s, sighandler_t f) { struct sigaction a{}, o{}; a.sa_handler = f; return sigaction(s, &a, &o) ? SIG_ERR : o.sa_handler; }
int posix_raise(int s) { if (!s) return 0; siginfo_t i{}; i.si_signo = s; i.si_code = SI_TKILL; i.si_pid = getpid(); ucontext_t u{}; return deliver(s, &i, &u); }
int sigaltstack(const stack_t *a, stack_t *o) { if (o) *o = t_alt; if (a) t_alt = *a; return 0; }
int sigemptyset(sigset_t *s) { s->v = 0; return 0; }
int sigfillset(sigset_t *s) { s->v = ~0ull; return 0; }
int sigaddset(sigset_t *s, int n) { s->v |= 1ull << (n - 1); return 0; }
int sigdelset(sigset_t *s, int n) { s->v &= ~(1ull << (n - 1)); return 0; }
int sigismember(const sigset_t *s, int n) { return s->v >> (n - 1) & 1; }
int posix_sigmask(int how, const sigset_t *a, sigset_t *o) { if (o) *o = t_mask; if (a) { if (how == SIG_BLOCK) t_mask.v |= a->v; else if (how == SIG_UNBLOCK) t_mask.v &= ~a->v; else t_mask = *a; for (u64 k; (k = t_held & ~t_mask.v);) { const int n = __builtin_ctzll(k); t_held &= ~(1ull << n); now(n + 1); } } return 0; }
int sigprocmask(int how, const sigset_t *a, sigset_t *o) { return posix_sigmask(how, a, o); }
int sigpending(sigset_t *s) { s->v = t_held; return 0; }
int sigsuspend(const sigset_t *m) { const sigset_t was = t_mask; const u32 n = t_seen; posix_sigmask(SIG_SETMASK, m, nullptr); while (t_seen == n) SleepEx(INFINITE, TRUE); posix_sigmask(SIG_SETMASK, &was, nullptr); return bad(EINTR); }
int sigwait(const sigset_t *m, int *s) { for (;;) { if (const u64 k = t_held & m->v) { *s = __builtin_ctzll(k) + 1; t_held &= ~(1ull << (*s - 1)); return 0; } SleepEx(INFINITE, TRUE); } }

// ---- processes
uid_t getuid(void) { return 1000; } uid_t geteuid(void) { return 1000; } gid_t getgid(void) { return 1000; } gid_t getegid(void) { return 1000; }
void _exit(int c) { posix_end(c & 0xff); }
static struct rlimit g_lim[16]; static const bool g_limits = [] { for (auto &l : g_lim) l = {~0ull, ~0ull}; g_lim[RLIMIT_NOFILE] = {16384, 16384}; g_lim[3] = {8 << 20, ~0ull}; return true; }();
int getrlimit(int w, struct rlimit *l) { if (w < 0 || w > 15) return bad(EINVAL); *l = g_lim[w]; return 0; }
int setrlimit(int w, const struct rlimit *l) { if (w < 0 || w > 15) return bad(EINVAL); if (l->rlim_cur > l->rlim_max) return bad(EINVAL); g_lim[w] = *l; return 0; }
int getrusage(int, struct rusage *u) { memset(u, 0, sizeof *u); FILETIME a, b, k, t; if (!GetProcessTimes(GetCurrentProcess(), &a, &b, &k, &t)) return bad_win(); auto us = [](FILETIME f) { return ((u64)f.dwHighDateTime << 32 | f.dwLowDateTime) / 10; }; u->ru_utime = {(i64)(us(t) / 1000000), (i64)(us(t) % 1000000)}; u->ru_stime.tv_sec = us(k) / 1000000; u->ru_stime.tv_usec = us(k) % 1000000; PROCESS_MEMORY_COUNTERS m{sizeof m}; K32GetProcessMemoryInfo(GetCurrentProcess(), &m, sizeof m); u->ru_maxrss = m.PeakWorkingSetSize / 1024; u->ru_minflt = m.PageFaultCount; return 0; }
int prctl(int, ...) { return 0; }                                                            // names of threads and what happens when the parent ends: hints here
int sysinfo(struct sysinfo *i) { memset(i, 0, sizeof *i); MEMORYSTATUSEX m{sizeof m}; GlobalMemoryStatusEx(&m); i->uptime = GetTickCount64() / 1000; i->totalram = m.ullTotalPhys; i->freeram = m.ullAvailPhys; i->mem_unit = 1; i->procs = 1; return 0; }
long sysconf(int w) { SYSTEM_INFO i; GetSystemInfo(&i); if (w == _SC_NPROCESSORS_ONLN || w == _SC_NPROCESSORS_CONF) return i.dwNumberOfProcessors; if (w == _SC_PAGESIZE) return 4096; if (w == _SC_CLK_TCK) return 100; if (w == _SC_PHYS_PAGES) { MEMORYSTATUSEX m{sizeof m}; GlobalMemoryStatusEx(&m); return (long)(m.ullTotalPhys / 4096); } return bad(EINVAL); }
long long syscall(long long nr, ...) { va_list a; va_start(a, nr); i64 v[6]; for (auto &x : v) x = va_arg(a, i64); va_end(a);
    switch (nr) { case SYS_gettid: return GetCurrentThreadId(); case SYS_sched_yield: SwitchToThread(); return 0; case SYS_getdents64: return posix_getdents((int)v[0], (void *)v[1], v[2]); case SYS_pidfd_open: return posix_pidfd((int)v[0]); case SYS_pidfd_getfd: return posix_pidfd_getfd((int)v[0], (int)v[1]); case SYS_renameat2: return posix_renameat2((int)v[0], (const char *)v[1], (int)v[2], (const char *)v[3], (unsigned)v[4]); case SYS_tgkill: { if ((DWORD)v[1] == GetCurrentThreadId()) return posix_raise((int)v[2]); siginfo_t i{}; i.si_signo = (int)v[2]; i.si_code = SI_TKILL; i.si_pid = getpid(); return to_thread((int)v[1], (int)v[2], i); } case SYS_rt_tgsigqueueinfo: { siginfo_t i = *(siginfo_t *)v[3]; i.si_signo = (int)v[2]; return to_thread((int)v[1], (int)v[2], i); } }
    static const bool say = getenv("IOSRUN_TRACE") || getenv("IOSRUN_MISSING"); if (say) fprintf(stderr, "windows: system call %lld is not there yet\n", nr); return bad(ENOSYS); }
unsigned sleep(unsigned s) { Sleep(s * 1000); return 0; }
// Windows' own waits end with its clock's ticks, every 15.6 ms: 20 microseconds become that. A timer of the fine kind is right to half a millisecond.
int posix_nanosleep(const struct timespec *t, struct timespec *rest) {
    if (t->tv_sec < 0 || t->tv_nsec < 0 || t->tv_nsec >= 1000000000) return bad(EINVAL); struct Timer { HANDLE h = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS); ~Timer() { CloseHandle(h); } }; static thread_local Timer timer;
    auto now = [] { struct timespec n; clock_gettime(CLOCK_MONOTONIC, &n); return n.tv_sec * 1000000000ll + n.tv_nsec; }; const i64 end = now() + std::min<i64>(t->tv_sec, 4000000000) * 1000000000 + t->tv_nsec; const u32 seen = t_seen;
    for (;;) { const i64 left = end - now(); if (left <= 0) return 0; LARGE_INTEGER d; d.QuadPart = -((left + 99) / 100); SetWaitableTimer(timer.h, &d, 0, nullptr, nullptr, FALSE); WaitForSingleObjectEx(timer.h, INFINITE, TRUE);
        if (t_seen != seen) { if (rest) { const i64 r = std::max<i64>(end - now(), 0); *rest = {(time_t)(r / 1000000000), (long)(r % 1000000000)}; } return bad(EINTR); } } }
int usleep(unsigned us) { struct timespec t{us / 1000000, (long)(us % 1000000 * 1000)}; return posix_nanosleep(&t, nullptr); }
// The waits with an end that stay Windows' own (condition variables, sockets): right to a millisecond, in this program
static const bool fine_clock = [] { using Fn = UINT(WINAPI *)(UINT); if (const auto f = (Fn)(void *)GetProcAddress(GetModuleHandleA("kernel32.dll"), "timeBeginPeriod")) f(1);
    PROCESS_POWER_THROTTLING_STATE s{PROCESS_POWER_THROTTLING_CURRENT_VERSION, PROCESS_POWER_THROTTLING_EXECUTION_SPEED | 4, 0}; SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &s, sizeof s); return true; }();      // nor slow, nor with a coarse clock (4), though it has no window
}
i64 posix_now() { struct timespec n; clock_gettime(CLOCK_MONOTONIC, &n); return n.tv_sec * 1000000000ll + n.tv_nsec; }
DWORD posix_wait_till(HANDLE h, i64 end) {
    struct Timer { HANDLE h = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS); ~Timer() { CloseHandle(h); } }; static thread_local Timer timer;
    for (;;) { const i64 left = end - posix_now(); if (left <= 0) return WaitForSingleObjectEx(h, 0, TRUE); LARGE_INTEGER d; d.QuadPart = -((left + 99) / 100); SetWaitableTimer(timer.h, &d, 0, nullptr, nullptr, FALSE);
        const HANDLE w[2] = {h, timer.h}; const DWORD r = WaitForMultipleObjectsEx(2, w, FALSE, INFINITE, TRUE); if (r != WAIT_OBJECT_0 + 1) return r; }
}
extern "C" {
int pause(void) { for (;;) Sleep(INFINITE); }
int setenv(const char *n, const char *v, int over) { return !over && getenv(n) ? 0 : _putenv_s(n, v) ? -1 : 0; }
int unsetenv(const char *n) { return _putenv_s(n, "") ? -1 : 0; }
int getentropy(void *p, size_t n) { return getrandom(p, n, 0) == (ssize_t)n ? 0 : -1; }
int mallopt(int, int) { return 1; }
int malloc_trim(size_t) { return 0; }
void *memmem(const void *a, size_t n, const void *b, size_t m) { if (!m) return (void *)a; for (const char *p = (const char *)a, *e = p + n; p + m <= e; p++) { p = (const char *)memchr(p, *(const char *)b, e - p - m + 1); if (!p) return nullptr; if (!memcmp(p, b, m)) return (void *)p; } return nullptr; }
static ssize_t copy(const struct iovec *a, u64 an, const struct iovec *b, u64 bn, bool out) { u64 i = 0, j = 0, x = 0, y = 0; i64 t = 0; while (i < an && j < bn) { const size_t n = std::min(a[i].iov_len - x, b[j].iov_len - y); if (n) { char *l = (char *)a[i].iov_base + x, *r = (char *)b[j].iov_base + y; SIZE_T k = 0; if (os_ready(l, n) && os_ready(r, n)) { if (out) WriteProcessMemory(GetCurrentProcess(), r, l, n, &k); else ReadProcessMemory(GetCurrentProcess(), r, l, n, &k); } t += k; if (k < n) return t ? t : bad(EFAULT); } x += n; y += n; if (x == a[i].iov_len) i++, x = 0; if (y == b[j].iov_len) j++, y = 0; } return t; }
ssize_t process_vm_readv(int p, const struct iovec *l, unsigned long long ln, const struct iovec *r, unsigned long long rn, unsigned long long) { return p == getpid() ? copy(l, ln, r, rn, false) : bad(ESRCH); }
ssize_t process_vm_writev(int p, const struct iovec *l, unsigned long long ln, const struct iovec *r, unsigned long long rn, unsigned long long) { return p == getpid() ? copy(l, ln, r, rn, true) : bad(ESRCH); }
void *dlopen(const char *n, int) { return n ? (void *)(*n == '/' ? LoadLibraryW(win_path(n).c_str()) : LoadLibraryA(n)) : (void *)GetModuleHandleA(nullptr); }
void *dlsym(void *l, const char *n) { return (void *)GetProcAddress(l == RTLD_NEXT || !l ? GetModuleHandleA(nullptr) : (HMODULE)l, n); }
char *dlerror(void) { static thread_local char b[64]; sprintf(b, "Windows error %lu", GetLastError()); return b; }
int dlclose(void *l) { return FreeLibrary((HMODULE)l) ? 0 : -1; }
int dladdr(const void *, Dl_info *) { return 0; }
int posix_spawnattr_init(posix_spawnattr_t *a) { memset(a, 0, sizeof *a); return 0; }
int posix_spawnattr_setflags(posix_spawnattr_t *a, short f) { a->flags = f; return 0; }
int posix_spawnattr_setsigmask(posix_spawnattr_t *a, const sigset_t *m) { a->mask = *m; return 0; }
int posix_spawnattr_destroy(posix_spawnattr_t *) { return 0; }
}
static const bool g_utf8 = (SetConsoleOutputCP(CP_UTF8), true);
