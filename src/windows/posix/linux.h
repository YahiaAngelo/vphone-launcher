// The Linux names that the engine and dynarmic use, for Windows builds: Linux's numbers, answered by posix.cpp and files.cpp here. What is only declared for now ends with ENOSYS (missing.cpp).
// Paths are written as in Git Bash: /c/Users/... is C:\Users\...
#pragma once
#include <errno.h>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
#include <time.h>
typedef int pid_t; typedef unsigned short mode_t; typedef long long off_t;         // what NO_OLDNAMES takes away; a process number has 32 bits as on Linux
#ifdef __cplusplus
#define P_BEGIN extern "C" {
#define P_END }
#else
#define P_BEGIN
#define P_END
#endif
#undef PATH_MAX                                                                        // Windows' own is 260, which would cut names off
#define PATH_MAX 4096
#ifndef ESTALE
#define ESTALE 1116
#define EDQUOT 1122
#endif
typedef unsigned uid_t, gid_t, socklen_t; typedef unsigned short sa_family_t, in_port_t; typedef unsigned in_addr_t; typedef unsigned long long rlim_t; typedef unsigned nfds_t;
struct iovec { void *iov_base; size_t iov_len; };

// ---- files
#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR 2
#define O_ACCMODE 3
#define O_CREAT 0100
#define O_EXCL 0200
#define O_NOCTTY 0400
#define O_TRUNC 01000
#define O_APPEND 02000
#define O_NONBLOCK 04000
#define O_DIRECTORY 0200000
#define O_NOFOLLOW 0400000
#define O_CLOEXEC 02000000
#define O_PATH 010000000
#define O_BINARY 0
#define F_DUPFD 0
#define F_GETFD 1
#define F_SETFD 2
#define F_GETFL 3
#define F_SETFL 4
#define F_GETLK 5
#define F_SETLK 6
#define F_SETLKW 7
#define F_OFD_GETLK 36
#define F_OFD_SETLK 37
#define F_OFD_SETLKW 38
#define F_DUPFD_CLOEXEC 1030
#define FD_CLOEXEC 1
#define F_RDLCK 0
#define F_WRLCK 1
#define F_UNLCK 2
#define F_OK 0
#define X_OK 1
#define W_OK 2
#define R_OK 4
#define AT_FDCWD (-100)
#define AT_SYMLINK_NOFOLLOW 0x100
#define AT_REMOVEDIR 0x200
#define AT_EACCESS 0x200
#define AT_EMPTY_PATH 0x1000
#define LOCK_SH 1
#define LOCK_EX 2
#define LOCK_NB 4
#define LOCK_UN 8
#define SYNC_FILE_RANGE_WRITE 2
#define UTIME_NOW 0x3fffffff
#define UTIME_OMIT 0x3ffffffe
#define FICLONE 0x40049409
#undef S_IFMT
#undef S_IFDIR
#undef S_IFCHR
#undef S_IFREG
#undef S_IFIFO
#undef S_IFBLK
#undef S_ISDIR
#undef S_ISCHR
#undef S_ISREG
#undef S_ISFIFO
#undef S_ISBLK
#define S_IFMT 0170000
#define S_IFSOCK 0140000
#define S_IFLNK 0120000
#define S_IFREG 0100000
#define S_IFBLK 0060000
#define S_IFDIR 0040000
#define S_IFCHR 0020000
#define S_IFIFO 0010000
#define S_ISREG(m) (((m) & S_IFMT) == S_IFREG)
#define S_ISDIR(m) (((m) & S_IFMT) == S_IFDIR)
#define S_ISLNK(m) (((m) & S_IFMT) == S_IFLNK)
#define S_ISCHR(m) (((m) & S_IFMT) == S_IFCHR)
#define S_ISBLK(m) (((m) & S_IFMT) == S_IFBLK)
#define S_ISFIFO(m) (((m) & S_IFMT) == S_IFIFO)
#define S_ISSOCK(m) (((m) & S_IFMT) == S_IFSOCK)
struct stat { uint64_t st_dev, st_ino; uint32_t st_mode, st_nlink, st_uid, st_gid; uint64_t st_rdev; int64_t st_size, st_blksize, st_blocks; struct timespec st_atim, st_mtim, st_ctim; };
#define st_atime st_atim.tv_sec
#define st_mtime st_mtim.tv_sec
#define st_ctime st_ctim.tv_sec
struct flock { short l_type, l_whence; off_t l_start, l_len; int l_pid; };
struct statfs { long long f_type, f_bsize; uint64_t f_blocks, f_bfree, f_bavail, f_files, f_ffree; int f_fsid[2]; long long f_namelen, f_frsize, f_flags; };
struct statvfs { uint64_t f_bsize, f_frsize, f_blocks, f_bfree, f_bavail, f_files, f_ffree, f_favail, f_fsid, f_flag, f_namemax; };
struct dirent { uint64_t d_ino; int64_t d_off; unsigned short d_reclen; unsigned char d_type; char d_name[256]; }; typedef struct Dir DIR;
#define DT_UNKNOWN 0
#define DT_FIFO 1
#define DT_CHR 2
#define DT_DIR 4
#define DT_BLK 6
#define DT_REG 8
#define DT_LNK 10
#define DT_SOCK 12
#ifndef SEEK_SET
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#endif
P_BEGIN
int open(const char *p, int fl, ...); int openat(int d, const char *p, int fl, ...); int close(int fd); ssize_t read(int fd, void *p, size_t n); ssize_t write(int fd, const void *p, size_t n); ssize_t pread(int fd, void *p, size_t n, off_t at); ssize_t pwrite(int fd, const void *p, size_t n, off_t at);
ssize_t readv(int fd, const struct iovec *v, int n); ssize_t writev(int fd, const struct iovec *v, int n); off_t lseek(int fd, off_t at, int from); int fcntl(int fd, int what, ...); int ioctl(int fd, unsigned long what, ...); int dup(int fd); int dup2(int fd, int to); int mkfifo(const char *p, mode_t m); int pipe(int *p); int pipe2(int *p, int fl); int isatty(int fd);
int stat(const char *p, struct stat *s); int lstat(const char *p, struct stat *s); int fstat(int fd, struct stat *s); int fstatat(int d, const char *p, struct stat *s, int fl); int access(const char *p, int m); int faccessat(int d, const char *p, int m, int fl); int statfs(const char *p, struct statfs *s); int fstatfs(int fd, struct statfs *s); int statvfs(const char *p, struct statvfs *s);
int truncate(const char *p, off_t n); int ftruncate(int fd, off_t n); int fsync(int fd); int fdatasync(int fd); int sync_file_range(int fd, off_t at, off_t n, unsigned fl); int flock(int fd, int op); ssize_t sendfile(int to, int from, off_t *at, size_t n);
int unlink(const char *p); int unlinkat(int d, const char *p, int fl); int rename(const char *a, const char *b); int renameat(int d, const char *a, int e, const char *b); int link(const char *a, const char *b); int linkat(int d, const char *a, int e, const char *b, int fl); int symlink(const char *to, const char *p); int symlinkat(const char *to, int d, const char *p); ssize_t readlink(const char *p, char *b, size_t n); ssize_t readlinkat(int d, const char *p, char *b, size_t n); char *realpath(const char *p, char *b);
int mkdir(const char *p, mode_t m); int mkdirat(int d, const char *p, mode_t m); int rmdir(const char *p); int chdir(const char *p); int fchdir(int fd); char *getcwd(char *b, size_t n); int chmod(const char *p, mode_t m); int fchmod(int fd, mode_t m); int fchmodat(int d, const char *p, mode_t m, int fl); mode_t umask(mode_t m); int futimens(int fd, const struct timespec *t); int utimensat(int d, const char *p, const struct timespec *t, int fl);
DIR *opendir(const char *p); DIR *fdopendir(int fd); struct dirent *readdir(DIR *d); int closedir(DIR *d); int dirfd(DIR *d); void rewinddir(DIR *d);
ssize_t getxattr(const char *p, const char *n, void *v, size_t z); ssize_t lgetxattr(const char *p, const char *n, void *v, size_t z); ssize_t fgetxattr(int fd, const char *n, void *v, size_t z); int setxattr(const char *p, const char *n, const void *v, size_t z, int fl); int lsetxattr(const char *p, const char *n, const void *v, size_t z, int fl); int fsetxattr(int fd, const char *n, const void *v, size_t z, int fl);
ssize_t listxattr(const char *p, char *b, size_t z); ssize_t llistxattr(const char *p, char *b, size_t z); ssize_t flistxattr(int fd, char *b, size_t z); int removexattr(const char *p, const char *n); int lremovexattr(const char *p, const char *n); int fremovexattr(int fd, const char *n);
int posix_renameat2(int d, const char *a, int e, const char *b, unsigned fl); long long posix_getdents(int fd, void *b, size_t n); void *posix_handle(int fd);                       // Windows' handle of a file; -1 and EBADF: none
P_END

