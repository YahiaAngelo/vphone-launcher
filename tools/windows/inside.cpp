// view in ...: starts a program inside a running phone, and the wake-up from outside. Apart from tools/view/view.cpp, since Windows' headers and those of src/windows/posix do not go together.
#include "../../src/windows/outside.h"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
using u64 = uint64_t;
// What the phone's first process passes on to its children (handles, whose numbers are in its variables) a program from outside gets by being started as its child.
int inside(const char *boot, int c, char **v) {
    const char *n = strrchr(boot, '-'); const HANDLE root = OpenProcess(PROCESS_CREATE_PROCESS | PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, n ? strtoul(n + 1, nullptr, 10) : 0); if (!root) { fprintf(stderr, "the phone's first process cannot be opened\n"); return 1; }
    wchar_t exe[4096]; DWORD k = 4096; if (!QueryFullProcessImageNameW(root, 0, exe, &k)) return 1; if (k < 10 || _wcsicmp(exe + k - 10, L"iosrun.exe")) { fprintf(stderr, "that is no phone\n"); return 1; }
    using Fn = LONG(NTAPI *)(HANDLE, int, void *, ULONG, ULONG *); const Fn ask = (Fn)(void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryInformationProcess"); PROCESS_BASIC_INFORMATION b{}; if (ask(root, 0, &b, sizeof b, nullptr)) return 1;
    auto word = [&](u64 at) { u64 x = 0; ReadProcessMemory(root, (void *)at, &x, 8, nullptr); return x; }; const u64 params = word((u64)b.PebBaseAddress + 0x20), env = word(params + 0x80), size = word(params + 0x3f0); if (!env || size > 1 << 20) return 1;
    std::wstring e(size / 2, 0); if (!ReadProcessMemory(root, (void *)env, e.data(), e.size() * 2, nullptr)) return 1; for (const wchar_t *l : {L"IOSRUN_PROCS=", L"IOSRUN_WAITERS="}) { const size_t at = e.find(l); if (at == e.npos) { fprintf(stderr, "the phone does not say %ls\n", l); return 1; } SetEnvironmentVariableW(std::wstring(l, wcslen(l) - 1).c_str(), e.c_str() + at + wcslen(l)); }
    SetEnvironmentVariableA("IOSRUN_JOIN", boot); SetEnvironmentVariableA("IOSRUN_AS", v[0]); for (const char *x : {"IOSRUN_PID", "IOSRUN_FILES", "IOSRUN_KIDS", "IOSRUN_BOOT"}) SetEnvironmentVariableA(x, nullptr);
    std::wstring line = L"iosrun"; for (int i = 1; i < c; i++) { line += L" \""; for (const char *p = v[i]; *p; p++) { if (*p == '"' || *p == '\\') { fprintf(stderr, "no quotes or backslashes\n"); return 64; } line += (wchar_t)(unsigned char)*p; } line += L'"'; }
    STARTUPINFOEXW s{}; s.StartupInfo.cb = sizeof s; SIZE_T z = 0; InitializeProcThreadAttributeList(nullptr, 1, 0, &z); std::vector<char> list(z); s.lpAttributeList = (LPPROC_THREAD_ATTRIBUTE_LIST)list.data(); InitializeProcThreadAttributeList(s.lpAttributeList, 1, 0, &z); HANDLE up = root; UpdateProcThreadAttribute(s.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_PARENT_PROCESS, &up, sizeof up, nullptr, nullptr);
    PROCESS_INFORMATION p; if (!CreateProcessW(exe, line.data(), nullptr, nullptr, TRUE, EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW, nullptr, nullptr, &s.StartupInfo, &p)) { fprintf(stderr, "not started: Windows error %lu\n", GetLastError()); return 1; }
    if (WaitForSingleObject(p.hProcess, 20000)) { TerminateProcess(p.hProcess, 1); return 124; } DWORD code = 1; GetExitCodeProcess(p.hProcess, &code); if (code > 255) fprintf(stderr, "ended with %lx\n", code); return code > 255 ? 128 : code;
}
void outside_wake(const char *boot, uint64_t at) {
    static HANDLE root; static outside::Table *t; if (!root) { const char *n = strrchr(boot, '-'); root = OpenProcess(PROCESS_DUP_HANDLE | PROCESS_QUERY_INFORMATION | PROCESS_VM_READ | SYNCHRONIZE, FALSE, n ? strtoul(n + 1, nullptr, 10) : 0); if (root) t = outside::sleepers(root); }
    if (t) outside::wake(root, t, at); }
