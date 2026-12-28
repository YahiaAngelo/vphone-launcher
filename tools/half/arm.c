// The reference: runs each case of tools/half/check under qemu-aarch64. Case: instruction, nzcv, x1, v0..v3; answer: x0, nzcv, v0.
typedef unsigned long u64; typedef unsigned int u32;
static long call(long n, long a, long b, long c, long d, long e, long f) { register long x8 asm("x8") = n, x0 asm("x0") = a, x1 asm("x1") = b, x2 asm("x2") = c, x3 asm("x3") = d, x4 asm("x4") = e, x5 asm("x5") = f; asm volatile("svc 0" : "+r"(x0) : "r"(x8), "r"(x1), "r"(x2), "r"(x3), "r"(x4), "r"(x5) : "memory"); return x0; }
void run(void *in, void *out, void *code);
asm(".globl run\nrun: stp x29, x30, [sp, #-32]!\n stp x19, x20, [sp, #16]\n mov x19, x1\n ldr w9, [x0, #4]\n lsl x9, x9, #28\n msr nzcv, x9\n ldp q0, q1, [x0, #16]\n ldp q2, q3, [x0, #48]\n ldr x1, [x0, #8]\n mov x0, #0\n blr x2\n mrs x9, nzcv\n lsr x9, x9, #28\n stp x0, x9, [x19]\n str q0, [x19, #16]\n ldp x19, x20, [sp, #16]\n ldp x29, x30, [sp], #32\n ret\n");
static char in[80 * 4096], out[32 * 4096];
void _start(void) {
    u32 *c = (u32 *)call(222, 0, 1 << 16, 7, 0x22, -1, 0);
    for (;;) { long n = 0, r; while (n < sizeof in && (r = call(63, 0, (long)in + n, sizeof in - n, 0, 0, 0)) > 0) n += r; const long k = n / 80; if (!k) break;
        for (long i = 0; i < k; i++) { c[2 * i] = *(u32 *)(in + 80 * i); c[2 * i + 1] = 0xd65f03c0; } for (long i = 0; i <= 8 * k; i += 16) asm volatile("dc cvau, %0\n dsb ish\n ic ivau, %0" : : "r"((char *)c + i)); asm volatile("dsb ish\n isb");
        for (long i = 0; i < k; i++) run(in + 80 * i, out + 32 * i, c + 2 * i); call(64, 1, (long)out, 32 * k, 0, 0, 0); }
    call(94, 0, 0, 0, 0, 0, 0);
}
