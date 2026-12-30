// Pipes, local sockets, and waiting for many files at once. Everything here is made of Windows' named pipes: the system itself notices when the last holder of an end has gone.
// A socket is a pipe of messages, each with a head (Head) and, if files go along, their description. The handles of files on their way are kept by the first process of the phone, which outlives all others.
// A bound address is a mailbox: some pipe ends that wait for a letter. Who sends a datagram there writes one letter; who connects makes a new pair of ends and sends one of them.
#include "win.h"
#include <map>
#include <winternl.h>
struct Head { u32 magic, len, text, last, pid; }; static constexpr u32 kMagic = 0x6b636f73, kRoom = 262144, kPart = 32768;
static HANDLE mine() { static thread_local struct E { HANDLE h = CreateEventW(nullptr, TRUE, FALSE, nullptr); ~E() { CloseHandle(h); } } e; return e.h; }
static S fresh_name() { static std::atomic<u32> n; char b[64]; sprintf(b, "iosrun-%lx-%x", GetCurrentProcessId(), ++n); return b; }
static HANDLE server(const S &name, DWORD dir, bool msg, DWORD most) { return CreateNamedPipeA(("\\\\.\\pipe\\" + name).c_str(), dir | FILE_FLAG_OVERLAPPED, (msg ? PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE : 0) | PIPE_REJECT_REMOTE_CLIENTS, most, kRoom, kRoom, 0, nullptr); }
static HANDLE client(const S &name, DWORD acc, bool msg) { const HANDLE h = CreateFileA(("\\\\.\\pipe\\" + name).c_str(), acc, 0, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr); if (h != INVALID_HANDLE_VALUE && msg && acc & GENERIC_READ) { DWORD m = PIPE_READMODE_MESSAGE; SetNamedPipeHandleState(h, &m, nullptr, nullptr); } return h; }
int pipe_pair(HANDLE &r, HANDLE &w, bool msg) { const S n = fresh_name(); r = server(n, (msg ? PIPE_ACCESS_DUPLEX : PIPE_ACCESS_INBOUND | WRITE_DAC) | FILE_FLAG_FIRST_PIPE_INSTANCE, msg, 1); if (r == INVALID_HANDLE_VALUE) return bad_win(); w = client(n, msg ? GENERIC_READ | GENERIC_WRITE : GENERIC_WRITE | FILE_READ_ATTRIBUTES, msg); if (w == INVALID_HANDLE_VALUE) { const int e = win_errno(); CloseHandle(r); return bad(e); } return 0; }
// One read or write to its end, or until a signal comes. -1: Windows' error in e
static i64 whole(HANDLE h, void *p, DWORD n, bool out, DWORD &e) {
    OVERLAPPED o{}; o.hEvent = mine(); DWORD k = 0; const bool ok = out ? WriteFile(h, p, n, &k, &o) : ReadFile(h, p, n, &k, &o); e = ok ? 0 : GetLastError(); if (ok || e == ERROR_MORE_DATA) { GetOverlappedResult(h, &o, &k, FALSE); return k; } if (e != ERROR_IO_PENDING) return -1;
    if (GetOverlappedResultEx(h, &o, &k, INFINITE, TRUE)) { e = 0; return k; } e = GetLastError(); if (e == ERROR_MORE_DATA) return k; if (e == WAIT_IO_COMPLETION) { CancelIoEx(h, &o); if (GetOverlappedResult(h, &o, &k, TRUE) || GetLastError() == ERROR_MORE_DATA) { e = 0; return k; } e = WAIT_IO_COMPLETION; } return -1;
}
static int err_of(DWORD e) { return e == WAIT_IO_COMPLETION ? EINTR : win_errno(e); }
static bool gone(DWORD e) { return e == ERROR_BROKEN_PIPE || e == ERROR_PIPE_NOT_CONNECTED || e == ERROR_NO_DATA || e == ERROR_BAD_PIPE; }
struct LocalInfo { ULONG type, config, most, current, inQuota, readable, outQuota, writable, state, end; };
static bool local(HANDLE h, LocalInfo &i) { using Fn = NTSTATUS(NTAPI *)(HANDLE, PIO_STATUS_BLOCK, PVOID, ULONG, int); static const Fn q = (Fn)(void *)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationFile"); IO_STATUS_BLOCK s; return q(h, &s, &i, sizeof i, 24) >= 0; }
static i64 has(HANDLE h) { DWORD n = 0; if (PeekNamedPipe(h, nullptr, 0, nullptr, &n, nullptr)) return n; return gone(GetLastError()) ? -1 : 0; }          // -1: the other end has gone and nothing is left
static i64 room(HANDLE h) { LocalInfo i; if (!local(h, i)) return kRoom; return i.state != 3 ? -1 : i.writable; }
bool pipe_wait(HANDLE h, int ms) { OVERLAPPED o{}; o.hEvent = mine(); DWORD k; char c; if (ReadFile(h, &c, 0, &k, &o) || GetLastError() != ERROR_IO_PENDING) return true; if (GetOverlappedResultEx(h, &o, &k, ms < 0 ? INFINITE : ms, TRUE)) return true; const DWORD e = GetLastError(); if (e != WAIT_TIMEOUT && e != WAIT_IO_COMPLETION) return true; CancelIoEx(h, &o); GetOverlappedResult(h, &o, &k, TRUE); if (e == WAIT_IO_COMPLETION) { errno = EINTR; return false; } return true; }
i64 pipe_io(File &f, void *p, size_t n, bool out) {
    DWORD e; if (!out) { if (f.fl & O_NONBLOCK) { const i64 k = has(f.h); if (!k) return bad(EAGAIN); if (k < 0) return 0; } const i64 r = whole(f.h, p, (DWORD)std::min<size_t>(n, 1 << 30), false, e); if (r > 0) f.count += r; return r >= 0 ? r : gone(e) ? 0 : bad(err_of(e)); }
    size_t done = 0; while (done < n) { size_t k = std::min<size_t>(n - done, kPart); if (f.fl & O_NONBLOCK) { const i64 m = room(f.h); if (m < 0) { errno = EPIPE; return done ? (i64)done : -1; } if (!m || (n <= 4096 && m < (i64)n)) return done ? (i64)done : bad(EAGAIN); k = std::min<size_t>(k, m); } const i64 r = whole(f.h, (char *)p + done, (DWORD)k, true, e); if (r < 0) return done ? (i64)done : bad(gone(e) ? EPIPE : err_of(e)); done += r; posix_wrote(); } return done;
}

// ---- pipes with a name. The file is only a mark; who opens it shares memory and an event ("there is something") that are named after it. Whether anybody reads or writes is told by two more events, which exist as long as somebody holds them: Windows lets go of them also when a program dies.
struct Ring { u64 sum; u32 at, n; u8 d[65536]; };      // sum: all that was ever written
static bool exists(const S &n) { const HANDLE h = OpenEventA(SYNCHRONIZE, FALSE, n.c_str()); if (h) CloseHandle(h); return h; }
static Ring *ring_of(File &f) { Ring *r = f.ring; if (!r && f.h2) { r = (Ring *)MapViewOfFile(f.h2, FILE_MAP_ALL_ACCESS, 0, 0, 0); Ring *was = nullptr; if (r && !f.ring.compare_exchange_strong(was, r)) { UnmapViewOfFile(r); r = was; } } return r; }
struct Alone { HANDLE m; Alone(File &f) : m(f.more[0]) { WaitForSingleObject(m, INFINITE); } ~Alone() { ReleaseMutex(m); } };
FileP fifo_open(const S &p, const S &name, int fl) {
    const S n = "Local\\iosrun-fifo-" + name; const int how = fl & 3; if (how == O_WRONLY && fl & O_NONBLOCK && !exists(n + "-r")) { errno = ENXIO; return nullptr; }
    FileP f = file_new(File::FIFO, CreateEventA(nullptr, TRUE, FALSE, n.c_str()), fl, p); f->name = n; f->h2 = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Ring), (n + "-b").c_str()); f->more.push_back(CreateMutexA(nullptr, FALSE, (n + "-m").c_str())); if (how != O_WRONLY) f->more.push_back(CreateEventA(nullptr, TRUE, FALSE, (n + "-r").c_str())); if (how != O_RDONLY) f->more.push_back(CreateEventA(nullptr, TRUE, FALSE, (n + "-w").c_str()));
    if (!f->h || !f->more[0] || !ring_of(*f)) { errno = ENOMEM; return nullptr; } if (how != O_RDWR && !(fl & O_NONBLOCK)) while (!exists(n + (how ? "-r" : "-w"))) if (SleepEx(2, TRUE) == WAIT_IO_COMPLETION) { errno = EINTR; return nullptr; } f->shut = !(fl & O_NONBLOCK); return f;       // shut: somebody has written, so that his going is an end
}
u32 fifo_has(File &f) { Ring *r = ring_of(f); if (!r) return 0; Alone l(f); return r->n; }
i64 fifo_io(File &f, void *p, size_t n, bool out) {
    Ring *r = ring_of(f); if (!r) return bad(EIO); constexpr u32 z = sizeof r->d; size_t done = 0; for (;;) {
        if (out && !exists(f.name + "-r")) return done ? (i64)done : bad(EPIPE);
        { Alone l(f); if (!out && r->n) { const u32 k = (u32)std::min<size_t>(n, r->n), a = std::min(k, z - r->at); memcpy(p, r->d + r->at, a); memcpy((u8 *)p + a, r->d, k - a); r->at = (r->at + k) % z; r->n -= k; f.shut = true; if (!r->n) ResetEvent(f.h); return k; }
          if (out && r->n < z && (n > 4096 || z - r->n >= n)) { const u32 to = (r->at + r->n) % z, k = (u32)std::min<size_t>(n - done, z - r->n), a = std::min(k, z - to); memcpy(r->d + to, (u8 *)p + done, a); memcpy(r->d, (u8 *)p + done + a, k - a); r->n += k; r->sum += k; done += k; SetEvent(f.h); } }
        if (out && done) posix_wrote(); if (out && done == n) return done; if (!out && !exists(f.name + "-w")) return 0; if (f.fl & O_NONBLOCK) return done ? (i64)done : bad(EAGAIN);
        if ((out ? SleepEx(1, TRUE) : WaitForSingleObjectEx(f.h, 20, TRUE)) == WAIT_IO_COMPLETION) return done ? (i64)done : bad(EINTR); }
}
static short fifo_ready(File &f) {
    const u32 k = fifo_has(f); short r = 0; const int how = f.fl & 3; if (how != O_WRONLY) { const bool w = how == O_RDWR || exists(f.name + "-w"); if (w) f.shut = true; r = k ? POLLIN : 0; if (!w && f.shut) r |= POLLHUP; } if (how != O_RDONLY) r |= how != O_RDWR && !exists(f.name + "-r") ? POLLERR | POLLOUT : sizeof(Ring::d) - k >= 4096 ? POLLOUT : 0; return r;
}

