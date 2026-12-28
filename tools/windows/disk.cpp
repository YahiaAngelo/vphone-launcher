// view copy FROM TO [open|say]: a copy of a folder with the files of an iPhone: owners, rights, links, attributes and times stay, sockets are left out. The files in SHARED are not copied but get a second name: a phone replaces them and
// does not write in them (the engine gives one that does a file of its own). TO keeps upper and lower case apart. open: its owner may read and write everything. say: tells how far it is. view erase FOLDER: away with it, never through a link. Both with several threads.
#include "../../src/windows/posix/win.h"
#include <condition_variable>
#include <deque>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <thread>
#include <winternl.h>
static const char *const SHARED[] = {"/var/containers/Bundle/", "/var/MobileAsset/AssetsV2/"};
static std::mutex m; static std::condition_variable cv; static std::deque<std::function<void()>> todo; static size_t busy; static long failed;
static void fail(const S &p, const char *what) { std::lock_guard l(m); if (failed++ < 20) fprintf(stderr, "%s: %s: %s\n", what, p.c_str(), strerror(errno)); }
static void add(std::function<void()> f) { std::lock_guard l(m); todo.push_front(std::move(f)); cv.notify_one(); }           // the newest first: so the list stays short
static void work() {                                                                         // until nothing is left to do
    auto one = [] { for (;;) { std::unique_lock l(m); cv.wait(l, [] { return !todo.empty() || !busy; }); if (todo.empty()) { cv.notify_all(); return; } auto f = std::move(todo.front()); todo.pop_front(); busy++; l.unlock(); f(); l.lock(); if (!--busy) cv.notify_all(); } };
    std::vector<std::thread> t; for (int i = 0; i < 12; i++) t.emplace_back(one); for (auto &x : t) x.join();
}
// How far a copy is, on its output as "37 %": by files and folders and their size, once all have been found.
static std::atomic<u64> g_done; static u64 g_all; static bool g_say; static constexpr u64 kFile = 256 << 10, kFolder = 64 << 10;       // what one costs apart from its bytes, as bytes
static void told(u64 n) { if (!g_say) return; const u64 d = g_done += n; if (g_all && d * 100 / g_all != (d - n) * 100 / g_all) { std::lock_guard l(m); printf("%d %%\n", (int)std::min<u64>(d * 100 / g_all, 100)); fflush(stdout); } }
static bool own_case(const S &p) {                                                           // only an empty folder can be told
    const HANDLE h = CreateFileW(win_path(p).c_str(), FILE_WRITE_ATTRIBUTES | SYNCHRONIZE, 7, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr); if (h == INVALID_HANDLE_VALUE) return false; using Fn = NTSTATUS(NTAPI *)(HANDLE, IO_STATUS_BLOCK *, void *, ULONG, int);
    static const Fn set = (Fn)(void *)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtSetInformationFile"); IO_STATUS_BLOCK b; ULONG on = 1; const bool ok = set(h, &b, &on, sizeof on, 71) >= 0; CloseHandle(h); return ok;
}
static bool attributes(const S &a, const S &b) {
    char n[4096]; const ssize_t k = llistxattr(a.c_str(), n, sizeof n); if (k < 0) return errno == ENOTSUP; for (const char *p = n; p < n + k; p += strlen(p) + 1) { const ssize_t z = lgetxattr(a.c_str(), p, nullptr, 0); std::vector<char> v(z > 0 ? z : 0); if (z < 0 || lgetxattr(a.c_str(), p, v.data(), z) != z || lsetxattr(b.c_str(), p, v.data(), z, 0)) return false; } return true;
}
static bool like(const S &a, const S &b, const struct stat &s) { const struct timespec t[2] = {s.st_atim, s.st_mtim}; return attributes(a, b) && !chmod(b.c_str(), s.st_mode & 07777) && !utimensat(AT_FDCWD, b.c_str(), t, 0); }
int disk_copy(const char *from, const char *to, bool open, bool say) {
    g_say = say; static std::vector<std::function<void()>> files; static u64 bytes;
    struct Folder { S a, b; struct stat s; }; struct stat s; const S A = full_path(AT_FDCWD, from), B = full_path(AT_FDCWD, to); if (A.empty() || B.empty() || stat(A.c_str(), &s) || !S_ISDIR(s.st_mode)) { perror(from); return 1; } if ((B + "/").compare(0, A.size() + 1, A + "/") == 0) { fprintf(stderr, "a folder cannot be copied into itself\n"); return 1; }
    if (mkdir(B.c_str(), 0755)) { perror(to); return 1; } if (!own_case(B)) { fprintf(stderr, "%s: Windows cannot keep upper and lower case apart there\n", to); rmdir(B.c_str()); return 1; }
    static std::vector<Folder> folders; static std::vector<std::pair<S, S>> again; static std::map<std::pair<u64, u64>, S> names; folders.push_back({A, B, s});
    static std::function<void(S, S)> tree; tree = [&, open](S a, S b) {
        DIR *d = opendir(a.c_str()); if (!d) return fail(a, "cannot be read"); std::vector<S> l; while (const dirent *e = readdir(d)) if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) l.push_back(e->d_name); closedir(d);
        for (const S &n : l) { const S x = a + "/" + n, y = b + "/" + n; struct stat s; if (lstat(x.c_str(), &s)) { fail(x, "cannot be read"); continue; }
            if (S_ISLNK(s.st_mode)) { char t[4096]; const ssize_t k = readlink(x.c_str(), t, sizeof t - 1); if (k < 0 || (t[k] = 0, symlink(t, y.c_str()))) fail(y, "link"); }
            else if (S_ISDIR(s.st_mode)) { if (mkdir(y.c_str(), 0755)) { fail(y, "folder"); continue; } { std::lock_guard g(m); folders.push_back({x, y, s}); if (open) folders.back().s.st_mode |= 0700; } add([x, y] { tree(x, y); }); }
            else if (S_ISREG(s.st_mode)) {
                if (s.st_nlink > 1) { std::lock_guard g(m); auto [i, first] = names.insert({{s.st_dev, s.st_ino}, y}); if (!first) { again.push_back({i->second, y}); continue; } }
                const S r = x.substr(A.size()); bool shared = false; for (const char *p : SHARED) shared |= !r.compare(0, strlen(p), p); if (shared && !link(x.c_str(), y.c_str())) continue;
                std::lock_guard g(m); bytes += s.st_size; files.push_back([x, y, s, open] { if (!CopyFileExW(win_path(x).c_str(), win_path(y).c_str(), nullptr, nullptr, nullptr, COPY_FILE_FAIL_IF_EXISTS)) { bad_win(); fail(y, "cannot be copied"); } else if (const mode_t want = s.st_mode | 0600 | (s.st_mode & 0111 ? 0100 : 0); open && want != s.st_mode && chmod(y.c_str(), want & 07777)) fail(y, "rights"); told(kFile + s.st_size); });      // with its streams, where owner, rights and attributes stand, and its time
            } } };
    add([=] { tree(A, B); }); work(); g_all = bytes + files.size() * kFile + folders.size() * kFolder; for (auto &f : files) add(std::move(f)); work();
    for (auto &[x, y] : again) if (link(x.c_str(), y.c_str())) fail(y, "second name"); std::map<size_t, std::vector<const Folder *>, std::greater<>> deep; for (const Folder &f : folders) deep[std::count(f.a.begin(), f.a.end(), '/')].push_back(&f);
    for (auto &[_, l] : deep) { for (size_t i = 0; i < l.size(); i += 64) add([&l, i] { size_t n = 0; for (size_t k = i; k < std::min(i + 64, l.size()); k++, n++) if (!like(l[k]->a, l[k]->b, l[k]->s)) fail(l[k]->b, "attributes"); told(n * kFolder); }); work(); }       // the innermost first: what is above keeps its time
    return failed != 0;
}
int disk_erase(const char *at) {
    struct stat s; const S A = full_path(AT_FDCWD, at); if (A.empty() || lstat(A.c_str(), &s) || !S_ISDIR(s.st_mode)) { fprintf(stderr, "%s is no folder\n", at); return 1; } static std::vector<S> folders{A};
    static std::function<void(S)> tree; tree = [](S a) { DIR *d = opendir(a.c_str()); if (!d) { chmod(a.c_str(), 0700); d = opendir(a.c_str()); } if (!d) return fail(a, "cannot be read"); std::vector<S> l; while (const dirent *e = readdir(d)) if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) l.push_back(e->d_name); closedir(d);
        for (const S &n : l) { const S x = a + "/" + n; struct stat s; if (!lstat(x.c_str(), &s) && S_ISDIR(s.st_mode)) { { std::lock_guard g(m); folders.push_back(x); } add([x] { tree(x); }); } else if (unlink(x.c_str())) fail(x, "cannot be deleted"); } };
    add([A] { tree(A); }); work(); for (size_t i = folders.size(); i--;) if (rmdir(folders[i].c_str())) fail(folders[i], "cannot be deleted"); return failed != 0;
}
