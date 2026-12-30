// IP sockets, by Windows' own. The phone sees the network that pasta gives it on Linux: en0 with 10.0.2.15, the router 10.0.2.2 and a name server 10.0.2.3, which is the PC's.
// - Out to the internet: an ordinary socket of the PC's. It is never bound to a port that others could reach: nobody outside can come in, and Windows' firewall has nothing to ask.
// - Inside the phone, 127.0.0.1 is an address of the phone's own in 127.0.0.0/8 (home(1); ::1 is home(6)), and whatever is bound is bound there.
//   A service of the PC's that listens on every address would answer on the phone's too, so nothing is sent inside unless a socket is bound at exactly that address (taken()).
//   Which of the two a socket is, is decided when it connects or sends; one that was bound before and goes out then gets a new Windows socket.
// - There is no IPv6 beyond the phone, as on Linux: IPv6 sockets are IPv4 ones underneath. But when the phone connects to a site that has an IPv6 address too, the PC goes there over IPv6 first,
//   as its browsers do, and over IPv4 if that is not there within 250 ms (race()). The phone sees the IPv4 address in both cases. IOSRUN_IPV6=0: never.
// - DHCP and ARP, with which iOS makes sure of its network, are answered here (wire()).
// Windows' functions are asked for by name: socket() and the others are Linux's in this folder.
#include "win.h"
#include <cstdarg>
#include <iptypes.h>
using SOCK = UINT_PTR; struct Buf { ULONG len; char *buf; }; struct Poll { SOCK fd; SHORT events, revents; }; using Addr = struct sockaddr_in;
#define FN(r, n, a) r(WINAPI *n) a = (r(WINAPI *) a)(void *)GetProcAddress(lib, #n)
struct Ws { HMODULE lib = LoadLibraryW(L"ws2_32.dll"); FN(int, WSAStartup, (WORD, void *)); FN(SOCK, WSASocketW, (int, int, int, void *, DWORD, DWORD)); FN(int, bind, (SOCK, const Addr *, int)); FN(int, listen, (SOCK, int)); FN(int, connect, (SOCK, const Addr *, int)); FN(SOCK, accept, (SOCK, Addr *, int *)); FN(int, closesocket, (SOCK)); FN(int, shutdown, (SOCK, int));
    FN(int, getsockname, (SOCK, Addr *, int *)); FN(int, getsockopt, (SOCK, int, int, char *, int *)); FN(int, setsockopt, (SOCK, int, int, const char *, int)); FN(int, ioctlsocket, (SOCK, long, ULONG *)); FN(int, WSAIoctl, (SOCK, DWORD, void *, DWORD, void *, DWORD, DWORD *, void *, void *)); FN(int, WSAPoll, (Poll *, ULONG, int)); FN(int, WSAEventSelect, (SOCK, HANDLE, long));
    FN(int, WSASendTo, (SOCK, Buf *, DWORD, DWORD *, DWORD, const Addr *, int, void *, void *)); FN(int, WSARecvFrom, (SOCK, Buf *, DWORD, DWORD *, DWORD *, Addr *, int *, void *, void *)); FN(const char *, inet_ntop, (int, const void *, char *, size_t)); FN(int, inet_pton, (int, const char *, void *)); Ws() { char b[1024]; WSAStartup(0x0202, b); } };
static Ws &ws() { static Ws &w = *new Ws; return w; }
enum : u32 { BOUND = 1, HOME = 2, STARTED = 4, UP = 8, LISTENS = 16, NAMES = 32, NODELAY = 64, ALIVE = 128, REUSE = 256, INWARD = 512, INWARD6 = 1024 };      // File::left. HOME: the Windows socket is bound inside the phone. NAMES: talks to the name server. INWARD: datagrams go to a fixed place inside the phone
static constexpr u32 ip(u32 a, u32 b, u32 c, u32 d) { return htonl(a << 24 | b << 16 | c << 8 | d); }
static constexpr u32 kSelf = ip(10, 0, 2, 15), kRouter = ip(10, 0, 2, 2), kNames = ip(10, 0, 2, 3), kLoop = ip(127, 0, 0, 1); static constexpr u8 kMac[6] = {0x52, 0x54, 0, 0x12, 0x34, 0x56}, kFar[6] = {0x52, 0x55, 10, 0, 2, 2};
static u32 home(u32 k) { static const u32 p = GetProcessId(posix_root()) >> 2; return ip(127, 64 | (p >> 8 & 63), p & 255, k); }
static bool internet() { static const bool y = [] { const char *q = getenv("IOSRUN_INTERNET"); return !(q && *q == '0'); }(); return y; }
static int err(int e = GetLastError()) {
    switch (e) { case 10035: return EAGAIN; case 10004: return EINTR; case 10013: return EADDRINUSE; case 10014: return EFAULT; case 10022: return EINVAL; case 10024: return EMFILE; case 10036: return EINPROGRESS; case 10037: return EALREADY; case 10038: return ENOTSOCK; case 10040: return EMSGSIZE; case 10045: return EOPNOTSUPP; case 10048: return EADDRINUSE; case 10049: return EADDRNOTAVAIL;
    case 10050: return ENETDOWN; case 10051: return ENETUNREACH; case 10053: case 10052: case 10054: return ECONNRESET; case 10055: return ENOBUFS; case 10056: return EISCONN; case 10057: return ENOTCONN; case 10058: return EPIPE; case 10060: return ETIMEDOUT; case 10061: return ECONNREFUSED; case 10064: case 10065: return EHOSTUNREACH; } return win_errno(e);     // 10013 (a bind): the port is another's, or kept by Windows
}
static u32 pc_names() {                                                                       // the PC's name server; asked again now and then, since the PC may change its network
    static std::mutex mu; static u32 a = 0; static u64 at = 0; std::lock_guard l(mu); if (const u64 t = GetTickCount64(); !at || t - at > 5000) { at = t; using Fn = DWORD(WINAPI *)(FIXED_INFO *, ULONG *); static const Fn ask = (Fn)(void *)GetProcAddress(LoadLibraryW(L"iphlpapi.dll"), "GetNetworkParams"); ULONG n = 0; ask(nullptr, &n); std::vector<char> b(n + sizeof(FIXED_INFO)); n = (ULONG)b.size();
        if (!ask((FIXED_INFO *)b.data(), &n)) for (IP_ADDR_STRING *i = &((FIXED_INFO *)b.data())->DnsServerList; i; i = i->Next) if (u32 v; ws().inet_pton(2, i->IpAddress.String, &v) == 1 && v) { a = v; break; } } return a;
}