// ---- letters
static u64 deposit(HANDLE h) { HANDLE d = nullptr; if (h && h != INVALID_HANDLE_VALUE) DuplicateHandle(GetCurrentProcess(), h, posix_root(), &d, 0, FALSE, DUPLICATE_SAME_ACCESS); return (u64)d; }
static HANDLE collect(u64 h) { HANDLE d = INVALID_HANDLE_VALUE; DuplicateHandle(posix_root(), (HANDLE)h, GetCurrentProcess(), &d, 0, FALSE, DUPLICATE_SAME_ACCESS | DUPLICATE_CLOSE_SOURCE); return d; }
static i64 write_letter(HANDLE h, const struct iovec *v, size_t vn, size_t n, const std::vector<FileP> &with, bool last, bool wait) {
    S t; for (const FileP &f : with) t += file_note(*f, deposit) + '\n'; if (!wait) { const i64 m = room(h); if (m < 0) return bad(EPIPE); if (m < (i64)(sizeof(Head) + t.size() + n)) return bad(EAGAIN); }
    S m(sizeof(Head), 0); *(Head *)m.data() = {kMagic, (u32)n, (u32)t.size(), last, (u32)getpid()}; m += t; size_t left = n; for (size_t i = 0; i < vn && left; i++) { const size_t k = std::min(left, v[i].iov_len); if (k && !os_ready(v[i].iov_base, k)) return bad(EFAULT); m.append((char *)v[i].iov_base, k); left -= k; }
    DWORD e; return whole(h, m.data(), (DWORD)m.size(), true, e) >= 0 ? (i64)n : bad(gone(e) ? EPIPE : err_of(e));
}
// The head of the next letter, if none is being read. 1: there is something, 0: nothing yet, -1: the end
static int open_letter(File &f, HANDLE h) {
    while (!f.left) { if (f.eof) return -1; const i64 k = has(h); if (k < 0) return -1; if (!k) return 0; Head d; DWORD e; if (whole(h, &d, sizeof d, false, e) != sizeof d || d.magic != kMagic) return -1; S t(d.text, 0); if (d.text) whole(h, t.data(), d.text, false, e);
        for (size_t a = 0, z; (z = t.find('\n', a)) != S::npos; a = z + 1) if (FileP g = file_noted(t.substr(a, z - a).c_str(), collect)) f.came.push_back(g); f.left = d.len; f.count = d.pid; if (d.last) f.eof = true; else if (!d.len && f.type != SOCK_STREAM) return 1; } return 1;
}
static HANDLE box_end(const S &name) { return server(name, PIPE_ACCESS_DUPLEX, true, PIPE_UNLIMITED_INSTANCES); }
static bool make_box(File &f) { f.name = fresh_name(); f.h2 = CreateEventA(nullptr, TRUE, FALSE, ("Local\\" + f.name).c_str()); for (int i = 0; i < 8; i++) { const HANDLE h = box_end(f.name); if (h == INVALID_HANDLE_VALUE) break; f.more.push_back(h); } return !f.more.empty(); }
static HANDLE *box_full(File &f) { for (HANDLE &h : f.more) { LocalInfo i; if (!local(h, i) || i.state == 2) continue; const i64 k = has(h); if (k > 0) return &h; if (k < 0) { const HANDLE n = box_end(f.name); if (n != INVALID_HANDLE_VALUE) { CloseHandle(h); h = n; } } } return nullptr; }     // state 2: nobody has come yet
static bool box_ready(File &f) { ResetEvent(f.h2); if (!box_full(f)) return false; SetEvent(f.h2); return true; }
static HANDLE box_open(const S &name) { for (int i = 0; i < 200; i++) { const HANDLE h = client(name, GENERIC_READ | GENERIC_WRITE, true); if (h != INVALID_HANDLE_VALUE) return h; if (GetLastError() != ERROR_PIPE_BUSY) break; Sleep(5); } errno = ECONNREFUSED; return INVALID_HANDLE_VALUE; }
static int box_of(const struct sockaddr *a, socklen_t n, S &name, S &path, int *pid = nullptr) { if (n < 3 || a->sa_family != AF_UNIX) return bad(EINVAL); const char *p = ((const struct sockaddr_un *)a)->sun_path; path.assign(p, strnlen(p, n - 2)); char b[96]; const ssize_t k = getxattr(path.c_str(), "ios.socket", b, 95); if (k < 0) return bad(errno == ENODATA ? ECONNREFUSED : errno); b[k] = 0; if (*b == '-') return bad(ECONNREFUSED); char *s = strchr(b, ' '); if (s) { *s = 0; if (pid) *pid = atoi(s + 1); } name = b; return 0; }
static int box_send(const S &name, const struct iovec *v, size_t vn, size_t n, const std::vector<FileP> &with) { const HANDLE h = box_open(name); if (h == INVALID_HANDLE_VALUE) return -1; const i64 r = write_letter(h, v, vn, n, with, false, true); const int e = errno; if (const HANDLE w = OpenEventA(EVENT_MODIFY_STATE, FALSE, ("Local\\" + name).c_str())) { SetEvent(w); CloseHandle(w); } CloseHandle(h); errno = e; return r < 0 ? -1 : (int)r; }

