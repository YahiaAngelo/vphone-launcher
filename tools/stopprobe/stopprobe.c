// stopprobe [ROUNDS]: suspends and resumes programs that keep taking the lock all programs share, and checks that nobody else ever has to wait for a suspended one
typedef unsigned u32; typedef unsigned long u64;
int printf(const char *, ...); int atoi(const char *); int getpid(void); void _exit(int); int kill(int, int); int usleep(u32); int posix_spawn(int *, const char *, void *, void *, char **, char **); int waitpid(int, int *, int);
u32 mach_port_allocate(u32, u32, u32 *); u32 mach_port_mod_refs(u32, u32, u32, int); extern u32 mach_task_self_; u64 clock_gettime_nsec_np(int); int pid_suspend(int); int pid_resume(int); extern char **environ;
static void use(int n) { while (n--) { u32 p = 0; if (mach_port_allocate(mach_task_self_, 1, &p)) printf("no port\n"); mach_port_mod_refs(mach_task_self_, p, 1, -1); } }
int main(int c, char **v) {
    if (c > 2) for (;;) use(1000);
    int rounds = c > 1 ? atoi(v[1]) : 3000, kid[4], bad = 0, slow = 0; u64 worst = 0; char *a[] = {v[0], "0", "child", 0};
    for (int i = 0; i < 4; i++) if (posix_spawn(&kid[i], v[0], 0, 0, a, environ)) { printf("cannot start\n"); return 1; }
    usleep(500000);
    for (int r = 0; r < rounds; r++) {
        int k = kid[r & 3]; if (pid_suspend(k)) bad++; u64 t = clock_gettime_nsec_np(8); use(20); t = clock_gettime_nsec_np(8) - t; if (t > worst) worst = t; if (t > 15000000) slow++;
        if (pid_resume(k)) bad++; if (!(r & 7)) usleep(50);
    }
    for (int i = 0; i < 4; i++) { int s; pid_resume(kid[i]); kill(kid[i], 9); waitpid(kid[i], &s, 0); }
    printf("%d rounds, %d failed, %d slow, longest wait %d us\n", rounds, bad, slow, (int)(worst / 1000)); return bad != 0;
}
