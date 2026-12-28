// Throwaway: how often is something of Windows' own in the way of the iPhone's addresses when a program starts, and does reserving them from the parent help?
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
using u64 = unsigned long long; static decltype(&VirtualAlloc2) VA2;
static void *hold(HANDLE p, u64 a, u64 n) { return VA2(p, (void *)a, n, MEM_RESERVE | MEM_RESERVE_PLACEHOLDER, PAGE_NOACCESS, nullptr, 0); }
int main(int c, char **v) { VA2 = (decltype(VA2))GetProcAddress(GetModuleHandleA("kernelbase"), "VirtualAlloc2"); const u64 lo = 0x100000000, n = 60ull << 30;
    if (c > 1) { MEMORY_BASIC_INFORMATION m; if (v[1][0] == 'h') { VirtualQuery((void *)lo, &m, sizeof m); return m.State == MEM_RESERVE && m.RegionSize >= n ? 0 : 1; }
        for (u64 a = lo; a < lo + n; a = (u64)m.BaseAddress + m.RegionSize) { if (!VirtualQuery((void *)a, &m, sizeof m)) return 9; if (m.State != MEM_FREE) { FILE *f = fopen(v[2], "a"); fprintf(f, "  %p + %llx type %lx protect %lx\n", m.BaseAddress, (u64)m.RegionSize, m.Type, m.Protect); fclose(f); return 1; } } return hold(GetCurrentProcess(), lo, n) ? 0 : 2; }
    const std::string log = std::string(v[0]) + ".txt"; remove(log.c_str());
    for (const char *how : {"inside", "held"}) { std::map<DWORD, int> r; for (int i = 0; i < 1500; i++) { STARTUPINFOA si{sizeof si}; PROCESS_INFORMATION p; std::string a = "\"" + std::string(v[0]) + "\" " + how + " \"" + log + "\""; if (!CreateProcessA(nullptr, a.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED, nullptr, nullptr, &si, &p)) continue; bool ok = how[0] != 'h' || hold(p.hProcess, lo, n); ResumeThread(p.hThread); WaitForSingleObject(p.hProcess, 9000); DWORD x; GetExitCodeProcess(p.hProcess, &x); r[ok ? x : 77]++; CloseHandle(p.hProcess); CloseHandle(p.hThread); }
        printf("%s:", how); for (auto [k, m] : r) printf("  code %lu: %d", k, m); puts(""); }
    if (FILE *f = fopen(log.c_str(), "r")) { char b[200]; for (int i = 0; i < 8 && fgets(b, 200, f); i++) fputs(b, stdout); } }
