// Linux's file calls on NTFS. Paths: /c/Users/... Characters that Windows forbids in names are written as WSL and Cygwin do (0xf000 + the character). Links are NTFS's own or those that WSL makes; both are read.
// Extended attributes are streams of the file (name:user.ios). Rights are kept in a stream too, when they are not the usual ones.
#include "win.h"
extern "C" __declspec(dllimport) int __cdecl _open_osfhandle(intptr_t, int);                    // io.h is ours
#include <string_view>
#include <winternl.h>
#include <bcrypt.h>
#include <cwctype>
static_assert(FileDispositionInfoEx == 21 && FileRenameInfoEx == 22);                         // Windows' numbers; the compiler's header counts them wrong for an older version
static constexpr int kMax = 16384; static struct { FileP f; bool cloexec; } g_fd[kMax]; static std::mutex &g_mu = *new std::mutex; static mode_t g_umask = 022;

int win_errno(DWORD e) {
    switch (e) { case ERROR_FILE_NOT_FOUND: case ERROR_PATH_NOT_FOUND: case ERROR_INVALID_NAME: case ERROR_BAD_PATHNAME: case ERROR_BAD_NETPATH: return ENOENT; case ERROR_ACCESS_DENIED: case ERROR_WRITE_PROTECT: case ERROR_PRIVILEGE_NOT_HELD: return EACCES; case ERROR_SHARING_VIOLATION: case ERROR_LOCK_VIOLATION: return EBUSY;
    case ERROR_ALREADY_EXISTS: case ERROR_FILE_EXISTS: return EEXIST; case ERROR_DIR_NOT_EMPTY: return ENOTEMPTY; case ERROR_NOT_ENOUGH_MEMORY: case ERROR_OUTOFMEMORY: case ERROR_COMMITMENT_LIMIT: return ENOMEM; case ERROR_DISK_FULL: return ENOSPC; case ERROR_INVALID_HANDLE: return EBADF; case ERROR_NOACCESS: return EFAULT; case ERROR_DIRECTORY: return ENOTDIR;
    case ERROR_NOT_SAME_DEVICE: return EXDEV; case ERROR_BROKEN_PIPE: case ERROR_NO_DATA: return EPIPE; case ERROR_TOO_MANY_OPEN_FILES: return EMFILE; case ERROR_CANT_RESOLVE_FILENAME: return ELOOP; case ERROR_FILENAME_EXCED_RANGE: return ENAMETOOLONG; case ERROR_INVALID_PARAMETER: case ERROR_NEGATIVE_SEEK: return EINVAL; case ERROR_NOT_SUPPORTED: case ERROR_INVALID_FUNCTION: return EOPNOTSUPP; case ERROR_USER_MAPPED_FILE: return ETXTBSY; default: return EIO; }
}
// ---- numbers
static FileP make(File::Kind k, HANDLE h, int fl, S path = "") { auto f = std::make_shared<File>(); f->kind = k; f->h = h; f->fl = fl; f->path = std::move(path); return f; }
FileP file_new(File::Kind k, HANDLE h, int fl, S path) { return make(k, h, fl, std::move(path)); }
S file_note(File &f, const std::function<u64(HANDLE)> &give) { if (f.kind == File::DISK || f.kind == File::DIR) posix_file_id(f); char b[300]; sprintf(b, "%d %d %llx %llx %lld %llu %d %d %d %u %d %d ", (int)f.kind, f.fl, give(f.h), f.kind == File::INET ? 0 : give(f.h2), f.pos, f.count.load(), f.fam, f.type, f.prio, f.left, f.eof, f.shut); S o = b; for (HANDLE x : f.more) { sprintf(b, "%llx,", give(x)); o += b; } return o + "|" + f.path + "|" + f.name + "|" + f.peer; }   // | is in no name of ours: name_in
FileP file_noted(const char *t, const std::function<HANDLE(u64)> &take) {
    int k, fl, fam, type, prio, eof, shut, at = 0; u32 left; u64 a, b, cnt; i64 pos; if (sscanf(t, "%d %d %llx %llx %lld %llu %d %d %d %u %d %d %n", &k, &fl, &a, &b, &pos, &cnt, &fam, &type, &prio, &left, &eof, &shut, &at) < 12) return nullptr;
    auto f = make((File::Kind)k, a ? take(a) : INVALID_HANDLE_VALUE, fl); if (b) f->h2 = take(b); f->pos = pos; f->count = cnt; f->fam = fam; f->type = type; f->prio = prio; f->left = left; f->eof = eof; f->shut = shut; const char *c = t + at; while (*c && *c != '|') { char *e; f->more.push_back(take(strtoull(c, &e, 16))); c = *e == ',' ? e + 1 : e; }
    const char *x = *c ? strchr(c + 1, '|') : nullptr, *y = x ? strchr(x + 1, '|') : nullptr; if (y) { f->path.assign(c + 1, x); f->name.assign(x + 1, y); f->peer = y + 1; } return f;
}
static S g_start;                                                                              // the folder that the program was started in, if another of ours started it
static bool inherited() {                                                                     // what spawn.cpp wrote down for us
    char e[32]; const DWORD n = GetEnvironmentVariableA("IOSRUN_FILES", e, sizeof e); if (!n || n >= sizeof e) return false; const HANDLE h = (HANDLE)strtoull(e, nullptr, 16); const char *t = (const char *)MapViewOfFile(h, FILE_MAP_READ, 0, 0, 0); if (!t) return false; SetEnvironmentVariableA("IOSRUN_FILES", nullptr); bool first = true;
    for (const char *c = t; *c;) { const char *z = strchr(c, '\n'); const S l(c, z - c); c = z + 1; if (first) { g_start = l; first = false; continue; } int fd, same, at = 0; if (sscanf(l.c_str(), "%d =%d", &fd, &same) == 2) { g_fd[fd].f = g_fd[same].f; continue; }
        if (sscanf(l.c_str(), "%d %n", &fd, &at) < 1) continue; g_fd[fd].f = file_noted(l.c_str() + at, [](u64 h) { SetHandleInformation((HANDLE)h, HANDLE_FLAG_INHERIT, 0); return (HANDLE)h; }); }
    UnmapViewOfFile(t); CloseHandle(h); return true;
}
std::map<int, std::pair<FileP, bool>> files_all() { std::lock_guard l(g_mu); std::map<int, std::pair<FileP, bool>> o; for (int i = 0; i < kMax; i++) if (g_fd[i].f) o[i] = {g_fd[i].f, g_fd[i].cloexec}; return o; }
static bool g_std = [] { if (inherited()) return true; for (int i = 0; i < 3; i++) { const HANDLE h = GetStdHandle(i == 0 ? STD_INPUT_HANDLE : i == 1 ? STD_OUTPUT_HANDLE : STD_ERROR_HANDLE); HANDLE d = INVALID_HANDLE_VALUE; const DWORD t = h && h != INVALID_HANDLE_VALUE ? GetFileType(h) : FILE_TYPE_UNKNOWN; if (t != FILE_TYPE_UNKNOWN) DuplicateHandle(GetCurrentProcess(), h, GetCurrentProcess(), &d, 0, FALSE, DUPLICATE_SAME_ACCESS);
    DWORD m; g_fd[i].f = make(d == INVALID_HANDLE_VALUE ? File::EMPTY : t == FILE_TYPE_PIPE ? File::PIPE : t == FILE_TYPE_CHAR ? GetConsoleMode(d, &m) ? File::CONSOLE : File::EMPTY : File::DISK, d, i ? O_WRONLY : O_RDONLY, "/dev/tty"); if (i && t == FILE_TYPE_DISK) g_fd[i].f->fl |= O_APPEND; } return true; }();
FileP file_of(int fd) { if (fd >= 0 && fd < kMax) { std::lock_guard l(g_mu); if (g_fd[fd].f) return g_fd[fd].f; } errno = EBADF; return nullptr; }
int file_put(FileP f, bool cx, int least) { std::lock_guard l(g_mu); for (int i = std::max(least, 0); i < kMax; i++) if (!g_fd[i].f) { g_fd[i].f = std::move(f); g_fd[i].cloexec = cx; return i; } return bad(EMFILE); }