// ---- processes, users, time
struct rlimit { rlim_t rlim_cur, rlim_max; }; struct rusage { struct { long long tv_sec, tv_usec; } ru_utime, ru_stime; long long ru_maxrss, ru_ixrss, ru_idrss, ru_isrss, ru_minflt, ru_majflt, ru_nswap, ru_inblock, ru_oublock, ru_msgsnd, ru_msgrcv, ru_nsignals, ru_nvcsw, ru_nivcsw; };
struct sysinfo { long long uptime; uint64_t loads[3], totalram, freeram, sharedram, bufferram, totalswap, freeswap; unsigned short procs; uint64_t totalhigh, freehigh; unsigned mem_unit; };
typedef int __rlimit_resource, __rlimit_resource_t;
#define RLIMIT_CPU 0
#define RLIMIT_CORE 4
#define RLIMIT_NOFILE 7
#define RUSAGE_SELF 0
#define RUSAGE_CHILDREN (-1)
#define _SC_PAGESIZE 30
#define _SC_NPROCESSORS_CONF 83
#define _SC_NPROCESSORS_ONLN 84
#define _SC_PHYS_PAGES 85
#define WNOHANG 1
#define WUNTRACED 2
#define WSTOPPED 2
#define WEXITED 4
#define WCONTINUED 8
#define WNOWAIT 0x1000000
#define WEXITSTATUS(s) (((s) >> 8) & 0xff)
#define WTERMSIG(s) ((s) & 0x7f)
#define WIFEXITED(s) (!WTERMSIG(s))
#define WIFSIGNALED(s) (((s) & 0x7f) && ((s) & 0x7f) != 0x7f)
#define WIFSTOPPED(s) (((s) & 0xff) == 0x7f)
#define WSTOPSIG(s) WEXITSTATUS(s)
#define P_ALL 0
#define P_PID 1
#define P_PGID 2
#define PR_SET_PDEATHSIG 1
#define PR_SET_NAME 15
#define PR_SET_THP_DISABLE 41
#define CLONE_FS 0x200
#define CLONE_NEWUSER 0x10000000
#define CLONE_NEWPID 0x20000000
#define CLONE_NEWNET 0x40000000
#define _SC_CLK_TCK 2
typedef int idtype_t; typedef int suseconds_t; 
#define environ (*__p__environ())
#define SYS_sched_yield 24
#define SYS_clone 56
#define SYS_rt_tgsigqueueinfo 297
#define SYS_renameat2 316
#define SYS_pidfd_open 434
#define SYS_close_range 436
#define SYS_pidfd_getfd 438
#define SYS_gettid 186
#define SYS_getdents64 217
#define SYS_tgkill 234
#define SYS_futex 202
#define M_TRIM_THRESHOLD (-1)
#define M_MMAP_THRESHOLD (-3)
#define M_ARENA_MAX (-8)
P_BEGIN
int getpid(void); int getppid(void); int gettid(void); uid_t getuid(void); uid_t geteuid(void); gid_t getgid(void); gid_t getegid(void); int getpgid(int p); int setpgid(int p, int g); int getpgrp(void); int getsid(int p); int setsid(void); int fork(void); int execv(const char *p, char *const *a); int execve(const char *p, char *const *a, char *const *e); int execlp(const char *p, const char *a, ...); 
int waitpid(int p, int *st, int fl); int wait4(int p, int *st, int fl, struct rusage *u); int getrlimit(int w, struct rlimit *l); int setrlimit(int w, const struct rlimit *l); int getrusage(int w, struct rusage *u); int prctl(int what, ...); int unshare(int fl); int sysinfo(struct sysinfo *i); long sysconf(int w); long long syscall(long long nr, ...);
unsigned sleep(unsigned s); int usleep(unsigned us); int posix_nanosleep(const struct timespec *t, struct timespec *rest); int pause(void); int setenv(const char *n, const char *v, int over); int unsetenv(const char *n); ssize_t getrandom(void *p, size_t n, unsigned fl); int getentropy(void *p, size_t n); int mallopt(int a, int b); int malloc_trim(size_t n); void *memmem(const void *a, size_t n, const void *b, size_t m);
P_END