// ---- addresses. In File::name (our end) and peer they stand as the phone sees them: "address port"; always IPv4, 127.0.0.1 for ::1 and 0 for ::
struct End { u32 a = 0; u16 port = 0; }; static S text(End e) { char b[32]; sprintf(b, "%x %u", e.a, ntohs(e.port)); return b; } static End end_of(const S &s) { u32 a = 0, p = 0; sscanf(s.c_str(), "%x %u", &a, &p); return {a, htons((u16)p)}; }
static bool six(const File &f) { return f.fam == AF_INET6; }
static int take(const struct sockaddr *a, socklen_t n, End &e, bool &loop6) {
    loop6 = false; if (a->sa_family == AF_INET && n >= 8) { auto &i = *(const struct sockaddr_in *)a; e = {i.sin_addr.s_addr, i.sin_port}; return 0; } if (a->sa_family != AF_INET6 || n < 24) return EAFNOSUPPORT;
    auto &i = *(const struct sockaddr_in6 *)a; const u8 *b = i.sin6_addr.s6_addr; static const u8 z[16]{}, map[12] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff}; e = {0, i.sin6_port}; if (!memcmp(b, z, 16)) return 0; if (!memcmp(b, z, 15) && b[15] == 1) { e.a = kLoop; loop6 = true; return 0; } if (!memcmp(b, map, 12)) { memcpy(&e.a, b + 12, 4); return 0; } return ENETUNREACH;
}
static int give(const File &f, End e, struct sockaddr *a, socklen_t *n) {
    if (!a || !n) return 0; struct sockaddr_in6 s{}; socklen_t k = sizeof(struct sockaddr_in); if (!six(f)) { auto &i = (struct sockaddr_in &)s; i.sin_family = AF_INET; i.sin_port = e.port; i.sin_addr.s_addr = e.a; } else { k = sizeof s; s.sin6_family = AF_INET6; s.sin6_port = e.port; u8 *b = s.sin6_addr.s6_addr; if (e.a == kLoop) b[15] = 1; else if (e.a) { b[10] = b[11] = 0xff; memcpy(b + 12, &e.a, 4); } } memcpy(a, &s, std::min(k, *n)); *n = k; return 0;
}
static End seen(const File &f, const Addr &a) { const u32 v = a.sin_addr.s_addr; return {v == home(1) || v == home(6) ? kLoop : v == home(2) ? kRouter : f.left & NAMES && a.sin_port == htons(53) && v == pc_names() ? kNames : v, a.sin_port}; }      // a Windows address as the phone sees it
static Addr real(u32 a, u16 port) { Addr r{}; r.sin_family = AF_INET; r.sin_port = port; r.sin_addr.s_addr = a; return r; }
static bool taken(bool stream, const Addr &a) {
    using Fn = DWORD(WINAPI *)(void *, DWORD *, BOOL, ULONG, int, ULONG); static const HMODULE lib = LoadLibraryW(L"iphlpapi.dll"); static const Fn tcp = (Fn)(void *)GetProcAddress(lib, "GetExtendedTcpTable"), udp = (Fn)(void *)GetProcAddress(lib, "GetExtendedUdpTable"); std::vector<u32> b(4096); DWORD n = (DWORD)b.size() * 4, e;
    while ((e = (stream ? tcp : udp)(b.data(), &n, FALSE, 2, 0, 0)) == ERROR_INSUFFICIENT_BUFFER) { n += 4096; b.resize(n / 4); n = (DWORD)b.size() * 4; } if (e) return false; const u32 step = stream ? 5 : 2, at = stream ? 1 : 0;      // rows: (state,) address, port (, the other end); listeners only
    for (u32 i = 0; i < b[0]; i++) { const u32 *r = &b[1 + i * step + at]; if (r[0] == a.sin_addr.s_addr && (u16)r[1] == a.sin_port) return true; } return false;
}
enum Way { INSIDE, OUTSIDE, NOWHERE }; static Way way(File &f, End e, bool loop6, Addr &to, int &why) {     // NOWHERE with why 0: into the void, as a network that nobody listens on
    why = 0; const u32 h = ntohl(e.a); if (!e.a || e.a == kSelf || e.a == kLoop) { to = real(home(loop6 || (six(f) && !e.a) ? 6 : 1), e.port); return INSIDE; } if (h >> 24 == 127) { why = ECONNREFUSED; return NOWHERE; } if (h >> 28 >= 14) return NOWHERE;
    if (!internet()) { why = ENETUNREACH; return NOWHERE; } if (e.a == kNames) { const u32 n = pc_names(); if (!n || e.port != htons(53)) { why = e.port == htons(53) ? ENETUNREACH : ECONNREFUSED; return NOWHERE; } f.left |= NAMES; to = real(n, e.port); return OUTSIDE; }
    if (h >> 8 == 0x0a0002) { why = EHOSTUNREACH; return (h & 255) == 255 ? why = 0, NOWHERE : NOWHERE; } to = real(e.a, e.port); return OUTSIDE;
}