// ---- paths
static W wide(const S &s) { W o(s.size(), 0); o.resize(MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), o.data(), (int)o.size())); return o; }
static S narrow(const wchar_t *w, size_t n) { S o(n * 3 + 1, 0); o.resize(n ? WideCharToMultiByte(CP_UTF8, 0, w, (int)n, o.data(), (int)o.size(), nullptr, nullptr) : 0); return o; }
static W name_in(W w) { for (wchar_t &c : w) if (c < 32 || wcschr(L":*?\"<>|\\", c)) c += 0xf000; if (!w.empty() && (w.back() == '.' || w.back() == ' ')) w.back() += 0xf000; return w; }   // a last dot or space would be dropped
static S name_out(W w) { for (wchar_t &c : w) if (c >= 0xf000 && c < 0xf080) c -= 0xf000; return narrow(w.data(), w.size()); }
static bool drive(const S &p) { return p.size() >= 2 && p[0] == '/' && isalpha((u8)p[1]) && (p.size() == 2 || p[2] == '/'); }
static S g_cwd = [] { if (!g_start.empty()) return g_start; wchar_t b[4096]; const DWORD n = GetCurrentDirectoryW(4096, b); S s = narrow(b, n); std::replace(s.begin(), s.end(), '\\', '/'); return s.size() > 1 && s[1] == ':' ? S("/") + (char)tolower(s[0]) + (s.size() > 3 ? s.substr(2) : "") : S("/c"); }();
static thread_local std::unique_ptr<S> t_cwd; static S &cwd() { return t_cwd ? *t_cwd : g_cwd; }                 // a thread that asked for it (unshare) has a current folder of its own, as iOS gives each thread one
static S clean(const S &p) { S o; for (size_t i = 0; i < p.size();) { const size_t a = p.find_first_not_of('/', i); if (a == S::npos) break; size_t e = p.find('/', a); if (e == S::npos) e = p.size(); const S c = p.substr(a, e - a); i = e; if (c == ".") continue; if (c == "..") { const size_t k = o.rfind('/'); o.resize(k == S::npos ? 0 : k); continue; } o += "/" + c; } return o.empty() ? "/" : o; }
S full_path(int d, const char *p) {
    if (p[0] && p[1] == ':' && isalpha((u8)*p) && (p[2] == '/' || p[2] == '\\')) { S s = S("/") + (char)tolower(*p) + "/" + (p + 2); std::replace(s.begin(), s.end(), '\\', '/'); return clean(s); }
    if (*p == '/') return clean(p); S base; if (d == AT_FDCWD) { std::lock_guard l(g_mu); base = cwd(); } else { const FileP f = file_of(d); if (!f) return ""; if (f->kind != File::DIR && *p) { errno = ENOTDIR; return ""; } base = f->path; } return *p ? clean(base + "/" + p) : base;
}
W win_path(const S &p) { if (!drive(p)) return L"\\\\?\\C:\\nonexistent-place"; W o = L"\\\\?\\"; o += (wchar_t)toupper(p[1]); o += L":\\"; for (size_t i = 3; i < p.size();) { size_t e = p.find('/', i); if (e == S::npos) e = p.size(); if (o.back() != '\\') o += L'\\'; o += name_in(wide(p.substr(i, e - i))); i = e + 1; } return o; }
static HANDLE open_win(const W &w, DWORD acc, DWORD how, bool follow, DWORD more = 0) { return CreateFileW(w.c_str(), acc, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, how, FILE_FLAG_BACKUP_SEMANTICS | (follow ? 0 : FILE_FLAG_OPEN_REPARSE_POINT) | more, nullptr); }
// What Windows knows of a name, without opening the file: an open passes every filter (antivirus) and waits for other programs' opens. While a phone starts a question costs 150 microseconds that way and 15 this way, and there are a million.
struct Facts { LARGE_INTEGER id, made, read, wrote, changed, alloc, size; DWORD attr, tag, links, access; }; static_assert(sizeof(Facts) == 72);      // FILE_STAT_INFORMATION
static bool facts_of(const W &w, Facts &s) {
    using Ask = NTSTATUS(NTAPI *)(OBJECT_ATTRIBUTES *, IO_STATUS_BLOCK *, void *, ULONG, int); using Say = ULONG(NTAPI *)(NTSTATUS); static const HMODULE nt = GetModuleHandleW(L"ntdll.dll"); static const Ask ask = (Ask)(void *)GetProcAddress(nt, "NtQueryInformationByName"); static const Say say = (Say)(void *)GetProcAddress(nt, "RtlNtStatusToDosError");
    if (ask && w.size() < 32000) { W n = w; n[1] = L'?'; UNICODE_STRING u{(USHORT)(n.size() * 2), (USHORT)(n.size() * 2), n.data()}; OBJECT_ATTRIBUTES o; InitializeObjectAttributes(&o, &u, OBJ_CASE_INSENSITIVE, nullptr, nullptr); IO_STATUS_BLOCK b; const NTSTATUS r = ask(&o, &b, &s, sizeof s, 68); if (r >= 0) return true;     // \\?\ is \??\ there; a folder that keeps case apart does so here too
        const DWORD e = say(r); if (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND) { SetLastError(e); return false; } }
    const HANDLE h = open_win(w, FILE_READ_ATTRIBUTES, OPEN_EXISTING, false); if (h == INVALID_HANDLE_VALUE) return false; BY_HANDLE_FILE_INFORMATION i; FILE_BASIC_INFO b; FILE_STANDARD_INFO z; const bool ok = GetFileInformationByHandle(h, &i) && GetFileInformationByHandleEx(h, FileBasicInfo, &b, sizeof b) && GetFileInformationByHandleEx(h, FileStandardInfo, &z, sizeof z); const DWORD e = GetLastError(); CloseHandle(h); if (!ok) { SetLastError(e); return false; }    // another file system
    s = {}; s.id.HighPart = i.nFileIndexHigh; s.id.LowPart = i.nFileIndexLow; s.made = b.CreationTime; s.read = b.LastAccessTime; s.wrote = b.LastWriteTime; s.changed = b.ChangeTime; s.alloc = z.AllocationSize; s.size = z.EndOfFile; s.attr = i.dwFileAttributes; s.links = i.nNumberOfLinks; return true;
}
static DWORD attributes(const W &w) { Facts s; return facts_of(w, s) ? s.attr : INVALID_FILE_ATTRIBUTES; }
// The phone's and the system's folder. Windows gets to them, so no link of WSL's kind leads there: the way to them is not looked at again
struct Root { S at; DWORD vol; };
static const Root *root_of(const S &p) {
    static const std::vector<Root> all = [] { std::vector<Root> o; for (const char *n : {"IOSRUN_DEVICE", "IOSRUN_SYSTEM"}) if (const char *v = getenv(n); v && *v) { const S d = full_path(AT_FDCWD, v); if (!drive(d) || d.size() < 4) continue; const HANDLE h = open_win(win_path(d), FILE_READ_ATTRIBUTES, OPEN_EXISTING, true); BY_HANDLE_FILE_INFORMATION i; if (h == INVALID_HANDLE_VALUE) continue; if (GetFileInformationByHandle(h, &i)) o.push_back({d, i.dwVolumeSerialNumber}); CloseHandle(h); } return o; }();
    for (const Root &r : all) if (p.size() > r.at.size() && p[r.at.size()] == '/' && !p.compare(0, r.at.size(), r.at)) return &r; return nullptr;
}
static bool link_text(const W &w, S &to) {
    const HANDLE h = open_win(w, FILE_READ_ATTRIBUTES, OPEN_EXISTING, false); if (h == INVALID_HANDLE_VALUE) { errno = win_errno(); return false; } alignas(8) u8 b[MAXIMUM_REPARSE_DATA_BUFFER_SIZE]; DWORD n = 0; const bool ok = DeviceIoControl(h, FSCTL_GET_REPARSE_POINT, nullptr, 0, b, sizeof b, &n, nullptr); CloseHandle(h); if (!ok || n < 12) { errno = EINVAL; return false; }
    const DWORD tag = *(DWORD *)b; const u16 *q = (u16 *)(b + 8); if (tag == 0xA000001D) { to.assign((char *)b + 12, *(u16 *)(b + 4) - 4); return true; }           // WSL's: four bytes, then the text
    if (tag != IO_REPARSE_TAG_SYMLINK && tag != IO_REPARSE_TAG_MOUNT_POINT) { errno = EINVAL; return false; } const wchar_t *t = (wchar_t *)(b + (tag == IO_REPARSE_TAG_SYMLINK ? 20 : 16)); to = name_out(W(t + q[2] / 2, q[3] / 2)); std::replace(to.begin(), to.end(), '\\', '/');
    if (to.size() > 1 && to[1] == ':') to = S("/") + (char)tolower(to[0]) + to.substr(2); return true;
}
static bool is_link(DWORD a, const W &w) { if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_REPARSE_POINT)) return false; S t; const int e = errno; const bool r = link_text(w, t); errno = e; return r; }
// The system disk, which does not change while a phone runs. iOS looks there for a hundred thousand files that do not exist when it lists its apps, and each costs several questions to Windows. A program that
// asks a lot gets the names of each folder once, and its answers from there.
static S g_still; static std::atomic<int> g_asked; enum { UNSURE, THERE, NONE };
static int still_in(const S &p, DWORD &a) {
    static std::unordered_map<S, std::unordered_map<S, DWORD>> lists; const size_t k = p.rfind('/'); const S d = p.substr(0, k); auto i = lists.find(d);
    if (i == lists.end()) {
        if (d.size() > g_still.size()) { DWORD b = 0; const int r = still_in(d, b); if (r != THERE) return r; if (!(b & FILE_ATTRIBUTE_DIRECTORY) || b & FILE_ATTRIBUTE_REPARSE_POINT) return UNSURE; }
        const HANDLE h = open_win(win_path(d), FILE_LIST_DIRECTORY | SYNCHRONIZE, OPEN_EXISTING, false); if (h == INVALID_HANDLE_VALUE) return UNSURE; std::unordered_map<S, DWORD> l; std::vector<u64> b(8192); bool first = true;
        for (; GetFileInformationByHandleEx(h, first ? FileFullDirectoryRestartInfo : FileFullDirectoryInfo, b.data(), (DWORD)(b.size() * 8)); first = false) for (auto *x = (FILE_FULL_DIR_INFO *)b.data();; x = (FILE_FULL_DIR_INFO *)((u8 *)x + x->NextEntryOffset)) { l[name_out(W(x->FileName, x->FileNameLength / 2))] = x->FileAttributes; if (!x->NextEntryOffset) break; }
        const bool all = GetLastError() == ERROR_NO_MORE_FILES; CloseHandle(h); if (!all) return UNSURE; i = lists.emplace(d, std::move(l)).first;
    }
    const auto x = i->second.find(p.substr(k + 1)); if (x == i->second.end()) return NONE; a = x->second; return THERE;
}
static bool is_still(const S &p) { return !g_still.empty() && p.size() > g_still.size() && p[g_still.size()] == '/' && !p.compare(0, g_still.size(), g_still); }
static int still(const S &p, DWORD &a) { if (!is_still(p) || (g_asked < 2000 && g_asked++ < 2000)) return UNSURE; static std::mutex mu; std::lock_guard l(mu); return still_in(p, a); }
static DWORD look(const S &p) { DWORD a = 0; switch (still(p, a)) { case THERE: return a; case NONE: SetLastError(ERROR_FILE_NOT_FOUND); return INVALID_FILE_ATTRIBUTES; } return attributes(win_path(p)); }
void os_still(const char *folder) { g_still = full_path(AT_FDCWD, folder); }
// Follows the links in a path, which Windows does only for its own kind. last: also the last part's
static S resolve(S p, bool last, DWORD *what = nullptr) {                                  // what: the file's attributes, if they are known by the way
    for (int hops = 0; hops < 40; hops++) { bool again = false;
        if (drive(p)) { const DWORD a = look(p); if (a == INVALID_FILE_ATTRIBUTES ? GetLastError() == ERROR_FILE_NOT_FOUND : !last || !(a & FILE_ATTRIBUTE_REPARSE_POINT)) { if (what && a != INVALID_FILE_ATTRIBUTES) *what = a; return p; } }      // Windows got there (or to its folder), so no link of WSL's kind is on the way: nearly always
        const Root *const top = root_of(p); for (size_t i = top ? top->at.size() + 1 : 3; i <= p.size() && drive(p);) { size_t e = p.find('/', i); const bool end = e == S::npos; if (end) e = p.size(); if (end && !last) break; const S at = p.substr(0, e); const W w = win_path(at); const DWORD a = attributes(w); if (a == INVALID_FILE_ATTRIBUTES) return p; S t;
            if (a & FILE_ATTRIBUTE_REPARSE_POINT && link_text(w, t)) { const S rest = p.substr(e); p = clean((t[0] == '/' ? t : at.substr(0, at.rfind('/')) + "/" + t) + rest); again = true; break; } if (end) break; i = e + 1; } if (!again) return p; }
    errno = ELOOP; return "";
}
bool os_no_links(const char *path, bool last) { const S p = full_path(AT_FDCWD, path); if (!drive(p)) return false; DWORD a = 0; if (is_still(p)) { const int r = still(p, a); return r == NONE || (r == THERE && (!last || !(a & FILE_ATTRIBUTE_REPARSE_POINT))); } a = attributes(win_path(p)); return a == INVALID_FILE_ATTRIBUTES ? GetLastError() == ERROR_FILE_NOT_FOUND : !last || !(a & FILE_ATTRIBUTE_REPARSE_POINT); }      // as in resolve
static S g_proc = "/proc/self/fd/";
static bool special(const S &p, S &fdp) { if (p == "/proc/self/exe") { wchar_t b[4096]; fdp = narrow(b, GetModuleFileNameW(nullptr, b, 4096)); std::replace(fdp.begin(), fdp.end(), '\\', '/'); fdp = full_path(AT_FDCWD, fdp.c_str()); return true; } if (p.compare(0, g_proc.size(), g_proc)) return false; if (const FileP f = file_of(atoi(p.c_str() + g_proc.size()))) fdp = f->path; return true; }