// ---- signals
#include <signal.h>
#undef SIGABRT
#undef SIGTERM
#undef SIG_DFL
#undef SIG_IGN
#undef SIG_ERR
#define SIGHUP 1
#define SIGINT 2
#define SIGQUIT 3
#define SIGILL 4
#define SIGTRAP 5
#define SIGABRT 6
#define SIGBUS 7
#define SIGFPE 8
#define SIGKILL 9
#define SIGUSR1 10
#define SIGSEGV 11
#define SIGUSR2 12
#define SIGPIPE 13
#define SIGALRM 14
#define SIGTERM 15
#define SIGCHLD 17
#define SIGCONT 18
#define SIGSTOP 19
#define SIGTSTP 20
#define SIGTTIN 21
#define SIGTTOU 22
#define SIGURG 23
#define SIGXCPU 24
#define SIGXFSZ 25
#define SIGVTALRM 26
#define SIGPROF 27
#define SIGWINCH 28
#define SIGIO 29
#define SIGPWR 30
#define SIGSYS 31
#define SIGRTMIN 34
#define SIGRTMAX 64
typedef struct { uint64_t v; } sigset_t; typedef void (*sighandler_t)(int); union sigval { int sival_int; void *sival_ptr; };
#define SIG_DFL ((sighandler_t)0)
#define SIG_IGN ((sighandler_t)1)
#define SIG_ERR ((sighandler_t)-1)
#define SIG_BLOCK 0
#define SIG_UNBLOCK 1
#define SIG_SETMASK 2
#define SA_SIGINFO 4
#define SA_ONSTACK 0x08000000
#define SA_RESTART 0x10000000
#define SS_DISABLE 2
#define SIGSTKSZ 8192
#define SI_USER 0
#define SI_TKILL (-6)
#define CLD_EXITED 1
#define CLD_KILLED 2
#define CLD_DUMPED 3
#define CLD_STOPPED 5
#define CLD_CONTINUED 6
typedef struct { int si_signo, si_errno, si_code, si_pid, si_uid, si_status; void *si_addr; union sigval si_value; } siginfo_t; typedef struct { void *ss_sp; int ss_flags; size_t ss_size; } stack_t;
struct sigaction { union { sighandler_t sa_handler; void (*sa_sigaction)(int, siginfo_t *, void *); }; sigset_t sa_mask; int sa_flags; };
enum { REG_R8, REG_R9, REG_R10, REG_R11, REG_R12, REG_R13, REG_R14, REG_R15, REG_RDI, REG_RSI, REG_RBP, REG_RBX, REG_RDX, REG_RAX, REG_RCX, REG_RSP, REG_RIP, REG_EFL }; typedef struct { struct { long long gregs[23]; } uc_mcontext; sigset_t uc_sigmask; } ucontext_t;
P_BEGIN
sighandler_t posix_signal(int s, sighandler_t f); int posix_raise(int s); int sigaction(int s, const struct sigaction *a, struct sigaction *o); int sigaltstack(const stack_t *a, stack_t *o); int kill(int p, int s); int sigemptyset(sigset_t *s); int sigfillset(sigset_t *s); int sigaddset(sigset_t *s, int n); int sigdelset(sigset_t *s, int n); int sigismember(const sigset_t *s, int n);
int posix_sigmask(int how, const sigset_t *a, sigset_t *o); int sigprocmask(int how, const sigset_t *a, sigset_t *o); int sigpending(sigset_t *s); int sigsuspend(const sigset_t *s); int sigwait(const sigset_t *s, int *n); int waitid(int t, int p, siginfo_t *i, int fl);
P_END
#define signal posix_signal
#define raise posix_raise
#define pthread_sigmask posix_sigmask