// ---- the IPv6 addresses of the sites that the phone asks for. The program that asks (mDNSResponder) is not the one that connects, so they lie in memory that all of the phone's programs see.
struct Six { u8 a[16]; }; struct Site { std::atomic<u32> seq; u32 v4, n, mixed; u64 name, at; Six six[4]; }; static constexpr u32 kSites = 1024;      // seq: odd while it is written. mixed: several names are at this address; then only what all of them have
static Site *sites() {
    static Site *const t = [] { const char *q = getenv("IOSRUN_IPV6"); if ((q && *q == '0') || !internet()) return (Site *)nullptr; char n[64]; sprintf(n, "Local\\iosrun-sites-%lu", GetProcessId(posix_root())); const HANDLE h = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, kSites * sizeof(Site), n); return h ? (Site *)MapViewOfFile(h, FILE_MAP_WRITE, 0, 0, 0) : nullptr; }(); return t;
}
static Site &site(u32 v4) { return sites()[(v4 * 2654435761u) >> 22]; } static constexpr u64 kHour = 3600000;
static bool near_by(u32 v4) { const u32 h = ntohl(v4); return h >> 24 == 10 || h >> 24 == 127 || h >> 20 == 0xac1 || h >> 16 == 0xc0a8 || h >> 16 == 0xa9fe || h >> 22 == 0x191; }       // of the PC's own network: left as it is
static void site_put(u32 v4, u64 name, const std::vector<Six> &six) {
    if (near_by(v4)) return; Site &s = site(v4); u32 q = s.seq; if (q & 1 || !s.seq.compare_exchange_strong(q, q + 1)) return; const u64 t = GetTickCount64();
    if (s.v4 != v4 || t - s.at > kHour || (s.name == name && !s.mixed)) { s.v4 = v4; s.name = name; s.mixed = 0; s.at = t; s.n = 0; for (auto &x : six) if (s.n < 4) s.six[s.n++] = x; }
    else { s.mixed = 1; u32 k = 0; for (u32 i = 0; i < s.n; i++) for (auto &x : six) if (!memcmp(&x, &s.six[i], 16)) { s.six[k++] = x; break; } s.n = k; } s.seq = q + 2;
}
static bool site_get(u32 v4, Six &o) { if (!sites()) return false; Site &s = site(v4); const u32 q = s.seq.load(std::memory_order_acquire); if (q & 1) return false; const bool ok = s.v4 == v4 && s.n && s.n <= 4 && GetTickCount64() - s.at <= kHour; o = s.six[0]; std::atomic_thread_fence(std::memory_order_acquire); return ok && s.seq == q; }
struct Asked { bool done = false; std::vector<Six> six; std::vector<u32> v4; u64 at = 0; }; static std::mutex g_askmu; static std::map<S, Asked> &g_asked = *new std::map<S, Asked>;
static u64 name_id(const S &n) { u64 h = 14695981039346656037ull; for (const char c : n) h = (h ^ (u8)c) * 1099511628211ull; return h; }
static S question(const u8 *p, size_t n, u32 &type, size_t &end) { S o; size_t i = 12; if (n < 17 || p[4] || p[5] != 1) return {}; while (i < n && p[i]) { const u8 k = p[i]; if (k > 63 || i + 1 + k >= n) return {}; if (!o.empty()) o += '.'; for (u8 j = 0; j < k; j++) o += (char)tolower(p[i + 1 + j]); i += 1 + k; } if (i + 5 > n) return {}; type = p[i + 1] << 8 | p[i + 2]; end = i + 5; return o; }
static DWORD WINAPI ask_six(void *q) {                                                         // asks Windows, which answers from what it knows already or from its own name server
    const std::unique_ptr<S> name((S *)q); struct Rec { Rec *next; char *name; WORD type, len; DWORD flags, ttl, x; union { Six six; char *s[4]; }; }; using Ask = LONG(WINAPI *)(const char *, WORD, DWORD, void *, Rec **, void *); using Drop = void(WINAPI *)(Rec *, int); static const HMODULE lib = LoadLibraryW(L"dnsapi.dll"); static const Ask ask = (Ask)(void *)GetProcAddress(lib, "DnsQuery_UTF8"); static const Drop drop = (Drop)(void *)GetProcAddress(lib, "DnsRecordListFree");
    std::vector<Six> v; Rec *r = nullptr; if (ask && !ask(name->c_str(), 28, 0, nullptr, &r, nullptr)) for (const Rec *i = r; i; i = i->next) if (i->type == 28 && (i->six.a[0] & 0xe0) == 0x20) v.push_back(i->six); if (r && drop) drop(r, 1);      // only addresses of the internet, 2000::/3
    std::lock_guard l(g_askmu); Asked &a = g_asked[*name]; a.done = true; a.six = v; for (const u32 x : a.v4) site_put(x, name_id(*name), v); a.v4.clear(); return 0;
}
static void names_sent(const u8 *p, size_t n) {
    u32 type; size_t end; if (!sites() || n < 17 || p[2] & 0x80) return; const S name = question(p, n, type, end); if (name.empty() || type != 1) return; { std::lock_guard l(g_askmu); if (g_asked.size() > 500) std::erase_if(g_asked, [](auto &x) { return x.second.done; }); Asked &a = g_asked[name]; const u64 t = GetTickCount64(); if (a.at && (!a.done || t - a.at < 2000)) return; a = {}; a.at = t; }
    if (const HANDLE h = CreateThread(nullptr, 262144, ask_six, new S(name), STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr)) CloseHandle(h);
}
static void names_came(const u8 *p, size_t n) {
    u32 type; size_t i; if (!sites() || n < 17 || !(p[2] & 0x80)) return; const S name = question(p, n, type, i); if (name.empty() || type != 1) return; std::vector<u32> v4; for (int k = p[6] << 8 | p[7]; k-- && i < n;) { while (i < n && p[i] && p[i] < 192) i += 1 + p[i]; i += i < n && p[i] ? 2 : 1; if (i + 10 > n) break; const u32 t = p[i] << 8 | p[i + 1], z = p[i + 8] << 8 | p[i + 9]; i += 10; if (i + z > n) break; if (t == 1 && z == 4) { u32 a; memcpy(&a, p + i, 4); v4.push_back(a); } i += z; }
    std::lock_guard l(g_askmu); const auto a = g_asked.find(name); if (a == g_asked.end()) return; if (a->second.done) for (const u32 x : v4) site_put(x, name_id(name), a->second.six); else a->second.v4 = v4;
}

