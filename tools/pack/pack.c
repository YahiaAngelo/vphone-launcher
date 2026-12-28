// pack FOLDER OUT: the contents of every file under FOLDER (up to 100 MB each, no Caches) in one file, read by the phone itself.
typedef unsigned long long u64; typedef unsigned int u32; typedef unsigned short u16; typedef unsigned char u8;
int printf(const char *, ...); int open(const char *, int, ...); long read(int, void *, u64); long write(int, const void *, u64); int close(int); void *opendir(const char *); int closedir(void *); u64 strlen(const char *); int strcmp(const char *, const char *); int snprintf(char *, u64, const char *, ...); int lstat(const char *, void *); void *malloc(u64);
struct ent { u64 ino, seek; u16 reclen, namlen; u8 type; char name[1024]; }; struct ent *readdir(void *);
static int out; static u8 *buf, *ob; static u64 on, files, bad, bytes; static const u64 B = 1 << 22;
static void flush(void) { u64 a = 0; while (a < on) { long k = write(out, ob + a, on - a); if (k <= 0) { printf("cannot write\n"); return; } a += k; } on = 0; }
static void put(const void *p, u64 n) { const u8 *q = p; if (on + n > B) flush(); for (u64 i = 0; i < n; i++) ob[on++] = q[i]; }
static void walk(const char *d) {
    void *h = opendir(d); if (!h) { bad++; return; } struct ent *e; char p[2048];
    while ((e = readdir(h))) { if (!strcmp(e->name, ".") || !strcmp(e->name, "..") || !strcmp(e->name, "Caches")) continue; snprintf(p, sizeof p, "%s/%s", d, e->name); if (e->type == 4) { walk(p); continue; } if (e->type != 8) continue;
        u8 st[144]; if (lstat(p, st)) { bad++; continue; } u64 size = *(u64 *)(st + 96), left = size; if (size > 100 << 20) continue; int f = open(p, 0); if (f < 0) { bad++; continue; }
        u32 n = strlen(p); put(&n, 4); put(p, n); put(&size, 8); while (left) { long k = read(f, buf, left < 1 << 20 ? left : 1 << 20); if (k <= 0) break; put(buf, k); left -= k; } if (left) { bad++; for (u64 i = 0; i < 1 << 20; i++) buf[i] = 0; while (left) { u64 k = left < 1 << 20 ? left : 1 << 20; put(buf, k); left -= k; } } close(f); files++; bytes += size; }
    closedir(h);
}
int main(int c, char **v) { if (c < 3) return 1; buf = malloc(1 << 20); ob = malloc(B); out = open(v[2], 0x601, 0644); walk(v[1]); flush(); close(out); printf("%llu files, %llu MB, %llu unreadable\n", files, bytes >> 20, bad); return 0; }
