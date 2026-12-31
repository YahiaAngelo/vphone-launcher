// memprobe: memory entries. A snapshot keeps what it held, whoever writes afterwards; private views of it are private; parts keep the whole.
typedef unsigned long u64; typedef unsigned int u32;
extern int printf(const char *, ...); extern u32 mach_task_self_;
extern int mach_make_memory_entry_64(u32, u64 *, u64, int, u32 *, u32), mach_vm_map(u32, u64 *, u64, u64, int, u32, u64, int, int, int, int), mach_vm_allocate(u32, u64 *, u64, int), mach_vm_deallocate(u32, u64, u64), mach_port_deallocate(u32, u32), mach_vm_copy(u32, u64, u64, u64);
extern int mach_vm_region(u32, u64 *, u64 *, int, int *, u32 *, u32 *), mach_vm_region_recurse(u32, u64 *, u64 *, u32 *, int *, u32 *), mach_vm_protect(u32, u64, u64, int, int);
static int bad; static void is(const char *n, int ok) { if (!ok) { bad++; printf("WRONG: %s\n", n); } }
static u64 look(u32 e, u64 n, u64 off, int copy) { u64 at = 0; int k = mach_vm_map(mach_task_self_, &at, n, 0, 1, e, off, copy, 3, 7, 1); if (k) { printf("map: %d\n", k); bad++; } return at; }
int main(int argc, char **argv) {
    const u64 n = 11 << 20; u64 a = 0; mach_vm_allocate(mach_task_self_, &a, n, 1); u32 *w = (u32 *)a; const int N = n / 4, S = 4096 / 4 * 3;
    for (int i = 0; i < N; i += S) w[i] = i;
    for (int r = 0; r < 40; r++) {
        u32 e1 = 0, e2 = 0, e3 = 0, part = 0; u64 z = n; is("make 1", !mach_make_memory_entry_64(mach_task_self_, &z, a, 0x200003, &e1, 0)); z = n; is("make 2", !mach_make_memory_entry_64(mach_task_self_, &z, a, 0x200003, &e2, 0));
        u64 v1 = look(e1, n, 0, 1), v2 = look(e2, n, 0, 1); u32 *p1 = (u32 *)v1, *p2 = (u32 *)v2; int same = 1; for (int i = S; i < N; i += S) same &= p1[i] == i && p2[i] == i; is("the views hold the data", same && p1[0] == p2[0] && p1[0] == w[0]);
        u64 c = 0; mach_vm_allocate(mach_task_self_, &c, n, 1); is("copy", !mach_vm_copy(mach_task_self_, v1, n, c)); u32 *pc = (u32 *)c; same = 1; for (int i = S; i < N; i += S) same &= pc[i] == i; pc[2 * S] = 5; is("a copy of a view is its own", same && pc[0] == p1[0] && p1[2 * S] == 2 * S && p2[2 * S] == 2 * S);
        p1[S] = 77; is("a write stays in its view", p2[S] == S && w[S] == S && p1[S] == 77);
        w[0] = 1000 + r; is("the source moves on alone", p1[0] != 1000 + r && p2[0] != 1000 + r); z = n; is("make 3", !mach_make_memory_entry_64(mach_task_self_, &z, a, 0x200003, &e3, 0)); u64 v3 = look(e3, n, 0, 1); is("a new snapshot is new", *(u32 *)v3 == 1000 + r); 
        z = 2 << 20; u64 lo = 1 << 20; is("part", !mach_make_memory_entry_64(mach_task_self_, &z, lo, 3, &part, e3)); mach_port_deallocate(mach_task_self_, e3); mach_vm_deallocate(mach_task_self_, v3, n);
        u64 v4 = look(part, 2 << 20, 0, 0); u32 *p4 = (u32 *)v4; int g = 1; for (int i = 0; i < N; i += S) if (i * 4ul >= lo && i * 4ul < lo + z) g &= p4[i - lo / 4] == i; is("a part outlives the whole's name", g);
        mach_vm_deallocate(mach_task_self_, v1 + (1 << 20), 1 << 20); is("a hole leaves the rest", p1[S] == 77 && p1[(5 << 20) / 4 / S * S] == (5 << 20) / 4 / S * S);
        is("the copy stays", pc[S] == S && pc[2 * S] == 5); mach_vm_deallocate(mach_task_self_, c, n); mach_vm_deallocate(mach_task_self_, v1, n); mach_vm_deallocate(mach_task_self_, v2, n); mach_vm_deallocate(mach_task_self_, v4, 2 << 20); mach_port_deallocate(mach_task_self_, e1); mach_port_deallocate(mach_task_self_, e2); mach_port_deallocate(mach_task_self_, part); }
    // what is given back is free again: 20 GB in all, more than there is. The engine kept each block for itself, and the phone ended when all was gone
    int kept = 0; for (int r = 0; r < 200 && !kept; r++) { u32 e = 0; u64 z = 100 << 20; if (mach_make_memory_entry_64(mach_task_self_, &z, 0, 0x20003, &e, 0)) kept++; else { const u64 v = look(e, 65536, 0, 0); *(u32 *)v = r; mach_vm_deallocate(mach_task_self_, v, 65536); mach_port_deallocate(mach_task_self_, e); } } is("blocks given back are free again", !kept);
    // "full": 13 GB of large blocks are given back, then the GPU's part takes 5 GB, more than lies between the two. Needs 3 GB of the computer's memory
    if (argc > 1) { static u32 big[26], gpu[50]; int no = 0; for (int i = 0; i < 26; i++) { u64 z = 511 << 20; no += !!mach_make_memory_entry_64(mach_task_self_, &z, 0, 0x20003, &big[i], 0); } for (int i = 0; i < 26; i++) mach_port_deallocate(mach_task_self_, big[i]);
        for (int i = 0; i < 50; i++) { u64 z = 100 << 20; no += !!mach_make_memory_entry_64(mach_task_self_, &z, 0, 0x20003, &gpu[i], 0); } for (int i = 0; i < 50; i++) mach_port_deallocate(mach_task_self_, gpu[i]); is("large free blocks go to the GPU", !no); }
    u64 s = 0; mach_vm_allocate(mach_task_self_, &s, 65536, 1); *(u32 *)s = 5; u32 e = 0; u64 z = 65536; is("shared entry", !mach_make_memory_entry_64(mach_task_self_, &z, s, 3, &e, 0)); u64 q = look(e, 65536, 0, 0); *(u32 *)q = 6; is("shared memory is shared", *(u32 *)s == 6);
    // what the kernel says of a piece of memory
    u64 g = 0; mach_vm_allocate(mach_task_self_, &g, 5 * 65536, 1); mach_vm_deallocate(mach_task_self_, g, 65536); mach_vm_protect(mach_task_self_, g + 2 * 65536, 65536, 0, 1); mach_vm_protect(mach_task_self_, g + 65536, 65536, 0, 3);
    for (int k = 0; k < 3; k++) { u64 at = g + (k + 1) * 65536 + (k ? 100 : 0), sz = 0; int v[19] = {}; u32 c = k == 2 ? 19 : 9, o = 9, d = 0; const int e = k == 2 ? mach_vm_region_recurse(mach_task_self_, &at, &sz, &d, v, &c) : mach_vm_region(mach_task_self_, &at, &sz, 9, v, &c, &o);
        const int want = k == 1 ? 1 : 3; if (e || at > g + (k + 1) * 65536 || at + sz < g + (k + 2) * 65536 || v[0] != want || o != (k == 2 ? 9 : 0) || c != (k == 2 ? 19 : 9)) { bad++; printf("WRONG: region %d: error %d, at %lx size %lx protection %d, wanted %lx and %d, name %u count %u\n", k, e, at, sz, v[0], g + (k + 1) * 65536, want, o, c); } }
    { u64 at = g + 100, sz = 0; int v[9]; u32 c = 9, o; const int e = mach_vm_region(mach_task_self_, &at, &sz, 9, v, &c, &o); if (e || at != g + 65536) { bad++; printf("WRONG: the next region after a hole: error %d, %lx, not %lx\n", e, at, g + 65536); } }
    printf("%d wrong\n", bad); return bad != 0;
}