// ---- the Windows socket
static void settle(File &f, SOCK s) { ULONG one = 1; ws().ioctlsocket(s, 0x8004667e, &one); if (f.type == SOCK_DGRAM) { DWORD off = 0, k; ws().WSAIoctl(s, 0x9800000c, &off, 4, nullptr, 0, &k, nullptr, nullptr); } auto on = [&](u32 bit, int level, int o) { const int v = 1; if (f.left & bit) ws().setsockopt(s, level, o, (const char *)&v, 4); }; on(NODELAY, 6, 1); on(ALIVE, 0xffff, 8); on(REUSE, 0xffff, 4); if (f.type == SOCK_DGRAM) { const int v = 1; ws().setsockopt(s, 0xffff, 0x20, (const char *)&v, 4); } }   // 0x9800000c: a datagram that nobody took is no error of the next read
static SOCK fresh(File &f, int fam = 2) { const SOCK s = ws().WSASocketW(fam, f.type == SOCK_STREAM ? 1 : 2, 0, nullptr, 0, 0x81); if (s != ~(SOCK)0) settle(f, s); return s; }
static HANDLE news(File &f) { std::lock_guard l(f.mu); if (!f.h2) { f.h2 = CreateEventW(nullptr, TRUE, FALSE, nullptr); if (f.fam != AF_PACKET) { settle(f, (SOCK)f.h); ws().WSAEventSelect((SOCK)f.h, f.h2, 0x3b); } } return f.h2; }      // read, write, accept, connect, close. A socket that came from another process gets ours now
static int renew(File &f) { const SOCK s = fresh(f); if (s == ~(SOCK)0) return bad(err()); std::lock_guard l(f.mu); const SOCK old = (SOCK)f.h; f.h = (HANDLE)s; if (f.h2) ws().WSAEventSelect(s, f.h2, 0x3b); f.left &= ~(HOME | BOUND); ws().closesocket(old); return 0; }
void inet_close(HANDLE h) { ws().closesocket((SOCK)h); }
static u16 port_of(File &f);
static int home_bind(File &f, u16 port, bool loop6) { const Addr a = real(home(loop6 ? 6 : 1), port); if (ws().bind((SOCK)f.h, &a, sizeof a)) return bad(err()); f.left |= HOME; return 0; }
static int inward(File &f) { return f.left & HOME ? 0 : port_of(f) && renew(f) ? -1 : home_bind(f, 0, false); }      // a datagram socket that sends inside must be found there by the answer
static u16 port_of(File &f) { struct sockaddr_in6 b{}; auto &a = (Addr &)b; int n = sizeof b; return ws().getsockname((SOCK)f.h, &a, &n) ? 0 : a.sin_port; }
static int fault(File &f) { int e = 0, n = 4; ws().getsockopt((SOCK)f.h, 0xffff, 0x1007, (char *)&e, &n); if (e) f.err = err(e); return f.err; }
// A connection that is tried over IPv6 (f.h) and, after 250 ms or when that fails, over IPv4 too (f.alt): the first that is there becomes the socket. False: neither is yet
static constexpr SOCK kNo = ~(SOCK)0;
static bool race_start(File &f, const Addr &to) {
    Six six; if (!site_get(to.sin_addr.s_addr, six)) return false; const SOCK s = fresh(f, 23); if (s == kNo) return false; struct sockaddr_in6 a{}; a.sin6_family = 23; a.sin6_port = to.sin_port; memcpy(&a.sin6_addr, &six, 16);
    ws().WSAEventSelect(s, f.h2, 0x3b); if (ws().connect(s, (const Addr *)&a, sizeof a) && GetLastError() != 10035) { ws().closesocket(s); return false; } std::lock_guard l(f.mu); ws().closesocket((SOCK)f.h); f.h = (HANDLE)s; f.left &= ~(HOME | BOUND); f.other = to.sin_addr.s_addr; f.port = to.sin_port; f.since = GetTickCount64(); return true;
}
static bool race(File &f) {
    std::lock_guard l(f.mu); if (!f.other) return true; auto is = [](HANDLE h) { Poll p{(SOCK)h, 0x10, 0}; ws().WSAPoll(&p, 1, 0); return p.revents & 1 || (p.revents & 2 && !(p.revents & 0x10)) ? -1 : p.revents & 0x10 ? 1 : 0; }; auto shut = [&](HANDLE &h) { if (h != INVALID_HANDLE_VALUE) ws().closesocket((SOCK)h); h = INVALID_HANDLE_VALUE; };
    const int a = is(f.h); if (a > 0) { shut(f.alt); f.other = 0; return true; } const bool second = f.alt != INVALID_HANDLE_VALUE;
    if (!second && (a < 0 || GetTickCount64() - f.since >= 250)) { const SOCK s = fresh(f); if (s != kNo) { const Addr to = real(f.other, f.port); ws().WSAEventSelect(s, f.h2, 0x3b); if (ws().connect(s, &to, sizeof to) && GetLastError() != 10035) { if (a >= 0) { ws().closesocket(s); f.other = 0; return true; } } f.alt = (HANDLE)s; } else if (a < 0) { f.other = 0; return true; } }
    if (f.alt == INVALID_HANDLE_VALUE) return false; const int b = is(f.alt); if (b > 0 || a < 0) { shut(f.h); f.h = f.alt; f.alt = INVALID_HANDLE_VALUE; f.other = 0; return true; } if (b < 0) { shut(f.alt); f.other = 0; return true; } return false;      // what is left goes on alone
}
// What is ready, as Linux' poll says it
static short level(File &f) {
    if (f.fam == AF_PACKET) { std::lock_guard l(f.mu); return (short)((f.packets.empty() ? 0 : POLLIN) | POLLOUT); } if (f.type == SOCK_STREAM && !(f.left & (STARTED | LISTENS))) return f.err ? POLLIN | POLLOUT | POLLERR | POLLHUP : POLLOUT | POLLHUP;
    if (f.other && !race(f)) return 0; Poll p{(SOCK)f.h, 0x110, 0}; ws().WSAPoll(&p, 1, 0); const bool in = p.revents & 0x100, out = p.revents & 0x10, bad_ = p.revents & 1, over = p.revents & 2; if (f.left & LISTENS) return in ? POLLIN : 0; if (f.type != SOCK_STREAM) return (short)((in ? POLLIN : 0) | (out ? POLLOUT : 0));
    if (!(f.left & UP)) { if (bad_ || (over && !out)) { fault(f); if (!f.err) f.err = ECONNREFUSED; f.left &= ~STARTED; return POLLIN | POLLOUT | POLLERR | POLLHUP; } if (!out) return 0; f.left |= UP; }
    short r = out && !f.shut ? POLLOUT : 0; if (f.shut) r |= POLLOUT; if (in || over || f.eof) { char c; Buf b{1, &c}; DWORD k = 0, fl = 2; const int x = f.eof ? 0 : ws().WSARecvFrom((SOCK)f.h, &b, 1, &k, &fl, nullptr, nullptr, nullptr, nullptr); const int e = x ? GetLastError() : 0; if (!x && k) r |= POLLIN; else if (!x) { f.eof = true; r |= POLLIN | POLLRDHUP | (f.shut ? POLLHUP : 0); } else if (e != 10035) { f.err = err(e); r |= POLLIN | POLLOUT | POLLRDHUP | POLLERR | POLLHUP; } } return r;
}
short inet_ready(File &f, short want) { return level(f) & (want | POLLHUP | POLLERR); }
// For epoll: rings when something has changed. Ask what is ready after this, not before. ms: look again after so long all the same
HANDLE inet_bell(File &f, bool out, int &ms) { const HANDLE h = news(f); ResetEvent(h); ms = out && f.left & UP ? 5 : f.other ? 50 : 100; return h; }
static int await(File &f, short want, int ms) { const i64 end = posix_now() + ms * 1000000ll; for (;;) { const HANDLE h = news(f); ResetEvent(h); if (inet_ready(f, want)) return 0; const i64 t = posix_now(); if (ms > 0 && t >= end) return bad(EAGAIN); const i64 till = t + (want & POLLOUT ? 10 : 100) * 1000000ll; if (posix_wait_till(h, ms > 0 ? std::min(till, end) : till) == WAIT_IO_COMPLETION) return bad(EINTR); } }