// ---- waiting for several files
struct pollfd { int fd; short events, revents; };
#define POLLIN 1
#define POLLPRI 2
#define POLLOUT 4
#define POLLERR 8
#define POLLHUP 16
#define POLLNVAL 32
#define POLLRDHUP 0x2000
#define EPOLLIN 1u
#define EPOLLOUT 4u
#define EPOLLERR 8u
#define EPOLLHUP 16u
#define EPOLLRDHUP 0x2000u
#define EPOLLONESHOT (1u << 30)
#define EPOLLET (1u << 31)
#define EPOLL_CLOEXEC 02000000
#define EPOLL_CTL_ADD 1
#define EPOLL_CTL_DEL 2
#define EPOLL_CTL_MOD 3
#define EFD_CLOEXEC 02000000
#define EFD_NONBLOCK 04000
typedef union { void *ptr; int fd; uint32_t u32; uint64_t u64; } epoll_data_t; struct epoll_event { uint32_t events; epoll_data_t data; };
#define FD_SETSIZE 1024
typedef struct { uint64_t fds_bits[FD_SETSIZE / 64]; } fd_set;
#define FD_ZERO(s) memset((s), 0, sizeof(fd_set))
#define FD_SET(f, s) ((s)->fds_bits[(f) / 64] |= 1ull << (f) % 64)
#define FD_CLR(f, s) ((s)->fds_bits[(f) / 64] &= ~(1ull << (f) % 64))
#define FD_ISSET(f, s) ((s)->fds_bits[(f) / 64] >> (f) % 64 & 1)
struct timeval; 
P_BEGIN
int poll(struct pollfd *p, nfds_t n, int ms); int select(int n, fd_set *r, fd_set *w, fd_set *e, struct timeval *t); int pselect(int n, fd_set *r, fd_set *w, fd_set *e, const struct timespec *t, const sigset_t *m); int eventfd(unsigned v, int fl); int epoll_create1(int fl); int epoll_ctl(int e, int op, int fd, struct epoll_event *v); int epoll_wait(int e, struct epoll_event *v, int n, int ms);
ssize_t process_vm_readv(int p, const struct iovec *l, unsigned long long ln, const struct iovec *r, unsigned long long rn, unsigned long long fl); ssize_t process_vm_writev(int p, const struct iovec *l, unsigned long long ln, const struct iovec *r, unsigned long long rn, unsigned long long fl);
P_END

