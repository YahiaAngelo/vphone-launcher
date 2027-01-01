// A file that is mapped is made shorter, which Windows refuses and iOS does: shorttest FOLDER, in the engine's own layers (src/windows/posix and src/os_windows.cpp)
#include "../../src/os.h"
#include <atomic>
#include <fcntl.h>
#include <string>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>
#include <vector>
static int bad, all; static void say(bool ok, const char *w) { all++; printf("%-5s %s\n", ok ? "right" : "WRONG", w); fflush(stdout); bad += !ok; }
constexpr uint64_t P = 4096, A = 0x340000000, B = 0x350000000, C = 0x360000000;
int main(int c, char **v) {
    if (c < 2) return 2; const std::string n = std::string(v[1]) + "/short", o = n + "2"; struct stat s; auto at = [](uint64_t a) -> uint64_t & { return *(uint64_t *)a; }; auto size = [&](int f) { return fstat(f, &s) ? -1 : (long long)s.st_size; };
    auto fill = [&](const std::string &p, int k) { const int f = open(p.c_str(), O_RDWR | O_CREAT | O_TRUNC, 0600); std::vector<uint64_t> d(k * P / 8); for (size_t i = 0; i < d.size(); i++) d[i] = 100 + i / 512; return write(f, d.data(), d.size() * 8) == (long long)(d.size() * 8) ? f : -1; }; auto map = [](uint64_t a, int k, int f, int fl, int pr = 3, uint64_t off = 0) { return os_map_file(a, k * P, pr, f, off, kOver | fl); };
    int f = fill(n, 32), g = fill(o, 32); say(f >= 0 && g >= 0 && map(A, 32, f, kSharedMap) && map(C, 32, g, kSharedMap), "two files of 32 pages, mapped"); say(!ftruncate(f, 0) && size(f) == 0, "emptied while it is mapped"); say(at(A) == 0 && at(A + 31 * P) == 0, "the old view is empty"); say(at(C + 5 * P) == 105, "the other file's view is as it was");
    say(!ftruncate(f, 16 * P) && map(B, 16, f, kSharedMap) && !at(B + 9 * P) && (at(B + 9 * P) = 7), "longer again and mapped anew: zeros"); { uint64_t x = 0; say(pread(f, &x, 8, 9 * P) == 8 && x == 7, "what is written is in the file"); } say(os_unmap(A, 32 * P) && os_unmap(B, 16 * P), "both gone"); close(f);
    f = fill(n, 32); map(A, 32, f, kSharedMap); map(B, 16, f, kSharedMap, 1, 8 * P); os_protect(A + 2 * P, P, 1); os_protect(A + 20 * P, P, 1); at(A + 9 * P) = 9; say(!ftruncate(f, 10 * P + 100) && size(f) == (long long)(10 * P + 100), "a part is cut off, with two views"); say(at(A + 9 * P) == 9 && at(B + P) == 9 && at(A + 3 * P) == 103 && at(A + 10 * P) == 110 && !at(A + 10 * P + 200) && !at(A + 11 * P) && !at(B + 9 * P), "both show the rest, and nothing behind it");
    at(A + 4 * P) = 44; { uint64_t x = 0; say(pread(f, &x, 8, 4 * P) == 8 && x == 44, "the first still writes into the file"); } { OsPiece p; say(os_piece(A + 2 * P, p) && p.at == A + 2 * P && p.size == P && p.prot == 1 && p.shared && os_piece(A + 20 * P, p) && p.at == A + 20 * P && p.prot == 1, "what was only to be read is so still"); } say(os_unmap(A + 5 * P, 10 * P) && at(A + 4 * P) == 44 && !at(A + 16 * P) && os_unmap(A, 32 * P) && os_unmap(B, 16 * P), "cut and taken away"); close(f);
    f = fill(n, 32); map(A, 32, f, 0); at(A + 3 * P) = 33; say(!ftruncate(f, 8 * P) && at(A + 3 * P) == 33 && at(A + 7 * P) == 107 && !at(A + 8 * P), "a view of our own keeps what was written"); { uint64_t x = 0; say(pread(f, &x, 8, 3 * P) == 8 && x == 103, "and the file does not have it"); } const int h = open(n.c_str(), O_RDWR | O_TRUNC); say(h >= 0 && size(h) == 0, "emptied by opening it"); close(h); os_unmap(A, 32 * P); close(f);
    f = fill(n, 32); map(A, 32, f, kSharedMap); map(C, 32, g, kSharedMap); std::atomic<bool> stop{false}; std::atomic<long> wrong{0}, k{0}; std::vector<std::thread> t; for (int i = 0; i < 4; i++) t.emplace_back([&, i] { uint64_t x = 0; volatile uint64_t *p = &at(A + i * P + 64), *q = &at(C + i * P + 64); *p = *q = 0; while (!stop) { if (*p != x || *q != x) wrong++; *p = *q = ++x; k++; } });
    for (int i = 0; i < 300; i++) if (ftruncate(f, (4 + i % 20) * P) || ftruncate(f, 32 * P)) wrong++; stop = true; for (auto &x : t) x.join(); say(!wrong && k > 1000, "300 times while four threads use it"); os_unmap(A, 32 * P); os_unmap(C, 32 * P); close(f); close(g); unlink(n.c_str()); unlink(o.c_str()); printf("%d of %d right\n", all - bad, all); return bad != 0; }
