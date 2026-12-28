// unpack FOLDER < what tools/windows/send.py writes: makes the files of an iPhone on NTFS through src/windows/posix, as the engine wants to find them. FOLDER keeps upper and lower case apart.
#include <algorithm>
#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#include <string>
#include <string.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>
#include <vector>
using S = std::string; static std::vector<char> g_buf(1 << 22); static S g_root;
static void need(void *p, size_t n) { for (size_t k = 0; k < n;) { const ssize_t r = read(0, (char *)p + k, n - k); if (r <= 0) { fprintf(stderr, "unpack: the stream ends too early\n"); _exit(2); } k += r; } }
#pragma pack(push, 1)
struct Rec { char kind; unsigned mode, uid, gid; long long time, size; unsigned path, link; };
#pragma pack(pop)
static void parents(const S &p) { for (size_t i = g_root.size() + 1; (i = p.find('/', i)) != S::npos; i++) mkdir(p.substr(0, i).c_str(), 0755); }
int main(int c, char **v) {
    if (c != 2) return 2; g_root = v[1]; long n = 0, bad = 0; long long bytes = 0; auto fail = [&](const S &p, const char *what) { if (bad++ < 20) fprintf(stderr, "unpack: %s: %s: %s\n", p.c_str(), what, strerror(errno)); };
    for (;;) { Rec r; need(&r, sizeof r); S p(r.path, 0), l(r.link, 0); need(p.data(), r.path); need(l.data(), r.link); if (r.kind == '.') break; p = g_root + "/" + p; n++;
        auto meta = [&] { if (r.uid || r.gid) { const S o = std::to_string(r.uid) + " " + std::to_string(r.gid); if (setxattr(p.c_str(), "user.ios", o.data(), o.size(), 0)) fail(p, "owner"); } if (chmod(p.c_str(), r.mode)) fail(p, "rights"); const struct timespec t[2] = {{r.time / 1000000000, (long)(r.time % 1000000000)}, {r.time / 1000000000, (long)(r.time % 1000000000)}}; if (utimensat(AT_FDCWD, p.c_str(), t, 0)) fail(p, "time"); };
        if (r.kind == 'd') { if (mkdir(p.c_str(), 0755) && errno == ENOENT) { parents(p); mkdir(p.c_str(), 0755); } struct stat s; if (stat(p.c_str(), &s) || !S_ISDIR(s.st_mode)) fail(p, "folder"); } else if (r.kind == 'D') meta();
        else if (r.kind == 'l') { if (symlink(l.c_str(), p.c_str())) { if (errno == ENOENT) { parents(p); if (symlink(l.c_str(), p.c_str())) fail(p, "link"); } else if (errno != EEXIST) fail(p, "link"); } } else if (r.kind == 'h') { unlink(p.c_str()); if (link((g_root + "/" + l).c_str(), p.c_str())) fail(p, "second name"); }
        else { int f = open(p.c_str(), O_CREAT | O_TRUNC | O_WRONLY | O_CLOEXEC, 0644); if (f < 0 && errno == ENOENT) { parents(p); f = open(p.c_str(), O_CREAT | O_TRUNC | O_WRONLY | O_CLOEXEC, 0644); } if (f < 0) fail(p, "file"); for (long long k = r.size; k;) { const size_t m = (size_t)std::min<long long>(k, g_buf.size()); need(g_buf.data(), m); if (f >= 0 && write(f, g_buf.data(), m) != (ssize_t)m) { fail(p, "write"); close(f); f = -1; } k -= m; } if (f >= 0) { close(f); meta(); } bytes += r.size; } }
    printf("%ld entries, %lld MB, %ld failed\n", n, bytes >> 20, bad); return bad != 0;
}