// ---- sockets
static FileP sock_of(int s) { FileP f = file_of(s); if (f && f->kind != File::SOCK && f->kind != File::LISTEN && f->kind != File::INET) { errno = ENOTSOCK; return nullptr; } return f; }
static bool bell(File &f, int ms) { const DWORD r = WaitForSingleObjectEx(f.h2, ms < 0 ? INFINITE : ms, TRUE); if (r == WAIT_IO_COMPLETION) { errno = EINTR; return false; } return true; }
static i64 receive(File &f, const struct iovec *v, size_t vn, int fl, std::vector<FileP> *files, int *flags) {
    size_t n = 0; for (size_t i = 0; i < vn; i++) { if (v[i].iov_len && !os_ready(v[i].iov_base, v[i].iov_len)) return bad(EFAULT); n += v[i].iov_len; } const bool box = !f.more.empty() && f.h == INVALID_HANDLE_VALUE; if (!box && f.h == INVALID_HANDLE_VALUE) return bad(f.type == SOCK_STREAM ? ENOTCONN : EAGAIN);
    for (;;) { { std::lock_guard l(f.in); HANDLE h = f.h; int r; if (box) { HANDLE *b = box_full(f); r = b ? (h = *b, open_letter(f, h)) : 0; } else r = open_letter(f, h); if (r < 0) return 0;
            if (r) { DWORD e = 0; size_t got = 0; const size_t want = std::min<size_t>(n, f.left); S b(want, 0); if (want) { if (fl & MSG_PEEK) { DWORD k = 0; PeekNamedPipe(h, b.data(), (DWORD)want, &k, nullptr, nullptr); got = k; } else { const i64 k = whole(h, b.data(), (DWORD)want, false, e); if (k < 0) return bad(err_of(e)); got = k; } }
                size_t at = 0; for (size_t i = 0; i < vn && at < got; i++) { const size_t k = std::min(got - at, v[i].iov_len); memcpy(v[i].iov_base, b.data() + at, k); at += k; } if (fl & MSG_PEEK) return got; f.left -= (u32)got;
                if (f.type != SOCK_STREAM) { if (f.left && flags) *flags |= MSG_TRUNC; char z[4096]; while (f.left) { const i64 k = whole(h, z, std::min<u32>(f.left, sizeof z), false, e); if (k <= 0) break; f.left -= (u32)k; } f.left = 0; } if (files) files->swap(f.came); f.came.clear(); return got; } }
        if (f.fl & O_NONBLOCK || fl & MSG_DONTWAIT) return bad(EAGAIN); if (box ? !(box_ready(f) || bell(f, -1)) : !pipe_wait(f.h, -1)) return -1; }
}
static i64 transmit(File &f, const struct iovec *v, size_t vn, int fl, const std::vector<FileP> &with, const struct sockaddr *to, socklen_t tn) {
    size_t n = 0; for (size_t i = 0; i < vn; i++) n += v[i].iov_len; if (to && f.type != SOCK_STREAM) { S name, path; if (box_of(to, tn, name, path)) return -1; return box_send(name, v, vn, n, with); } if (f.h == INVALID_HANDLE_VALUE) return bad(ENOTCONN); if (f.shut) return bad(EPIPE); const bool wait = !(f.fl & O_NONBLOCK || fl & MSG_DONTWAIT);
    if (f.type != SOCK_STREAM) return n > kRoom - 65536 ? bad(EMSGSIZE) : write_letter(f.h, v, vn, n, with, false, wait); if (!n) return 0; S all; if (vn > 1) for (size_t i = 0; i < vn; i++) { if (v[i].iov_len && !os_ready(v[i].iov_base, v[i].iov_len)) return bad(EFAULT); all.append((char *)v[i].iov_base, v[i].iov_len); } const char *p = vn > 1 ? all.data() : (char *)v[0].iov_base;
    size_t done = 0; while (done < n) { size_t k = std::min<size_t>(n - done, kPart); if (!wait) { const i64 m = room(f.h); if (m >= 0 && m < (i64)(sizeof(Head) + 4096)) return done ? (i64)done : bad(EAGAIN); if (m > 0) k = std::min<size_t>(k, m - sizeof(Head) - (with.empty() || done ? 0 : 2048)); } struct iovec o{(void *)(p + done), k}; const i64 r = write_letter(f.h, &o, 1, k, done ? std::vector<FileP>{} : with, false, wait); if (r < 0) return done ? (i64)done : -1; done += r; } return done;
}
i64 sock_io(File &f, void *p, size_t n, int fl, bool out) { struct iovec v{p, n}; if (f.kind == File::INET) return out ? inet_send(f, &v, 1, fl, nullptr, 0) : inet_recv(f, &v, 1, fl, nullptr, nullptr, nullptr, nullptr); return out ? transmit(f, &v, 1, fl, {}, nullptr, 0) : receive(f, &v, 1, fl, nullptr, nullptr); }
static FileP sock_new(int type, HANDLE h) { FileP f = file_new(File::SOCK, h, O_RDWR); f->fam = AF_UNIX; f->type = type; return f; }
static int give_name(const S &p, struct sockaddr *a, socklen_t *n) { struct sockaddr_un u{}; u.sun_family = AF_UNIX; strncpy(u.sun_path, p.c_str(), sizeof u.sun_path - 1); const socklen_t k = p.empty() ? 2 : (socklen_t)(3 + p.size()); if (a && n) { memcpy(a, &u, std::min(k, *n)); *n = k; } return 0; }
short posix_ready(File &f, short want) {
    if (f.kind == File::INET) return inet_ready(f, want); short r = 0; switch (f.kind) { case File::PIPE: if (f.fl & 3) { const i64 m = room(f.h); r = m < 0 ? POLLERR | POLLOUT : m >= 4096 ? POLLOUT : 0; } else { const i64 k = has(f.h); r = k > 0 ? POLLIN : k < 0 ? POLLHUP : 0; } break;
    case File::SOCK: if (f.h == INVALID_HANDLE_VALUE) { std::lock_guard l(f.in); r = f.more.empty() ? f.type == SOCK_STREAM ? POLLOUT | POLLHUP : POLLOUT : (box_ready(f) ? POLLIN : 0) | POLLOUT; break; } if (want & (POLLIN | POLLRDHUP)) { std::unique_lock l(f.in, std::try_to_lock); if (l) { const i64 k = f.left ? 1 : f.eof ? -2 : has(f.h); r |= k > 0 ? POLLIN : k == -1 ? POLLIN | POLLRDHUP | POLLHUP : k == -2 ? POLLIN | POLLRDHUP : 0; } } if (want & POLLOUT) { const i64 m = room(f.h); if (m < 0 || m > (i64)sizeof(Head) + 4096) r |= POLLOUT; } if (room(f.h) < 0 && has(f.h) < 0) r |= POLLHUP; break;
    case File::LISTEN: { std::lock_guard l(f.in); r = box_ready(f) ? POLLIN : 0; break; } case File::EVENT: r = f.count ? POLLIN | POLLOUT : POLLOUT; break; case File::CONSOLE: r = f.fl & 3 ? POLLOUT : 0; break; case File::PROCESS: r = posix_ended(f) ? POLLIN : 0; break; case File::FIFO: r = fifo_ready(f); break; default: r = POLLIN | POLLOUT; }
    return r & (want | POLLHUP | POLLERR);
}

