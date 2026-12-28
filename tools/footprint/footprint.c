// footprint NAME...: how much memory these programs answer for, in MB (Apple's own number for it)
typedef unsigned uint32_t; typedef unsigned long long uint64_t; int printf(const char *, ...); int strcmp(const char *, const char *);
int proc_listallpids(void *, int); int proc_name(int, void *, uint32_t); int proc_pid_rusage(int, int, void *);
int main(int c, char **v) { int p[4096], n = proc_listallpids(p, sizeof p); for (int i = 0; i < n; i++) { char s[256] = {}; proc_name(p[i], s, 256); for (int k = 1; k < c; k++) if (!strcmp(s, v[k])) { uint64_t u[64] = {}; int e = proc_pid_rusage(p[i], 4, u); printf("%s %d: footprint %.1f MB, resident %.1f MB%s\n", s, p[i], u[9] / 1048576., u[8] / 1048576., e ? " (refused)" : ""); } } return 0; }
