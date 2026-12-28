// Linux's memory calls for dynarmic and for what the engine maps for itself. The iPhone's memory is src/os_windows.cpp's.
#include "win.h"
#include <bcrypt.h>
#include "sys/mman.h"
#include "sys/random.h"
bool (*posix_reachable)(uint64_t, uint64_t);

static DWORD page(int p) { return p & PROT_EXEC ? (p & PROT_WRITE ? PAGE_EXECUTE_READWRITE : PAGE_EXECUTE_READ) : p & PROT_WRITE ? PAGE_READWRITE : p & PROT_READ ? PAGE_READONLY : PAGE_NOACCESS; }
// Memory anywhere: high up, where Linux has it too. Translated code is patched in places that are sized for such addresses, and the iPhone's own lie below.
void *posix_place(size_t n, DWORD kind, DWORD prot) {
    using Fn = PVOID(WINAPI *)(HANDLE, PVOID, SIZE_T, ULONG, ULONG, MEM_EXTENDED_PARAMETER *, ULONG); static const Fn va2 = (Fn)(void *)GetProcAddress(GetModuleHandleW(L"kernelbase.dll"), "VirtualAlloc2");
    MEM_ADDRESS_REQUIREMENTS r{(PVOID)0x700000000000, (PVOID)0x7ffeffffffff, 0}; MEM_EXTENDED_PARAMETER p{}; p.Type = MemExtendedParameterAddressRequirements; p.Pointer = &r; return va2(GetCurrentProcess(), nullptr, (n + 0xfff) & ~(size_t)0xfff, kind, prot, &p, 1);
}
// The place for translated code, always the same one, so that programs can share what was translated once (dynarmic's image file). It is held as a placeholder, which lets a file take the place of a part of it. Windows would count a
// view that may be written as promised memory, 400 MB for each program: so the image is only to be read and run, and 64K of it become the program's own when it first writes there.
static decltype(&VirtualAlloc2) VA2; static decltype(&MapViewOfFile3) MV3; static struct { u64 at, end; } g_code, g_view[4]; static std::atomic<int> g_views;
static LONG CALLBACK on_code_write(EXCEPTION_POINTERS *x) {
    const auto &r = *x->ExceptionRecord; if (r.ExceptionCode != EXCEPTION_ACCESS_VIOLATION || r.NumberParameters < 2 || r.ExceptionInformation[0] != 1) return EXCEPTION_CONTINUE_SEARCH; const u64 a = r.ExceptionInformation[1]; if (a < g_code.at || a >= g_code.end) return EXCEPTION_CONTINUE_SEARCH;
    for (int i = 0; i < g_views; i++) if (const auto v = g_view[i]; a >= v.at && a < v.end) { const DWORD e = GetLastError(); const u64 end = std::min((a & ~0xffffull) + 0x10000, v.end); bool ok = true;
            for (u64 p = std::max(a & ~0xffffull, v.at); ok && p < end;) { MEMORY_BASIC_INFORMATION m; if (!(ok = VirtualQuery((void *)p, &m, sizeof m))) break; const u64 to = std::min((u64)m.BaseAddress + m.RegionSize, end); DWORD old; if (!(m.Protect & (PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY))) ok = VirtualProtect((void *)p, to - p, PAGE_EXECUTE_WRITECOPY, &old); p = to; }
            SetLastError(e); return ok ? EXCEPTION_CONTINUE_EXECUTION : EXCEPTION_CONTINUE_SEARCH; }
    return EXCEPTION_CONTINUE_SEARCH; }
void *posix_code_place(u64 at, size_t n) {                                     // reserved, not promised; null: something is there
    const HMODULE k = GetModuleHandleW(L"kernelbase.dll"); VA2 = (decltype(VA2))(void *)GetProcAddress(k, "VirtualAlloc2"); MV3 = (decltype(MV3))(void *)GetProcAddress(k, "MapViewOfFile3"); if (g_code.at || !VA2 || !MV3) return nullptr; n = (n + 0xffff) & ~(size_t)0xffff;
    if (!VA2(nullptr, (void *)at, n, MEM_RESERVE | MEM_RESERVE_PLACEHOLDER, PAGE_NOACCESS, nullptr, 0)) return nullptr; if (!VA2(nullptr, (void *)at, n, MEM_RESERVE | MEM_REPLACE_PLACEHOLDER, PAGE_READWRITE, nullptr, 0)) { VirtualFree((void *)at, 0, MEM_RELEASE); return nullptr; }
    g_code = {at, at + n}; AddVectoredExceptionHandler(1, on_code_write); return (void *)at; }
