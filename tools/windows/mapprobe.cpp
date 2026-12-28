// Throwaway: can Windows place 16K pieces of files at fixed addresses, private and shared? (docs/WINDOWS.md, the open questions)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <psapi.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <atomic>
#include <thread>
#include <vector>
using u8 = uint8_t; using i64 = int64_t; using u64 = uint64_t; constexpr u64 K = 1024, M = K * K, G = M * K, P = 16 * K;
static decltype(&VirtualAlloc2) VA2; static decltype(&MapViewOfFile3) MV3; static decltype(&UnmapViewOfFile2) UV2;
static double now() { LARGE_INTEGER f, c; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&c); return c.QuadPart * 1e6 / f.QuadPart; }
static int fails; static void say(bool ok, const char *w) { printf("%-4s %s%s\n", ok ? "yes" : "NO", w, ""); if (!ok) printf("       (error %lu)\n", GetLastError()); fails += !ok; }
static void *hold(HANDLE p, u64 at, u64 n) { return VA2(p, (void *)at, n, MEM_RESERVE | MEM_RESERVE_PLACEHOLDER, PAGE_NOACCESS, nullptr, 0); }
static bool cut(u64 at, u64 n) { return VirtualFree((void *)at, n, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER); }
static void *put(HANDLE s, u64 at, u64 off, u64 n, DWORD prot) { return MV3(s, GetCurrentProcess(), (void *)at, off, n, MEM_REPLACE_PLACEHOLDER, prot, nullptr, 0); }
static bool lift(u64 at) { return UV2(GetCurrentProcess(), (void *)at, MEM_PRESERVE_PLACEHOLDER); }
static u64 commit() { PERFORMANCE_INFORMATION i{sizeof i}; GetPerformanceInfo(&i, sizeof i); return (u64)i.CommitTotal * i.PageSize; }

static HANDLE file(const char *name, u64 size, bool fill) {
    HANDLE f = CreateFileA(name, GENERIC_READ | GENERIC_WRITE | DELETE, 7, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY, nullptr);
    if (fill) { std::vector<u8> b(size); for (u64 i = 0; i < size; i++) b[i] = (u8)(i / P + 1); DWORD w; WriteFile(f, b.data(), (DWORD)size, &w, nullptr); }
    return f; }

