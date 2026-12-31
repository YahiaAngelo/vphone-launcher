// What the sources in this folder share. Windows' headers come first: linux.h then puts Linux's names over them.
#pragma once
#define NO_OLDNAMES 1
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define NOGDI
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#undef NTDDI_VERSION
#define NTDDI_VERSION 0x0A00000C
#include <windows.h>
#include <winioctl.h>
#include <algorithm>
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#ifndef FILE_RENAME_FLAG_IGNORE_READONLY_ATTRIBUTE
#define FILE_RENAME_FLAG_IGNORE_READONLY_ATTRIBUTE 0x40
#endif
#include "posix.h"
using u8 = uint8_t; using u16 = uint16_t; using u32 = uint32_t; using u64 = uint64_t; using i64 = int64_t; using W = std::wstring; using S = std::string;
int win_errno(DWORD e = GetLastError());                                                     // Windows' error as errno
inline int bad(int e) { errno = e; return -1; } inline int bad_win() { return bad(win_errno()); }
// An open file: several numbers may mean the same one. Windows' own position is not used, since reading at a place moves it.
void inet_close(HANDLE h);
struct File; using FileP = std::shared_ptr<File>;
struct File { enum Kind { DISK, DIR, CONSOLE, PIPE, EVENT, EMPTY, RANDOM, PLACE, SOCK, LISTEN, EPOLL, PROCESS, INET, FIFO } kind; HANDLE h = INVALID_HANDLE_VALUE; int fl = 0; S path; std::mutex mu; i64 pos = 0; std::vector<struct dirent> list; bool listed = false; HANDLE h2 = nullptr; std::atomic<u64> count{0};
    int fam = 0, type = 0, prio = 0; u32 left = 0; bool eof = false, shut = false; S name, peer; std::mutex in; std::vector<HANDLE> more; std::vector<FileP> came; std::shared_ptr<struct Epoll> ep; int err = 0, rto = 0, sto = 0, tell = 0; std::vector<S> packets; HANDLE alt = INVALID_HANDLE_VALUE; u64 since = 0; u32 other = 0; u16 port = 0;   // alt..port: a connection over IPv6 that is being made, see race() in inet.cpp.
    // sockets: left: of the message being read; more: a listener's waiting ends; came: files that arrived with it. count of a process: its number
    std::atomic<struct Ring *> ring{nullptr};    // of a pipe with a name
    ~File() { if (ring) UnmapViewOfFile((void *)ring.load()); if (alt != INVALID_HANDLE_VALUE) inet_close(alt); if (h != INVALID_HANDLE_VALUE) { if (kind == INET) inet_close(h); else CloseHandle(h); } if (h2) CloseHandle(h2); for (HANDLE x : more) CloseHandle(x); } };
FileP file_of(int fd); int file_put(FileP f, bool cloexec, int least = 0);                      // null and EBADF; the lowest free number
extern bool (*posix_reachable)(uint64_t at, uint64_t size);                                    // os_reachable (src/os.h), if the engine is there: before Windows is given an address of the program's
inline bool os_ready(const void *p, size_t n) { return !posix_reachable || posix_reachable((u64)p, n); }
W win_path(const S &p); S full_path(int dir, const char *p);                                   // full: from /, without . and ..
void posix_deliver(int sig); [[noreturn]] void posix_end(DWORD code); [[noreturn]] void posix_end_by(int sig); void posix_stop();
#include <map>
std::map<int, std::pair<FileP, bool>> files_all();                                            // every open number: the file, and whether an exec closes it
#include <functional>
S file_note(File &f, const std::function<u64(HANDLE)> &give); FileP file_noted(const char *t, const std::function<HANDLE(u64)> &take);      // a file in words, for another process; handles as they are named there
void posix_file_id(File &f); int posix_lock(File &f, int set, int &kind, u64 &from, u64 &to, int &who, bool test);   // spawn.cpp: file locks
// inet.cpp: sockets of the kind INET (left: their state; name, peer: addresses as the phone sees them; packets: of a packet socket)
int inet_socket(int fam, int t, int proto); int inet_bind(File &f, const struct sockaddr *a, socklen_t n); int inet_listen(File &f, int n); int inet_accept(File &f, struct sockaddr *a, socklen_t *n, int fl); int inet_connect(File &f, const struct sockaddr *a, socklen_t n); int inet_shutdown(File &f, int how); int inet_name(File &f, struct sockaddr *a, socklen_t *n, bool peer);
i64 inet_send(File &f, const struct iovec *v, size_t vn, int fl, const struct sockaddr *a, socklen_t an); struct End; i64 inet_recv(File &f, const struct iovec *v, size_t vn, int fl, struct sockaddr *a, socklen_t *an, int *flags, End *from); i64 inet_recvmsg(File &f, struct msghdr *m, int fl); int inet_getopt(File &f, int l, int o, void *v, socklen_t *n); int inet_setopt(File &f, int l, int o, const void *p, socklen_t n); int inet_ioctl(File &f, unsigned long what, void *v);
short inet_ready(File &f, short want); HANDLE inet_bell(File &f, bool out, int &ms); HANDLE posix_root();
FileP file_new(File::Kind k, HANDLE h, int fl, S path = "");
short posix_ready(File &f, short want); bool posix_ended(File &f); int posix_pidfd(int pid); int posix_pidfd_getfd(int pidfd, int fd); u32 posix_win(int pid); int posix_pid(u32 win); HANDLE posix_root(); void posix_publish(int fd, FileP f);   // POLLIN and so on; Windows' process numbers; the first process, which keeps handles that are on their way
i64 pipe_io(File &f, void *p, size_t n, bool out); int pipe_pair(HANDLE &r, HANDLE &w, bool messages); bool pipe_wait(HANDLE h, int ms); i64 sock_io(File &f, void *p, size_t n, int flags, bool out);   // pipe_wait: until there is something to read; false: EINTR
FileP fifo_open(const S &p, const S &name, int fl); i64 fifo_io(File &f, void *p, size_t n, bool out); u32 fifo_has(File &f);      // a pipe with a name (mkfifo)
void posix_wrote();                                                                           // into a pipe, by this process
void posix_closed(const FileP &f);                                                            // a number of it was closed
bool posix_proc(const S &p, S &text);                                                         // what a file of /proc says
// Waits with an exact end. Windows' counter of milliseconds (GetTickCount64) moves in steps of 15.6, which made iOS's display tick unevenly
i64 posix_now();                                    // nanoseconds
DWORD posix_wait_till(HANDLE h, i64 end);           // WAIT_OBJECT_0, WAIT_TIMEOUT or WAIT_IO_COMPLETION: a signal came