static void *code_file(u64 at, size_t n, int fd, u64 off) {
    LARGE_INTEGER z; const HANDLE f = ReOpenFile(posix_handle(fd), GENERIC_READ | GENERIC_EXECUTE, 7, 0); if (f == INVALID_HANDLE_VALUE) { bad_win(); return MAP_FAILED; } n = (n + 0xfff) & ~(size_t)0xfff; const HANDLE s = CreateFileMappingW(f, nullptr, PAGE_EXECUTE_WRITECOPY, 0, 0, nullptr); const bool sized = GetFileSizeEx(f, &z); if (!s) bad_win(); CloseHandle(f); if (!s) return MAP_FAILED;
    const u64 len = sized && off < (u64)z.QuadPart ? std::min<u64>(n, z.QuadPart - off) : 0; const int i = g_views; void *p = nullptr;
    if (((len + 0xfff) & ~0xfffull) == n && i < 4 && VirtualFree((void *)at, n, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER)) { p = MV3(s, GetCurrentProcess(), (void *)at, off, len, MEM_REPLACE_PLACEHOLDER, PAGE_EXECUTE_READ, nullptr, 0); if (!p) { char b[120]; const int k = sprintf(b, "iosrun: the translated code cannot be placed: Windows error %lu\n", GetLastError()); DWORD w; WriteFile(GetStdHandle(STD_ERROR_HANDLE), b, k, &w, nullptr); TerminateProcess(GetCurrentProcess(), 134); } }      // what was there is gone
    CloseHandle(s); if (!p) { errno = EINVAL; return MAP_FAILED; } g_view[i] = {at, at + n}; g_views = i + 1; return p; }
extern "C" {
void *mmap(void *at, size_t n, int prot, int flags, int fd, long long off) {
    if (flags & MAP_FIXED && !(flags & MAP_ANONYMOUS) && (u64)at >= g_code.at && (u64)at + n <= g_code.end) return code_file((u64)at, n, fd, off);
    if (flags & MAP_FIXED) { errno = ENOTSUP; return MAP_FAILED; }          // placing over what is there is the platform layer's work
    if (flags & MAP_ANONYMOUS) {
        const DWORD kind = MEM_RESERVE | (prot == PROT_NONE ? 0 : MEM_COMMIT);
        void *p = flags & MAP_FIXED_NOREPLACE ? VirtualAlloc(at, n, kind, page(prot)) : posix_place(n, kind, page(prot));
        if (p && flags & MAP_FIXED_NOREPLACE && p != at) { VirtualFree(p, 0, MEM_RELEASE); p = nullptr; }   // Windows rounds down to 64K
        if (!p) { errno = ENOMEM; return MAP_FAILED; } return p;
    }
    if (flags & MAP_FIXED_NOREPLACE || off & 0xffff || posix_handle(fd) == INVALID_HANDLE_VALUE) { errno = ENOTSUP; return MAP_FAILED; }
    const bool copy = flags & MAP_PRIVATE && prot & PROT_WRITE;
    LARGE_INTEGER z; if (GetFileSizeEx(posix_handle(fd), &z) && off < z.QuadPart && (long long)n > z.QuadPart - off && !(prot & PROT_WRITE && !copy)) n = 0;   // to its end: Windows maps no more than that
    HANDLE s = CreateFileMappingW(posix_handle(fd), nullptr, copy ? PAGE_WRITECOPY : prot & PROT_WRITE ? PAGE_READWRITE : PAGE_READONLY, 0, 0, nullptr);
    if (!s) { errno = EACCES; return MAP_FAILED; }
    void *p = MapViewOfFile(s, copy ? FILE_MAP_COPY : prot & PROT_WRITE ? FILE_MAP_WRITE : FILE_MAP_READ, (DWORD)(off >> 32), (DWORD)off, n); CloseHandle(s);
    if (!p) { errno = ENOMEM; return MAP_FAILED; } return p;
}
int munmap(void *at, size_t) {
    MEMORY_BASIC_INFORMATION m; if (!VirtualQuery(at, &m, sizeof m) || m.State == MEM_FREE) { errno = EINVAL; return -1; }
    if (m.Type == MEM_PRIVATE ? VirtualFree(at, 0, MEM_RELEASE) : UnmapViewOfFile(at)) return 0;
    errno = EINVAL; return -1;
}
int mprotect(void *at, size_t n, int prot) {
    if (prot != PROT_NONE) for (char *a = (char *)at, *e = a + n; a < e;) {                 // what was only reserved gets memory now
        MEMORY_BASIC_INFORMATION m; if (!VirtualQuery(a, &m, sizeof m)) break; char *b = (char *)m.BaseAddress + m.RegionSize; if (b > e) b = e;
        if (m.State == MEM_RESERVE && !VirtualAlloc(a, b - a, MEM_COMMIT, page(prot))) { errno = ENOMEM; return -1; } a = b; }
    DWORD old; if (VirtualProtect(at, n, page(prot), &old)) return 0; errno = EACCES; return -1;
}
int madvise(void *at, size_t n, int what) {
    if (what != MADV_DONTNEED) return 0;
    // Threads may be reading here, so the pages must stay: they are cleared, not given back.
    for (char *a = (char *)at, *e = a + n; a < e;) {
        MEMORY_BASIC_INFORMATION m; if (!VirtualQuery(a, &m, sizeof m)) { errno = EINVAL; return -1; } char *b = (char *)m.BaseAddress + m.RegionSize; if (b > e) b = e;
        if (m.State == MEM_COMMIT && m.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE)) memset(a, 0, b - a);
        a = b; }
    return 0;
}
ssize_t getrandom(void *p, size_t n, unsigned) { return BCryptGenRandom(nullptr, (PUCHAR)p, (ULONG)n, BCRYPT_USE_SYSTEM_PREFERRED_RNG) ? bad(EIO) : (ssize_t)n; }
int gettid(void) { return (int)GetCurrentThreadId(); }
}
