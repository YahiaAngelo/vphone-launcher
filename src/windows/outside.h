// The list of sleepers of a phone (src/os_windows.cpp), for a program that does not belong to it: the app and tools/view.
#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <windows.h>
#include <winternl.h>
namespace outside {
using u32 = uint32_t; using u64 = uint64_t; using a32 = std::atomic<u32>;
// As in src/os_windows.cpp
enum : u32 { IDLE, QUEUED, WOKEN }; struct Slot { a32 pid; u32 next, prev, space; u64 key; a32 state, waker; }; struct alignas(64) Bucket { a32 lock, waiters; u32 head, tail; }; constexpr u32 kSlots = 8192, kBuckets = 1024; struct Table { u32 magic; a32 turn; HANDLE ev[kSlots]; Slot s[kSlots]; Bucket b[kBuckets]; };
static Table *sleepers(HANDLE root) {                                 // the table's handle stands in the process' variables
    using Fn = LONG(NTAPI *)(HANDLE, int, void *, ULONG, ULONG *); static const Fn ask = (Fn)(void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryInformationProcess"); PROCESS_BASIC_INFORMATION b{}; if (ask(root, 0, &b, sizeof b, nullptr)) return nullptr;
    auto word = [&](u64 at) { u64 x = 0; ReadProcessMemory(root, (void *)at, &x, 8, nullptr); return x; }; const u64 params = word((u64)b.PebBaseAddress + 0x20), env = word(params + 0x80), size = word(params + 0x3f0); if (!env || size > 1 << 20) return nullptr;
    std::wstring e(size / 2, 0); if (!ReadProcessMemory(root, (void *)env, e.data(), e.size() * 2, nullptr)) return nullptr; const wchar_t *l = L"IOSRUN_WAITERS="; const size_t at = e.find(l); if (at == e.npos) return nullptr;
    HANDLE h; if (!DuplicateHandle(root, (HANDLE)wcstoull(e.c_str() + at + wcslen(l), nullptr, 16), GetCurrentProcess(), &h, 0, FALSE, DUPLICATE_SAME_ACCESS)) return nullptr; auto *t = (Table *)MapViewOfFile(h, FILE_MAP_WRITE, 0, 0, sizeof(Table)); CloseHandle(h); if (t && t->magic != 0x73746977) { UnmapViewOfFile(t); t = nullptr; } return t; }
static u32 number(u64 key) { return ((key >> 2) * 0x9E3779B97F4A7C15ull) >> 54; }
static bool enter(Bucket &b) { const u32 me = GetCurrentProcessId(); for (u32 i = 1; i < 200000; i++) { u32 was = 0; if (b.lock.compare_exchange_weak(was, me)) return true; if (i < 100) YieldProcessor(); else SwitchToThread(); } return false; }
static void leave(Bucket &b) { b.lock.store(0, std::memory_order_release); }
static void wake(HANDLE root, Table *t, u64 there) {
    Bucket &b = t->b[number(there)]; std::atomic_thread_fence(std::memory_order_seq_cst); if (!b.waiters.load() || !enter(b)) return; u32 to[64], k = 0;
    for (u32 i = b.head, next; i && k < 64; i = next) { Slot &s = t->s[i]; next = s.next; if (s.key != there || s.space) continue; (s.prev ? t->s[s.prev].next : b.head) = s.next; (s.next ? t->s[s.next].prev : b.tail) = s.prev; b.waiters--; s.waker = GetCurrentProcessId(); s.state = WOKEN; to[k++] = i; } leave(b);
    for (u32 i = 0; i < k; i++) { HANDLE h; if (DuplicateHandle(root, t->ev[to[i]], GetCurrentProcess(), &h, 0, FALSE, DUPLICATE_SAME_ACCESS)) { SetEvent(h); CloseHandle(h); } } }
}