// ---- attributes: streams
static W stream(const S &p, const char *n) { W w = wide(n); for (wchar_t &c : w) if (c == L':' || c == L'/' || c == L'\\') c += 0xf000; return win_path(p) + L":" + w; }   // Apple's names have a colon ("com.apple.metadata:...")
static i64 read_stream(const S &p, const char *n, void *v, size_t z) { const HANDLE h = CreateFileW(stream(p, n).c_str(), GENERIC_READ, 7, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr); if (h == INVALID_HANDLE_VALUE) return bad(attributes(win_path(p)) == INVALID_FILE_ATTRIBUTES ? ENOENT : ENODATA); LARGE_INTEGER s; GetFileSizeEx(h, &s); DWORD k = 0; i64 r = s.QuadPart; if (z) { if (r > (i64)z) r = bad(ERANGE); else r = ReadFile(h, v, (DWORD)z, &k, nullptr) ? (i64)k : bad_win(); } CloseHandle(h); return r; }
// A file's streams, which hold its rights and its owner: iOS asks for them all the time, and each is an open. So a program remembers them, with the short ones' contents, as long as the file is the same one and did not change: Windows' time of
// change moves with a stream too. A change within the last tenth of a second is not trusted, for a second one could have the same time.
struct Streams { i64 id, changed; std::vector<std::pair<S, S>> all; static constexpr const char *kLong = "\1"; const S *find(const char *n) const { for (auto &[k, v] : all) if (k == n) return &v; return nullptr; } };
static std::shared_ptr<const Streams> streams_of(const S &p, const Facts &i) {
    static std::mutex mu; static auto &seen = *new std::unordered_map<S, std::shared_ptr<const Streams>>; { std::lock_guard l(mu); if (auto k = seen.find(p); k != seen.end() && k->second->id == i.id.QuadPart && k->second->changed == i.changed.QuadPart) return k->second; }
    const HANDLE h = open_win(win_path(p), FILE_READ_ATTRIBUTES, OPEN_EXISTING, false); if (h == INVALID_HANDLE_VALUE) return nullptr; auto o = std::make_shared<Streams>(); o->id = i.id.QuadPart; o->changed = i.changed.QuadPart; std::vector<u64> q(512); bool ok; while (!(ok = GetFileInformationByHandleEx(h, FileStreamInfo, q.data(), (DWORD)(q.size() * 8))) && GetLastError() == ERROR_MORE_DATA && q.size() < 1 << 17) q.resize(q.size() * 4); const bool none = !ok && GetLastError() == ERROR_HANDLE_EOF; CloseHandle(h); if (!ok && !none) return nullptr;
    if (ok) for (auto *t = (FILE_STREAM_INFO *)q.data();; t = (FILE_STREAM_INFO *)((u8 *)t + t->NextEntryOffset)) { W n(t->StreamName, t->StreamNameLength / 2); if (n.size() > 1 && n[0] == L':' && n[1] != L':') { n = n.substr(1, n.find(L':', 1) - 1); for (wchar_t &c : n) if (c == 0xf03a || c == 0xf02f || c == 0xf05c) c -= 0xf000; S k = narrow(n.data(), n.size()), v = Streams::kLong; if (t->StreamSize.QuadPart <= 64) { char b[64]; const i64 g = read_stream(p, k.c_str(), b, sizeof b); if (g < 0) return nullptr; v.assign(b, g); } o->all.emplace_back(std::move(k), std::move(v)); } if (!t->NextEntryOffset) break; }
    FILETIME now; GetSystemTimePreciseAsFileTime(&now); if (((i64)now.dwHighDateTime << 32 | now.dwLowDateTime) - o->changed > 1000000) { std::lock_guard l(mu); if (seen.size() > 20000) seen.clear(); seen[p] = o; } return o;
}
extern bool (*posix_shorten)(void *, long long); extern std::atomic<bool> posix_short;
static i64 get_stream(const S &p, const char *n, void *v, size_t z) {
    Facts i; if (!facts_of(win_path(p), i)) return bad_win(); const auto o = streams_of(p, i); if (!o) return read_stream(p, n, v, z); const S *const x = o->find(n); if (!x) return bad(ENODATA); if (*x == Streams::kLong) return read_stream(p, n, v, z); if (z && x->size() > z) return bad(ERANGE); if (z) memcpy(v, x->data(), x->size()); return x->size(); }
