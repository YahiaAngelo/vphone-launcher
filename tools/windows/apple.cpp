// apple IMAGE KEY.pem|- PART PARTS TARGET=FOLDER[!SKIP,SKIP]...: reads Apple's disk image (encrypted, or - for a plain one; FILE@POSITION and ADDRESS@POSITION as aeafs) without mounting it, and writes folders of it to the standard
// output for unpack.cpp, as send.py does from a mounted one. FOLDER: a path in the image; SKIP: paths below it, or *END for names that end so. Files are divided among PARTS programs at once; PART end0, end1, ... send the rights and times of the folders, when everything is in them.
// apple -k IMAGE: the address where Apple gives out the image's key. With the library of apfs-fuse (GPL 2), so it is a program of its own. `ios setup` uses it on Windows, where there is no FUSE.
#include "../../firmware/aea.h"
#include <ApfsLib/ApfsContainer.h>
#include <ApfsLib/ApfsDir.h>
#include <ApfsLib/ApfsVolume.h>
#include <ApfsLib/Decmpfs.h>
#include <ApfsLib/Device.h>
#include <ApfsLib/GptPartitionMap.h>
#include <list>
struct Plain : Device { int fd = -1; uint64_t base = 0, size = 0; bool Open(const char *f) override { const char *at = strrchr(f, '@'); if (at) base = strtoull(at + 1, nullptr, 10); fd = _open(S(f, at ? at - f : strlen(f)).c_str(), O_RDONLY | O_CLOEXEC); if (fd >= 0) size = _filelengthi64(fd) - base; return fd >= 0; } void Close() override {} uint64_t GetSize() const override { return size; }
    bool Read(void *d, uint64_t at, uint64_t n) override { for (uint64_t k = 0; k < n;) { const ssize_t r = pread(fd, (char *)d + k, n - k, base + at + k); if (r <= 0) return false; k += r; } return true; } };
struct Sealed : Device { Image *g; std::map<size_t, std::pair<std::shared_ptr<S>, std::list<size_t>::iterator>> have; std::list<size_t> use; bool Open(const char *) override { return true; } void Close() override {} uint64_t GetSize() const override { return g->size; }
    std::shared_ptr<S> piece(size_t i) { if (auto f = have.find(i); f != have.end()) { use.splice(use.begin(), use, f->second.second); return f->second.first; } auto p = std::make_shared<S>(g->segment(i)); use.push_front(i); have[i] = {p, use.begin()}; if (have.size() > 256) { have.erase(use.back()); use.pop_back(); } return p; }
    bool Read(void *d, uint64_t at, uint64_t n) override { if (at + n > g->size) return false; for (uint64_t k = 0; k < n;) { const size_t i = (at + k) / g->seg, o = (at + k) % g->seg; const auto p = piece(i); if (p->size() <= o) return false; const size_t m = std::min<uint64_t>(n - k, p->size() - o); memcpy((char *)d + k, p->data() + o, m); k += m; } return true; } };
