// persona: every persona the kernel knows and which one each process has. Runs on the phone and here.
typedef unsigned long long u64; typedef unsigned int u32; typedef unsigned char u8;
int printf(const char *, ...); void *memset(void *, int, u64); int *__error(void); int proc_name(int, void *, u32); int task_info(u32, int, void *, u32 *); extern u32 mach_task_self_;
int kpersona_find_by_type(int, u32 *, u64 *); int kpersona_info(u32, void *); int kpersona_pidinfo(int, void *); int kpersona_get(u32 *); int kpersona_getpath(u32, char *); int kpersona_find(const char *, u32, u32 *, u64 *); int kpersona_pidinfo_audit_token(void *, void *);
static void show(const u8 *b) { const u32 *w = (const u32 *)b; int ng = w[4]; printf(" version %u id %u type %d gid %d groups %d", w[0], w[1], (int)w[2], (int)w[3], ng); for (int i = 0; i < ng && i < 16; i++) printf(" %d", (int)w[5 + i]); printf(" gmuid %d name '%s' uid %d\n", (int)w[21], (const char *)b + 88, *(const int *)(b + 344)); }
int main(void) {
    static u8 b[2048]; static char path[2048]; u32 id = 0; int r = kpersona_get(&id); printf("mine: %d (%d) %u\n", r, r ? *__error() : 0, id);
    for (int t = 0; t < 10; t++) { u32 v[16]; u64 n = 16; memset(v, 0, sizeof v); r = kpersona_find_by_type(t, v, &n); printf("type %d: %d (%d) n %llu\n", t, r, r < 0 ? *__error() : 0, n); for (u64 i = 0; r >= 0 && i < n && i < 16; i++) { memset(b, 0, sizeof b); *(u32 *)b = 2; r = kpersona_info(v[i], b); printf("  %u: %d (%d)", v[i], r, r ? *__error() : 0); show(b); path[0] = 0; int q = kpersona_getpath(v[i], path); printf("    path %d (%d) '%s'\n", q, q ? *__error() : 0, path); r = 0; } }
    { u32 v[16]; u64 n = 16; r = kpersona_find(0, 501, v, &n); printf("uid 501: %d (%d) n %llu first %u\n", r, r < 0 ? *__error() : 0, n, v[0]); }
    { u32 tok[8], k = 8; r = task_info(mach_task_self_, 15, tok, &k); memset(b, 0, sizeof b); *(u32 *)b = 2; int q = kpersona_pidinfo_audit_token(tok, b); printf("by token: %d, %d (%d)", r, q, q ? *__error() : 0); show(b); }
    for (int p = 0; p < 1500; p++) { memset(b, 0, sizeof b); *(u32 *)b = 2; r = kpersona_pidinfo(p, b); char n[64] = ""; if (r) { if (proc_name(p, n, 64) > 0) printf("pid %d %s: error %d\n", p, n, *__error()); continue; } proc_name(p, n, 64); printf("pid %d %s: persona %u type %u\n", p, n, ((u32 *)b)[1], ((u32 *)b)[2]); }
    return 0;
}