// ---- the network
#define AF_UNSPEC 0
#define AF_UNIX 1
#define AF_INET 2
#define AF_INET6 10
#define AF_NETLINK 16
#define AF_PACKET 17
#define SOCK_STREAM 1
#define SOCK_DGRAM 2
#define SOCK_RAW 3
#define SOCK_SEQPACKET 5
#define SOCK_NONBLOCK 04000
#define SOCK_CLOEXEC 02000000
#define SOL_SOCKET 1
#define SOL_PACKET 263
#define SO_REUSEADDR 2
#define SO_TYPE 3
#define SO_ERROR 4
#define SO_BROADCAST 6
#define SO_SNDBUF 7
#define SO_RCVBUF 8
#define SO_KEEPALIVE 9
#define SO_OOBINLINE 10
#define SO_PRIORITY 12
#define SO_LINGER 13
#define SO_REUSEPORT 15
#define SO_PASSCRED 16
#define SO_PEERCRED 17
#define SO_RCVTIMEO 20
#define SO_SNDTIMEO 21
#define SO_ATTACH_FILTER 26
#define SO_DETACH_FILTER 27
#define SO_ACCEPTCONN 30
#define SO_PROTOCOL 38
#define SO_DOMAIN 39
#define SO_COOKIE 57
#define SO_BINDTOIFINDEX 62
#define MSG_OOB 1
#define MSG_PEEK 2
#define MSG_CTRUNC 8
#define MSG_TRUNC 0x20
#define MSG_DONTWAIT 0x40
#define MSG_WAITALL 0x100
#define MSG_NOSIGNAL 0x4000
#define MSG_CMSG_CLOEXEC 0x40000000
#define SCM_RIGHTS 1
#define SHUT_RD 0
#define SHUT_WR 1
#define SHUT_RDWR 2
#define IPPROTO_IP 0
#define IPPROTO_ICMP 1
#define IPPROTO_TCP 6
#define IPPROTO_UDP 17
#define IPPROTO_IPV6 41
#define IPPROTO_ICMPV6 58
#define IP_TOS 1
#define IP_TTL 2
#define IP_PKTINFO 8
#define IPV6_UNICAST_HOPS 16
#define IPV6_V6ONLY 26
#define IPV6_RECVPKTINFO 49
#define IPV6_PKTINFO 50
#define TCP_NODELAY 1
#define TCP_MAXSEG 2
#define TCP_KEEPIDLE 4
#define TCP_KEEPINTVL 5
#define TCP_KEEPCNT 6
#define TCP_INFO 11
#define TCP_USER_TIMEOUT 18
#define TCP_FASTOPEN 23
#define TCP_FASTOPEN_CONNECT 30
#define TCP_NOTSENT_LOWAT 25
enum { TCP_ESTABLISHED = 1, TCP_SYN_SENT, TCP_SYN_RECV, TCP_FIN_WAIT1, TCP_FIN_WAIT2, TCP_TIME_WAIT, TCP_CLOSE, TCP_CLOSE_WAIT, TCP_LAST_ACK, TCP_LISTEN, TCP_CLOSING };
#define INADDR_ANY 0u
#define INADDR_LOOPBACK 0x7f000001u
#define INET_ADDRSTRLEN 16
#define INET6_ADDRSTRLEN 46
#define IFNAMSIZ 16
#define IF_NAMESIZE 16
#define IFF_UP 1
#define IFF_LOOPBACK 8
#define IFF_RUNNING 0x40
#define SIOCGIFFLAGS 0x8913
#define SIOCSIFFLAGS 0x8914
#define SIOCGIFADDR 0x8915
#define SIOCGIFMTU 0x8921
#define SIOCGIFHWADDR 0x8927
#define FIONREAD 0x541b
#define FIONBIO 0x5421
#define TIOCGWINSZ 0x5413
#define ETH_P_ALL 3
#define ETH_P_IP 0x800
#define PACKET_IGNORE_OUTGOING 23
struct winsize { unsigned short ws_row, ws_col, ws_xpixel, ws_ypixel; }; struct sockaddr { sa_family_t sa_family; char sa_data[14]; }; struct sockaddr_storage { sa_family_t ss_family; char pad[622]; unsigned long long align; };/* larger than Linux's: paths are long here */ struct in_addr { in_addr_t s_addr; };
struct in6_addr { union { uint8_t s6_addr[16]; uint16_t s6_addr16[8]; uint32_t s6_addr32[4]; }; }; struct sockaddr_in { sa_family_t sin_family; in_port_t sin_port; struct in_addr sin_addr; char sin_zero[8]; }; struct sockaddr_in6 { sa_family_t sin6_family; in_port_t sin6_port; uint32_t sin6_flowinfo; struct in6_addr sin6_addr; uint32_t sin6_scope_id; };
struct sockaddr_un { sa_family_t sun_family; char sun_path[600]; }; struct sockaddr_ll { unsigned short sll_family, sll_protocol; int sll_ifindex; unsigned short sll_hatype; unsigned char sll_pkttype, sll_halen, sll_addr[8]; }; struct in_pktinfo { int ipi_ifindex; struct in_addr ipi_spec_dst, ipi_addr; }; struct in6_pktinfo { struct in6_addr ipi6_addr; int ipi6_ifindex; };
struct msghdr { void *msg_name; socklen_t msg_namelen; struct iovec *msg_iov; size_t msg_iovlen; void *msg_control; size_t msg_controllen; int msg_flags; }; struct cmsghdr { size_t cmsg_len; int cmsg_level, cmsg_type; }; struct ucred { int pid; uid_t uid; gid_t gid; }; struct linger { int l_onoff, l_linger; };
#define CMSG_ALIGN(n) (((n) + 7) & ~7ull)
#define CMSG_LEN(n) (sizeof(struct cmsghdr) + (n))
#define CMSG_SPACE(n) (sizeof(struct cmsghdr) + CMSG_ALIGN(n))
#define CMSG_DATA(c) ((unsigned char *)((struct cmsghdr *)(c) + 1))
#define CMSG_FIRSTHDR(m) ((m)->msg_controllen >= sizeof(struct cmsghdr) ? (struct cmsghdr *)(m)->msg_control : (struct cmsghdr *)0)
#define CMSG_NXTHDR(m, c) ((char *)(c) + CMSG_ALIGN((c)->cmsg_len) + sizeof(struct cmsghdr) > (char *)(m)->msg_control + (m)->msg_controllen ? (struct cmsghdr *)0 : (struct cmsghdr *)((char *)(c) + CMSG_ALIGN((c)->cmsg_len)))
struct ifreq { char ifr_name[IFNAMSIZ]; union { struct sockaddr ifr_addr, ifr_netmask, ifr_hwaddr, ifr_broadaddr; short ifr_flags; int ifr_ifindex, ifr_mtu; char pad[24]; }; }; struct ifaddrs { struct ifaddrs *ifa_next; char *ifa_name; unsigned ifa_flags; struct sockaddr *ifa_addr, *ifa_netmask, *ifa_dstaddr; void *ifa_data; };
struct tcp_info { uint8_t tcpi_state, tcpi_ca_state, tcpi_retransmits, tcpi_probes, tcpi_backoff, tcpi_options, tcpi_wscale, tcpi_flags; uint32_t tcpi_rto, tcpi_ato, tcpi_snd_mss, tcpi_rcv_mss, tcpi_unacked, tcpi_sacked, tcpi_lost, tcpi_retrans, tcpi_fackets, tcpi_last_data_sent, tcpi_last_ack_sent, tcpi_last_data_recv, tcpi_last_ack_recv, tcpi_pmtu, tcpi_rcv_ssthresh, tcpi_rtt, tcpi_rttvar, tcpi_snd_ssthresh, tcpi_snd_cwnd, tcpi_advmss, tcpi_reordering, tcpi_rcv_rtt, tcpi_rcv_space, tcpi_total_retrans; uint64_t tcpi_pacing_rate, tcpi_max_pacing_rate, tcpi_bytes_acked, tcpi_bytes_received; uint32_t tcpi_segs_out, tcpi_segs_in; };
struct sock_filter { uint16_t code; uint8_t jt, jf; uint32_t k; }; struct sock_fprog { unsigned short len; struct sock_filter *filter; }; struct ethhdr { uint8_t h_dest[6], h_source[6]; uint16_t h_proto; };
#ifdef __cplusplus
static inline constexpr uint16_t htons(uint16_t v) { return __builtin_bswap16(v); } static inline constexpr uint16_t ntohs(uint16_t v) { return __builtin_bswap16(v); } static inline constexpr uint32_t htonl(uint32_t v) { return __builtin_bswap32(v); } static inline constexpr uint32_t ntohl(uint32_t v) { return __builtin_bswap32(v); }
static constexpr in6_addr in6addr_any{}, in6addr_loopback{{{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1}}};
#endif
P_BEGIN
int socket(int f, int t, int p); int socketpair(int f, int t, int p, int *s); int bind(int s, const struct sockaddr *a, socklen_t n); int listen(int s, int n); int accept(int s, struct sockaddr *a, socklen_t *n); int accept4(int s, struct sockaddr *a, socklen_t *n, int fl); int connect(int s, const struct sockaddr *a, socklen_t n); int shutdown(int s, int how); int getsockname(int s, struct sockaddr *a, socklen_t *n); int getpeername(int s, struct sockaddr *a, socklen_t *n); int getsockopt(int s, int l, int o, void *v, socklen_t *n); int setsockopt(int s, int l, int o, const void *v, socklen_t n);
ssize_t send(int s, const void *p, size_t n, int fl); ssize_t recv(int s, void *p, size_t n, int fl); ssize_t sendto(int s, const void *p, size_t n, int fl, const struct sockaddr *a, socklen_t z); ssize_t recvfrom(int s, void *p, size_t n, int fl, struct sockaddr *a, socklen_t *z); ssize_t sendmsg(int s, const struct msghdr *m, int fl); ssize_t recvmsg(int s, struct msghdr *m, int fl);
int getifaddrs(struct ifaddrs **o); void freeifaddrs(struct ifaddrs *i); unsigned if_nametoindex(const char *n); char *if_indextoname(unsigned i, char *n); const char *inet_ntop(int f, const void *a, char *b, socklen_t n); int inet_pton(int f, const char *s, void *a); in_addr_t inet_addr(const char *s);
P_END

