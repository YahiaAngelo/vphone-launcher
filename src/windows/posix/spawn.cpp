// Processes. Windows cannot copy a running program (fork), so a program is started anew each time and is told what it inherits. All of one phone share a table: a program's number there is what the phone sees as its process
// number, and it stays when the program turns into another one (exec), which is a new process for Windows. A program that has ended is known by its exit code: the code itself, or kSignal + the signal that ended it.
#include "win.h"
#include <condition_variable>
#include <map>
#include <tlhelp32.h>
enum : u32 { FREE, RUNS, STOPPED, DEAD, STOPPING }; static constexpr DWORD kSignal = 0x51600000, kExec = 0x51700000;
struct Proc { std::atomic<u32> code; std::atomic<u32> pid, win, parent, state; std::atomic<u32> group, session; std::atomic<u64> pending, next; };          // win: Windows' number. next: after an exec, the new process as a handle of the parent's
static constexpr u32 kProcs = 2048; struct Pub { std::atomic<u32> pid; int fd; char text[1000]; }; static constexpr u32 kPubs = 2048;       // files that other programs may ask for by number (pidfd_getfd)
// File locks (posix_lock below): in chains by file. next: the number of the next one + 1. who: a process, or an open file by its number (posix_file_id)
struct Held { u64 vol, file, from, to, who; u32 next; u8 set, write; }; static constexpr u32 kHeld = 16384, kChains = 1024;
struct Table { std::atomic<u32> last, root; std::atomic<u32> publock, heldlock, files; u32 chain[kChains], spare, used; Held held[kHeld]; Pub pub[kPubs]; HANDLE bell[kProcs]; Proc p[kProcs]; };    // bell: rung when pending has something new
struct Kid { HANDLE h, wait; bool ended; DWORD code; u32 win; };
static Table *T; static u32 g_me; static std::mutex &g_mu = *new std::mutex; static std::condition_variable &g_cv = *new std::condition_variable; static std::map<int, Kid> &g_kids = *new std::map<int, Kid>;
bool (*posix_halted)(int win);                                                               // halted (src/os_windows.cpp), likewise
bool (*posix_shorten)(void *file, long long size);                                                 // sets the length of a file that this program has mapped (src/os_windows.cpp), likewise
std::atomic<bool> posix_short{false};                                                         // such a file is shorter than it is mapped: whoever makes it longer has to say so
void (*posix_gone)(int win);                                                                 // os_process_gone (src/os.h), if the engine is there
static S env(const char *n) { char b[4096]; const DWORD k = GetEnvironmentVariableA(n, b, sizeof b); return k && k < sizeof b ? S(b, k) : S(); }
static Proc *slot(u32 pid) { Proc *p = &T->p[pid % kProcs]; return pid && p->pid == pid ? p : nullptr; }
static u32 number() { for (u32 n = 0; n < kProcs; n++) { const u32 pid = ++T->last & 0x3fffffff; u32 z = 0; if (pid && T->p[pid % kProcs].pid.compare_exchange_strong(z, pid)) { Proc &p = T->p[pid % kProcs]; p.win = p.parent = p.group = p.session = 0; p.pending = p.next = 0; p.code = 0; p.state = RUNS; return pid; } } return 0; }
static DWORD WINAPI signals(void *) { Proc &me = *slot(g_me); for (;;) { WaitForSingleObject(T->bell[g_me % kProcs], INFINITE); for (u64 k; (k = me.pending.exchange(0));) for (int s = 1; s < 64; s++) if (k >> s & 1) posix_deliver(s); } }
static void adopt(int pid, HANDLE h); void posix_child_ended();
// Process 1 gets the children of programs that have ended
// in one step with the news that the parent has ended: find() looks here before it says that there is no child
static void take_orphans() { static std::mutex &one = *new std::mutex; std::lock_guard o(one); for (Proc &p : T->p) { const u32 pid = p.pid, up = p.parent; if (!pid || pid == 1 || up <= 1) continue; const Proc *q = slot(up); if (q && q->state != DEAD) continue; const HANDLE h = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, p.win); p.parent = 1; if (h) { adopt(pid, h); continue; } { std::lock_guard l(g_mu); g_kids[pid] = {nullptr, nullptr, true, p.code, p.win}; } g_cv.notify_all(); posix_child_ended(); } }
static DWORD WINAPI orphans(void *) { for (;;) { Sleep(100); take_orphans(); } }
// A start keeps every core busy for some ten seconds, so `ios start` begins a phone below the PC's other programs (IOSRUN_GENTLE) and each program of the phone inherits that. Here it ends: when half of the PC has been idle for two seconds, or after
// a minute, for a phone in use is worth as much as the rest. Twice more, for those that a program still below started meanwhile
static DWORD WINAPI gentle(void *) {
    auto idle = [](u64 &i, u64 &all) { FILETIME a, k, u; if (!GetSystemTimes(&a, &k, &u)) return false; auto n = [](FILETIME t) { return (u64)t.dwHighDateTime << 32 | t.dwLowDateTime; }; i = n(a); all = n(k) + n(u); return true; };      // the kernel's time has the idle time in it
    u64 i = 0, all = 0; int calm = 0; for (int s = 0; s < 60 && calm < 2; s++) { const u64 wi = i, wa = all; Sleep(1000); if (!idle(i, all)) continue; calm = s >= 12 && all > wa && (i - wi) * 2 > all - wa ? calm + 1 : 0; }
    for (const int wait : {500, 3000, 0}) { for (Proc &p : T->p) if (const u32 w = p.win; p.pid && w && p.state != DEAD) if (const HANDLE h = OpenProcess(PROCESS_SET_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, w)) { if (GetPriorityClass(h) == BELOW_NORMAL_PRIORITY_CLASS) SetPriorityClass(h, NORMAL_PRIORITY_CLASS); CloseHandle(h); } Sleep(wait); }
    return 0; }