static int set_stream(const S &p, const char *n, const void *v, size_t z) { FILETIME t; HANDLE f = open_win(win_path(p), FILE_READ_ATTRIBUTES | FILE_WRITE_ATTRIBUTES, OPEN_EXISTING, false); if (f == INVALID_HANDLE_VALUE) return bad_win(); const bool had = GetFileTime(f, nullptr, nullptr, &t); const HANDLE h = CreateFileW(stream(p, n).c_str(), GENERIC_WRITE, 7, nullptr, OPEN_ALWAYS, FILE_FLAG_BACKUP_SEMANTICS, nullptr); if (h == INVALID_HANDLE_VALUE) { const int e = win_errno(); CloseHandle(f); return bad(e); }
    DWORD k; LARGE_INTEGER was{}; GetFileSizeEx(h, &was); const bool ok = (!z || WriteFile(h, v, (DWORD)z, &k, nullptr)) && (was.QuadPart <= (i64)z || SetEndOfFile(h));     // over the old content, not after emptying it: who reads meanwhile gets one of the two
    const int e = win_errno(); CloseHandle(h); if (had) SetFileTime(f, nullptr, nullptr, &t); CloseHandle(f); return ok ? 0 : bad(e); }   // the content did not change, so its time stays
static int no_stream(const S &p, const char *n) { return DeleteFileW(stream(p, n).c_str()) ? 0 : bad(attributes(win_path(p)) == INVALID_FILE_ATTRIBUTES ? ENOENT : ENODATA); }
static i64 all_streams(const S &p, char *b, size_t z) { WIN32_FIND_STREAM_DATA d; const HANDLE h = FindFirstStreamW(win_path(p).c_str(), FindStreamInfoStandard, &d, 0); S o; if (h == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_HANDLE_EOF ? 0 : bad_win(); do { W n = d.cStreamName + 1; n.resize(n.find(L':')); for (wchar_t &c : n) if (c == 0xf03a || c == 0xf02f || c == 0xf05c) c -= 0xf000; const S s = narrow(n.data(), n.size()); if (!s.empty() && s != "ios.mode" && s != "ios.socket") o += s + '\0'; } while (FindNextStreamW(h, &d)); FindClose(h); if (z && o.size() > z) return bad(ERANGE); if (z) memcpy(b, o.data(), o.size()); return o.size(); }

// ---- what a file is
static timespec when(LARGE_INTEGER t) { const i64 v = t.QuadPart - 116444736000000000ll; timespec r; r.tv_sec = v / 10000000; r.tv_nsec = (long)(v % 10000000 * 100); return r; }
static LARGE_INTEGER back(const timespec &t) { LARGE_INTEGER r; r.QuadPart = t.tv_sec * 10000000ll + t.tv_nsec / 100 + 116444736000000000ll; return r; }
static int stat_facts(const Facts &i, DWORD vol, const S &p, bool link, struct stat *s) {
    memset(s, 0, sizeof *s); s->st_dev = vol; const u64 id = i.id.QuadPart; s->st_ino = (id & 0xffffffffffff) | (id >> 48 & 0xfff) << 48; s->st_nlink = i.links; s->st_blksize = 4096; s->st_size = i.size.QuadPart; s->st_blocks = i.alloc.QuadPart / 512; s->st_atim = when(i.read); s->st_mtim = when(i.wrote); s->st_ctim = when(i.changed);
    const int e = errno; const auto o = streams_of(p, i); const S *const m = o ? o->find("ios.mode") : nullptr, *const k = o ? o->find("ios.socket") : nullptr; const u32 mode = m && !m->empty() && *m != Streams::kLong ? (u32)strtoul(m->c_str(), nullptr, 8) & 07777 : 0755;
    S t; if (link && i.attr & FILE_ATTRIBUTE_REPARSE_POINT && link_text(win_path(p), t)) { s->st_mode = S_IFLNK | 0777; s->st_size = t.size(); } else if (i.attr & FILE_ATTRIBUTE_DIRECTORY) { s->st_mode = S_IFDIR | mode; s->st_nlink = 2; s->st_size = 4096; } else s->st_mode = (!k ? S_IFREG : *k == "fifo" ? S_IFIFO : S_IFSOCK) | mode; errno = e; return 0;
}
static int stat_handle(HANDLE h, const S &p, bool link, struct stat *s) {
    BY_HANDLE_FILE_INFORMATION i; FILE_BASIC_INFO b; FILE_STANDARD_INFO z; if (!GetFileInformationByHandle(h, &i) || !GetFileInformationByHandleEx(h, FileBasicInfo, &b, sizeof b) || !GetFileInformationByHandleEx(h, FileStandardInfo, &z, sizeof z)) return bad_win();
    Facts f{}; f.id.HighPart = i.nFileIndexHigh; f.id.LowPart = i.nFileIndexLow; f.read = b.LastAccessTime; f.wrote = b.LastWriteTime; f.changed = b.ChangeTime; f.alloc = z.AllocationSize; f.size.HighPart = i.nFileSizeHigh; f.size.LowPart = i.nFileSizeLow; f.attr = i.dwFileAttributes; f.links = i.nNumberOfLinks; return stat_facts(f, i.dwVolumeSerialNumber, p, link, s); }
static int stat_device(struct stat *s, u32 mode = S_IFCHR | 0666, u64 dev = 0x103) { memset(s, 0, sizeof *s); s->st_mode = mode; s->st_nlink = 1; s->st_rdev = dev; s->st_ino = dev; s->st_blksize = 4096; return 0; }
static int bad_path(const S &p) { const int e = win_errno(); DWORD x; if (e == ENOENT && (GetLastError() == ERROR_FILE_NOT_FOUND || still(p, x) == NONE)) return bad(e); if (e == ENOENT) for (size_t k = p.rfind('/'); k > 2 && k != S::npos; k = p.rfind('/', k - 1)) { const DWORD a = attributes(win_path(p.substr(0, k))); if (a != INVALID_FILE_ATTRIBUTES) return bad(a & FILE_ATTRIBUTE_DIRECTORY ? ENOENT : ENOTDIR); } return bad(e); }   // Windows says only that nothing is there
static File::Kind device(const S &p) { return p == "/dev/null" || p == "/dev/zero" ? File::EMPTY : p == "/dev/random" || p == "/dev/urandom" ? File::RANDOM : p == "/dev/tty" || p == "/dev/console" ? File::CONSOLE : File::DISK; }
static int stat_path(S p, struct stat *s, bool follow) { if (p.empty()) return -1; S f; if (special(p, f)) { if (f.empty()) return bad(ENOENT); p = f; } if (device(p) != File::DISK) return stat_device(s); if (p == "/" || p == "/dev") { stat_device(s, S_IFDIR | 0755, 1); return 0; } p = resolve(p, follow); if (p.empty()) return -1; if (DWORD x; still(p, x) == NONE) return bad(ENOENT);
    if (const Root *const top = root_of(p)) { Facts i; return facts_of(win_path(p), i) ? stat_facts(i, top->vol, p, !follow, s) : bad_path(p); }
    const HANDLE h = open_win(win_path(p), FILE_READ_ATTRIBUTES, OPEN_EXISTING, false); if (h == INVALID_HANDLE_VALUE) return bad_path(p); const int r = stat_handle(h, p, !follow, s), e = errno; CloseHandle(h); errno = e; return r; }
// Windows' names for the entries of a folder, all at once: the position is a number in this list
static void list(File &f) {
    if (f.listed) return; f.listed = true; f.list.clear(); struct stat s; auto add = [&](u64 ino, int type, const S &n) { struct dirent d{}; d.d_ino = ino; d.d_type = type; d.d_off = f.list.size() + 1; d.d_reclen = (u16)((19 + n.size() + 1 + 7) & ~7); if (n.size() < sizeof d.d_name) { memcpy(d.d_name, n.c_str(), n.size() + 1); f.list.push_back(d); } }; add(stat_path(f.path, &s, true) ? 1 : s.st_ino, DT_DIR, "."); add(1, DT_DIR, "..");
    std::vector<u64> b(8192); for (bool first = true; GetFileInformationByHandleEx(f.h, first ? FileIdBothDirectoryRestartInfo : FileIdBothDirectoryInfo, b.data(), (DWORD)(b.size() * 8)); first = false) for (auto *i = (FILE_ID_BOTH_DIR_INFO *)b.data();; i = (FILE_ID_BOTH_DIR_INFO *)((u8 *)i + i->NextEntryOffset)) {
        const S n = name_out(W(i->FileName, i->FileNameLength / 2)); const u64 id = i->FileId.QuadPart; if (n != "." && n != "..") add((id & 0xffffffffffff) | (id >> 48 & 0xfff) << 48, i->FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT && is_link(i->FileAttributes, win_path(f.path + "/" + n)) ? DT_LNK : i->FileAttributes & FILE_ATTRIBUTE_DIRECTORY ? DT_DIR : DT_REG, n); if (!i->NextEntryOffset) break; }
}
static int set_mode(const S &p, mode_t m) { char b[8]; const int n = sprintf(b, "%o", m & 07777); return (m & 07777) == 0755 ? (no_stream(p, "ios.mode"), errno = 0, 0) : set_stream(p, "ios.mode", b, n); }

static bool set_length(HANDLE h, i64 n) { if (posix_shorten) return posix_shorten(h, n); FILE_END_OF_FILE_INFO z; z.EndOfFile.QuadPart = n; return SetFileInformationByHandle(h, FileEndOfFileInfo, &z, sizeof z); }
static int open_at(int d, const char *path, int fl, mode_t mode) {
    S p = full_path(d, path), q; if (p.empty()) return -1; const bool cx = fl & O_CLOEXEC; if (special(p, q)) { if (q.empty()) return bad(ENOENT); if (p.compare(0, g_proc.size(), g_proc) == 0 && device(q) != File::DISK) { const FileP f = file_of(atoi(p.c_str() + g_proc.size())); return f ? file_put(f, cx) : -1; } p = q; }
    if (const auto k = device(p); k != File::DISK) { HANDLE h = INVALID_HANDLE_VALUE; if (k == File::CONSOLE && (h = CreateFileW(fl & 3 ? L"CONOUT$" : L"CONIN$", GENERIC_READ | GENERIC_WRITE, 3, nullptr, OPEN_EXISTING, 0, nullptr)) == INVALID_HANDLE_VALUE) return bad(ENXIO); return file_put(make(k, h, fl & ~O_CLOEXEC, p), cx); }
    if (!drive(p)) return bad(ENOENT); DWORD a = 0; p = resolve(p, !(fl & (O_NOFOLLOW | O_EXCL)), &a); if (p.empty()) return -1; const W w = win_path(p); if (!a) a = look(p); const bool there = a != INVALID_FILE_ATTRIBUTES, dir = there && a & FILE_ATTRIBUTE_DIRECTORY; if (!there && !(fl & O_CREAT)) return bad_path(p);
    if (there && fl & O_CREAT && fl & O_EXCL) return bad(EEXIST); if (there && is_link(a, w) && !(fl & O_PATH)) return bad(ELOOP); if (dir && (fl & 3 || fl & O_CREAT)) return bad(EISDIR); if (there && !dir && fl & O_DIRECTORY) return bad(ENOTDIR);
    const DWORD acc = fl & O_PATH ? FILE_READ_ATTRIBUTES : dir ? FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES | SYNCHRONIZE : ((fl & 3) != O_WRONLY ? GENERIC_READ : 0) | (fl & 3 ? GENERIC_WRITE : 0) | FILE_READ_ATTRIBUTES; const HANDLE h = open_win(w, acc, fl & O_CREAT ? fl & O_EXCL ? CREATE_NEW : OPEN_ALWAYS : OPEN_EXISTING, false); if (h == INVALID_HANDLE_VALUE) return bad_win(); const bool made = !there;
    if (fl & O_TRUNC && fl & 3 && there) { if (!set_length(h, 0)) { const int e = win_errno(); CloseHandle(h); return bad(e); } } if (made) set_mode(p, mode & ~g_umask);
    if (LARGE_INTEGER z; there && !dir && !(fl & O_PATH) && GetFileSizeEx(h, &z) && !z.QuadPart) { char m[8]; const int e = errno; const bool fifo = get_stream(p, "ios.socket", m, sizeof m) == 4 && !memcmp(m, "fifo", 4); errno = e; if (fifo) { BY_HANDLE_FILE_INFORMATION i; const bool ok = GetFileInformationByHandle(h, &i); CloseHandle(h); if (!ok) return bad(EIO); char n[64]; sprintf(n, "%lx-%lx-%lx", i.dwVolumeSerialNumber, i.nFileIndexHigh, i.nFileIndexLow); const FileP f = fifo_open(p, n, fl & ~(O_CREAT | O_EXCL | O_TRUNC | O_CLOEXEC)); return f ? file_put(f, cx) : -1; } }
    return file_put(make(fl & O_PATH ? File::PLACE : dir ? File::DIR : File::DISK, h, fl & ~(O_CREAT | O_EXCL | O_TRUNC | O_CLOEXEC), p), cx);
}
static i64 rw(File &f, void *p, size_t n, i64 at, bool out) {                                 // at -1: where the file is
    if ((f.fl & 3) == (out ? O_RDONLY : O_WRONLY)) return bad(EBADF); if (!n) return 0; if (!os_ready(p, n)) return bad(EFAULT); const DWORD k = (DWORD)std::min<size_t>(n, 1 << 30); DWORD done = 0;
    switch (f.kind) { case File::EMPTY: return out ? (i64)n : f.path == "/dev/zero" ? (memset(p, 0, n), (i64)n) : 0; case File::RANDOM: return out ? (i64)n : getrandom(p, n, 0); case File::DIR: return bad(EISDIR); case File::PLACE: return bad(EBADF);
    case File::EVENT: if (n < 8) return bad(EINVAL); if (out) { f.count += *(u64 *)p; SetEvent(f.h); return 8; } for (;;) { if (u64 c = f.count.exchange(0)) { ResetEvent(f.h); if (f.count) SetEvent(f.h); *(u64 *)p = c; return 8; } if (f.fl & O_NONBLOCK) return bad(EAGAIN); if (WaitForSingleObjectEx(f.h, INFINITE, TRUE) == WAIT_IO_COMPLETION) return bad(EINTR); }
    case File::PIPE: return at >= 0 ? bad(ESPIPE) : pipe_io(f, p, n, out); case File::FIFO: return at >= 0 ? bad(ESPIPE) : fifo_io(f, p, n, out); case File::SOCK: case File::INET: return at >= 0 ? bad(ESPIPE) : sock_io(f, p, n, 0, out); case File::LISTEN: return bad(ENOTCONN); case File::EPOLL: case File::PROCESS: return bad(EINVAL);
    case File::CONSOLE: { if (at >= 0) return bad(ESPIPE); const bool ok = out ? WriteFile(f.h, p, k, &done, nullptr) : ReadFile(f.h, p, k, &done, nullptr); return ok ? (i64)done : bad_win(); }
    case File::DISK: { std::unique_lock l(f.mu, std::defer_lock); if (at < 0) l.lock(); const bool app = out && f.fl & O_APPEND; const u64 w = at < 0 ? f.pos : at; OVERLAPPED o{}; o.Offset = app ? ~0u : (DWORD)w; o.OffsetHigh = app ? ~0u : (DWORD)(w >> 32); const bool ok = out ? WriteFile(f.h, p, k, &done, &o) : ReadFile(f.h, p, k, &done, &o); if (!ok && (out || GetLastError() != ERROR_HANDLE_EOF)) return bad_win(); if (out && posix_short) posix_shorten(f.h, -1);
        if (at < 0) { if (app) { LARGE_INTEGER z; GetFileSizeEx(f.h, &z); f.pos = z.QuadPart; } else f.pos += done; } return done; } } return bad(EBADF);
}
static int remove_at(const S &p, bool dir) {                                                   // the name is gone at once, also while somebody has the file open
    const HANDLE h = open_win(win_path(p), DELETE | FILE_READ_ATTRIBUTES, OPEN_EXISTING, false); if (h == INVALID_HANDLE_VALUE) return bad_win(); FILE_BASIC_INFO b; GetFileInformationByHandleEx(h, FileBasicInfo, &b, sizeof b); const bool d = b.FileAttributes & FILE_ATTRIBUTE_DIRECTORY && !is_link(b.FileAttributes, win_path(p)); if (d != dir) { CloseHandle(h); return bad(dir ? ENOTDIR : EISDIR); }
    FILE_DISPOSITION_INFO_EX x{FILE_DISPOSITION_FLAG_DELETE | FILE_DISPOSITION_FLAG_POSIX_SEMANTICS | FILE_DISPOSITION_FLAG_IGNORE_READONLY_ATTRIBUTE}; const bool ok = SetFileInformationByHandle(h, FileDispositionInfoEx, &x, sizeof x); const int e = win_errno(); CloseHandle(h); return ok ? 0 : bad(e);
}
static int rename_to(const S &a, const S &b, bool over) {
    if (a.empty() || b.empty()) return -1; const HANDLE h = open_win(win_path(a), DELETE | SYNCHRONIZE, OPEN_EXISTING, false); if (h == INVALID_HANDLE_VALUE) return bad_win(); const W to = win_path(b); std::vector<u64> m((sizeof(FILE_RENAME_INFO) + to.size() * 2 + 16) / 8 + 1); auto *r = (FILE_RENAME_INFO *)m.data(); r->Flags = FILE_RENAME_FLAG_POSIX_SEMANTICS | (over ? FILE_RENAME_FLAG_REPLACE_IF_EXISTS : 0) | FILE_RENAME_FLAG_IGNORE_READONLY_ATTRIBUTE; r->FileNameLength = (DWORD)to.size() * 2; memcpy(r->FileName, to.data(), to.size() * 2);
    bool ok = SetFileInformationByHandle(h, FileRenameInfoEx, r, (DWORD)(m.size() * 8)); int e = win_errno(); if (!ok && over && e == EACCES) { const DWORD t = GetFileAttributesW(to.c_str()); if (t != INVALID_FILE_ATTRIBUTES && t & FILE_ATTRIBUTE_DIRECTORY) { if (RemoveDirectoryW(to.c_str())) { ok = SetFileInformationByHandle(h, FileRenameInfoEx, r, (DWORD)(m.size() * 8)); e = win_errno(); } else e = win_errno(); } } CloseHandle(h); return ok ? 0 : bad(e);
}
struct Dir { FileP f; int fd; size_t at = 0; };
static int times(const S &p, HANDLE own, const struct timespec *t) { FILE_BASIC_INFO b{}; LARGE_INTEGER now; GetSystemTimePreciseAsFileTime((FILETIME *)&now); auto one = [&](int i) { if (!t || t[i].tv_nsec == UTIME_NOW) return now; if (t[i].tv_nsec == UTIME_OMIT) return LARGE_INTEGER{}; return back(t[i]); }; b.LastAccessTime = one(0); b.LastWriteTime = one(1); (void)own; const HANDLE h = open_win(win_path(p), FILE_WRITE_ATTRIBUTES, OPEN_EXISTING, false); if (h == INVALID_HANDLE_VALUE) return bad_win(); const bool ok = SetFileInformationByHandle(h, FileBasicInfo, &b, sizeof b); const int e = win_errno(); CloseHandle(h); return ok ? 0 : bad(e); }
static S name_of(const char *p, bool follow) { const S f = full_path(AT_FDCWD, p); return f.empty() ? f : resolve(f, follow); }
static S name_of(int fd) { const FileP f = file_of(fd); return f ? f->path : S(); }
FILE *posix_fopen(const char *p, const char *m) {
    if (S t; !strncmp(p, "/proc/", 6) && posix_proc(p, t)) { HANDLE a, b; if (!CreatePipe(&a, &b, nullptr, (DWORD)t.size() + 4096)) { errno = EMFILE; return nullptr; } DWORD k; WriteFile(b, t.data(), (DWORD)t.size(), &k, nullptr); CloseHandle(b); const int f = _open_osfhandle((intptr_t)a, 0); FILE *o = f < 0 ? nullptr : _fdopen(f, "rb"); if (!o) { if (f < 0) CloseHandle(a); errno = EMFILE; } return o; }
    const S f = name_of(p, true); if (f.empty()) return nullptr; if (!drive(f)) { errno = ENOENT; return nullptr; } W w; for (; *m; m++) if (*m != 'e' && *m != 'b') w += (wchar_t)*m; return _wfopen(win_path(f).c_str(), (w + L"bN").c_str()); }
#define PATH(v, e) const S v = e; if (v.empty()) return -1

extern "C" {
void *posix_handle(int fd) { const FileP f = file_of(fd); return f ? f->h : INVALID_HANDLE_VALUE; }
int openat(int d, const char *p, int fl, ...) { va_list a; va_start(a, fl); const mode_t m = fl & O_CREAT ? (mode_t)va_arg(a, int) : 0; va_end(a); return *p ? open_at(d, p, fl, m) : bad(ENOENT); }
int open(const char *p, int fl, ...) { va_list a; va_start(a, fl); const mode_t m = fl & O_CREAT ? (mode_t)va_arg(a, int) : 0; va_end(a); return *p ? open_at(AT_FDCWD, p, fl, m) : bad(ENOENT); }
static constexpr u64 kEnd = 1ull << 63; static std::atomic<bool> g_locked{getenv("IOSRUN_PID") != nullptr};      // this process has locked something; after an exec it may have before
int close(int fd) { FileP f; if (fd >= 6000) posix_publish(fd, nullptr); if (fd >= 0 && fd < kMax) { std::lock_guard l(g_mu); f.swap(g_fd[fd].f); } if (!f) return bad(EBADF);
    if (g_locked && f->kind == File::DISK) { const int e = errno; int none = 0, who; u64 a = 0, z = kEnd; posix_lock(*f, 0, none, a, z, who, false); errno = e; }   // a process's locks on a file end when it closes the file, whichever number
    posix_closed(f); return 0; }
ssize_t read(int fd, void *p, size_t n) { const FileP f = file_of(fd); return f ? rw(*f, p, n, -1, false) : -1; }
ssize_t write(int fd, const void *p, size_t n) { const FileP f = file_of(fd); return f ? rw(*f, (void *)p, n, -1, true) : -1; }
ssize_t pread(int fd, void *p, size_t n, off_t at) { const FileP f = file_of(fd); return !f ? -1 : at < 0 ? bad(EINVAL) : rw(*f, p, n, at, false); }
ssize_t pwrite(int fd, const void *p, size_t n, off_t at) { const FileP f = file_of(fd); return !f ? -1 : at < 0 ? bad(EINVAL) : rw(*f, (void *)p, n, at, true); }
ssize_t readv(int fd, const struct iovec *v, int n) { i64 t = 0; for (int i = 0; i < n; i++) { const i64 k = read(fd, v[i].iov_base, v[i].iov_len); if (k < 0) return t ? t : -1; t += k; if (k < (i64)v[i].iov_len) break; } return t; }
ssize_t writev(int fd, const struct iovec *v, int n) { i64 t = 0; for (int i = 0; i < n; i++) { const i64 k = write(fd, v[i].iov_base, v[i].iov_len); if (k < 0) return t ? t : -1; t += k; if (k < (i64)v[i].iov_len) break; } return t; }
off_t lseek(int fd, off_t at, int from) { const FileP f = file_of(fd); if (!f) return -1; if (f->kind != File::DISK && f->kind != File::DIR) return bad(ESPIPE); std::lock_guard l(f->mu); i64 b = 0; if (from == SEEK_CUR) b = f->pos; else if (from == SEEK_END) { LARGE_INTEGER z; if (!GetFileSizeEx(f->h, &z)) return bad_win(); b = z.QuadPart; } else if (from != SEEK_SET) return bad(EINVAL); if (b + at < 0) return bad(EINVAL); if (f->kind == File::DIR && !(b + at)) f->listed = false; return f->pos = b + at; }
int fcntl(int fd, int what, ...) {
    va_list a; va_start(a, what); const i64 v = va_arg(a, i64); va_end(a); const FileP f = file_of(fd); if (!f) return -1;
    switch (what) { case F_DUPFD: case F_DUPFD_CLOEXEC: { const int n = file_put(f, what == F_DUPFD_CLOEXEC, (int)v); if (n >= 6000) posix_publish(n, f); return n; } case F_GETFD: { std::lock_guard l(g_mu); return g_fd[fd].cloexec; } case F_SETFD: { std::lock_guard l(g_mu); g_fd[fd].cloexec = v & 1; return 0; } case F_GETFL: return f->fl; case F_SETFL: f->fl = (f->fl & ~(O_APPEND | O_NONBLOCK)) | ((int)v & (O_APPEND | O_NONBLOCK)); return 0;
    case F_GETLK: case F_OFD_GETLK: case F_SETLK: case F_SETLKW: case F_OFD_SETLK: case F_OFD_SETLKW: { auto &q = *(struct flock *)v; if (f->kind != File::DISK) return bad(EINVAL); i64 s = q.l_start, n = q.l_len; if (q.l_whence == SEEK_CUR) s += f->pos; else if (q.l_whence == SEEK_END) { LARGE_INTEGER z; GetFileSizeEx(f->h, &z); s += z.QuadPart; } if (n < 0) { s += n; n = -n; } if (s < 0) return bad(EINVAL);
        const bool ask = what == F_GETLK || what == F_OFD_GETLK, open = what == F_OFD_GETLK || what == F_OFD_SETLK || what == F_OFD_SETLKW; const int want = q.l_type == F_UNLCK ? 0 : q.l_type == F_WRLCK ? 2 : 1; int kind = want, who = 0; u64 a = s, z = n ? s + n : kEnd; if (want && !open && !ask) g_locked = true;
        for (int k = 0; posix_lock(*f, open, kind, a, z, who, ask); k++) if (errno != EAGAIN || (what != F_SETLKW && what != F_OFD_SETLKW)) return -1; else if (SleepEx(k < 20 ? 1 : 5, TRUE) == WAIT_IO_COMPLETION) return bad(EINTR);
        if (ask) { q.l_type = kind == 2 ? F_WRLCK : kind ? F_RDLCK : F_UNLCK; if (kind) { q.l_whence = SEEK_SET; q.l_start = a; q.l_len = z == kEnd ? 0 : z - a; q.l_pid = who; } } return 0; } }
    return bad(EINVAL);
}
int flock(int fd, int op) {
    const FileP f = file_of(fd); if (!f) return -1; if (f->kind != File::DISK && f->kind != File::DIR) return bad(EINVAL); int kind = op & LOCK_UN ? 0 : op & LOCK_EX ? 2 : 1, who; u64 a = 0, z = kEnd;
    for (int k = 0; posix_lock(*f, 2, kind, a, z, who, false); k++) if (errno != EAGAIN || op & LOCK_NB) return -1; else if (SleepEx(k < 20 ? 1 : 5, TRUE) == WAIT_IO_COMPLETION) return bad(EINTR); return 0; }
int dup(int fd) { const FileP f = file_of(fd); return f ? file_put(f, false) : -1; }
int dup2(int fd, int to) { FileP f = file_of(fd); if (!f) return -1; if (to < 0 || to >= kMax) return bad(EBADF); if (fd == to) return to; FileP old; std::unique_lock l(g_mu); old.swap(g_fd[to].f); g_fd[to].f = f; g_fd[to].cloexec = false; l.unlock(); if (to == 2 && f->kind == File::DISK) if (const HANDLE h = ReOpenFile(f->h, FILE_APPEND_DATA, 7, 0); h != INVALID_HANDLE_VALUE) SetStdHandle(STD_ERROR_HANDLE, h);   // for libraries: they write at the end
    if (old) posix_closed(old); return to; }
int pipe2(int *p, int fl) { HANDLE r, w; if (pipe_pair(r, w, false)) return -1; p[0] = file_put(make(File::PIPE, r, O_RDONLY | (fl & O_NONBLOCK)), fl & O_CLOEXEC); p[1] = file_put(make(File::PIPE, w, O_WRONLY | (fl & O_NONBLOCK)), fl & O_CLOEXEC); return 0; }
int pipe(int *p) { return pipe2(p, 0); }
int eventfd(unsigned v, int fl) { auto f = make(File::EVENT, CreateEventW(nullptr, TRUE, v != 0, nullptr), O_RDWR | (fl & O_NONBLOCK)); f->count = v; return file_put(f, fl & O_CLOEXEC); }
int isatty(int fd) { const FileP f = file_of(fd); return !f ? 0 : f->kind == File::CONSOLE ? 1 : (errno = ENOTTY, 0); }
int fstatat(int d, const char *p, struct stat *s, int fl) { if (!*p) return fl & AT_EMPTY_PATH ? fstat(d, s) : bad(ENOENT); return stat_path(full_path(d, p), s, !(fl & AT_SYMLINK_NOFOLLOW)); }
int stat(const char *p, struct stat *s) { return fstatat(AT_FDCWD, p, s, 0); }
int lstat(const char *p, struct stat *s) { return fstatat(AT_FDCWD, p, s, AT_SYMLINK_NOFOLLOW); }
int mkfifo(const char *p, mode_t m) { const int fd = open(p, O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC, m); if (fd < 0) return -1; const S f = file_of(fd)->path; close(fd); return set_stream(f, "ios.socket", "fifo", 4); }
int fstat(int fd, struct stat *s) { const FileP f = file_of(fd); if (!f) return -1; if (f->kind == File::FIFO) return stat_path(f->path, s, false); if (f->kind == File::DISK || f->kind == File::DIR || f->kind == File::PLACE) return stat_handle(f->h, f->path, false, s); return stat_device(s, f->kind == File::PIPE ? S_IFIFO | 0600 : f->kind == File::SOCK || f->kind == File::LISTEN || f->kind == File::INET ? S_IFSOCK | 0777 : S_IFCHR | 0620); }
int faccessat(int d, const char *p, int, int fl) { struct stat s; return fstatat(d, p, &s, fl & AT_SYMLINK_NOFOLLOW); }
int access(const char *p, int m) { return faccessat(AT_FDCWD, p, m, 0); }
static int space(const S &p, u64 &all, u64 &fr, u64 &av) { ULARGE_INTEGER a, t, f; if (!GetDiskFreeSpaceExW((L"\\\\?\\" + W(1, (wchar_t)(drive(p) ? p[1] : 'c')) + L":\\").c_str(), &a, &t, &f)) return bad_win(); all = t.QuadPart / 4096; fr = f.QuadPart / 4096; av = a.QuadPart / 4096; return 0; }
static int statfs_of_path(const S &p, struct statfs *s) { memset(s, 0, sizeof *s); if (space(p, s->f_blocks, s->f_bfree, s->f_bavail)) return -1; s->f_bsize = s->f_frsize = 4096; s->f_files = s->f_blocks / 4; s->f_ffree = s->f_bfree / 4; s->f_namelen = 255; return 0; }
int statfs(const char *p, struct statfs *s) { struct stat t; if (stat(p, &t)) return -1; return statfs_of_path(name_of(p, true), s); }
int fstatfs(int fd, struct statfs *s) { PATH(p, name_of(fd)); return statfs_of_path(p, s); }
int statvfs(const char *p, struct statvfs *v) { struct statfs s; if (statfs(p, &s)) return -1; memset(v, 0, sizeof *v); v->f_bsize = v->f_frsize = 4096; v->f_blocks = s.f_blocks; v->f_bfree = s.f_bfree; v->f_bavail = s.f_bavail; v->f_files = s.f_files; v->f_ffree = v->f_favail = s.f_ffree; v->f_namemax = 255; return 0; }
int ftruncate(int fd, off_t n) { const FileP f = file_of(fd); if (!f) return -1; if (n < 0 || f->kind != File::DISK || !(f->fl & 3)) return bad(EINVAL); return set_length(f->h, n) ? 0 : bad_win(); }
int truncate(const char *p, off_t n) { const int f = open(p, O_WRONLY); if (f < 0) return -1; const int r = ftruncate(f, n), e = errno; close(f); errno = e; return r; }
int fsync(int fd) { const FileP f = file_of(fd); return !f ? -1 : f->kind != File::DISK || !(f->fl & 3) || FlushFileBuffers(f->h) ? 0 : bad_win(); }
int fdatasync(int fd) { return fsync(fd); }
int sync_file_range(int, off_t, off_t, unsigned) { return 0; }
ssize_t sendfile(int to, int from, off_t *at, size_t n) { std::vector<char> b(std::min<size_t>(n, 1 << 20)); size_t t = 0; while (t < n) { const size_t k = std::min(b.size(), n - t); const i64 r = at ? pread(from, b.data(), k, *at) : read(from, b.data(), k); if (r <= 0) return t ? (i64)t : r; const i64 w = write(to, b.data(), r); if (w < 0) return t ? (i64)t : -1; if (at) *at += w; t += w; if (w < r) break; } return t; }
int unlinkat(int d, const char *p, int fl) { PATH(f, full_path(d, p)); PATH(q, resolve(f, false)); return remove_at(q, fl & AT_REMOVEDIR); }
int unlink(const char *p) { return unlinkat(AT_FDCWD, p, 0); }
int rmdir(const char *p) { return unlinkat(AT_FDCWD, p, AT_REMOVEDIR); }
int renameat(int d, const char *a, int e, const char *b) { PATH(x, full_path(d, a)); PATH(y, full_path(e, b)); return rename_to(resolve(x, false), resolve(y, false), true); }
int rename(const char *a, const char *b) { return renameat(AT_FDCWD, a, AT_FDCWD, b); }
int posix_renameat2(int d, const char *a, int e, const char *b, unsigned fl) { PATH(x, full_path(d, a)); PATH(y, full_path(e, b)); if (fl & ~1u) return bad(EINVAL); return rename_to(resolve(x, false), resolve(y, false), !(fl & 1)); }      // 1: not over another file. Changing places: not there yet
int linkat(int d, const char *a, int e, const char *b, int) { PATH(x, full_path(d, a)); PATH(y, full_path(e, b)); return CreateHardLinkW(win_path(resolve(y, false)).c_str(), win_path(resolve(x, false)).c_str(), nullptr) ? 0 : bad_win(); }
int link(const char *a, const char *b) { return linkat(AT_FDCWD, a, AT_FDCWD, b, 0); }
int symlinkat(const char *to, int d, const char *p) {                                          // of WSL's kind: the text stays as it is, and no right is needed
    PATH(q, full_path(d, p)); const W w = win_path(resolve(q, false)); const HANDLE h = CreateFileW(w.c_str(), GENERIC_WRITE, 7, nullptr, CREATE_NEW, FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, nullptr); if (h == INVALID_HANDLE_VALUE) return bad_win(); const size_t n = strlen(to); std::vector<u8> b(12 + n); *(DWORD *)&b[0] = 0xA000001D; *(u16 *)&b[4] = (u16)(4 + n); b[8] = 2; memcpy(&b[12], to, n);
    DWORD k; const bool ok = DeviceIoControl(h, FSCTL_SET_REPARSE_POINT, b.data(), (DWORD)b.size(), nullptr, 0, &k, nullptr); const int e = win_errno(); CloseHandle(h); if (ok) return 0; DeleteFileW(w.c_str()); return bad(e); }
int symlink(const char *to, const char *p) { return symlinkat(to, AT_FDCWD, p); }
ssize_t readlinkat(int d, const char *p, char *b, size_t n) { PATH(f, full_path(d, p)); S t; if (f == "/proc/self") t = std::to_string(getpid()); else if (special(f, t)) { if (t.empty()) return bad(ENOENT); } else { DWORD a = 0; const S q = resolve(f, false, &a); const W w = win_path(q); if (!a) a = look(q); if (a == INVALID_FILE_ATTRIBUTES) return bad_win(); if (!(a & FILE_ATTRIBUTE_REPARSE_POINT)) return bad(EINVAL); if (!link_text(w, t)) return -1; } n = std::min(n, t.size()); memcpy(b, t.data(), n); return n; }
ssize_t readlink(const char *p, char *b, size_t n) { return readlinkat(AT_FDCWD, p, b, n); }
char *realpath(const char *p, char *b) { struct stat s; if (stat(p, &s)) return nullptr; const S r = name_of(p, true); if (!b) b = (char *)malloc(r.size() + 1); memcpy(b, r.c_str(), r.size() + 1); return b; }
int mkdirat(int d, const char *p, mode_t m) { PATH(f, full_path(d, p)); const S q = resolve(f, false); if (!CreateDirectoryW(win_path(q).c_str(), nullptr)) return bad_win(); set_mode(q, m & ~g_umask); return 0; }
int mkdir(const char *p, mode_t m) { return mkdirat(AT_FDCWD, p, m); }
static int go(const S &p) { struct stat s; if (p.empty() || stat_path(p, &s, true)) return -1; if (!S_ISDIR(s.st_mode)) return bad(ENOTDIR); const S q = resolve(p, true); std::lock_guard l(g_mu); cwd() = q; return 0; }
int chdir(const char *p) { return *p ? go(full_path(AT_FDCWD, p)) : bad(ENOENT); }
int fchdir(int fd) { return go(name_of(fd)); }
char *getcwd(char *b, size_t n) { std::lock_guard l(g_mu); const S &c = cwd(); if (c.size() + 1 > n) { errno = ERANGE; return nullptr; } return (char *)memcpy(b, c.c_str(), c.size() + 1); }
int unshare(int what) { if (what != CLONE_FS) return bad(ENOSYS); std::lock_guard l(g_mu); if (!t_cwd) t_cwd = std::make_unique<S>(g_cwd); return 0; }
int fchmodat(int d, const char *p, mode_t m, int) { struct stat s; if (fstatat(d, p, &s, 0)) return -1; return set_mode(resolve(full_path(d, p), true), m); }
int chmod(const char *p, mode_t m) { return fchmodat(AT_FDCWD, p, m, 0); }
int fchmod(int fd, mode_t m) { PATH(p, name_of(fd)); return set_mode(p, m); }
mode_t umask(mode_t m) { const mode_t o = g_umask; g_umask = m & 0777; return o; }
int futimens(int fd, const struct timespec *t) { PATH(p, name_of(fd)); return times(p, nullptr, t); }
int utimensat(int d, const char *p, const struct timespec *t, int fl) { PATH(f, full_path(d, p)); return times(resolve(f, !(fl & AT_SYMLINK_NOFOLLOW)), nullptr, t); }
DIR *fdopendir(int fd) { const FileP f = file_of(fd); if (!f) return nullptr; if (f->kind != File::DIR) { errno = ENOTDIR; return nullptr; } return new Dir{f, fd}; }
DIR *opendir(const char *p) { const int fd = open(p, O_RDONLY | O_DIRECTORY | O_CLOEXEC); return fd < 0 ? nullptr : fdopendir(fd); }
struct dirent *readdir(DIR *d) { std::lock_guard l(d->f->mu); list(*d->f); return d->at < d->f->list.size() ? &d->f->list[d->at++] : nullptr; }
int closedir(DIR *d) { close(d->fd); delete d; return 0; }
int dirfd(DIR *d) { return d->fd; }
void rewinddir(DIR *d) { std::lock_guard l(d->f->mu); d->f->listed = false; d->at = 0; }
long long posix_getdents(int fd, void *b, size_t n) { const FileP f = file_of(fd); if (!f) return -1; if (f->kind != File::DIR) return bad(ENOTDIR); std::lock_guard l(f->mu); list(*f); size_t k = 0; for (; f->pos < (i64)f->list.size(); f->pos++) { const struct dirent &d = f->list[f->pos]; if (k + d.d_reclen > n) { if (!k) return bad(EINVAL); break; } char *o = (char *)b + k; memset(o, 0, d.d_reclen); memcpy(o, &d.d_ino, 8); memcpy(o + 8, &d.d_off, 8); memcpy(o + 16, &d.d_reclen, 2); o[18] = d.d_type; strcpy(o + 19, d.d_name); k += d.d_reclen; } return k; }
ssize_t getxattr(const char *p, const char *n, void *v, size_t z) { PATH(f, name_of(p, true)); return get_stream(f, n, v, z); }
ssize_t lgetxattr(const char *p, const char *n, void *v, size_t z) { PATH(f, name_of(p, false)); return get_stream(f, n, v, z); }
ssize_t fgetxattr(int fd, const char *n, void *v, size_t z) { PATH(f, name_of(fd)); return get_stream(f, n, v, z); }
int setxattr(const char *p, const char *n, const void *v, size_t z, int) { PATH(f, name_of(p, true)); return set_stream(f, n, v, z); }
int lsetxattr(const char *p, const char *n, const void *v, size_t z, int) { PATH(f, name_of(p, false)); return set_stream(f, n, v, z); }
int fsetxattr(int fd, const char *n, const void *v, size_t z, int) { PATH(f, name_of(fd)); return set_stream(f, n, v, z); }
ssize_t listxattr(const char *p, char *b, size_t z) { PATH(f, name_of(p, true)); return all_streams(f, b, z); }
ssize_t llistxattr(const char *p, char *b, size_t z) { PATH(f, name_of(p, false)); return all_streams(f, b, z); }
ssize_t flistxattr(int fd, char *b, size_t z) { PATH(f, name_of(fd)); return all_streams(f, b, z); }
int removexattr(const char *p, const char *n) { PATH(f, name_of(p, true)); return no_stream(f, n); }
int lremovexattr(const char *p, const char *n) { PATH(f, name_of(p, false)); return no_stream(f, n); }
int fremovexattr(int fd, const char *n) { PATH(f, name_of(fd)); return no_stream(f, n); }
int ioctl(int fd, unsigned long what, ...) { va_list a; va_start(a, what); void *v = va_arg(a, void *); va_end(a); const FileP f = file_of(fd); if (!f) return -1; if (what == FIONBIO) { f->fl = *(int *)v ? f->fl | O_NONBLOCK : f->fl & ~O_NONBLOCK; return 0; }
    if (what == TIOCGWINSZ) { CONSOLE_SCREEN_BUFFER_INFO i; if (f->kind != File::CONSOLE || !GetConsoleScreenBufferInfo(f->h, &i)) return bad(ENOTTY); *(struct winsize *)v = {(u16)(i.srWindow.Bottom - i.srWindow.Top + 1), (u16)(i.srWindow.Right - i.srWindow.Left + 1), 0, 0}; return 0; }
    if (f->kind == File::INET) return inet_ioctl(*f, what, v);
    if (what == FIONREAD) { DWORD n = 0; if (f->kind == File::FIFO) { *(int *)v = (int)fifo_has(*f); return 0; } if (f->kind == File::PIPE && PeekNamedPipe(f->h, nullptr, 0, nullptr, &n, nullptr)) { *(int *)v = n; return 0; } if (f->kind == File::DISK) { LARGE_INTEGER z; GetFileSizeEx(f->h, &z); *(int *)v = (int)std::max<i64>(0, z.QuadPart - f->pos); return 0; } } return bad(ENOTTY); }
}
