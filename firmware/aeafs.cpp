// aeafs IMAGE.aea MOUNTPOINT [KEY.pem]: shows one of the encrypted disk images of Apple's firmware as the file MOUNTPOINT/image, decrypted piece by piece as it is read,
// so that no second copy of 10 GB is needed. aeafs -k IMAGE.aea: prints the address where Apple gives out the key for it, to all.
//
// IMAGE can also be FILE@POSITION, an image that lies in an archive (.ipsw) as it is, and ADDRESS@POSITION, one on Apple's server: only the parts that are read come over the
// net. firmware/remote.py tells the positions.
//
// The format (AEA1, profile 1) as linux-create's VPhoneAEADecrypt.swift describes it: a root header, then clusters of segments, each segment AES-CTR encrypted and
// compressed on its own under keys derived from one. The key comes by HPKE (RFC 9180) from the private key at that address and the answer stored in the image.
#define FUSE_USE_VERSION 31
#include <fuse3/fuse.h>
#include "aea.h"
#include <list>
static Image *g; static std::mutex g_mu; typedef std::shared_ptr<S> P; static std::map<size_t, std::pair<P, std::list<size_t>::iterator>> g_have; static std::list<size_t> g_use;
static P piece(size_t i) {
    { std::lock_guard l(g_mu); if (auto f = g_have.find(i); f != g_have.end()) { g_use.splice(g_use.begin(), g_use, f->second.second); return f->second.first; } }
    P p = std::make_shared<S>(g->segment(i)); std::lock_guard l(g_mu); if (!g_have.count(i)) { g_use.push_front(i); g_have[i] = {p, g_use.begin()}; if (g_have.size() > 512) { g_have.erase(g_use.back()); g_use.pop_back(); } } return p; }
static int f_getattr(const char *p, struct stat *s, fuse_file_info *) { memset(s, 0, sizeof *s); if (!strcmp(p, "/")) { s->st_mode = S_IFDIR | 0555; s->st_nlink = 2; return 0; } if (strcmp(p, "/image")) return -ENOENT; s->st_mode = S_IFREG | 0444; s->st_nlink = 1; s->st_size = g->size; return 0; }
static int f_readdir(const char *, void *b, fuse_fill_dir_t f, off_t, fuse_file_info *, fuse_readdir_flags) { f(b, "image", nullptr, 0, (fuse_fill_dir_flags)0); return 0; }
static int f_read(const char *, char *b, size_t n, off_t at, fuse_file_info *) { size_t d = 0; if ((uint64_t)at >= g->size) return 0; n = std::min<uint64_t>(n, g->size - at); while (d < n) { const size_t i = (at + d) / g->seg, o = (at + d) % g->seg; const P p = piece(i); if (p->size() <= o) return -EIO; const size_t k = std::min(n - d, p->size() - o); memcpy(b + d, p->data() + o, k); d += k; } return d; }
int main(int c, char **v) {
    if (c > 2 && !strcmp(v[1], "-k")) { Image i(v[2]); puts(i.fields["com.apple.wkms.fcs-key-url"].c_str()); return 0; } if (c < 4) die("usage: aeafs IMAGE.aea MOUNTPOINT KEY.pem | aeafs -k IMAGE.aea");
    g = new Image(v[1]); g->open_with(g->unwrap(v[3])); fprintf(stderr, "%lu bytes, segments of %u, compression %c\n", g->size, g->seg, g->how); static fuse_operations o{}; o.getattr = f_getattr; o.readdir = f_readdir; o.read = f_read; std::vector<char *> a{v[0], v[2], (char *)"-oro,kernel_cache,fsname=aeafs"}; return fuse_main((int)a.size(), a.data(), &o, nullptr); }