// ---- epoll. Windows is asked to ring for each file that has nothing yet; then all are looked at again. Reads that wait belong to the thread that began them, so only the waiting thread begins them.
// EPOLLET: a pipe is told of once for the bytes in it, and again when more have come. While old ones lie there Windows has nothing to ring with: a write of this process does it, and what others write is looked for
struct Watch { FileP f; u32 ev; u64 data; bool armed; i64 seen = -1; short ends = 0; int rest = 1; HANDLE bell = nullptr, wait = nullptr; OVERLAPPED o{}; bool reading = false; HANDLE on = nullptr; };
struct Epoll { std::mutex mu; std::map<int, std::unique_ptr<Watch>> w; HANDLE wake = CreateEventW(nullptr, FALSE, FALSE, nullptr); ~Epoll() { CloseHandle(wake); } };
static VOID CALLBACK ring(void *e, BOOLEAN) { SetEvent((HANDLE)e); }
static void quiet(Watch &w) { if (w.wait) { UnregisterWaitEx(w.wait, INVALID_HANDLE_VALUE); w.wait = nullptr; } if (w.reading) { DWORD k; CancelIoEx(w.f->h, &w.o); GetOverlappedResult(w.f->h, &w.o, &k, TRUE); w.reading = false; } if (w.bell) { CloseHandle(w.bell); w.bell = nullptr; } }
static int listen_for(Watch &w, HANDLE wake) {                                               // after how many ms to look again all the same, since Windows has nothing to ring with; 0: not needed
    if (w.wait) { UnregisterWaitEx(w.wait, INVALID_HANDLE_VALUE); w.wait = nullptr; } File &f = *w.f; HANDLE on = nullptr; const bool in = w.ev & (EPOLLIN | EPOLLRDHUP);
    if (f.kind == File::INET) { int ms; on = inet_bell(f, w.ev & EPOLLOUT, ms); return RegisterWaitForSingleObject(&w.wait, on, ring, wake, INFINITE, WT_EXECUTEONLYONCE) ? ms : 5; }
    if (f.kind == File::FIFO && !(f.fl & 3)) return RegisterWaitForSingleObject(&w.wait, f.h, ring, wake, INFINITE, WT_EXECUTEONLYONCE) ? 20 : 5;      // nothing rings when the last writer goes
    if (f.kind == File::EVENT || f.kind == File::PROCESS || f.kind == File::FIFO) on = f.h; else if (f.kind == File::LISTEN || (f.kind == File::SOCK && f.h == INVALID_HANDLE_VALUE && f.h2)) on = f.h2;
    else if ((f.kind == File::PIPE && !(f.fl & 3)) || (f.kind == File::SOCK && in && f.h != INVALID_HANDLE_VALUE && !f.eof)) { if (!w.bell) w.bell = CreateEventW(nullptr, TRUE, FALSE, nullptr); if (w.reading && WaitForSingleObject(w.bell, 0) == WAIT_OBJECT_0) w.reading = false; if (!w.reading) { ResetEvent(w.bell); w.o = {}; w.o.hEvent = w.bell; static char c; DWORD k; if (ReadFile(f.h, &c, 0, &k, &w.o) || GetLastError() != ERROR_IO_PENDING) return 5; w.reading = true; } on = w.bell; }
    if (!on) return 5; const bool ok = RegisterWaitForSingleObject(&w.wait, on, ring, wake, INFINITE, WT_EXECUTEONLYONCE); return ok && !(w.ev & EPOLLOUT && f.kind != File::EVENT) ? 0 : 5;
}
// A file that nobody has open any more leaves the lists too, at once: who has the other end of it is waiting to hear that
static std::mutex &g_mu = *new std::mutex; static std::vector<std::weak_ptr<Epoll>> &g_all = *new std::vector<std::weak_ptr<Epoll>>;
void posix_closed(const FileP &f) {
    if (f->kind == File::DISK || f->kind == File::DIR) return; std::lock_guard g(g_mu); std::vector<std::shared_ptr<Epoll>> all; for (auto &w : g_all) if (auto e = w.lock()) all.push_back(e); long in = 1; for (auto &e : all) { std::lock_guard l(e->mu); for (auto &[fd, w] : e->w) in += w->f == f; } if (f.use_count() > in) return;
    for (auto &e : all) { std::lock_guard l(e->mu); for (auto i = e->w.begin(); i != e->w.end();) if (i->second->f == f) { quiet(*i->second); i = e->w.erase(i); } else ++i; }
}
static std::atomic<bool> g_edges;
static bool edgy(const File &f) { return f.kind == File::PIPE ? !(f.fl & 3) : f.kind == File::FIFO && (f.fl & 3) != O_WRONLY; }
static i64 arrived(File &f) { if (f.kind == File::FIFO) { Alone l(f); return ring_of(f)->sum; } const i64 read = f.count; return read + std::max<i64>(has(f.h), 0); }
static bool news(Watch &w, short r) {
    const i64 all = arrived(*w.f); const short ends = r & (POLLHUP | POLLERR | POLLRDHUP) & ~w.ends; const bool y = all > w.seen || ends; w.seen = all; w.ends |= ends; w.rest = y ? 1 : std::min(w.rest * 2, 20); return y;      // fewer than before: another process has read some
}
void posix_wrote() { if (!g_edges) return; std::lock_guard g(g_mu); for (auto &w : g_all) if (auto e = w.lock()) SetEvent(e->wake); }
extern "C" {
int epoll_create1(int fl) { FileP f = file_new(File::EPOLL, INVALID_HANDLE_VALUE, O_RDWR); f->ep = std::make_shared<Epoll>(); { std::lock_guard l(g_mu); g_all.push_back(f->ep); } return file_put(f, fl & EPOLL_CLOEXEC); }
int epoll_ctl(int e, int op, int fd, struct epoll_event *v) {
    const FileP q = file_of(e); if (!q) return -1; if (!q->ep) return bad(EINVAL); Epoll &p = *q->ep; std::lock_guard l(p.mu); auto i = p.w.find(fd); if (op == EPOLL_CTL_DEL) { if (i == p.w.end()) return bad(ENOENT); quiet(*i->second); p.w.erase(i); return 0; }
    if (op == EPOLL_CTL_MOD) { if (i == p.w.end()) return bad(ENOENT); Watch &o = *i->second; if (v->events & EPOLLET && !edgy(*o.f)) return bad(EINVAL); o.ev = v->events; o.data = v->data.u64; o.armed = true; o.seen = -1; o.ends = 0; SetEvent(p.wake); return 0; }
    const FileP f = file_of(fd); if (!f) return -1; if (i != p.w.end()) { if (i->second->f == f) return bad(EEXIST); quiet(*i->second); p.w.erase(i); } if (f->kind == File::DISK || f->kind == File::DIR || f->kind == File::EMPTY || f->kind == File::RANDOM || f->kind == File::PLACE) return bad(EPERM);
    if (v->events & EPOLLET) { if (!edgy(*f)) return bad(EINVAL); g_edges = true; } auto w = std::make_unique<Watch>(); w->f = f; w->ev = v->events; w->data = v->data.u64; w->armed = true; p.w[fd] = std::move(w); SetEvent(p.wake); return 0;
}
int epoll_wait(int e, struct epoll_event *v, int n, int ms) {
    const FileP q = file_of(e); if (!q) return -1; if (!q->ep) return bad(EINVAL); Epoll &p = *q->ep; const i64 end = ms < 0 ? INT64_MAX : posix_now() + ms * 1000000ll;
    for (;;) { int k = 0, soon = 0; { std::lock_guard l(p.mu); for (auto &[fd, w] : p.w) { if (!w->armed || k == n) continue; const short r = posix_ready(*w->f, (short)(w->ev & 0x203f)); if (r && w->ev & EPOLLET && !news(*w, r)) { soon = soon ? std::min(soon, w->rest) : w->rest; continue; } if (!r) { if (const int ms = listen_for(*w, p.wake)) soon = soon ? std::min(soon, ms) : ms; if (const short a = posix_ready(*w->f, (short)(w->ev & 0x203f)); !a || (w->ev & EPOLLET && !news(*w, a))) continue; else v[k] = {(u32)(u16)a, {.u64 = w->data}}; } else v[k] = {(u32)(u16)r, {.u64 = w->data}}; k++; if (w->ev & EPOLLONESHOT) w->armed = false; } }
        if (k) return k; const i64 t = posix_now(); if (t >= end) return 0; const i64 till = soon ? std::min(end, t + soon * 1000000ll) : end; if ((till == INT64_MAX ? WaitForSingleObjectEx(p.wake, INFINITE, TRUE) : posix_wait_till(p.wake, till)) == WAIT_IO_COMPLETION) return bad(EINTR); }
}
int poll(struct pollfd *p, nfds_t n, int ms) {
    static const HANDLE never = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    const i64 end = posix_now() + (ms < 0 ? 0 : ms) * 1000000ll; std::vector<FileP> f(n); for (nfds_t i = 0; i < n; i++) if (p[i].fd >= 0) f[i] = file_of(p[i].fd);
    for (;;) { int k = 0; for (nfds_t i = 0; i < n; i++) { p[i].revents = p[i].fd < 0 ? 0 : !f[i] ? POLLNVAL : posix_ready(*f[i], p[i].events); k += p[i].revents != 0; } if (k || !ms || (ms > 0 && posix_now() >= end)) return k; const i64 step = posix_now() + 1000000; if (posix_wait_till(never, ms > 0 ? std::min(end, step) : step) == WAIT_IO_COMPLETION) return bad(EINTR); }      // (SleepEx's milliseconds are up to two long, and eight of them add up)
}
int pselect(int n, fd_set *r, fd_set *w, fd_set *x, const struct timespec *t, const sigset_t *) {
    std::vector<struct pollfd> p; for (int i = 0; i < n; i++) { short e = (r && FD_ISSET(i, r) ? POLLIN : 0) | (w && FD_ISSET(i, w) ? POLLOUT : 0) | (x && FD_ISSET(i, x) ? POLLPRI : 0); if (e) p.push_back({i, e, 0}); }
    if (poll(p.data(), (nfds_t)p.size(), t ? (int)std::min<i64>(t->tv_sec * 1000 + (t->tv_nsec + 999999) / 1000000, 1 << 30) : -1) < 0) return -1; int k = 0; for (auto &q : p) { if (q.revents & POLLNVAL) return bad(EBADF); auto set = [&](fd_set *s, short e, short on) { if (!s || !(q.events & e)) return; if (q.revents & on) k++; else FD_CLR(q.fd, s); }; set(r, POLLIN, POLLIN | POLLHUP | POLLERR); set(w, POLLOUT, POLLOUT | POLLERR); set(x, POLLPRI, POLLPRI); } return k;
}
int select(int n, fd_set *r, fd_set *w, fd_set *x, struct timeval *t) { struct timespec s; if (t) { s.tv_sec = t->tv_sec; s.tv_nsec = t->tv_usec * 1000; } return pselect(n, r, w, x, t ? &s : nullptr, nullptr); }

int socket(int fam, int t, int proto) { if (fam == AF_INET || fam == AF_INET6 || fam == AF_PACKET) return inet_socket(fam, t, proto); if (fam != AF_UNIX) return bad(EAFNOSUPPORT); if (const int k = t & 15; k != SOCK_STREAM && k != SOCK_DGRAM && k != SOCK_SEQPACKET) return bad(EINVAL); FileP f = sock_new(t & 15, INVALID_HANDLE_VALUE); f->fl |= t & O_NONBLOCK; return file_put(f, t & SOCK_CLOEXEC); }
int socketpair(int fam, int t, int, int *s) { if (fam != AF_UNIX) return bad(EAFNOSUPPORT); HANDLE a, b; if (pipe_pair(a, b, true)) return -1; for (int i = 0; i < 2; i++) { FileP f = sock_new(t & 15, i ? b : a); f->fl |= t & O_NONBLOCK; f->count = getpid(); s[i] = file_put(f, t & SOCK_CLOEXEC); } return 0; }
int bind(int s, const struct sockaddr *a, socklen_t n) {
    const FileP f = sock_of(s); if (!f) return -1; if (f->kind == File::INET) return inet_bind(*f, a, n); if (n < 3 || a->sa_family != AF_UNIX || !f->path.empty()) return bad(EINVAL); const char *p = ((const struct sockaddr_un *)a)->sun_path; const S path(p, strnlen(p, n - 2)); const int d = open(path.c_str(), O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC, 0777); if (d < 0) return bad(errno == EEXIST ? EADDRINUSE : errno); close(d);
    if (f->type != SOCK_STREAM && !make_box(*f)) return bad(EMFILE); const S t = f->type == SOCK_STREAM ? "-" : f->name + " " + std::to_string(getpid()); if (setxattr(path.c_str(), "ios.socket", t.data(), t.size(), 0)) return -1; f->path = path; return 0; }
int listen(int s, int most) { const FileP f = sock_of(s); if (!f) return -1; if (f->kind == File::INET) return inet_listen(*f, most); if (f->kind == File::LISTEN) return 0; if (f->type != SOCK_STREAM || f->path.empty() || !make_box(*f)) return bad(EINVAL); const S t = f->name + " " + std::to_string(getpid()); if (setxattr(f->path.c_str(), "ios.socket", t.data(), t.size(), 0)) return -1; f->kind = File::LISTEN; return 0; }
int connect(int s, const struct sockaddr *a, socklen_t n) {
    const FileP f = sock_of(s); if (!f) return -1; if (f->kind == File::INET) return inet_connect(*f, a, n); if (f->h != INVALID_HANDLE_VALUE) return bad(EISCONN); S name, path; int pid = 0; if (box_of(a, n, name, path, &pid)) return -1; if (f->type != SOCK_STREAM) { const HANDLE h = box_open(name); if (h == INVALID_HANDLE_VALUE) return -1; f->h = h; f->peer = path; f->count = pid; return 0; }
    HANDLE x, y; if (pipe_pair(x, y, true)) return -1; { FileP g = sock_new(f->type, y); g->name = f->path; g->path = path; g->count = getpid(); char c = 1; const struct iovec v{&c, 1}; if (box_send(name, &v, 1, 1, {g}) < 0) { CloseHandle(x); return -1; } } f->h = x; f->peer = path; f->count = pid; return 0; }
int accept4(int s, struct sockaddr *a, socklen_t *n, int fl) { const FileP f = sock_of(s); if (!f) return -1; if (f->kind == File::INET) return inet_accept(*f, a, n, fl); if (f->kind != File::LISTEN) return bad(EINVAL); char c; const struct iovec v{&c, 1}; std::vector<FileP> g; for (;;) { if (receive(*f, &v, 1, 0, &g, nullptr) < 0) return -1; if (!g.empty()) break; } FileP x = g[0]; x->peer = x->name; x->name.clear(); x->fl = O_RDWR | (fl & O_NONBLOCK); give_name(x->peer, a, n); return file_put(x, fl & SOCK_CLOEXEC); }
int accept(int s, struct sockaddr *a, socklen_t *n) { return accept4(s, a, n, 0); }
int shutdown(int s, int how) { const FileP f = sock_of(s); if (!f) return -1; if (f->kind == File::INET) return inet_shutdown(*f, how); if (f->h == INVALID_HANDLE_VALUE) return bad(ENOTCONN); if (how != SHUT_RD && !f->shut) { write_letter(f->h, nullptr, 0, 0, {}, true, true); f->shut = true; } if (how != SHUT_WR) f->eof = true; return 0; }
int getsockname(int s, struct sockaddr *a, socklen_t *n) { const FileP f = sock_of(s); if (f && f->kind == File::INET) return inet_name(*f, a, n, false); return f ? give_name(f->path, a, n) : -1; }
int getpeername(int s, struct sockaddr *a, socklen_t *n) { const FileP f = sock_of(s); if (f && f->kind == File::INET) return inet_name(*f, a, n, true); return !f ? -1 : f->h == INVALID_HANDLE_VALUE ? bad(ENOTCONN) : give_name(f->peer, a, n); }
int getsockopt(int s, int l, int o, void *v, socklen_t *n) { const FileP f = sock_of(s); if (!f) return -1; if (f->kind == File::INET) return inet_getopt(*f, l, o, v, n); if (l != SOL_SOCKET) return bad(EOPNOTSUPP); if (o == SO_PEERCRED) { if (f->h == INVALID_HANDLE_VALUE) return bad(ENOTCONN); struct ucred c{(int)f->count.load(), getuid(), getgid()}; memcpy(v, &c, std::min<size_t>(*n, sizeof c)); *n = sizeof c; return 0; }
    int r = 0; switch (o) { case SO_DOMAIN: r = f->fam; break; case SO_TYPE: r = f->type; break; case SO_PRIORITY: r = f->prio; break; case SO_ACCEPTCONN: r = f->kind == File::LISTEN; break; case SO_SNDBUF: case SO_RCVBUF: r = kRoom; break; } if (*n < 4) return bad(EINVAL); *(int *)v = r; if (*n > 4) memset((char *)v + 4, 0, *n - 4); else *n = 4; return 0; }
int setsockopt(int s, int l, int o, const void *v, socklen_t n) { const FileP f = sock_of(s); if (!f) return -1; if (f->kind == File::INET) return inet_setopt(*f, l, o, v, n); if (l != SOL_SOCKET) return bad(EOPNOTSUPP); if (o == SO_PRIORITY && n >= 4) f->prio = *(const int *)v; return 0; }
ssize_t sendmsg(int s, const struct msghdr *m, int fl) { const FileP f = sock_of(s); if (!f) return -1; if (f->kind == File::INET) return inet_send(*f, m->msg_iov, m->msg_iovlen, fl, (struct sockaddr *)m->msg_name, m->msg_namelen); std::vector<FileP> w; if (m->msg_control) for (struct cmsghdr *h = CMSG_FIRSTHDR(m); h; h = CMSG_NXTHDR(m, h)) if (h->cmsg_level == SOL_SOCKET && h->cmsg_type == SCM_RIGHTS) for (size_t i = 0; i + 4 <= h->cmsg_len - CMSG_LEN(0); i += 4) { const FileP g = file_of(*(int *)(CMSG_DATA(h) + i)); if (!g) return -1; w.push_back(g); } return transmit(*f, m->msg_iov, m->msg_iovlen, fl, w, (struct sockaddr *)m->msg_name, m->msg_namelen); }
ssize_t recvmsg(int s, struct msghdr *m, int fl) { const FileP f = sock_of(s); if (!f) return -1; if (f->kind == File::INET) return inet_recvmsg(*f, m, fl); std::vector<FileP> g; m->msg_flags = 0; const i64 r = receive(*f, m->msg_iov, m->msg_iovlen, fl, &g, &m->msg_flags); if (r < 0) return -1; m->msg_namelen = 0; size_t can = m->msg_control && m->msg_controllen >= CMSG_LEN(4) ? (m->msg_controllen - CMSG_LEN(0)) / 4 : 0; if (g.size() > can) { g.resize(can); m->msg_flags |= MSG_CTRUNC; } if (g.empty()) { m->msg_controllen = 0; return r; }
    auto *h = (struct cmsghdr *)m->msg_control; h->cmsg_len = CMSG_LEN(g.size() * 4); h->cmsg_level = SOL_SOCKET; h->cmsg_type = SCM_RIGHTS; for (size_t i = 0; i < g.size(); i++) ((int *)CMSG_DATA(h))[i] = file_put(g[i], fl & MSG_CMSG_CLOEXEC); m->msg_controllen = std::min<size_t>(m->msg_controllen, CMSG_SPACE(g.size() * 4)); return r; }
ssize_t send(int s, const void *p, size_t n, int fl) { const FileP f = sock_of(s); return f ? sock_io(*f, (void *)p, n, fl, true) : -1; }
ssize_t recv(int s, void *p, size_t n, int fl) { const FileP f = sock_of(s); return f ? sock_io(*f, p, n, fl, false) : -1; }
ssize_t sendto(int s, const void *p, size_t n, int fl, const struct sockaddr *a, socklen_t z) { const FileP f = sock_of(s); struct iovec v{(void *)p, n}; if (f && f->kind == File::INET) return inet_send(*f, &v, 1, fl, a, z); return f ? transmit(*f, &v, 1, fl, {}, a, z) : -1; }
ssize_t recvfrom(int s, void *p, size_t n, int fl, struct sockaddr *a, socklen_t *z) { if (const FileP f = sock_of(s); f && f->kind == File::INET) { struct iovec v{p, n}; return inet_recv(*f, &v, 1, fl, a, z, nullptr, nullptr); } if (z) *z = 0; return recv(s, p, n, fl); }
}