// ---- the wire: what the phone sends to everyone on its network. DHCP goes on as a letter from the router to port 68 inside the phone; ARP answers wait at the packet socket that asked.
static void dhcp(const u8 *q, size_t n) {
    if (n < 240 || q[0] != 1 || !internet()) return; int kind = 0; for (size_t i = 240; i + 1 < n && q[i] != 255; i += q[i] ? 2 + q[i + 1] : 1) if (q[i] == 53 && i + 2 < n) kind = q[i + 2]; if (kind != 1 && kind != 3 && kind != 8) return;
    S o(240, 0); auto *b = (u8 *)o.data(); memcpy(b, q, 44); b[0] = 2; b[3] = 0; memcpy(b + 16, &kSelf, 4); memcpy(b + 20, &kRouter, 4); static const u8 cookie[4] = {99, 130, 83, 99}; memcpy(b + 236, cookie, 4); auto put = [&](u8 t, const void *p, u8 k) { o += (char)t; o += (char)k; o.append((const char *)p, k); }; auto word = [&](u8 t, u32 v) { put(t, &v, 4); };
    const u8 is = kind == 1 ? 2 : 5; put(53, &is, 1); word(54, kRouter); word(51, htonl(86400)); word(1, htonl(0xffffff00)); word(3, kRouter); word(6, kNames); o += (char)255; o.resize(std::max<size_t>(o.size(), 300), 0);
    const SOCK s = ws().WSASocketW(2, 2, 0, nullptr, 0, 0x81); const int one = 1; ws().setsockopt(s, 0xffff, 4, (const char *)&one, 4); const Addr from = real(home(2), htons(67)), to = real(home(1), htons(68)); if (!ws().bind(s, &from, sizeof from)) { Buf v{(ULONG)o.size(), o.data()}; DWORD k; ws().WSASendTo(s, &v, 1, &k, 0, &to, sizeof to, nullptr, nullptr); } ws().closesocket(s);
}
static void wire(File &f, const u8 *p, size_t n) {
    if (n >= 42 && p[12] == 8 && p[13] == 6 && p[21] == 1) { u32 who; memcpy(&who, p + 38, 4); if ((who != kRouter && who != kNames) || !internet()) return; S o((const char *)p, 42); auto *b = (u8 *)o.data(); memcpy(b, p + 6, 6); memcpy(b + 6, kFar, 6); b[21] = 2; memcpy(b + 22, kFar, 6); memcpy(b + 28, &who, 4); memcpy(b + 32, p + 22, 10); o.resize(60, 0); { std::lock_guard l(f.mu); if (f.packets.size() < 64) f.packets.push_back(o); } SetEvent(news(f)); return; }
    if (n > 42 && p[12] == 8 && !p[13] && p[23] == 17) { const size_t h = 14 + (p[14] & 15) * 4; if (n > h + 8 && p[h + 2] == 0 && p[h + 3] == 67) dhcp(p + h + 8, n - h - 8); }
}