static void init() {
    static std::once_flag once; std::call_once(once, [] {
        SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE}; const S t = env("IOSRUN_PROCS"); HANDLE h = t.empty() ? CreateFileMappingA(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, sizeof(Table), nullptr) : (HANDLE)strtoull(t.c_str(), nullptr, 16);
        T = h ? (Table *)MapViewOfFile(h, FILE_MAP_WRITE, 0, 0, 0) : nullptr; if (!T) { fprintf(stderr, "iosrun: no table of processes (Windows error %lu)\n", GetLastError()); TerminateProcess(GetCurrentProcess(), 70); }
        if (t.empty()) { T->last = GetCurrentProcessId() - 1; T->root = GetCurrentProcessId(); for (HANDLE &b : T->bell) b = CreateEventW(&sa, FALSE, FALSE, nullptr); char b[32]; sprintf(b, "%llx", (u64)h); SetEnvironmentVariableA("IOSRUN_PROCS", b); }
        const S n = env("IOSRUN_PID"); g_me = n.empty() ? number() : atoi(n.c_str()); Proc &p = *slot(g_me); if (n.empty()) p.group = p.session = g_me; p.win = GetCurrentProcessId(); SetEnvironmentVariableA("IOSRUN_PID", nullptr);
        const S k = env("IOSRUN_KIDS"); SetEnvironmentVariableA("IOSRUN_KIDS", nullptr); for (const char *c = k.c_str(); *c;) { char *e; const int pid = strtol(c, &e, 10); const HANDLE x = (HANDLE)strtoull(e + 1, &e, 16); SetHandleInformation(x, HANDLE_FLAG_INHERIT, 0); adopt(pid, x); c = *e ? e + 1 : e; }
        if (g_me == 1) CloseHandle(CreateThread(nullptr, 65536, orphans, nullptr, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr));
        if (g_me == 1 && !env("IOSRUN_GENTLE").empty()) { SetEnvironmentVariableA("IOSRUN_GENTLE", nullptr); CloseHandle(CreateThread(nullptr, 65536, gentle, nullptr, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr)); }
        CloseHandle(CreateThread(nullptr, 65536, signals, nullptr, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr)); });
}
// ---- the end of a child
static VOID CALLBACK over(void *arg, BOOLEAN) {
    const int pid = (int)(i64)arg; std::unique_lock l(g_mu); auto i = g_kids.find(pid); if (i == g_kids.end()) return; Kid &k = i->second; DWORD c = 0; GetExitCodeProcess(k.h, &c); if (posix_gone) posix_gone(k.win); Proc *p = slot(pid);
    if (c == kExec && p) { const HANDLE n = (HANDLE)p->next.exchange(0); if (n) { CloseHandle(k.h); UnregisterWaitEx(k.wait, nullptr); k.h = n; k.win = p->win; RegisterWaitForSingleObject(&k.wait, n, over, arg, INFINITE, WT_EXECUTEONLYONCE); return; } }
    k.ended = true; k.code = c; if (p) { p->code = c; p->state = DEAD; } l.unlock(); g_cv.notify_all(); extern void posix_child_ended(); posix_child_ended();
}
static void adopt(int pid, HANDLE h) { std::lock_guard l(g_mu); Kid &k = g_kids[pid]; k = {h, nullptr, false, 0, GetProcessId(h)}; RegisterWaitForSingleObject(&k.wait, h, over, (void *)(i64)pid, INFINITE, WT_EXECUTEONLYONCE); }
// A signal from a program outside the phone, which has no part in the table: it borrows it from the one the signal is for. table: IOSRUN_PROCS of that program
bool posix_signal_from_outside(int win, u64 table, int s) {
    const HANDLE h = OpenProcess(PROCESS_DUP_HANDLE, FALSE, win); if (!h) return false; auto borrow = [&](HANDLE x) { HANDLE d = nullptr; DuplicateHandle(h, x, GetCurrentProcess(), &d, 0, FALSE, DUPLICATE_SAME_ACCESS); return d; }; bool ok = false;
    if (const HANDLE t = borrow((HANDLE)table)) { if (Table *o = (Table *)MapViewOfFile(t, FILE_MAP_WRITE, 0, 0, sizeof(Table))) { for (u32 i = 0; i < kProcs && !ok; i++) if (Proc &p = o->p[i]; p.pid && p.win == (u32)win && p.state == RUNS) if (const HANDLE b = borrow(o->bell[i])) { p.pending |= 1ull << s; ok = SetEvent(b); CloseHandle(b); } UnmapViewOfFile(o); } CloseHandle(t); }
    CloseHandle(h); return ok; }
