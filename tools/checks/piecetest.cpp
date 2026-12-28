// Linux: does the engine see its memory the same way with and without the kernel's quick question (os_piece in src/os_linux.cpp; before Linux 6.11 there is only the text)?
// g++ -std=c++20 -Isrc -o piecetest tools/checks/piecetest.cpp src/os_linux.cpp; piecetest > a; IOSRUN_OLDKERNEL=1 piecetest > b; the two are the same
#include "os.h"
#include <cstdio>
#include <fcntl.h>
#include <sys/mman.h>
int main() {
    const uint64_t at = 0x300000000; const int f = open("/proc/self/exe", O_RDONLY); setvbuf(stdout, nullptr, _IONBF, 0);
    for (int i = 0; i < 400; i++) { const uint64_t p = at + i * 0x8000ull; const int prot[] = {PROT_NONE, PROT_READ, PROT_READ | PROT_WRITE, PROT_READ | PROT_EXEC}; mmap((void *)p, 0x4000, prot[i % 4], (i % 3 ? MAP_PRIVATE : MAP_SHARED) | MAP_FIXED | (i % 5 ? MAP_ANONYMOUS : 0), i % 5 ? -1 : f, 0); }
    int n = 0; for (uint64_t a = at - 0x10000; a < at + 0x400000; a += 0x1000) { OsPiece o{}; const bool ok = os_piece(a, o); if (ok && o.at < at + 0x400000) { n++; printf("%lx: %lx %lx %lx %u %d\n", a, o.at, o.size, o.at >= at ? o.off : 0, o.prot, o.shared); } }
    OsPiece o; printf("%d answers, above: %d\n", n, os_piece(1ull << 40, o));
}