// ---- the calls
int inet_socket(int fam, int t, int proto) {
    const int k = t & 15; if (fam != AF_PACKET && k != SOCK_STREAM && k != SOCK_DGRAM) return bad(EPROTONOSUPPORT); if (proto && fam != AF_PACKET && proto != (k == SOCK_STREAM ? IPPROTO_TCP : IPPROTO_UDP)) return bad(EPROTONOSUPPORT);
    FileP f = file_new(File::INET, INVALID_HANDLE_VALUE, O_RDWR | (t & O_NONBLOCK)); f->fam = fam; f->type = k; if (fam != AF_PACKET) { const SOCK s = fresh(*f); if (s == ~(SOCK)0) return bad(err()); f->h = (HANDLE)s; } return file_put(f, t & SOCK_CLOEXEC);
}
int inet_bind(File &f, const struct sockaddr *a, socklen_t n) {
    if (f.fam == AF_PACKET) { f.count = (u64)((const struct sockaddr_ll *)a)->sll_ifindex; return 0; } End e; bool l6; if (const int x = take(a, n, e, l6)) return bad(x == ENETUNREACH ? EADDRNOTAVAIL : x); if (f.left & (BOUND | STARTED)) return bad(EINVAL); const u32 h = ntohl(e.a); if (e.a && e.a != kLoop && e.a != kSelf && !(f.type == SOCK_DGRAM && h >> 28 >= 14)) return bad(EADDRNOTAVAIL);
    if (home_bind(f, e.port, l6 || (six(f) && !e.a))) return -1; f.left |= BOUND; f.name = text({e.a, e.port ? e.port : port_of(f)}); return 0;
}
int inet_listen(File &f, int n) { if (f.type != SOCK_STREAM) return bad(EOPNOTSUPP); if (f.left & STARTED) return bad(EINVAL); if (!(f.left & HOME)) { if (home_bind(f, 0, six(f))) return -1; f.left |= BOUND; f.name = text({0, port_of(f)}); } if (ws().listen((SOCK)f.h, n > 0 ? n : 1)) return bad(err()); f.left |= LISTENS; return 0; }
int inet_accept(File &f, struct sockaddr *a, socklen_t *n, int fl) {
    if (!(f.left & LISTENS)) return bad(EINVAL); for (;;) { news(f); Addr r{}; int k = sizeof r; const SOCK s = ws().accept((SOCK)f.h, &r, &k); if (s == ~(SOCK)0) { if (const int e = err(); e != EAGAIN) return bad(e); if (f.fl & O_NONBLOCK) return bad(EAGAIN); if (await(f, POLLIN, f.rto)) return -1; continue; }
        ws().WSAEventSelect(s, nullptr, 0); FileP g = file_new(File::INET, (HANDLE)s, O_RDWR | (fl & O_NONBLOCK)); g->fam = f.fam; g->type = f.type; g->left = STARTED | UP | BOUND | HOME | (f.left & (NODELAY | ALIVE)); settle(*g, s); End me = end_of(f.name); if (!me.a) me.a = kLoop; const End e = seen(f, r); g->name = text(me); g->peer = text(e); give(f, e, a, n); return file_put(g, fl & SOCK_CLOEXEC); }
}
int inet_connect(File &f, const struct sockaddr *a, socklen_t n) {
    if (a->sa_family == 0 && f.type == SOCK_DGRAM) { f.peer.clear(); f.left &= ~(STARTED | UP | INWARD | INWARD6); return renew(f); } End e; bool l6; Addr to; int why; if (const int x = take(a, n, e, l6)) return bad(x); if (f.left & LISTENS) return bad(EISCONN); if (f.type == SOCK_STREAM && f.left & STARTED) { level(f); if (f.left & UP) return bad(EISCONN); if (f.left & STARTED) return bad(EALREADY); return bad(fault(f)); }
    const Way w = way(f, e, l6, to, why); if (w == NOWHERE) return bad(why ? why : ENETUNREACH); if ((w == OUTSIDE && f.left & HOME) || (f.type == SOCK_STREAM && f.err)) { if (renew(f)) return -1; } f.err = 0; news(f);
    if (w == INSIDE) { if (f.type == SOCK_STREAM) { if (!taken(true, to)) return bad(ECONNREFUSED); } else if (inward(f)) return -1; } f.left &= ~(INWARD | INWARD6); if (w == INSIDE && f.type != SOCK_STREAM) f.left |= to.sin_addr.s_addr == home(6) ? INWARD6 : INWARD;
    if (!(w == OUTSIDE && f.type == SOCK_STREAM && race_start(f, to)) && ws().connect((SOCK)f.h, &to, sizeof to) && GetLastError() != 10035) return bad(err()); f.left |= STARTED; f.peer = text(e); if (f.type != SOCK_STREAM) { f.left |= UP; return 0; }
    if (f.fl & O_NONBLOCK) { const short r = level(f); if (f.left & UP) return 0; if (r & POLLERR) { const int x = f.err; f.err = 0; return bad(x); } return bad(EINPROGRESS); } for (;;) { if (await(f, POLLOUT, f.sto)) { if (errno == EAGAIN) errno = EINPROGRESS; return -1; } if (f.left & UP) return 0; const int x = f.err; f.err = 0; return bad(x ? x : ECONNREFUSED); }
}
int inet_shutdown(File &f, int how) { if (f.type == SOCK_STREAM && !(f.left & UP)) { level(f); if (!(f.left & UP)) return bad(ENOTCONN); } if (ws().shutdown((SOCK)f.h, how) && err() != ENOTCONN) return bad(err()); if (how != SHUT_RD) f.shut = true; if (how != SHUT_WR) f.eof = true; if (f.h2) SetEvent(f.h2); return 0; }
int inet_name(File &f, struct sockaddr *a, socklen_t *n, bool peer) {
    if (f.fam == AF_PACKET) { struct sockaddr_ll l{}; l.sll_family = AF_PACKET; l.sll_ifindex = (int)f.count; l.sll_halen = 6; memcpy(l.sll_addr, kMac, 6); memcpy(a, &l, std::min<size_t>(*n, sizeof l)); *n = sizeof l; return peer ? bad(ENOTCONN) : 0; } if (peer) { if (f.type == SOCK_STREAM && !(f.left & UP)) level(f); return !(f.left & UP) ? bad(ENOTCONN) : give(f, end_of(f.peer), a, n); }
    End e = end_of(f.name); if (f.left & STARTED && !e.a) { const u32 p = end_of(f.peer).a; e.a = p == kLoop || !p ? kLoop : kSelf; } if (!e.port) e.port = port_of(f); return give(f, e, a, n);
}
i64 inet_send(File &f, const struct iovec *v, size_t vn, int fl, const struct sockaddr *a, socklen_t an) {
    std::vector<Buf> b; size_t n = 0; for (size_t i = 0; i < vn; i++) { if (!v[i].iov_len) continue; if (!os_ready(v[i].iov_base, v[i].iov_len)) return bad(EFAULT); b.push_back({(ULONG)std::min<size_t>(v[i].iov_len, 1 << 30), (char *)v[i].iov_base}); n += b.back().len; } S all; auto whole = [&] { if (all.empty()) for (auto &x : b) all.append(x.buf, x.len); return (const u8 *)all.data(); };
    if (f.fam == AF_PACKET) { wire(f, whole(), n); return n; } const bool wait = !(f.fl & O_NONBLOCK || fl & MSG_DONTWAIT); Addr to; bool named = false; if (f.type == SOCK_STREAM) { if (!(f.left & UP)) { level(f); if (!(f.left & UP)) { if (f.left & STARTED) { if (!wait) return bad(EAGAIN); if (await(f, POLLOUT, f.sto)) return -1; } if (!(f.left & UP)) { const int e = f.err; f.err = 0; return bad(e ? e : EPIPE); } } } if (f.shut) return bad(EPIPE); if (!n) return 0; }
    else if (a) { End e; bool l6; int why; if (const int x = take(a, an, e, l6)) return bad(x); if (e.port == htons(67) && (e.a == kRouter || e.a == ~0u)) { dhcp(whole(), n); return n; } const Way w = way(f, e, l6, to, why); if (w == NOWHERE) return why ? bad(why) : (i64)n; if (w == OUTSIDE && f.left & HOME && renew(f)) return -1; if (w == INSIDE) { if (inward(f)) return -1; if (!taken(false, to)) return n; } named = true; }
    else if (!(f.left & UP)) return bad(EDESTADDRREQ); else if (f.left & (INWARD | INWARD6) && !taken(false, real(home(f.left & INWARD6 ? 6 : 1), end_of(f.peer).port))) return bad(ECONNREFUSED);
    if (f.type != SOCK_STREAM && f.left & NAMES) names_sent(whole(), n); if (b.empty()) b.push_back({0, (char *)&n});
    for (;;) { DWORD k = 0; if (!ws().WSASendTo((SOCK)f.h, b.data(), (DWORD)b.size(), &k, fl & MSG_OOB ? 1 : 0, named ? &to : nullptr, named ? sizeof to : 0, nullptr, nullptr)) return k; const int e = err(); if (e != EAGAIN) return bad(f.type != SOCK_STREAM && e == ECONNRESET ? ECONNREFUSED : e == ENOTCONN ? EPIPE : e); if (!wait) return bad(EAGAIN); if (await(f, POLLOUT, f.sto)) return -1; }
}
i64 inet_recv(File &f, const struct iovec *v, size_t vn, int fl, struct sockaddr *a, socklen_t *an, int *flags, End *from) {
    std::vector<Buf> b; size_t n = 0; for (size_t i = 0; i < vn; i++) { if (!v[i].iov_len) continue; if (!os_ready(v[i].iov_base, v[i].iov_len)) return bad(EFAULT); b.push_back({(ULONG)std::min<size_t>(v[i].iov_len, 1 << 30), (char *)v[i].iov_base}); n += b.back().len; } const bool wait = !(f.fl & O_NONBLOCK || fl & MSG_DONTWAIT), stream = f.type == SOCK_STREAM;
    if (f.fam == AF_PACKET) for (;;) { { std::unique_lock l(f.mu); if (!f.packets.empty()) { const S p = f.packets.front(); if (!(fl & MSG_PEEK)) f.packets.erase(f.packets.begin()); l.unlock(); size_t at = 0; for (auto &x : b) { const size_t k = std::min<size_t>(x.len, p.size() - at); memcpy(x.buf, p.data() + at, k); at += k; } return fl & MSG_TRUNC ? p.size() : at; } } if (!wait) return bad(EAGAIN); if (await(f, POLLIN, f.rto)) return -1; }
    if (stream && !(f.left & UP)) { level(f); if (!(f.left & UP)) { if (f.err) { const int e = f.err; f.err = 0; return bad(e); } if (!(f.left & STARTED)) return bad(ENOTCONN); } } if (stream && (f.eof || !n)) return 0; if (b.empty()) b.push_back({0, (char *)&n}); size_t done = 0;
    for (;;) { DWORD k = 0, g = (fl & MSG_PEEK ? 2 : 0) | (fl & MSG_OOB ? 1 : 0); Addr r{}; int z = sizeof r; const int x = ws().WSARecvFrom((SOCK)f.h, b.data(), (DWORD)b.size(), &k, &g, stream ? nullptr : &r, stream ? nullptr : &z, nullptr, nullptr), e = x ? GetLastError() : 0;
        if (!x || e == 10040) { if (stream && !k) { f.eof = !(fl & MSG_PEEK) || f.eof; return done; } done += k; if (e == 10040) { done = n; if (flags) *flags |= MSG_TRUNC; } if (!stream) { if (f.left & NAMES && !b.empty()) { S d; size_t m = std::min<size_t>(k, n); for (auto &x : b) { const size_t z = std::min<size_t>(x.len, m - d.size()); d.append(x.buf, z); } names_came((const u8 *)d.data(), d.size()); } const End s = seen(f, r); if (from) *from = s; give(f, s, a, an); return done; } if (an) *an = 0; if (!(fl & MSG_WAITALL) || fl & MSG_PEEK || done >= n) return done; while (k) { const ULONG c = std::min<ULONG>(k, b[0].len); b[0].len -= c; b[0].buf += c; k -= c; if (!b[0].len) b.erase(b.begin()); } continue; }
        if (e != 10035 && !(stream && e == 10057)) { if (done) return done; return bad(!stream && err(e) == ECONNRESET ? ECONNREFUSED : err(e)); } if (!wait) return done ? (i64)done : bad(EAGAIN); if (await(f, POLLIN, f.rto)) return done ? (i64)done : -1; }
}
i64 inet_recvmsg(File &f, struct msghdr *m, int fl) {
    End from; m->msg_flags = 0; socklen_t n = m->msg_name ? m->msg_namelen : 0; const i64 r = inet_recv(f, m->msg_iov, m->msg_iovlen, fl, (struct sockaddr *)m->msg_name, m->msg_name ? &n : nullptr, &m->msg_flags, &from); if (r < 0) return -1; m->msg_namelen = f.type == SOCK_STREAM ? 0 : n; const size_t room = m->msg_control ? m->msg_controllen : 0; m->msg_controllen = 0;
    if (f.tell && room >= CMSG_SPACE(sizeof(struct in_pktinfo))) { auto *h = (struct cmsghdr *)m->msg_control; h->cmsg_len = CMSG_LEN(sizeof(struct in_pktinfo)); h->cmsg_level = IPPROTO_IP; h->cmsg_type = IP_PKTINFO; auto &i = *(struct in_pktinfo *)CMSG_DATA(h); const bool lo = from.a == kLoop; i.ipi_ifindex = lo ? 1 : 2; i.ipi_spec_dst.s_addr = i.ipi_addr.s_addr = lo ? kLoop : kSelf; m->msg_controllen = CMSG_SPACE(sizeof i); } return r;
}
int inet_getopt(File &f, int l, int o, void *v, socklen_t *n) {
    if (l == IPPROTO_TCP && o == TCP_INFO) { if (f.type != SOCK_STREAM) return bad(EOPNOTSUPP); struct tcp_info i{}; const short r = level(f); i.tcpi_state = f.left & LISTENS ? TCP_LISTEN : !(f.left & STARTED) || r & POLLERR ? TCP_CLOSE : !(f.left & UP) ? TCP_SYN_SENT : f.eof ? f.shut ? TCP_CLOSE : TCP_CLOSE_WAIT : f.shut ? TCP_FIN_WAIT2 : TCP_ESTABLISHED; memcpy(v, &i, std::min<size_t>(*n, sizeof i)); *n = std::min<socklen_t>(*n, sizeof i); return 0; }
    int r = 0; if (l == SOL_SOCKET) switch (o) { case SO_DOMAIN: r = f.fam; break; case SO_TYPE: r = f.type; break; case SO_PROTOCOL: r = f.type == SOCK_STREAM ? IPPROTO_TCP : IPPROTO_UDP; break; case SO_ACCEPTCONN: r = !!(f.left & LISTENS); break; case SO_ERROR: if (f.type == SOCK_STREAM) level(f); r = f.err; f.err = 0; break; case SO_SNDBUF: case SO_RCVBUF: { int k = 4; ws().getsockopt((SOCK)f.h, 0xffff, o == SO_SNDBUF ? 0x1001 : 0x1002, (char *)&r, &k); r *= 2; break; } }   // twice what was set, as Linux tells it
    else if (l == IPPROTO_TCP && o == TCP_NODELAY) r = !!(f.left & NODELAY); if (*n < 4) return bad(EINVAL); *(int *)v = r; *n = 4; return 0;
}
int inet_setopt(File &f, int l, int o, const void *p, socklen_t n) {
    if (f.fam == AF_PACKET && !(l == SOL_SOCKET && o == SO_RCVTIMEO)) return 0; const int v = n >= 4 ? *(const int *)p : 0; auto flag = [&](u32 bit, int level, int opt) { f.left = v ? f.left | bit : f.left & ~bit; ws().setsockopt((SOCK)f.h, level, opt, (const char *)&v, 4); return 0; };
    if (l == IPPROTO_TCP && o == TCP_NODELAY) return flag(NODELAY, 6, 1); if (l == IPPROTO_IP && o == IP_PKTINFO) { f.tell = v; return 0; } if (l != SOL_SOCKET) return 0;
    switch (o) { case SO_KEEPALIVE: return flag(ALIVE, 0xffff, 8); case SO_REUSEADDR: case SO_REUSEPORT: return f.type == SOCK_DGRAM ? flag(REUSE, 0xffff, 4) : 0; case SO_SNDBUF: case SO_RCVBUF: ws().setsockopt((SOCK)f.h, 0xffff, o == SO_SNDBUF ? 0x1001 : 0x1002, (const char *)&v, 4); return 0;      // reusing a TCP port means stealing it on Windows, which gives a finished one back by itself
    case SO_LINGER: { const u16 g[2] = {(u16)v, (u16)(n >= 8 ? ((const int *)p)[1] : 0)}; ws().setsockopt((SOCK)f.h, 0xffff, 0x80, (const char *)g, 4); return 0; } case SO_RCVTIMEO: case SO_SNDTIMEO: { if (n < sizeof(struct timeval)) return bad(EINVAL); auto &t = *(const struct timeval *)p; (o == SO_RCVTIMEO ? f.rto : f.sto) = (int)std::min<i64>(t.tv_sec * 1000 + (t.tv_usec + 999) / 1000, 1 << 30); return 0; } } return 0;
}
int inet_ioctl(File &f, unsigned long what, void *v) {
    if (what == FIONREAD) { ULONG k = 0; if (f.fam == AF_PACKET) k = f.packets.empty() ? 0 : (ULONG)f.packets[0].size(); else if (ws().ioctlsocket((SOCK)f.h, 0x4004667f, &k)) return bad(err()); *(int *)v = (int)k; return 0; } auto &q = *(struct ifreq *)v; const u32 i = if_nametoindex(q.ifr_name);
    if (what != SIOCGIFMTU && what != SIOCGIFHWADDR && what != SIOCGIFADDR && what != SIOCGIFFLAGS) return bad(ENOTTY); if (!i) return bad(ENODEV); if (what == SIOCGIFMTU) q.ifr_mtu = i == 1 ? 65536 : 1500; else if (what == SIOCGIFFLAGS) q.ifr_flags = i == 1 ? 0x49 : 0x1043; else { q.ifr_addr = {}; if (what == SIOCGIFHWADDR) { q.ifr_hwaddr.sa_family = i == 1 ? 772 : 1; if (i == 2) memcpy(q.ifr_hwaddr.sa_data, kMac, 6); } else { auto &s = (struct sockaddr_in &)q.ifr_addr; s.sin_family = AF_INET; s.sin_addr.s_addr = i == 1 ? kLoop : kSelf; } } return 0;
}
extern "C" {
unsigned if_nametoindex(const char *n) { return !strcmp(n, "lo") ? 1 : !strcmp(n, "en0") && internet() ? 2 : 0; }
char *if_indextoname(unsigned i, char *n) { if (i != 1 && !(i == 2 && internet())) { errno = ENXIO; return nullptr; } return strcpy(n, i == 1 ? "lo" : "en0"); }
int getifaddrs(struct ifaddrs **o) {
    struct All { struct ifaddrs i[2]; struct sockaddr_in a[4]; char n[2][8]; }; auto *x = (All *)calloc(1, sizeof(All)); if (!x) return bad(ENOMEM); const int n = internet() ? 2 : 1; const u32 a[4] = {kLoop, ip(255, 0, 0, 0), kSelf, ip(255, 255, 255, 0)};
    for (int k = 0; k < n; k++) { strcpy(x->n[k], k ? "en0" : "lo"); for (int j = 0; j < 2; j++) { x->a[k * 2 + j].sin_family = AF_INET; x->a[k * 2 + j].sin_addr.s_addr = a[k * 2 + j]; } auto &i = x->i[k]; i.ifa_name = x->n[k]; i.ifa_flags = k ? 0x1043 : 0x49; i.ifa_addr = (struct sockaddr *)&x->a[k * 2]; i.ifa_netmask = (struct sockaddr *)&x->a[k * 2 + 1]; if (k + 1 < n) i.ifa_next = &x->i[k + 1]; } *o = x->i; return 0;
}
void freeifaddrs(struct ifaddrs *i) { free(i); }
const char *inet_ntop(int f, const void *a, char *b, socklen_t n) { const char *r = ws().inet_ntop(f == AF_INET6 ? 23 : f, a, b, n); if (!r) errno = ENOSPC; return r; }
int inet_pton(int f, const char *s, void *a) { return ws().inet_pton(f == AF_INET6 ? 23 : f, s, a); }
in_addr_t inet_addr(const char *s) { u32 a; return inet_pton(AF_INET, s, &a) == 1 ? a : ~0u; }
}