void posix_child_ended() { posix_deliver(SIGCHLD); }
static int status(DWORD c) { return (c & 0xffff0000) == kSignal ? (int)(c & 0x7f) : c == 0xC0000005 ? SIGSEGV : (int)(c & 0xff) << 8; }
// what: 0 all, 1 a process, 2 a group. 0: none has news (WNOHANG)
static int find(int what, int id, int fl, int &st, bool ended, bool stopped) {
    init(); std::unique_lock l(g_mu, std::defer_lock); for (;;) { if (!l.owns_lock()) { if (g_me == 1) take_orphans(); l.lock(); } bool any = false; for (auto i = g_kids.begin(); i != g_kids.end(); ++i) { Proc *p = slot(i->first); if (what == 1 ? i->first != id : what == 2 && (!p || (int)p->group != id)) continue; any = true; const int pid = i->first;
            if (ended && i->second.ended) { st = status(i->second.code); if (!(fl & WNOWAIT)) { if (i->second.wait) UnregisterWaitEx(i->second.wait, nullptr); if (i->second.h) CloseHandle(i->second.h); g_kids.erase(i); if (p) p->pid = 0; } return pid; }
            if (stopped && p && p->state == STOPPED && !(p->next.load() >> 63)) { if (!(fl & WNOWAIT)) p->next = 1ull << 63; st = 0x137f; return pid; } }
        if (!any) return bad(ECHILD); if (fl & WNOHANG) return 0; if (stopped) g_cv.wait_for(l, std::chrono::milliseconds(2)); else g_cv.wait(l); l.unlock(); }
}
[[noreturn]] void posix_end(DWORD code) { fflush(stdout); fflush(stderr); if (T) if (Proc *p = slot(g_me); p && code != kExec) { p->code = code; p->state = DEAD; if (!p->parent) p->pid = 0; } TerminateProcess(GetCurrentProcess(), code); __builtin_unreachable(); }
u32 posix_win(int pid) { init(); Proc *p = slot(pid); return p ? p->win.load() : 0; }
void posix_outside(int root) { init(); T->root = root; }                                      // for a program that talks to a phone it does not belong to: what it sends goes by way of the phone's first process
HANDLE posix_root() { init(); static const HANDLE h = T->root == GetCurrentProcessId() ? GetCurrentProcess() : OpenProcess(PROCESS_DUP_HANDLE, FALSE, T->root); return h; }
bool posix_ended(File &f) { const int pid = (int)f.count.load(); { std::lock_guard l(g_mu); if (auto i = g_kids.find(pid); i != g_kids.end()) { if (!i->second.ended && WaitForSingleObject(f.h, 0) == WAIT_OBJECT_0 && slot(pid) && slot(pid)->win != GetProcessId(f.h)) if (const HANDLE h = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, slot(pid)->win)) { CloseHandle(f.h); f.h = h; } return i->second.ended; } }
    if (WaitForSingleObject(f.h, 0) != WAIT_OBJECT_0) return false; DWORD c = 0; GetExitCodeProcess(f.h, &c); Proc *p = slot(pid); if (c != kExec || !p) return true; const HANDLE h = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, p->win); if (!h) return true; CloseHandle(f.h); f.h = h; return WaitForSingleObject(h, 0) == WAIT_OBJECT_0; }
