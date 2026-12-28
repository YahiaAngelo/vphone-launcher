// The part of Linux's memory calls that dynarmic uses, for Windows builds only (posix.cpp answers them).
#pragma once
#include <stddef.h>
#include <sys/types.h>
#define PROT_NONE 0
#define PROT_READ 1
#define PROT_WRITE 2
#define PROT_EXEC 4
#define MAP_SHARED 1
#define MAP_PRIVATE 2
#define MAP_FIXED 0x10
#define MAP_ANONYMOUS 0x20
#define MAP_NORESERVE 0x4000
#define MAP_FIXED_NOREPLACE 0x100000
#define MAP_FAILED ((void *)-1)
#define MADV_DONTNEED 4
#define MADV_HUGEPAGE 14
#define MADV_DONTDUMP 16
#define MADV_COLLAPSE 25
#ifdef __cplusplus
extern "C" {
#endif
void *mmap(void *at, size_t n, int prot, int flags, int fd, long long off);
int munmap(void *at, size_t n);                    // only a whole mapping
int mprotect(void *at, size_t n, int prot);
int madvise(void *at, size_t n, int what);         // MADV_DONTNEED leaves zeros, as Linux does; the rest are hints
#ifdef __cplusplus
}
#endif
#define MADV_FREE 8
#define MADV_REMOVE 9
#define MADV_NOHUGEPAGE 15
