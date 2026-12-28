// ownprobe FILE: writes one byte in a file, in its place, as a program that does not replace files would (test of own_file in src/kern.cpp: the other phone's file must stay).
int printf(const char *, ...); int open(const char *, int, ...); long pwrite(int, const void *, unsigned long, long long); long pread(int, void *, unsigned long, long long); int close(int);
int main(int c, char **v) { char b = 'X', o = 0; int f = open(v[1], 2); long n = pwrite(f, &b, 1, 0); pread(f, &o, 1, 0); close(f); printf("written %ld, reads %c\n", n, o); return n != 1 || o != 'X'; }
