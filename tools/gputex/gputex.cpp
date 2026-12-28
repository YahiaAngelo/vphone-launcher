// gputex OUTDIR [MINWIDTH]: copies every texture that lies in a buffer (all text and most drawn layers) of a running boot, from the memory that metal2vulkan reads. Reads only.
#include "../../src/gpu.h"
#include <fcntl.h>
#include <filesystem>
#include <sys/mman.h>
int main(int c, char **v) {
    std::string f; auto t = std::filesystem::file_time_type::min(); for (auto &d : std::filesystem::directory_iterator("/dev/shm")) if (d.path().filename().string().rfind("iosrun-", 0) == 0 && std::filesystem::last_write_time(d) > t) { t = std::filesystem::last_write_time(d); f = d.path(); }
    int fd = open(f.c_str(), O_RDONLY); if (mmap((void *)kShared, kSharedSize, PROT_READ, MAP_SHARED | MAP_FIXED_NOREPLACE | MAP_NORESERVE, fd, 0) == MAP_FAILED) { perror(f.c_str()); return 1; }
    const u32 least = c > 2 ? atoi(v[2]) : 0;
    for (GDev *d : SH->gpu->devs) if (!d->gone) for (auto &[ref, o] : d->objs) { const u32 *w = (u32 *)(d->recs + o.rec - kRecVA), n = o.recz / 4; for (u32 i = 6; i + 3 < n; i++) {
        if ((w[i] & 0xff) != 0x42 || w[i - 6] != ref) continue; const u32 fmt = w[i] >> 8 & 0x3ff, off = w[i - 4], bpr = w[i - 2]; const u8 *q = (u8 *)&w[i + 1]; const u32 W = q[3] | q[4] << 8, H = q[7] | q[8] << 8, buf = w[i - 5]; if (W < least || !W || !H) continue;
        for (auto &[id, r] : d->res) if (r.ref == buf && r.base) { const u32 b = fmt == 1 || fmt == 10 ? 1 : fmt == 30 ? 2 : fmt == 115 ? 8 : 4; const u8 *p = (u8 *)r.base + off; printf("%s ref %#x: %ux%u format %u, row %u, offset %u, buffer %#x of %lu bytes at %#lx, gpu %#lx, %s%s\n", d->name, ref, W, H, fmt, bpr, off, buf, r.size, r.base - kShared, r.va, r.lent ? "lent" : "own", (u64)off + (u64)bpr * (H - 1) + W * b > r.size ? "  DOES NOT FIT" : "");
            if ((u64)off + (u64)bpr * H > r.size + bpr) break; char nm[300]; snprintf(nm, sizeof nm, "%s/%s-%x-%ux%u-f%u.pgm", v[1], d->name, ref, W, H, fmt); if (FILE *g = fopen(nm, "wb")) { fprintf(g, "P5\n%u %u\n255\n", W * b, H); for (u32 y = 0; y < H; y++) fwrite(p + (u64)y * bpr, 1, W * b, g); fclose(g); } break; }
        break; } }
}