// The files of /proc that the engine reads. false: no such file
bool posix_proc(const S &p, S &text) {
    init(); if (p == "/proc/self/cmdline") { text.clear(); for (int i = 0; i < __argc; i++) text += S(__argv[i]) + '\0'; return true; } int n = 0, at = 0; if (sscanf(p.c_str(), "/proc/%d/stat%n", &n, &at) != 1 || !at || p.size() != (size_t)at) return false; Proc *q = slot(n); if (!q) return false;
    FILETIME a, b, k{}, u{}; if (const HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, q->win)) { GetProcessTimes(h, &a, &b, &k, &u); CloseHandle(h); } auto ticks = [](FILETIME t) { return ((u64)t.dwHighDateTime << 32 | t.dwLowDateTime) / 100000; };       // Linux counts 100 in a second
    char o[300]; sprintf(o, "%d (iosrun) %c %u %u %u 0 -1 0 0 0 0 0 %llu %llu 0 0 20 0 1 0 0\n", n, q->state == STOPPED ? 'T' : q->state == DEAD ? 'Z' : 'S', q->parent.load(), q->group.load(), q->session.load(), ticks(u), ticks(k)); text = o; return true;
}
struct PubLock { PubLock() { for (u32 i = 0;; i++) { u32 z = 0; if (T->publock.compare_exchange_strong(z, GetCurrentProcessId())) return; if (i > 100) Sleep(1); if (i > 3000 && T->publock.compare_exchange_strong(z, GetCurrentProcessId())) return; } } ~PubLock() { T->publock = 0; } };
void posix_publish(int fd, FileP f) { init(); const S t = f ? file_note(*f, [](HANDLE h) { return h == INVALID_HANDLE_VALUE ? 0 : (u64)h; }) : S(); if (t.size() >= sizeof(Pub::text)) return; PubLock l; Pub *to = nullptr; for (Pub &p : T->pub) { const u32 pid = p.pid; if (pid == g_me && p.fd == fd) { p.pid = 0; to = &p; } else if (!to && (!pid || !slot(pid))) to = &p; } if (!f || !to) return; to->fd = fd; memcpy(to->text, t.c_str(), t.size() + 1); to->pid = g_me; }
int posix_pidfd(int pid) { init(); Proc *p = slot(pid); const HANDLE h = p ? OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, p->win) : nullptr; HANDLE k = nullptr; if (!h) { std::lock_guard l(g_mu); auto i = g_kids.find(pid); if (i != g_kids.end() && i->second.h) DuplicateHandle(GetCurrentProcess(), i->second.h, GetCurrentProcess(), &k, 0, FALSE, DUPLICATE_SAME_ACCESS); if (!k) return bad(ESRCH); } FileP f = file_new(File::PROCESS, h ? h : k, O_RDWR); f->count = pid; return file_put(f, true); }
int posix_pidfd_getfd(int pf, int fd) { const FileP f = file_of(pf); if (!f) return -1; if (f->kind != File::PROCESS) return bad(EBADF); const u32 pid = (u32)f->count.load(); S t; { PubLock l; for (Pub &p : T->pub) if (p.pid == pid && p.fd == fd) t = p.text; } if (t.empty()) return bad(EBADF); const HANDLE h = OpenProcess(PROCESS_DUP_HANDLE, FALSE, posix_win(pid)); if (!h) return bad(ESRCH);
    const FileP g = file_noted(t.c_str(), [&](u64 x) { HANDLE d = INVALID_HANDLE_VALUE; DuplicateHandle(h, (HANDLE)x, GetCurrentProcess(), &d, 0, FALSE, DUPLICATE_SAME_ACCESS); return d; }); CloseHandle(h); return g ? file_put(g, true) : bad(EBADF); }