#pragma pack(push, 1)
struct Rec { char kind; uint32_t mode, uid, gid; int64_t time, size; uint32_t path, link; };
#pragma pack(pop)
static ApfsVolume *V; static bool last; static uint32_t part, parts; static int bad; static std::vector<S> skip;
static void out(const void *p, size_t n) { if (fwrite(p, 1, n, stdout) != n) die("nobody takes the files"); }
static void rec(char kind, const ApfsDir::Inode &i, const S &path, const S &link = "", int64_t size = 0) { const Rec r{kind, i.mode & 07777u, i.owner, i.group, (int64_t)i.mod_time, size, (uint32_t)path.size(), (uint32_t)link.size()}; out(&r, sizeof r); out(path.data(), path.size()); out(link.data(), link.size()); }
static uint32_t crc(const S &s) { return crc32(0, (const U *)s.data(), s.size()); }
static bool skipped(const S &r) { for (const S &s : skip) if (s[0] == '*' ? r.size() >= s.size() - 1 && !r.compare(r.size() - s.size() + 1, S::npos, s, 1) : r == s) return true; return false; }
static void file(ApfsDir &d, uint64_t id, const ApfsDir::Inode &i, const S &to) {
    if (i.bsd_flags & 0x20) { std::vector<uint8_t> a, b; if (!d.GetAttribute(a, id, "com.apple.decmpfs") || !DecompressFile(d, id, b, a)) { bad++; fprintf(stderr, "failed: %s\n", to.c_str()); return; }        // compressed by the file system
        if (i.internal_flags & INODE_HAS_UNCOMPRESSED_SIZE && i.uncompressed_size != b.size()) { bad++; fprintf(stderr, "failed: %s: %zu bytes instead of %llu\n", to.c_str(), b.size(), (unsigned long long)i.uncompressed_size); return; } rec('f', i, to, "", b.size()); out(b.data(), b.size()); return; }
    const uint64_t size = i.optional_present_flags & ApfsDir::Inode::INO_HAS_DSTREAM ? i.ds_size : 0; std::vector<char> b(std::min<uint64_t>(size, 4 << 20)); rec('f', i, to, "", size); for (uint64_t at = 0; at < size;) { const size_t n = std::min<uint64_t>(b.size(), size - at); if (!d.ReadFile(b.data(), i.private_id, at, n)) die(to + " cannot be read"); out(b.data(), n); at += n; }
}
static void tree(ApfsDir &d, uint64_t id, const S &t, const S &rel) {
    ApfsDir::Inode here; std::vector<ApfsDir::DirRec> l; if (!d.GetInode(here, id) || !d.ListDirectory(l, id)) die(t + " cannot be read"); if (!last && !part) rec('d', here, t); std::sort(l.begin(), l.end(), [](auto &a, auto &b) { return a.name < b.name; });
    for (auto &e : l) { const S r = rel + e.name, to = t + "/" + e.name; if (skipped(r)) continue; ApfsDir::Inode i; if (!d.GetInode(i, e.file_id)) die(to + " cannot be read");
        switch (i.mode & 0170000) { case 0040000: tree(d, e.file_id, to, r + "/"); break;
        case 0120000: if (std::vector<uint8_t> a; !last && !part) { if (!d.GetAttribute(a, e.file_id, "com.apple.fs.symlink")) die(to + " cannot be read"); rec('l', i, to, S((char *)a.data(), strnlen((char *)a.data(), a.size()))); } break;
        case 0100000: if (!last && crc(to) % parts == part) file(d, e.file_id, i, to); } }
    if (last && crc(t) % parts == part) rec('D', here, t);
}
int main(int c, char **v) {
    if (c > 2 && !strcmp(v[1], "-k")) { Image i(v[2]); puts(i.fields["com.apple.wkms.fcs-key-url"].c_str()); return 0; } if (c < 6) die("usage: apple IMAGE KEY PART PARTS TARGET=FOLDER[!SKIP,SKIP]... | apple -k IMAGE"); _setmode(1, _O_BINARY); setvbuf(stdout, nullptr, _IOFBF, 1 << 20);
    Device *disk; if (!strcmp(v[2], "-")) { auto *p = new Plain; if (!p->Open(v[1])) die(S("cannot open ") + v[1]); disk = p; } else { auto *p = new Sealed; p->g = new Image(v[1]); p->g->open_with(p->g->unwrap(v[2])); disk = p; }
    uint64_t at = 0, size = disk->GetSize(); { GptPartitionMap m; if (m.LoadAndVerify(*disk)) if (const int k = m.FindFirstAPFSPartition(); k != -1) m.GetPartitionOffsetAndSize(k, at, size); } auto *box = new ApfsContainer(disk, at, size, nullptr, 0, 0); if (!box->Init(0) || !(V = box->GetVolume(0, "", 0))) die("there is no Apple disk in the image");
    last = !strncmp(v[3], "end", 3); part = atoi(v[3] + 3 * last); parts = std::max(atoi(v[4]), 1); ApfsDir d(*V); ApfsDir::Inode none{};
    for (int a = 5; a < c; a++) { const S x = v[a]; const size_t e = x.find('='), s = x.find('!', e); const S from = x.substr(e + 1, s == S::npos ? s : s - e - 1); skip.clear(); if (s != S::npos) for (size_t i = s + 1, k; i <= x.size(); i = k + 1) { k = std::min(x.find(',', i), x.size()); if (k > i) skip.push_back(x.substr(i, k - i)); }
        uint64_t id = 2; for (size_t i = 0, k; i < from.size(); i = k + 1) { k = std::min(from.find('/', i), from.size()); if (k == i) continue; ApfsDir::DirRec r; if (!d.LookupName(r, id, from.substr(i, k - i).c_str())) die("the image has no " + from); id = r.file_id; } tree(d, id, x.substr(0, e), ""); }
    rec('.', none, "end"); fflush(stdout); return bad > 0;
}