int main(int c, char **v) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    HMODULE kb = GetModuleHandleA("kernelbase.dll"); VA2 = (decltype(VA2))GetProcAddress(kb, "VirtualAlloc2"); MV3 = (decltype(MV3))GetProcAddress(kb, "MapViewOfFile3"); UV2 = (decltype(UV2))GetProcAddress(kb, "UnmapViewOfFile2");
    const u64 B = 0x180000000, S = 0x500000000000;
    if (c > 1 && !strcmp(v[1], "child")) {                                    // the second process: same shared piece, same address
        HANDLE s = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, v[2]); hold(GetCurrentProcess(), S, 1 * G); cut(S + P, P); auto *p = (volatile u8 *)put(s, S + P, P, P, PAGE_READWRITE);
        if (!p) return 1; const bool ok = p[5] == 77; p[6] = 88; return ok ? 42 : 2; }
    if (c > 1 && !strcmp(v[1], "held")) {                                     // ranges that the parent reserved before this program's first instruction
        MEMORY_BASIC_INFORMATION m; VirtualQuery((void *)0x100000000, &m, sizeof m); return m.State == MEM_RESERVE && m.RegionSize >= 60 * G ? 42 : 3; }
    std::string dir = v[1]; HANDLE f = file((dir + "\\map.bin").c_str(), 1 * M, true); HANDLE fs = CreateFileMappingA(f, nullptr, PAGE_EXECUTE_READWRITE, 0, 0, nullptr); if (!fs) fs = CreateFileMappingA(f, nullptr, PAGE_READWRITE, 0, 0, nullptr);

    puts("-- fixed addresses");
    say(hold(GetCurrentProcess(), 0x100000000, 60 * G), "reserve 0x100000000 .. 0x1000000000 (programs, shared cache, heap) from inside, at start");
    say(hold(GetCurrentProcess(), S, 16 * G), "reserve the 16 GB shared region at 0x500000000000");
    STARTUPINFOA si{sizeof si}; PROCESS_INFORMATION pi; char cmd[600]; snprintf(cmd, sizeof cmd, "\"%s\" held", v[0]); DWORD code = 0;
    if (CreateProcessA(nullptr, cmd, nullptr, nullptr, TRUE, CREATE_SUSPENDED, nullptr, nullptr, &si, &pi)) { void *h = hold(pi.hProcess, 0x100000000, 60 * G); ResumeThread(pi.hThread); WaitForSingleObject(pi.hProcess, 5000); GetExitCodeProcess(pi.hProcess, &code); say(h && code == 42, "the parent reserves it in a suspended child, before anything else can land there"); }

    puts("-- 16K pieces of a file");
    int good = 0, all = 0; for (u64 a = 0; a < 4; a++) for (u64 o = 0; o < 4; o++) { const u64 at = B + (8 + 8 * all + a) * P; all++; if (!cut(at, P)) continue; void *p = put(fs, at, o * P, P, PAGE_READONLY); good += p && *(u8 *)p == o + 1; }
    char t[200]; snprintf(t, sizeof t, "address and file offset both only 16K-aligned: %d of %d combinations right", good, all); say(good == all, t);
    const u64 a4 = B + 0x280000 + 4 * K; say(cut(a4, 4 * K) && put(fs, a4, 4 * K, 4 * K, PAGE_READONLY), "even 4K pieces at 4K addresses and offsets");

    const u64 w = B + 0x200000 + P; cut(w, P); auto *wc = (u8 *)put(fs, w, 3 * P, P, PAGE_WRITECOPY); say(wc, "a private writable 16K piece (PAGE_WRITECOPY)");
    if (wc) { const u8 was = wc[0]; wc[0] = 200; u8 b = 0; DWORD n; OVERLAPPED o{}; o.Offset = 3 * P; ReadFile(f, &b, 1, &n, &o); say(was == 4 && wc[0] == 200 && b == 4, "writing it changes neither the file nor other views"); 
        DWORD old; say(VirtualProtect(wc, 4 * K, PAGE_READONLY, &old) && wc[0] == 200 && VirtualProtect(wc, 4 * K, PAGE_WRITECOPY, &old), "its protection can be changed and back, the change stays"); 
        say(VirtualProtect(wc, P, PAGE_NOACCESS, &old), "no access at all"); VirtualProtect(wc, P, PAGE_WRITECOPY, &old); }
    { const u64 r = B + 0x240000; cut(r, 4 * P); void *p = put(fs, r, 0, 4 * P, PAGE_READONLY); DWORD old; say(p && VirtualProtect((u8 *)p + P, P, PAGE_WRITECOPY, &old) && (((u8 *)p)[P] = 9), "a view placed read-only becomes privately writable later, in part"); 
      SetLastError(0); const bool part = VirtualFree((u8 *)p + P, P, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER) || lift(r + P); printf("%-4s one 16K piece out of the middle of a larger view can be taken away\n", part ? "yes" : "no*"); }
    const u64 an = B + 0x300000 + P; cut(an, P); auto *ap = (u8 *)VA2(GetCurrentProcess(), (void *)an, P, MEM_RESERVE | MEM_COMMIT | MEM_REPLACE_PLACEHOLDER, PAGE_READWRITE, nullptr, 0); say(ap && (ap[0] = 1), "ordinary memory in one 16K piece between others");
    { const u64 r = B + 0x340000; cut(r, 4 * P); auto *p = (u8 *)VA2(GetCurrentProcess(), (void *)r, 4 * P, MEM_RESERVE | MEM_COMMIT | MEM_REPLACE_PLACEHOLDER, PAGE_READWRITE, nullptr, 0); p[0] = 5; p[3 * P] = 6; const bool ok = cut(r + P, P) && put(fs, r + P, 0, P, PAGE_WRITECOPY); say(ok && p[0] == 5 && p[3 * P] == 6 && p[P] == 1, "a file piece in the middle of ordinary memory in use, both sides keep their content"); }
    { const u64 r = B + 0x360000; cut(r, 4 * P); auto *p = (u8 *)put(fs, r, 0, 4 * P, PAGE_WRITECOPY); p[4 * K] = 9; MEMORY_BASIC_INFORMATION m0, m1; VirtualQuery(p, &m0, sizeof m0); VirtualQuery(p + 4 * K, &m1, sizeof m1); say(m0.Protect == PAGE_WRITECOPY && m1.Protect == PAGE_READWRITE, "Windows tells which pages of a private view were written (needed to rebuild a view around a hole)"); }
    { HANDLE g = file((dir + "\\odd.bin").c_str(), 5000, true), gs = CreateFileMappingA(g, nullptr, PAGE_WRITECOPY, 0, 0, nullptr); const u64 at = B + 0x380000; cut(at, P); void *whole = put(gs, at, 0, P, PAGE_WRITECOPY); if (whole) lift(at);
      printf("%-4s a 16K view of a 5000-byte file (its end lies inside)\n", whole ? "yes" : "no*"); cut(at, 8 * K); { auto *q = (u8 *)put(gs, at, 0, 5000, PAGE_WRITECOPY); say(q && q[4999] == 1 && q[5000] == 0 && (q[8191] = 7), "the file's own 5000 bytes as a view: its last page is whole, zeros behind the end"); } say(VA2(GetCurrentProcess(), (void *)(at + 8 * K), 8 * K, MEM_RESERVE | MEM_COMMIT | MEM_REPLACE_PLACEHOLDER, PAGE_READWRITE, nullptr, 0), "and ordinary zeros in the rest of the 16K"); }

    puts("-- shared between processes");
    { char name[64]; snprintf(name, sizeof name, "Local\\iosnative-map-%lu", GetCurrentProcessId()); HANDLE s = CreateFileMappingA(f, nullptr, PAGE_READWRITE, 0, 0, name); cut(S + P, P); auto *p = (volatile u8 *)put(s, S + P, P, P, PAGE_READWRITE); say(p, "a shared 16K piece"); 
      if (p) { p[5] = 77; snprintf(cmd, sizeof cmd, "\"%s\" child %s", v[0], name); code = 0; CreateProcessA(nullptr, cmd, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi); WaitForSingleObject(pi.hProcess, 5000); GetExitCodeProcess(pi.hProcess, &code); say(code == 42 && p[6] == 88, "two processes see each other's writes in it, at the same address"); } }

    puts("-- cost");
    { const u64 at = B + 1 * G; const int N = 2000; double q = now(); for (int i = 0; i < N; i++) { cut(at + i * P, P); if (!put(fs, at + i * P, (i % 64) * P, P, PAGE_WRITECOPY)) { fails++; break; } } double d = (now() - q) / N; q = now(); for (int i = 0; i < N; i++) lift(at + i * P); double e = (now() - q) / N; q = now(); say(VirtualFree((void *)at, N * P, MEM_RELEASE | MEM_COALESCE_PLACEHOLDERS), "2000 pieces side by side, and joined to one placeholder again"); printf("     place %.1f us, take away %.1f us a piece; join %.0f us\n", d, e, now() - q); }
    { cut(B + 2 * G, 64 * M); const u64 at = B + 2 * G; double q = now(); auto *p = (u8 *)VA2(GetCurrentProcess(), (void *)at, 64 * M, MEM_RESERVE | MEM_COMMIT | MEM_REPLACE_PLACEHOLDER, PAGE_READWRITE, nullptr, 0); double d = now() - q; q = now(); for (u64 i = 0; i < 64 * M; i += 4 * K) p[i] = 1; printf("     64 MB of ordinary memory: %.0f us to place, %.2f us a 4K page at first touch\n", d, (now() - q) / (64 * M / (4 * K))); }

    puts("-- replacing a piece while another thread uses it (Linux's MAP_FIXED does it in one step)");
    { const u64 at = B + 3 * G; cut(at, P); put(fs, at, 0, P, PAGE_READONLY); static std::atomic<bool> stop{false}; static std::atomic<u64> holes{0}, reads{0};
      AddVectoredExceptionHandler(1, [](EXCEPTION_POINTERS *e) -> LONG { if (e->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH; holes++; YieldProcessor(); return EXCEPTION_CONTINUE_EXECUTION; });
      std::thread r([&] { while (!stop) { (void)*(volatile u8 *)at; reads++; } }); double q = now(); int n = 0; for (; n < 20000; n++) { lift(at); put(fs, at, (n % 4) * P, P, PAGE_READONLY); } q = (now() - q) / n; stop = true; r.join();
      printf("     %d replacements at %.1f us; the reader hit a hole %llu times and went on after each (%llu reads)\n", n, q, (unsigned long long)holes, (unsigned long long)reads); }

    puts("-- what 16 GB of address space costs (Windows counts promised memory; Linux's MAP_NORESERVE does not)");
    { u64 a = commit(); HANDLE s1 = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE | SEC_RESERVE, 4, 0, nullptr); u64 b = commit(); printf("     shared, reserved only: %.2f GB counted\n", (double)(i64)(b - a) / G); 
      HANDLE s2 = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 4, 0, nullptr); u64 d = commit(); printf("     shared, committed: %.2f GB counted\n", (double)(i64)(d - b) / G); CloseHandle(s2);
      if (s1) { auto *p = (u8 *)MapViewOfFile(s1, FILE_MAP_WRITE, 0, 0, 0); double q = now(); int n = 1000; bool ok = p; for (int i = 0; ok && i < n; i++) { ok = VirtualAlloc(p + i * 64 * K, 64 * K, MEM_COMMIT, PAGE_READWRITE); p[i * 64 * K] = 1; } say(ok, "pieces of it get memory when needed"); printf("     %.1f us for each 64K\n", (now() - q) / n); } }

    puts("-- files that are mapped");
    { HANDLE g = file((dir + "\\del.bin").c_str(), 64 * K, true), gs = CreateFileMappingA(g, nullptr, PAGE_READONLY, 0, 0, nullptr); auto *p = (u8 *)MapViewOfFile(gs, FILE_MAP_READ, 0, 0, 0); FILE_DISPOSITION_INFO_EX x{FILE_DISPOSITION_FLAG_DELETE | FILE_DISPOSITION_FLAG_POSIX_SEMANTICS}; bool ok = SetFileInformationByHandle(g, FileDispositionInfoEx, &x, sizeof x); DWORD er = GetLastError(); SetLastError(er); say(ok, "delete while mapped, the POSIX way"); 
      if (ok) { CloseHandle(g); say(GetFileAttributesA((dir + "\\del.bin").c_str()) == INVALID_FILE_ATTRIBUTES && p[0] == 1, "the name is gone at once, the mapping lives on"); }
      HANDLE k = file((dir + "\\cut.bin").c_str(), 64 * K, true), ks = CreateFileMappingA(k, nullptr, PAGE_READONLY, 0, 0, nullptr); MapViewOfFile(ks, FILE_MAP_READ, 0, 0, 0); FILE_END_OF_FILE_INFO e; e.EndOfFile.QuadPart = 4096; const bool shr = SetFileInformationByHandle(k, FileEndOfFileInfo, &e, sizeof e); printf("%-4s shorten a file while it is mapped\n", shr ? "yes" : "no*"); }
    printf("\n%d unexpected\n", fails); return fails != 0;
}
