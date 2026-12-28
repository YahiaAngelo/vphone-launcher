// surfs [OUTDIR [W H]]: every picture (IOSurface) of a running boot, who uses it, and how its bytes look; with OUTDIR those of that size are saved raw. Reads only.
#include "../../src/ipc.h"
#include <fcntl.h>
#include <filesystem>
#include <sys/mman.h>
struct PlaneRec;
struct PlaneRec { u64 w, h, _10, offset, bpr, size; u16 bpe; u8 ew, eh; u8 _34[0x98 - 0x34]; };                                    // 0x98 bytes each, at 0x88
struct SurfRec { u64 base, state, times; u32 id, _1c; u64 alloc, w, h, bpr, offset; u32 fmt, _4c; u64 size; u32 planes, _5c; u16 bpe; u8 ew, eh; u32 cache, _68, _6c, parent, slices; u64 trace, prot; PlaneRec p[20]; };
struct Surface { u32 refs = 0, writers = 0; void *raw = nullptr; SurfRec r{}; ShVec<u8> values; u32 detach[4]{}; };
int main(int c, char **v) {
    std::string f; auto t = std::filesystem::file_time_type::min(); for (auto &d : std::filesystem::directory_iterator("/dev/shm")) if (d.path().filename().string().rfind("iosrun-", 0) == 0 && std::filesystem::last_write_time(d) > t) { t = std::filesystem::last_write_time(d); f = d.path(); }
    int fd = open(f.c_str(), O_RDONLY); if (mmap((void *)kShared, kSharedSize, PROT_READ, MAP_SHARED | MAP_FIXED_NOREPLACE | MAP_NORESERVE, fd, 0) == MAP_FAILED) { perror(f.c_str()); return 1; }
    for (auto &[id, s] : *SH->surfaces) { const SurfRec &r = s->r; std::string who; for (auto &[p, o] : *SH->spaces) if (!o->dead && o->surfs.contains(id)) who += std::string(" ") + o->name; char cc[5] = {(char)(r.fmt >> 24), (char)(r.fmt >> 16), (char)(r.fmt >> 8), (char)r.fmt, 0};
        printf("%5u %5lu x %-5lu %s bpe %u el %ux%u row %lu size %lu planes %u cache %u parent %u:%s\n", id, r.w, r.h, cc, r.bpe, r.ew, r.eh, r.bpr, r.size, r.planes, r.cache, r.parent, who.c_str());
        if (c > 3 && r.base && (long)r.w == atol(v[2]) && (long)r.h == atol(v[3])) if (FILE *o = fopen((std::string(v[1]) + "/" + std::to_string(id) + ".raw").c_str(), "wb")) { fwrite((void *)r.base, 1, r.size, o); fclose(o); } }
}