void posix_end_by(int s) { init(); Proc *p = slot(g_me); posix_end(p && p->parent ? kSignal | s : 128 + s); }      // who started the first one is a Windows program
void posix_stop() { init(); Proc &p = *slot(g_me); p.next = 0; p.state = STOPPED; for (int i = 0; p.state == STOPPED; i++) Sleep(i < 200 ? 1 : 10); }      // by itself: only this thread, at its start there is no other
// Another program is halted as a whole, by Windows, and takes no processor time until it goes on. Never while it holds what all programs share: they would wait for it
static LONG halt(HANDLE h, bool on) { using Fn = LONG(NTAPI *)(HANDLE); static const HMODULE n = GetModuleHandleW(L"ntdll.dll"); static const Fn f[2] = {(Fn)(void *)GetProcAddress(n, "NtResumeProcess"), (Fn)(void *)GetProcAddress(n, "NtSuspendProcess")}; return f[on](h); }
static int stop(Proc &p) {
    for (int i = 0; i < 2000; i++) { u32 s = RUNS; if (!p.state.compare_exchange_strong(s, STOPPING)) { if (s != STOPPING) return 0; Sleep(1); continue; }              // it is stopped or has ended
        const u32 w = p.win; const HANDLE h = OpenProcess(PROCESS_SUSPEND_RESUME, FALSE, w); if (h && halt(h, true) >= 0) {
            if (p.win == w && T->publock != w && T->heldlock != w && (!posix_halted || posix_halted((int)w))) { p.next = 0; s = STOPPING; if (!p.state.compare_exchange_strong(s, STOPPED)) halt(h, false); CloseHandle(h); return 0; } halt(h, false); }
        if (h) CloseHandle(h); s = STOPPING; p.state.compare_exchange_strong(s, RUNS); if (i < 20) SwitchToThread(); else Sleep(1); }
    return bad(EPERM);
}
static void go_on(Proc &p) { for (;;) { u32 s = STOPPED; if (p.state.compare_exchange_strong(s, RUNS)) break; if (s != STOPPING) return; Sleep(0); } if (const HANDLE h = OpenProcess(PROCESS_SUSPEND_RESUME, FALSE, p.win)) { halt(h, false); CloseHandle(h); } }

