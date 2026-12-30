// Included ahead of every source of dynarmic and of the engine on Windows: Linux's names in place of the C library's old ones, whose types are smaller.
#pragma once
#define NO_OLDNAMES 1
#undef _WIN32_WINNT                                                                              // Windows 10 and later, before the first header: some of Windows' own numbers in them depend on it
#define _WIN32_WINNT 0x0A00
#undef NTDDI_VERSION
#define NTDDI_VERSION 0x0A00000C
#include "linux.h"
#ifdef __cplusplus
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <pthread.h>
#include <sched.h>
#include <string>
#endif
#include <setjmp.h>
// Our own setjmp and longjmp (process.cpp): the C library's longjmp unwinds the stack through the exception tables, which translated code has none of for every frame, and Clang's own one comes back with a wrong frame pointer into a function with a large frame.
typedef unsigned long long sigjmp_buf[32];
#ifdef __cplusplus
extern "C" {
#endif
__attribute__((returns_twice)) int posix_setjmp(unsigned long long *b); __attribute__((noreturn)) void posix_longjmp(const unsigned long long *b, int v);
#ifdef __cplusplus
}
#endif
#define sigsetjmp(b, m) posix_setjmp(b)
#define siglongjmp(b, v) posix_longjmp(b, v)
#if defined(IOSNATIVE) && defined(__cplusplus)
// The engine prints 64-bit numbers with %lx: a long has 32 bits here, so these read "l" as "ll". %m, the text of errno, is Linux's too.
#include <stdarg.h>
int posix_vsnprintf(char *b, size_t n, const char *f, va_list a); int posix_snprintf(char *b, size_t n, const char *f, ...); int posix_fprintf(FILE *o, const char *f, ...); int posix_printf(const char *f, ...); int posix_sscanf(const char *s, const char *f, ...); int posix_fscanf(FILE *i, const char *f, ...);
FILE *posix_fopen(const char *p, const char *m);
#define fopen posix_fopen
#define vsnprintf posix_vsnprintf
#define snprintf posix_snprintf
#define fprintf posix_fprintf
#define printf posix_printf
#define nanosleep posix_nanosleep
#define sscanf posix_sscanf
#define fscanf posix_fscanf
#define strtoul strtoull
#endif