// ---- libraries, starting programs, processors
#define RTLD_LAZY 1
#define RTLD_NOW 2
#define RTLD_LOCAL 0
#define RTLD_GLOBAL 0x100
#define RTLD_NEXT ((void *)-1)
#define POSIX_SPAWN_SETSIGMASK 8
#define POSIX_SPAWN_SETSID 128
typedef struct { const char *dli_fname; void *dli_fbase; const char *dli_sname; void *dli_saddr; } Dl_info; typedef struct { int flags; sigset_t mask; } posix_spawnattr_t; typedef struct { int n; } posix_spawn_file_actions_t; typedef struct { uint64_t v[16]; } cpu_set_t;
#define CPU_SETSIZE 1024
#define CPU_ZERO(s) memset((s), 0, sizeof(cpu_set_t))
#define CPU_SET(c, s) ((s)->v[(c) / 64] |= 1ull << (c) % 64)
#define CPU_ISSET(c, s) ((s)->v[(c) / 64] >> (c) % 64 & 1)
#define CPU_COUNT(s) (__builtin_popcountll((s)->v[0]) + __builtin_popcountll((s)->v[1]))
P_BEGIN
void *dlopen(const char *n, int fl); void *dlsym(void *l, const char *n); char *dlerror(void); int dlclose(void *l); int dladdr(const void *a, Dl_info *i); int posix_spawn(int *p, const char *f, const posix_spawn_file_actions_t *x, const posix_spawnattr_t *a, char *const *v, char *const *e); int posix_spawnattr_init(posix_spawnattr_t *a); int posix_spawnattr_setflags(posix_spawnattr_t *a, short f); int posix_spawnattr_setsigmask(posix_spawnattr_t *a, const sigset_t *m); int posix_spawnattr_destroy(posix_spawnattr_t *a);
int posix_setaffinity(int p, size_t n, const cpu_set_t *s); int posix_getaffinity(int p, size_t n, cpu_set_t *s);
P_END
#ifdef __cplusplus
// A program to start: what it will have open, changed step by step as posix_spawn's file actions do in the child, then started. Each step: 0, or -1 and errno.
struct Plan { struct In; In *in; int group = 0; bool group_new = false, session = false, first = false; Plan(); ~Plan(); Plan(const Plan &) = delete; int open(int fd, const char *path, int flags, int mode); int close(int fd); int dup2(int fd, int to); int chdir(const char *path); int fchdir(int fd); void close_on_exec();
    int start(char *const *argv, char *const *envp, bool exec); };                             // this program again with other arguments: its process number. exec: in place of this one, comes back only if that failed
#endif
#define sched_setaffinity posix_setaffinity
#define sched_getaffinity posix_getaffinity