// ---- the start
struct Plan::In { std::map<int, std::pair<FileP, bool>> fd; S cwd; };
Plan::Plan() : in(new In) { in->fd = files_all(); char b[4096]; in->cwd = getcwd(b, sizeof b) ? b : "/c"; } Plan::~Plan() { delete in; }
int Plan::open(int fd, const char *p, int fl, int m) { const int f = ::open(p, fl, m); if (f < 0) return -1; in->fd[fd] = {file_of(f), false}; ::close(f); return 0; }
int Plan::close(int fd) { return in->fd.erase(fd) ? 0 : bad(EBADF); }
int Plan::dup2(int fd, int to) { auto i = in->fd.find(fd); if (i == in->fd.end()) return bad(EBADF); const FileP f = i->second.first; in->fd[to] = {f, false}; return 0; }
int Plan::chdir(const char *p) { struct stat s; if (stat(p, &s)) return -1; if (!S_ISDIR(s.st_mode)) return bad(ENOTDIR); in->cwd = full_path(AT_FDCWD, p); return 0; }
int Plan::fchdir(int fd) { auto i = in->fd.find(fd); if (i == in->fd.end()) return bad(EBADF); in->cwd = i->second.first->path; return 0; }
void Plan::close_on_exec() { for (auto &[n, f] : in->fd) f.second = true; }
int Plan::start(char *const *argv, char *const *envp, bool exec) {
    init(); static std::mutex &one = *new std::mutex; std::lock_guard l(one);                 // one at a time: Windows hands down every handle that is marked, also those meant for another child
    std::vector<HANDLE> mine; auto give = [&](HANDLE h) -> u64 { HANDLE d; if (!h || h == INVALID_HANDLE_VALUE || !DuplicateHandle(GetCurrentProcess(), h, GetCurrentProcess(), &d, 0, TRUE, DUPLICATE_SAME_ACCESS)) return 0; mine.push_back(d); return (u64)d; };
    S text = in->cwd + '\n'; std::map<File *, int> seen; for (auto &[n, f] : in->fd) { if (f.second) continue; File &x = *f.first; auto [i, fresh] = seen.insert({&x, n}); char b[48]; if (!fresh) { sprintf(b, "%d =%d", n, i->second); text += b; } else text += std::to_string(n) + ' ' + file_note(x, give); text += '\n'; }
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE}; const HANDLE sec = CreateFileMappingW(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, (DWORD)text.size() + 1, nullptr); if (!sec) return bad_win(); mine.push_back(sec); if (void *v = MapViewOfFile(sec, FILE_MAP_WRITE, 0, 0, 0)) { memcpy(v, text.c_str(), text.size() + 1); UnmapViewOfFile(v); }
    u32 one_is_free = 0; const u32 pid = exec ? g_me : !first ? number() : T->p[1].pid.compare_exchange_strong(one_is_free, 1) ? (T->p[1].state = RUNS, 1) : 0; if (!pid) return bad(EAGAIN); Proc &p = *slot(pid); if (!exec) { p.parent = g_me; p.group = group ? group : group_new ? pid : slot(g_me)->group.load(); p.session = session ? pid : slot(g_me)->session.load(); if (session) p.group = pid; }
    char num[64]; std::vector<S> ev; for (char *const *e = envp; *e; e++) if (strncmp(*e, "IOSRUN_PROCS=", 13) && strncmp(*e, "IOSRUN_WAITERS=", 15) && strncmp(*e, "IOSRUN_FILES=", 13) && strncmp(*e, "IOSRUN_PID=", 11) && strncmp(*e, "IOSRUN_KIDS=", 12)) ev.push_back(*e); sprintf(num, "IOSRUN_PID=%u", pid); ev.push_back(num); sprintf(num, "IOSRUN_FILES=%llx", (u64)sec); ev.push_back(num);
    for (const char *n : {"IOSRUN_PROCS", "IOSRUN_WAITERS", "SystemRoot", "SystemDrive", "TEMP", "TMP", "USERPROFILE", "LOCALAPPDATA", "PATH"}) { char b[32767]; if (GetEnvironmentVariableA(n, b, sizeof b)) ev.push_back(S(n) + "=" + b); }
    if (exec) { S k; std::lock_guard g(g_mu); for (auto &[c, d] : g_kids) { char b[48]; sprintf(b, "%d:%llx,", c, give(d.h)); k += b; } if (!k.empty()) ev.push_back("IOSRUN_KIDS=" + k); }
    if (first) { const HANDLE j = CreateJobObjectW(nullptr, (L"iosrun-job-" + std::to_wstring(GetCurrentProcessId())).c_str()); JOBOBJECT_EXTENDED_LIMIT_INFORMATION x{}; x.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; if (const u64 g = strtoull(env("IOSRUN_MEMORY").c_str(), nullptr, 10)) { x.BasicLimitInformation.LimitFlags |= JOB_OBJECT_LIMIT_JOB_MEMORY | JOB_OBJECT_LIMIT_ACTIVE_PROCESS; x.BasicLimitInformation.ActiveProcessLimit = 1000; x.JobMemoryLimit = g << 30; } SetInformationJobObject(j, JobObjectExtendedLimitInformation, &x, sizeof x); AssignProcessToJobObject(j, GetCurrentProcess()); }   // when this program ends, however it does, all of the phone ends. By its name the app finds what belongs to the phone
    std::sort(ev.begin(), ev.end(), [](const S &a, const S &b) { return _stricmp(a.c_str(), b.c_str()) < 0; }); auto wide = [](const S &s) { W o(s.size() + 1, 0); o.resize(MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), o.data(), (int)o.size())); return o; }; W block; for (auto &s : ev) { block += wide(s); block += L'\0'; } block += L'\0';
    W line; for (char *const *a = argv; *a; a++) { W w = wide(*a), q = L"\""; size_t back = 0; for (wchar_t c : w) { if (c == '\\') back++; else { if (c == '"') q.append(back + 1, L'\\'); back = 0; } q += c; } q.append(back, L'\\'); line += (line.empty() ? L"" : L" ") + q + L"\""; }
    wchar_t exe[4096]; GetModuleFileNameW(nullptr, exe, 4096); STARTUPINFOW si{sizeof si}; PROCESS_INFORMATION pi; const bool ok = CreateProcessW(exe, line.data(), nullptr, nullptr, TRUE, CREATE_SUSPENDED | CREATE_UNICODE_ENVIRONMENT, block.data(), nullptr, &si, &pi); const int e = win_errno(); for (HANDLE h : mine) CloseHandle(h);
    if (!ok) { if (!exec) p.pid = 0; return bad(e); } p.win = pi.dwProcessId;
    if (!exec) { adopt(pid, pi.hProcess); ResumeThread(pi.hThread); CloseHandle(pi.hThread); return pid; }
    if (Proc *up = slot(p.parent)) { const HANDLE h = OpenProcess(PROCESS_DUP_HANDLE, FALSE, up->win); HANDLE d = nullptr; if (h) DuplicateHandle(GetCurrentProcess(), pi.hProcess, h, &d, 0, FALSE, DUPLICATE_SAME_ACCESS); p.next = (u64)d; ResumeThread(pi.hThread); TerminateProcess(GetCurrentProcess(), kExec); }
    // the first one: a Windows program waits for this process, so it stays, with nothing running in it, and ends as the new one does
    { const HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0); THREADENTRY32 t{sizeof t}; for (BOOL b = Thread32First(all, &t); b; b = Thread32Next(all, &t)) if (t.th32OwnerProcessID == GetCurrentProcessId() && t.th32ThreadID != GetCurrentThreadId()) if (const HANDLE h = OpenThread(THREAD_SUSPEND_RESUME, FALSE, t.th32ThreadID)) SuspendThread(h); }
    if (posix_gone) posix_gone(GetCurrentProcessId()); ResumeThread(pi.hThread); WaitForSingleObject(pi.hProcess, INFINITE); DWORD c = 1; GetExitCodeProcess(pi.hProcess, &c); TerminateProcess(GetCurrentProcess(), c); __builtin_unreachable();
}
// ---- file locks. Unix knows two sorts: a process's (fcntl), which go with whatever number of the file it uses and end when it closes any of them, and an open file's (flock, F_OFD_SETLK), which all who have it share. Windows' own belong to one handle and cannot be cut,
// so they stand in our table. Those of a program or a file that is gone are found and dropped when they are in somebody's way.
struct HeldLock { HeldLock() { for (u32 i = 0;; i++) { u32 z = 0; if (T->heldlock.compare_exchange_strong(z, GetCurrentProcessId())) return; if (i < 200) { YieldProcessor(); continue; } Sleep(i < 400 ? 0 : 1); if (i > 500 && i % 50 == 0) { const HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, z); const bool gone = !h || !WaitForSingleObject(h, 0); if (h) CloseHandle(h); if (gone && T->heldlock.compare_exchange_strong(z, GetCurrentProcessId())) return; } } } ~HeldLock() { T->heldlock = 0; } };
static S file_event(u64 id) { char b[64]; sprintf(b, "Local\\iosrun-file-%x-%llx", T->root.load(), id); return b; }
void posix_file_id(File &f) { init(); std::lock_guard l(f.mu); if (f.h2) return; f.count = ++T->files; f.h2 = CreateEventA(nullptr, TRUE, FALSE, file_event(f.count).c_str()); }   // lives as long as somebody has the file open
static bool holder_lives(const Held &h) {
    if (h.set) { const HANDLE e = OpenEventA(SYNCHRONIZE, FALSE, file_event(h.who).c_str()); if (e) CloseHandle(e); return e; }
    for (int k = 0; k < 3; k++) { Proc *p = slot((u32)h.who); if (!p || p->state == DEAD) return false; const u32 w = p->win; if (!w) return true; const HANDLE x = OpenProcess(SYNCHRONIZE, FALSE, w); const bool gone = !x || !WaitForSingleObject(x, 0); if (x) CloseHandle(x); if (!gone) return true; if (p->win == w) return false; } return true;   // an exec changes win
}
static void drop(u32 *at) { const u32 i = *at - 1; *at = T->held[i].next; T->held[i].next = T->spare; T->spare = i + 1; }
static u32 fresh() {
    for (int pass = 0; pass < 2; pass++) { if (const u32 i = T->spare) { T->spare = T->held[i - 1].next; return i; } if (T->used < kHeld) return ++T->used; for (u32 &c : T->chain) for (u32 *at = &c; *at;) if (holder_lives(T->held[*at - 1])) at = &T->held[*at - 1].next; else drop(at); } return 0;
}
// set: 0 fcntl's, 1 those of F_OFD_SETLK, 2 flock's, which do not meet the others. kind: 0 none, 1 to read, 2 to write. test: only tells who is in the way. 0, or -1 and EAGAIN or ENOLCK; in the way: in, from, to, who.
int posix_lock(File &f, int set, int &kind, u64 &from, u64 &to, int &who, bool test) {
    init(); BY_HANDLE_FILE_INFORMATION b; if (!GetFileInformationByHandle(f.h, &b)) return bad(EINVAL); if (set) posix_file_id(f); const u64 vol = b.dwVolumeSerialNumber, file = (u64)b.nFileIndexHigh << 32 | b.nFileIndexLow, me = set ? f.count.load() : g_me; const bool write = kind == 2;
    HeldLock l; u32 &chain = T->chain[(file * 0x9e3779b97f4a7c15 >> 40) % kChains]; auto here = [&](const Held &h) { return h.vol == vol && h.file == file && (h.set == 2) == (set == 2); }; auto mine = [&](const Held &h) { return h.set == set && h.who == me; };
    if (kind) for (u32 *at = &chain; *at;) { Held &h = T->held[*at - 1]; if (here(h) && !mine(h) && h.from < to && from < h.to && (write || h.write)) { if (holder_lives(h)) { if (test) { kind = h.write ? 2 : 1; from = h.from; to = h.to; who = h.set ? -1 : (int)h.who; return 0; } return bad(EAGAIN); } drop(at); continue; } at = &h.next; }
    if (test) { kind = 0; return 0; } u32 two = 0, one = 0; if (!(one = fresh()) || !(two = fresh())) { if (one) { T->held[one - 1].next = T->spare; T->spare = one; } return bad(ENOLCK); }
    auto put = [&](u32 i, u64 a, u64 z, bool w) { T->held[i - 1] = {vol, file, a, z, me, chain, (u8)set, w}; chain = i; }; u64 a = from, z = to;
    for (u32 *at = &chain; *at;) { Held &h = T->held[*at - 1]; if (!here(h) || !mine(h) || h.to < from || h.from > to) { at = &h.next; continue; } if (kind && h.write == write) { a = std::min(a, h.from); z = std::max(z, h.to); drop(at); continue; }   // the same: one piece
        if (h.to == from || h.from == to) { at = &h.next; continue; } if (h.from < from && h.to > to) { const u64 end = h.to; const bool w = h.write; h.to = from; put(two, to, end, w); two = 0; break; } if (h.from < from) h.to = from; else if (h.to > to) h.from = to; else { drop(at); continue; } at = &h.next; }
    if (kind) { put(one, a, z, write); one = 0; } for (const u32 i : {one, two}) if (i) { T->held[i - 1].next = T->spare; T->spare = i; } return 0;
}
extern "C" {
int getpid(void) { init(); return g_me; }
int getppid(void) { init(); Proc *p = slot(g_me); return p ? p->parent.load() : 0; }
int getpgid(int n) { init(); Proc *p = slot(n ? n : g_me); return p ? (int)p->group : bad(ESRCH); }
int getpgrp(void) { return getpgid(0); }
int getsid(int n) { init(); Proc *p = slot(n ? n : g_me); return p ? (int)p->session : bad(ESRCH); }
int setsid(void) { init(); Proc &p = *slot(g_me); if (p.group == g_me) return bad(EPERM); p.group = p.session = g_me; return g_me; }
int setpgid(int n, int g) { init(); Proc *p = slot(n ? n : g_me); if (!p) return bad(ESRCH); p->group = g ? g : p->pid.load(); return 0; }
int waitpid(int n, int *st, int fl) { return wait4(n, st, fl, nullptr); }
int wait4(int n, int *st, int fl, struct rusage *u) { if (u) memset(u, 0, sizeof *u); int s = 0; const int r = find(n > 0 ? 1 : n == -1 ? 0 : 2, n < -1 ? -n : n ? n : getpgrp(), fl & ~WNOWAIT, s, true, fl & WUNTRACED); if (r > 0 && st) *st = s; return r; }
int waitid(int t, int n, siginfo_t *i, int fl) { int s = 0; const int r = find(t, n, fl, s, fl & WEXITED, fl & WSTOPPED); if (i) memset(i, 0, sizeof *i); if (r <= 0) return r; if (i) { i->si_signo = SIGCHLD; i->si_pid = r; i->si_uid = getuid(); i->si_code = WIFSTOPPED(s) ? CLD_STOPPED : WIFSIGNALED(s) ? CLD_KILLED : CLD_EXITED; i->si_status = WIFEXITED(s) ? WEXITSTATUS(s) : WIFSTOPPED(s) ? WSTOPSIG(s) : WTERMSIG(s); } return 0; }
int kill(int n, int s) {
    init(); if (s < 0 || s > 63) return bad(EINVAL); if (n <= 0) { const u32 g = n ? -n : getpgrp(); int k = 0; bool me = false; for (Proc &p : T->p) if (const u32 pid = p.pid; pid && (n == -1 ? pid != g_me : p.group == g)) { if (pid == g_me) me = true; else k += !kill(pid, s); } if (me) { k++; if (s) posix_raise(s); } return k ? 0 : bad(ESRCH); }
    if ((u32)n == g_me) return s ? posix_raise(s) : 0; Proc *p = slot(n); if (!p) return bad(ESRCH); if (!s) return 0;
    if (s == SIGSTOP) return stop(*p); if (s == SIGCONT) go_on(*p); if (s == SIGKILL) { for (int k = 0; k < 100; k++) { const u32 w = p->win; const HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, w); if (h) p->code = kSignal | s; const bool ok = h && TerminateProcess(h, kSignal | s); if (h) CloseHandle(h); if (p->win == w) return ok || !h || GetLastError() == ERROR_ACCESS_DENIED ? 0 : bad_win(); Sleep(1); } return 0; }   // again if it was becoming another one
    p->pending |= 1ull << s; SetEvent(T->bell[n % kProcs]); return 0;
}
}
