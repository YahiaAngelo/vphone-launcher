// gpumem FORMAT DIR [REGION]: every texture of a Metal pixel format in a running boot: its record, and the program's memory behind it into DIR; also
// what each screen-sized surface says about itself. Reads only.
#include "../../src/gpu.h"
#include <fcntl.h>
#include <filesystem>
#include <sys/mman.h>
struct PlaneRec { u64 a[0x98 / 8]; }; struct SurfRec { u64 base, state, times; u32 id, _1c; u64 alloc, w, h, bpr, offset; u32 fmt, _4c; u64 size; u32 planes, _5c; u16 bpe; u8 ew, eh; u32 cache, _68, _6c, parent, slices; u64 trace, prot; PlaneRec p[20]; };
struct Surface { u32 refs = 0; void *raw = nullptr; SurfRec r{}; ShVec<u8> values; u32 detach[4]{}; };
int main(int c, char **v) {
    const u32 want = atoi(v[1]); std::string f = c > 3 ? v[3] : ""; auto t = std::filesystem::file_time_type::min(); if (f.empty()) for (auto &d : std::filesystem::directory_iterator("/dev/shm")) if (d.path().filename().string().rfind("iosrun-", 0) == 0 && std::filesystem::last_write_time(d) >= t) { t = std::filesystem::last_write_time(d); f = d.path(); }
    int fd = open(f.c_str(), O_RDONLY); if (mmap((void *)kShared, kSharedSize, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_FIXED_NOREPLACE | MAP_NORESERVE, fd, 0) == MAP_FAILED) { perror(f.c_str()); return 1; }
    auto has = [&](GDev *d, u64 &rec, u32 n) { if (rec < kShared) rec = d->recs + (rec - kRecVA); if (rec < kShared || rec + n > kShared + kSharedSize) return false; for (u32 i = 0; i + 4 <= n; i += 4) { u32 w = *(u32 *)(rec + i); if ((w & 0xff) == 0x42 && (w >> 8 & 0x3ff) == want) return true; } return false; };
    auto words = [&](u64 rec, u32 n) { for (u32 i = 0; i + 4 <= n && i < 160; i += 4) printf(" %x", *(u32 *)(rec + i)); printf("\n"); };
    for (GDev *d : SH->gpu->devs) { auto save = [&](const GRes &r, const char *k) { if (!r.base) return; std::string o = std::string(v[2]) + "/" + d->name + "." + k + "." + std::to_string(r.ref); if (FILE *q = fopen(o.c_str(), "wb")) { fwrite((void *)r.base, 1, r.size, q); fclose(q); } printf("   %s: memory %u, %lu bytes, lent %d\n", o.c_str(), r.id, r.size, !!r.lent); };
        for (auto &[i, r] : d->res) if (r.rec && has(d, r.rec, r.recz)) { printf("%s memory %u number %x type %u:", d->name, i, r.ref, r.type); words(r.rec, r.recz); save(r, "texture"); }
        for (auto &[n, o] : d->objs) if (o.rec && has(d, o.rec, o.recz)) { printf("%s object %x:", d->name, n); words(o.rec, o.recz); for (u32 i = 0; i + 4 <= o.recz && i < 40; i += 4) for (auto &[j, r] : d->res) if (r.ref && r.ref == *(u32 *)(o.rec + i) && r.ref != n && r.ref > 8) save(r, "parent"); } }
    for (auto &[i, s] : *SH->surfaces) if (s->r.w == 1398 && s->r.h == 2034) { printf("surface %u %.4s, values %zu:", i, (char *)&s->r.fmt, s->values.size()); for (u8 b : s->values) putchar(b >= 32 && b < 127 ? b : '.'); printf("\n"); }
}
