// Declared in linux.h, not there yet on Windows: each says so once, if IOSRUN_TRACE or IOSRUN_MISSING is set, and ends with ENOSYS.
#include "win.h"
static int none(const char *n, bool &told) { static const bool say = getenv("IOSRUN_TRACE") || getenv("IOSRUN_MISSING"); if (say && !told) { told = true; fprintf(stderr, "windows: %s is not there yet\n", n); } return bad(ENOSYS); }
#define NO(r, n, a) extern "C" r n a { static bool told; return (r)none(#n, told); }
NO(int, fork, (void)) NO(int, execv, (const char *, char *const *)) NO(int, execve, (const char *, char *const *, char *const *)) NO(int, execlp, (const char *, const char *, ...)) 
NO(int, posix_spawn, (int *, const char *, const posix_spawn_file_actions_t *, const posix_spawnattr_t *, char *const *, char *const *)) NO(int, posix_setaffinity, (int, size_t, const cpu_set_t *)) NO(int, posix_getaffinity, (int, size_t, cpu_set_t *))
