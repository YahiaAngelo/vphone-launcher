// rw: readers and writers of one lock, and a queue between threads with timed waits. Every count must come out, and nothing may hang.
// clang -target arm64-apple-ios18.0 -O1 -nostdlib -fuse-ld=lld -Wl,-undefined,dynamic_lookup ... (see tools/rwlock/build.sh)
typedef unsigned long u64; typedef void *T; typedef struct { long sig; char o[192]; } RW; typedef struct { long sig; char o[56]; } MX; typedef struct { long sig; char o[40]; } CV; typedef struct { long s, ns; } TS;
int printf(const char *, ...); int usleep(unsigned); int pthread_create(T *, void *, void *(*)(void *), void *); int pthread_join(T, void **); int pthread_rwlock_init(RW *, void *); int pthread_rwlock_rdlock(RW *); int pthread_rwlock_wrlock(RW *); int pthread_rwlock_unlock(RW *);
int pthread_mutex_init(MX *, void *); int pthread_mutex_lock(MX *); int pthread_mutex_unlock(MX *); int pthread_cond_init(CV *, void *); int pthread_cond_wait(CV *, MX *); int pthread_cond_signal(CV *); int pthread_cond_broadcast(CV *); int pthread_cond_timedwait_relative_np(CV *, MX *, TS *);
static RW l; static MX m; static CV c, never; static volatile long a, b, bad, reads, q, got, done, late;
static void *w(void *x) { for (int i = 0; i < 20000; i++) { pthread_rwlock_wrlock(&l); a++; if (i % 256 == 0) usleep(1); b++; pthread_rwlock_unlock(&l); } return 0; }
static void *r(void *x) { for (int i = 0; i < 40000; i++) { pthread_rwlock_rdlock(&l); if (a != b) bad++; if (i % 512 == 0) usleep(1); pthread_rwlock_unlock(&l); __sync_fetch_and_add(&reads, 1); } return 0; }
static void *eat(void *x) { for (;;) { pthread_mutex_lock(&m); while (!q && !done) pthread_cond_wait(&c, &m); if (q) { q--; got++; } else { pthread_mutex_unlock(&m); return 0; } pthread_mutex_unlock(&m); } }
static void *nap(void *x) { TS t = {0, 2000000}; for (int i = 0; i < 100; i++) { pthread_mutex_lock(&m); if (pthread_cond_timedwait_relative_np(&never, &m, &t) == 60) __sync_fetch_and_add(&late, 1); pthread_mutex_unlock(&m); } return 0; }
int main(void) {
    T t[10], e[6]; pthread_rwlock_init(&l, 0); pthread_mutex_init(&m, 0); pthread_cond_init(&c, 0); pthread_cond_init(&never, 0);
    for (int i = 0; i < 10; i++) pthread_create(&t[i], 0, i < 3 ? w : r, 0); for (int i = 0; i < 6; i++) pthread_create(&e[i], 0, i < 4 ? eat : nap, 0);
    for (int i = 0; i < 50000; i++) { pthread_mutex_lock(&m); q++; pthread_mutex_unlock(&m); pthread_cond_signal(&c); } pthread_mutex_lock(&m); done = 1; pthread_mutex_unlock(&m); pthread_cond_broadcast(&c);
    for (int i = 0; i < 10; i++) pthread_join(t[i], 0); for (int i = 0; i < 6; i++) pthread_join(e[i], 0);
    printf("writes %ld (60000), reads %ld (280000), torn %ld (0), taken %ld (50000), timeouts %ld (200)\n", a, reads, bad, got, late); return 0; }
