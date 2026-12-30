// metalprobe: the small Metal job of tools/gpurec/job.js as a program: clear a 64x64 texture, copy it to a buffer, read it back.
// The phone's pixel is ff407fbf.
typedef unsigned long u64; typedef unsigned int u32; typedef void *id;
extern int printf(const char *, ...); extern void *dlopen(const char *, int); extern void *dlsym(void *, const char *); extern int setvbuf(void *, char *, int, u64); extern void exit(int);
typedef struct { double r, g, b, a; } Color; typedef struct { u64 x, y, z; } Three;
static id (*cls)(const char *); static void *(*sel)(const char *); static void *send;
#define S(ret, ...) ((ret(*)(id, void *, ##__VA_ARGS__))send)
static id get(id o, const char *s) { return S(id)(o, sel(s)); }
static id must(const char *n, id o) { printf("%s %s\n", n, o ? "ok" : "MISSING"); if (!o) exit(1); return o; }
// The same into a shared surface, read by the CPU under its lock: what every app and the screen do.
static int surface(id d, id q, u32 fourcc, int bpe, u64 fmt, int round) {
    void *io = dlopen("/System/Library/Frameworks/IOSurface.framework/IOSurface", 2); id (*mk)(id) = dlsym(io, "IOSurfaceCreate"); void *(*base)(id) = dlsym(io, "IOSurfaceGetBaseAddress"); u64 (*bpr)(id) = dlsym(io, "IOSurfaceGetBytesPerRow"); int (*lock)(id, u32, u32 *) = dlsym(io, "IOSurfaceLock"), (*unlock)(id, u32, u32 *) = dlsym(io, "IOSurfaceUnlock");
    id o = get(cls("NSMutableDictionary"), "dictionary"); const char *names[] = {"kIOSurfaceWidth", "kIOSurfaceHeight", "kIOSurfaceBytesPerElement", "kIOSurfacePixelFormat"}; const u64 v[] = {256, 128, bpe, fourcc}; for (int i = 0; i < 4; i++) S(void, id, id)(o, sel("setObject:forKey:"), S(id, u64)(cls("NSNumber"), sel("numberWithUnsignedLong:"), v[i]), *(id *)dlsym(io, names[i]));
    id s = must("surface", mk(o)), t = S(id, u64, u64, u64, int)(cls("MTLTextureDescriptor"), sel("texture2DDescriptorWithPixelFormat:width:height:mipmapped:"), fmt, 256, 128, 0); S(void, u64)(t, sel("setUsage:"), 5); id x = must("surface texture", S(id, id, id, u64)(d, sel("newTextureWithDescriptor:iosurface:plane:"), t, s, 0));
    id c = get(q, "commandBuffer"), p = get(cls("MTLRenderPassDescriptor"), "renderPassDescriptor"), a = S(id, u64)(get(p, "colorAttachments"), sel("objectAtIndexedSubscript:"), 0); Color k = {1, 0, 1, 1}; S(void, id)(a, sel("setTexture:"), x); S(void, u64)(a, sel("setLoadAction:"), 2); S(void, u64)(a, sel("setStoreAction:"), 1); S(void, Color)(a, sel("setClearColor:"), k);
    get(S(id, id)(c, sel("renderCommandEncoderWithDescriptor:"), p), "endEncoding"); get(c, "commit"); get(c, "waitUntilCompleted"); lock(s, 1, 0); int same = 0; const char *b = base(s); for (int y = 0; y < 128; y++) for (int i = 0; i < 256; i++) same += bpe == 8 ? *(u64 *)(b + y * bpr(s) + i * 8) == 0x3c003c0000003c00 : *(u32 *)(b + y * bpr(s) + i * 4) == 0xffff00ff;
    printf("surface %c%c%c%c status %lu: %d of 32768 right, first %lx\n", fourcc >> 24, fourcc >> 16 & 255, fourcc >> 8 & 255, fourcc & 255, S(u64)(c, sel("status")), same, *(u64 *)b); unlock(s, 1, 0); return same != 32768;
}
// The program's own memory, which starts inside a page: read it with the GPU, then draw into it through a texture. Nothing around it may change.
static int own(id d, id q) {
    int (*pm)(void **, u64, u64) = dlsym((void *)-2, "posix_memalign"); unsigned char *page; pm((void **)&page, 16384, 65536); for (int i = 0; i < 65536; i++) page[i] = i * 7 + (i >> 8); u32 *mine = (u32 *)(page + 0x3000); const int n = 0x6e40;
    id b = S(id, void *, u64, u64, id)(d, sel("newBufferWithBytesNoCopy:length:options:deallocator:"), mine, n, 0, 0), o = S(id, u64, u64)(d, sel("newBufferWithLength:options:"), 32768, 0); if (!b) { printf("own memory: refused\n"); return 1; }
    id c = get(q, "commandBuffer"), l = get(c, "blitCommandEncoder"); S(void, id, u64, id, u64, u64)(l, sel("copyFromBuffer:sourceOffset:toBuffer:destinationOffset:size:"), b, 0, o, 0, n); get(l, "endEncoding"); get(c, "commit"); get(c, "waitUntilCompleted"); const unsigned char *r = S(void *)(o, sel("contents")); int read = 0, in = 0, out = 0; for (int i = 0; i < n; i++) read += r[i] == page[0x3000 + i];
    id t = S(id, u64, u64, u64, int)(cls("MTLTextureDescriptor"), sel("texture2DDescriptorWithPixelFormat:width:height:mipmapped:"), 80, 84, 84, 0); S(void, u64)(t, sel("setUsage:"), 5); id x = S(id, id, u64, u64)(b, sel("newTextureWithDescriptor:offset:bytesPerRow:"), t, 0, 0x150); if (!x) { printf("own memory: no texture\n"); return 1; }
    c = get(q, "commandBuffer"); id p = get(cls("MTLRenderPassDescriptor"), "renderPassDescriptor"), a = S(id, u64)(get(p, "colorAttachments"), sel("objectAtIndexedSubscript:"), 0); Color k = {1, 0, 1, 1}; S(void, id)(a, sel("setTexture:"), x); S(void, u64)(a, sel("setLoadAction:"), 2); S(void, u64)(a, sel("setStoreAction:"), 1); S(void, Color)(a, sel("setClearColor:"), k);
    get(S(id, id)(c, sel("renderCommandEncoderWithDescriptor:"), p), "endEncoding"); get(c, "commit"); get(c, "waitUntilCompleted"); for (int i = 0; i < n / 4; i++) in += mine[i] == 0xffff00ff; for (int i = 0; i < 65536; i++) if (i < 0x3000 || i >= 0x3000 + n) out += page[i] == (unsigned char)(i * 7 + (i >> 8));
    printf("own memory: status %lu, %d of %d bytes read, %d of %d pixels drawn, %d of %d bytes around it left alone, contents %s\n", S(u64)(c, sel("status")), read, n, in, n / 4, out, 65536 - n, S(void *)(b, sel("contents")) == mine ? "right" : "WRONG"); return read != n || in != n / 4 || out != 65536 - n || S(void *)(b, sel("contents")) != mine;
}
// Compressed (ASTC 6x6) layers as the wallpaper loads them: into a shared texture, from there into a private one, the shared one let go at once.
static int layers(id d, id q, char how, u64 fmt) {
    static const int sz[8][2] = {{3000, 1111}, {3000, 1111}, {4335, 797}, {4335, 797}, {1589, 301}, {1589, 301}, {2988, 1589}, {2988, 1589}}; id priv[8], out[8]; int bad = 0; void *(*mal)(u64) = dlsym((void *)-2, "malloc"); void (*fre)(void *) = dlsym((void *)-2, "free");
    for (int i = 0; i < 8; i++) {
        const int bw = (sz[i][0] + 5) / 6, bh = (sz[i][1] + 5) / 6, w = fmt == 190 ? sz[i][0] : bw, h = fmt == 190 ? sz[i][1] : bh; u64 *b = mal(bw * bh * 16ul); for (int k = 0; k < bw * bh; k++) { b[k * 2] = 0xfffffffffffffdfcul; b[k * 2 + 1] = 0xffff000000000000ul | (u64)(i * 8000 + 100) << 32 | (u32)k; }
        id t = S(id, u64, u64, u64, int)(cls("MTLTextureDescriptor"), sel("texture2DDescriptorWithPixelFormat:width:height:mipmapped:"), fmt, w, h, 0), sh = S(id, id)(d, sel("newTextureWithDescriptor:"), t); struct { Three o, s; } r = {{0, 0, 0}, {w, h, 1}}; if (!sh) { printf("layers: refused\n"); return 1; }
        S(void, __typeof__(r), u64, const void *, u64)(sh, sel("replaceRegion:mipmapLevel:withBytes:bytesPerRow:"), r, 0, b, bw * 16); fre(b); S(void, u64)(t, sel("setStorageMode:"), 2); priv[i] = S(id, id)(d, sel("newTextureWithDescriptor:"), t);
        id c = get(q, "commandBuffer"), l = get(c, "blitCommandEncoder"); S(void, id, u64, u64, Three, Three, id, u64, u64, Three)(l, sel("copyFromTexture:sourceSlice:sourceLevel:sourceOrigin:sourceSize:toTexture:destinationSlice:destinationLevel:destinationOrigin:"), sh, 0, 0, r.o, r.s, priv[i], 0, 0, r.o); get(l, "endEncoding"); get(c, "commit"); if (how == 'w') get(c, "waitUntilCompleted"); if (how != 'k') get(sh, "release"); }
    for (int i = 0; i < 8; i++) {
        const int bw = (sz[i][0] + 5) / 6, bh = (sz[i][1] + 5) / 6, w = fmt == 190 ? sz[i][0] : bw, h = fmt == 190 ? sz[i][1] : bh; out[i] = S(id, u64, u64)(d, sel("newBufferWithLength:options:"), bw * bh * 16ul, 0); Three o = {0, 0, 0}, s = {w, h, 1};
        id c = get(q, "commandBuffer"), l = get(c, "blitCommandEncoder"); S(void, id, u64, u64, Three, Three, id, u64, u64, u64)(l, sel("copyFromTexture:sourceSlice:sourceLevel:sourceOrigin:sourceSize:toBuffer:destinationOffset:destinationBytesPerRow:destinationBytesPerImage:"), priv[i], 0, 0, o, s, out[i], 0, bw * 16, bw * bh * 16ul); get(l, "endEncoding"); get(c, "commit"); get(c, "waitUntilCompleted");
        const u64 *b = S(void *)(out[i], sel("contents")); int ok = 0, zero = 0; for (int k = 0; k < bw * bh; k++) { ok += b[k * 2] == 0xfffffffffffffdfcul && b[k * 2 + 1] == (0xffff000000000000ul | (u64)(i * 8000 + 100) << 32 | (u32)k); zero += !b[k * 2]; }
        printf("layer %d %dx%d status %lu: %d of %d blocks right, %d empty, holds layer %d\n", i, w, h, S(u64)(c, sel("status")), ok, bw * bh, zero, b[0] ? (int)((b[1] >> 32 & 0xffff) - 100) / 8000 : -1); bad += ok != bw * bh; }
    return bad;
}
// Memory that a message used before and that is lent to the GPU now: the GPU must see what is there now, not the pages from before.
extern u32 mach_task_self_; extern int mach_port_allocate(u32, u32, u32 *), mach_port_insert_right(u32, u32, u32, u32), mach_msg(void *, int, u32, u32, u32, u32, u32), vm_deallocate(u32, u64, u64), vm_allocate(u32, u64 *, u64, int);
static int recycled(id d, id q, int rounds) {
    const int n = 0x34000; struct { u32 bits, size, to, from, voucher, id, count; void *at; u32 how, len; u32 trailer[32]; } __attribute__((packed, aligned(4))) m; u32 port = 0; int wrong = 0, sent = 0; mach_port_allocate(mach_task_self_, 1, &port); mach_port_insert_right(mach_task_self_, port, port, 20); u64 a = 0; vm_allocate(mach_task_self_, &a, n, 1); for (int i = 0; i < n; i++) ((unsigned char *)a)[i] = 0xee;
    for (int r = 0; r < rounds; r++) {
        m.bits = 0x80000013; m.size = 44; m.to = port; m.from = m.voucher = 0; m.id = 77; m.count = 1; m.at = (void *)a; m.how = 1 << 24 | 1 << 8; m.len = n; int k = mach_msg(&m, 1, 44, 0, 0, 0, 0); if (!k) k = mach_msg(&m, 2, 0, sizeof m, port, 0, 0); if (!k) { sent += *(unsigned char *)m.at == 0xee; vm_deallocate(mach_task_self_, (u64)m.at, n); }
        u64 mine = 0; vm_allocate(mach_task_self_, &mine, n, 1); u32 *w = (u32 *)mine; for (int i = 0; i < n / 4; i++) w[i] = r << 20 | i;
        id b = S(id, void *, u64, u64, id)(d, sel("newBufferWithBytesNoCopy:length:options:deallocator:"), w, n, 0, 0), o = S(id, u64, u64)(d, sel("newBufferWithLength:options:"), n, 0), c = get(q, "commandBuffer"), l = get(c, "blitCommandEncoder"); S(void, id, u64, id, u64, u64)(l, sel("copyFromBuffer:sourceOffset:toBuffer:destinationOffset:size:"), b, 0, o, 0, n); get(l, "endEncoding"); get(c, "commit"); get(c, "waitUntilCompleted");
        const u32 *g = S(void *)(o, sel("contents")); int same = 0; for (int i = 0; i < n / 4; i++) same += g[i] == (r << 20 | i); if (same != n / 4 && !wrong++) printf("recycled memory: round %d, %d of %d words right, first %x\n", r, same, n / 4, g[0]); }
    printf("recycled memory: %d messages, %d rounds, %d wrong\n", sent, rounds, wrong); return wrong || sent != rounds;
}
int main(int argc, char **argv) {
    void *rt = dlopen("/usr/lib/libobjc.A.dylib", 2), *m = dlopen("/System/Library/Frameworks/Metal.framework/Metal", 2); cls = dlsym(rt, "objc_getClass"); sel = dlsym(rt, "sel_registerName"); send = dlsym(rt, "objc_msgSend");
    id (*make)(void) = dlsym(m, "MTLCreateSystemDefaultDevice"); id d = must("device", make()); printf("name %s\n", ((char *(*)(id, void *))send)(get(d, "name"), sel("UTF8String"))); id q = must("queue", get(d, "newCommandQueue"));
    int bad = 0; const int rounds = argc > 1 && *argv[1] == 'm' ? 200 : 1;
    for (int r = 0; r < rounds; r++) {
        id t = S(id, u64, u64, u64, int)(cls("MTLTextureDescriptor"), sel("texture2DDescriptorWithPixelFormat:width:height:mipmapped:"), 80, 64, 64, 0); S(void, u64)(t, sel("setUsage:"), 5); S(void, u64)(t, sel("setStorageMode:"), 2);
        id x = S(id, id)(d, sel("newTextureWithDescriptor:"), t), b = S(id, u64, u64)(d, sel("newBufferWithLength:options:"), 16384, 0); if (!r) { must("texture", x); must("buffer", b); }
        id c = get(q, "commandBuffer"), p = get(cls("MTLRenderPassDescriptor"), "renderPassDescriptor"), a = S(id, u64)(get(p, "colorAttachments"), sel("objectAtIndexedSubscript:"), 0); if (!r) must("command buffer", c);
        Color k = {0.25, 0.5, 0.75, 1}; if (r) k.r = (r % 256) / 255.0; S(void, id)(a, sel("setTexture:"), x); S(void, u64)(a, sel("setLoadAction:"), 2); S(void, u64)(a, sel("setStoreAction:"), 1); S(void, Color)(a, sel("setClearColor:"), k);
        get(S(id, id)(c, sel("renderCommandEncoderWithDescriptor:"), p), "endEncoding"); id l = get(c, "blitCommandEncoder"); Three z = {0, 0, 0}, s = {64, 64, 1};
        S(void, id, u64, u64, Three, Three, id, u64, u64, u64)(l, sel("copyFromTexture:sourceSlice:sourceLevel:sourceOrigin:sourceSize:toBuffer:destinationOffset:destinationBytesPerRow:destinationBytesPerImage:"), x, 0, 0, z, s, b, 0, 256, 16384); get(l, "endEncoding"); get(c, "commit"); get(c, "waitUntilCompleted");
        u32 *w = S(void *)(b, sel("contents")), first = w[0], want = r ? 0xff007fbf | (u32)(r % 256) << 16 : 0xff407fbf; int same = 0; for (int i = 0; i < 4096; i++) same += w[i] == first; if ((first != want && first != want + 0x100) || same != 4096) bad++;   // green is a half, 127.5 of 255: a card may round it down (NVIDIA) or up (Intel)
        if (!r) printf("status %lu error %s pixel %x, %d of 4096 the same\n", S(u64)(c, sel("status")), get(c, "error") ? "yes" : "none", first, same); get(x, "release"); get(b, "release"); }
    bad += layers(d, q, argc > 1 ? *argv[1] : 0, argc > 2 ? 125 : 190); bad += own(d, q); bad += recycled(d, q, 24); bad += surface(d, q, 'BGRA', 4, 80, 0) + surface(d, q, 'RGhA', 8, 115, 0);
    printf("%d rounds, %d wrong\n", rounds, bad); return bad != 0;
}
