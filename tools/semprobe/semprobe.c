// semprobe: named semaphores, in one program and between two
extern int printf(const char *, ...); extern void *sem_open(const char *, int, ...); extern int sem_close(void *), sem_unlink(const char *), sem_wait(void *), sem_trywait(void *), sem_post(void *); extern int *__error(void); extern int posix_spawn(int *, const char *, void *, void *, char **, char **); extern int waitpid(int, int *, int); extern void _exit(int); extern int usleep(unsigned); extern int fflush(void *);
static int bad; static void is(const char *w, long a, long b) { if (a != b) bad++; printf("%s %s: %ld, wanted %ld\n", a == b ? "ok " : "BAD", w, a, b); fflush(0); }
#define ERR(x) ((x) == -1 ? *__error() : 0)
int main(int argc, char **argv) {
    if (argc > 1) { void *t = sem_open("sp.a", 0); usleep(100000); return sem_post(t); }
    sem_unlink("sp.a"); void *s = sem_open("sp.a", 0); is("open one that is not there", (long)s == -1 ? *__error() : 0, 2); s = sem_open("sp.a", 0x200, 0644, 2); is("create", (long)s != -1, 1); is("create only if new", (long)sem_open("sp.a", 0xa00, 0644, 1) == -1 ? *__error() : 0, 17);
    is("take 1", ERR(sem_trywait(s)), 0); is("take 2", ERR(sem_wait(s)), 0); is("take 3", ERR(sem_trywait(s)), 35); is("the same by name", (long)sem_open("sp.a", 0) != -1, 1);
    int p = 0; char *av[] = {argv[0], "post", 0}, *ev[] = {0}; is("start another", posix_spawn(&p, argv[0], 0, 0, av, ev), 0); is("wait for another program", ERR(sem_wait(s)), 0); waitpid(p, 0, 0);
    is("unlink", ERR(sem_unlink("sp.a")), 0); is("gone by name", (long)sem_open("sp.a", 0) == -1 ? *__error() : 0, 2); is("still open here", ERR(sem_post(s)), 0); is("take it", ERR(sem_trywait(s)), 0); is("close", ERR(sem_close(s)), 0); is("a wrong one", ERR(sem_post((void *)8)), 22);
    printf("%d wrong\n", bad); return bad;
}
