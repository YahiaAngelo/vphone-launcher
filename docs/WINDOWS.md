# The Windows port

The program runs on Windows 11 (x86-64), native, without WSL or a virtual machine at run time, from one code base with Linux. How to start it is in the [README](INSTALL.md#windows). This page is the port's notebook: the first plan, what was measured, what is done and what is open. Where the table's Windows column differs from what follows it, the later text is right. Read `docs/HOW-IT-WORKS.md` and `docs/DEVELOPING.md` first.

## What the engine leans on

The engine is about 3,500 (long) lines of C++ in `src/`. Guest addresses are host addresses, and every iPhone program is an operating system process of its own.

| On Linux | Where | On Windows, to look into |
|---|---|---|
| Fixed addresses: programs at 0x100000000, Apple's shared cache from 0x180000000, one region that all programs share (`kShared`), all with `MAP_FIXED` | `main.cpp`, `mem.cpp`, `ipc.cpp` | `VirtualAlloc2` and `MapViewOfFile3` with placeholders. iOS pages are 16K, Windows places views on 64K borders: first prove that 16K pieces of files can be placed, privately writable and shared. Reserve the ranges before any DLL or heap lands there |
| Futexes in memory that several processes share: about 40 places, under every lock, Mach message and event | `ipc.*`, `kq.cpp`, `threads.cpp`, `mach.cpp`, `gfx.cpp`, `gpu*.cpp` | **The hardest point.** `WaitOnAddress` works inside one process only. Put wait and wake behind one small interface first, then measure candidates (keyed events, named events or semaphores by address) |
| Signals: a fault is an iOS exception, and one thread interrupts another | `main.cpp`, `proc.cpp`, `kq.cpp` | Vectored exception handling; `SuspendThread` or special user APCs |
| `execve` of itself for a new program, process groups, exit codes, pid namespaces | `proc.cpp`, `main.cpp` | `CreateProcess` with handed-down handles, job objects, an own table of process numbers |
| Reading and writing another program's memory | `mach.cpp`, `debug.cpp` | `ReadProcessMemory`, `WriteProcessMemory` |
| epoll, eventfd, pidfd | `kq.cpp`, `gpuhost.cpp` | Completion ports or one waiting thread; note that `kq.cpp` answers iOS's kqueue |
| `/proc/self/maps` and others | several | `VirtualQueryEx`, process functions |
| A POSIX file system | `files.cpp`, `kern.cpp` | iOS needs upper and lower case kept apart, symbolic links, owners and modes, extended attributes, deleting open files. NTFS can do most (case per folder, POSIX delete); the rest needs a side table |
| Private copies of files | `FICLONE` in `kern.cpp`, `clone()` in `ios` | ReFS/Dev Drive block cloning; otherwise plain copies |
| Network through `passt` in a namespace | `net.cpp`, `netpath.cpp` | Winsock directly |
| The app and the tools read `/proc`, cgroups and Unix sockets, and run `ps`-like tools | `ios`, `app/src/phone.cpp` | Windows has Unix sockets for C; Python on Windows may not offer them |
| Setup: bash, FUSE (`apfs-fuse`, `aeafs`) | `firmware/` | `apfs-fuse`'s library can be read without mounting. vphone-windows has an own reader and writer |

Portable already, in the main: the translator (dynarmic has a Windows back end; our changes are in `dynarmic.patch`), the answers to Mach, IOKit and the GPU driver, reims-vgpu and metal2vulkan (Vulkan; both have been
made to work on Windows by vphone-windows), and the app's QML. The translation image (`src/aot.cpp`) assumes that `iosrun` lies at the same address every time: address randomisation has to be off for it.

## What was measured

On one PC: Windows 11 26H2 (build 26300), i7-14700K, 64 GB. `tools/windows/build.sh` fetches the tools (llvm-mingw's clang and lld, CMake, Ninja; no administrator rights) and builds and tests dynarmic; with `probes` it runs the three programs behind this list.

**dynarmic** at the version of `build.sh`: its Windows back end had stopped compiling, because the fork calls Linux directly in some 60 places. `src/windows/posix` answers those calls, `dynarmic.windows.patch` has the rest. All 115
tests pass. The fork's 32-bit front end is broken on every system and is left out, as in our own build. Not covered yet: faults inside translated code of the engine, `tests/A64/x86sim_diff`.

**The shared translation image** (`src/aot.cpp`) works on Windows too. The place for translated code is held as a placeholder at the address that Linux uses, and the image's file takes the place of its first part (`posix_code_place` and `code_file` in `src/windows/posix/posix.cpp`). Windows would count a view that may be written as promised memory, 400 MB in each program; so the image can only be read and run, and 64 KB of it become a program's own at its first write there. `image()` in `tools/windows/ios.py` does what `aot.sh` does: start a phone with `IOSRUN_TRAIN=folder`, use the usual apps, then make the list and the image from the notes (3.4 million blocks, 36 s). `ios start` makes the image anew when the engine is another one. No address of a Windows library is in the image, so it should stay good after a restart of Windows; that restart itself is not tested yet.

Measured on an i7-14700K, the same phone and the same movements (three apps opened, lists and home screen moved), one run each, without and with the image: start 70 s and 31 s; the programs' own memory in RAM 11.7 GB (343 programs) and 4.1 GB (332); gaps between two pictures over 25 ms 174 and 33, over 50 ms 132 and 14. The shared region comes on top, about 1 GB. A steady drag in Settings gives 116 to 123 pictures a second, 110 to 120 before. `ios devices` and the app now show what is in RAM and no longer what Windows has only reserved.

**Halting and exact time.** Two things made the phone slower than on Linux. A program that iOS suspends was halted only in one thread, so a hundred suspended programs went on working; now Windows halts the whole program (`stop` in `spawn.cpp`), but never while it holds a lock that others share: at rest the programs use 0.2 cores instead of 5. And waits for files with an end (`epoll_wait`, `poll`) measured it with a counter that moves every 15.6 ms, so iOS's display ticked late: now they are right to about a millisecond, and animations come every 8.5 ms instead of every 15 (half of the gaps are shorter). `posixtest` checks both.
`dynarmic.patch` also mends a mistake of the fork, on every system: `FRINT*` of a NaN, when the registers are full, lost the value of an unrelated register (`FPTwoOp` in `emit_x64_floating_point.cpp`). A test for it is in the patch; it fails on Linux and Windows without the change.

**Places in memory.** 16K pieces work, at any 16K (even 4K) address and file offset: `VirtualAlloc2` with a placeholder, `VirtualFree` to cut it, `MapViewOfFile3` to fill it. Microsoft's documentation says so too: the 64K rule does not hold for placeholders.

- Private writable copies (`PAGE_WRITECOPY`), shared pieces between processes, and changes of protection behave as on Linux. A piece costs about 2 us to place and 1 us to take away.
- The addresses are not free by themselves: in 7 of 100 starts Windows had put the stack or its own tables of the new program between 0x100000000 and 0x1000000000, before the program's first instruction and before its parent can reserve
  anything. Linked with `--disable-high-entropy-va` this happened in none of 3000 starts, and in none of 3000 with a fixed address for the program itself (`--disable-dynamicbase --image-base=0x6f0000000000`), which `aot.cpp` wants anyway.
- A replacement takes two steps, and another thread can look into the hole between them. A fault handler that waits and tries again hides it (tested). System calls that are given such an address fail instead: they do not reach the handler.
- Ordinary memory can be cut anywhere. A view of a file cannot: around a hole it has to be placed again, and the pages that were written copied. Windows tells which ones those are.
- A view ends where the file ends; the rest of its last 16K is ordinary memory.
- Windows counts memory when it is promised, not when it is used. `MAP_NORESERVE` has no equal: the 16 GB region is reserved (counts nothing) and gets its memory in pieces (about 1.3 us for 64K).
- A mapped file can be deleted the POSIX way, but not shortened.

**Waiting.** Round trip between two programs, in microseconds:

| | two processes | two threads |
|---|---|---|
| `WaitOnAddress` | does not work | 0.3 |
| Keyed events, `NtAlertThreadByThreadId` | do not work | 5, 3 to 5 |
| Inherited events, semaphores | 4 to 5 | 4 to 5 |
| A list of waiters in shared memory, one event for each thread | 4 to 5 | 5 |
| The same, looking at the value for a moment before sleeping | 0.07 | 0.07 |

The list is the choice. A wake when nobody waits, the most frequent case, costs 5 ns and no system call. The first version hung when a process was killed at the wrong moment; so a waiter's entry says whether it was woken and the event only makes it look, and
the list of a dead process is made anew. That passed 5 runs with 960000 locked steps by 24 threads in 4 processes, and with 150 processes killed in the middle of it. Limits of a wait are 15 ms coarse unless a high-resolution timer waits beside the event (2 ms took 2.3 ms).

## The platform layer (a proposal)

`src/os.h` names what the engine needs, `src/os_linux.cpp` and `src/os_windows.cpp` do it; no Linux or Windows header in any other file at the end. On Linux each function is the call that stands there today.

| Part | Functions, roughly | Windows |
|---|---|---|
| Memory | `os_map` (nothing, a file, the shared region; may replace or not), `os_unmap`, `os_protect`, `os_forget`, `os_query` | A table of the pieces in each process, under one lock; holes hidden by the fault handler; large ranges get memory at first touch |
| Memory for a system call | `os_reachable(address, size)` before Windows gets a guest address | Touches it first. Linux: nothing |
| Waiting | `os_wait(address, value, limit)`, `os_wake(address, n)`, `os_break_wait(thread)` for signals | The list above, for all waits of the phone. The shared region's lock is built on it |
| Processes | `os_spawn`, `os_become` (exec), `os_kill`, `os_on_exit`, `os_read`, `os_write` | Always our own `CreateProcess`, which hands down the events. The phone's process numbers come from the shared region, so that exec can be a new Windows process with the old number. Who sees a process end clears its waits |
| Faults and interruptions | `os_on_fault`, `os_interrupt(thread)` | Vectored handler; `SuspendThread` and a changed context, only while the thread is in translated code |
| Files | `os_open`, `os_stat`, names, owners, links | Folders with case kept apart, POSIX delete; owners, modes and attributes in a stream beside the file. To be tested on its own first |

The order: waiting first (the smallest and best separated: `ipc.cpp` already has `futex_wait` and `futex_wake`), then memory, then what the first program needs of faults and files, then processes.

Done: waiting and the shared region's lock (`src/os.h`, both systems). `tools/checks/ostest.cpp` tests them alike on both, without a phone: `tools/windows/build.sh os`, and `tools/windows/linuxcheck.sh`, which also builds the Linux
engine and dynarmic's tests in WSL (for development only). A phone has not been started on Linux with it yet. Still direct: the futex calls of the app (`app/src/phone.cpp`) and of `tools/view`. Two differences remain on Windows: a signal does not end
a wait yet (`EINTR`), and a killed holder of the shared lock is noticed by its process number, which Windows may have given to another program in the meantime (whoever sees a process end has to free the lock as well).

Done: memory (`os_map` and the functions after it). `tools/checks/memtest.cpp` makes thousands of random changes on both systems and compares every page with a model. How Windows does it stands in `src/os_windows.cpp`; what is
different from Linux there: ordinary memory is promised at the first touch, in chunks of 64K, so a system call must be given its addresses through `os_reachable` (the engine's own calls do not do that yet); a hole in a private view of a
file copies the written parts, 64K at a time; memory of the shared region that is given back is emptied but stays with the region, since Windows cannot take back a part of a section. Pieces of the region that are mapped elsewhere are promised
whole if they are small or a view of our own; the pages of a shared one of 4 MB or more come at the first touch. Not tested: the region joined from a second process, very many pieces, and memory running out. The debugger asks `os_maps` what lies where. Still direct: the crash report's look at memory.

On Linux the engine with both parts runs real iPhone programs of iOS 26.6.2 (`df`, `vm_stat` and others, in WSL), with the same output as before the change; no whole phone was started with it yet. For the port a small part of a system is enough:
`bin`, `sbin`, `etc`, `usr/bin`, `usr/lib`, `usr/libexec` and the library cache, 5.3 GB, read out of the .ipsw with `aeafs` and `apfsfuse` in WSL. The smallest program, `/usr/bin/truncate` without arguments, prints its usage after some 1000
calls of about 45 kinds: files (`open`, `openat`, `stat`, `fcntl`, `pread`, `getattrlist`), memory, `sysctl`, a few Mach calls, no other process.

Done: files, and the first iPhone programs on Windows. Unlike the table above says, the engine keeps Linux's file calls, and `src/windows/posix` answers them (so nothing changes on Linux): `linux.h` has the names with Linux's numbers, `files.cpp` its own table
of open files on NTFS, `process.cpp` text, signals and faults, `missing.cpp` what is not there yet (`IOSRUN_MISSING=1` says what a program asked for). Paths are `/c/Users/...`. Attributes and unusual rights are streams of a file, links are
those of WSL. `tools/checks/posixtest.cpp` checks these calls alike on both systems. `tools/windows/build.sh engine` makes `build/win/iosrun.exe`; `tools/windows/programs.sh` runs 19 programs of iOS 26.6.2 from `systems/mini` and compares them with the Linux build in
WSL: 18 say the same and end alike, `ifconfig` lists what each side has. `truncate` takes 0.17 s. Three things differed and are solved: translated code has to lie high in memory, as its patches are sized for that; tagged addresses go through dynarmic's Linux fault handler; and
Windows keeps an interrupted thread's vector registers right below its stack pointer, so what a handler pushes there is pushed afterwards.

Done: processes. `src/windows/posix/spawn.cpp` has a table that all programs of a phone share: a program keeps its number there when it turns into another one (`exec`), which is a new process for Windows. Without `fork`, the engine plans what the child would do to
itself (`Plan` in `linux.h`, used in `start()` of `src/proc.cpp`); open files go along as inherited handles. Signals reach other processes through an event, and a chosen thread through Windows' `QueueUserAPC2`; they end a wait. `tools/procprobe` (for the phone, no SDK)
starts programs in the ways iOS does, and says the same on both systems, also 24 times at once.

Done: waiting for many files at once, and local sockets (`src/windows/posix/events.cpp`). Pipes and sockets are Windows' named pipes, so that Windows itself tells when the last holder of an end has gone. A socket's data
goes in messages with a small head; files go along as a description, and their handles wait with the first process of the phone, which outlives the others. A bound name is a file with the name of a mailbox in its stream `ios.socket`.
`epoll` lets Windows ring for what can be read, and looks every 5 ms for room to write. Process 1 is a program of its own; it gets the children of programs that have ended, and all end when the program that started it does.
`tools/checks/posixtest.cpp` and `tools/procprobe` (also as process 1, with `IOSRUN_INIT=1`) say the same on both systems. With the small system `/sbin/launchd` stops at its first task, on Linux too.

Done: the whole phone starts. `tools/windows/send.py` (in WSL, from the mounted images) and `tools/windows/unpack.cpp` put a complete iOS 26.6.2 on NTFS, in folders that keep upper and lower case apart (`owncase.cpp`; Windows allows that where WSL is
installed), and `tools/windows/phone.sh SECONDS` starts it: after 20 seconds 126 programs run, with 5.4 GB in use and 9.5 GB promised. The writable parts of the library cache are only to be read at first, and a chunk becomes the program's own at the first write:
else each program promises 250 MB more. A job of Windows limits the memory of the whole phone (`IOSRUN_MEMORY`, in GB; three quarters of the RAM in the scripts here): what is promised, not what is used, and at the limit Windows gives error 1455, as if the PC had no more. With 24 GB the first start ended early, and later `backboardd` did.

Windows counts all memory that is promised, used or not, and refuses more at the limit (RAM and page file). A program of the phone costs about 40 MB of it: the shared region is mapped in pieces of 64 MB when they are needed (all of it cost every program 33 MB in tables), and the translator starts with 4 MB for its code, not 16. A phone after its first start has some 300 programs and is promised about 20 GB. A request that Windows refuses is in run.log with its error number.

`tools/windows/window.sh [SECONDS [PICTURE.bmp]]` shows the phone's display in a window: the Apple logo and the bar of the first start, which iOS draws without the GPU. The mouse is a finger, the Home key the home button. The first start takes about 13 minutes, later ones two to the lock screen. `tools/windows/ask.sh` looks into the running phone: its programs (`ps`), their system log (`logs NAMES`), a program started inside it (`in NAME PROGRAM`: as a child of the phone's first process, so that it gets the shared handles), auto-lock (`autolock [SECONDS]`, off on a new phone).

Done: the GPU process. `tools/windows/build.sh gpu` makes `build/win/lib/reims_vgpu_c.dll` from the same versions of reims-vgpu and metal2vulkan as on Linux, with a Rust of its own under `third/win/rust`. `reims-vgpu.windows.patch` and
`metal2vulkan.windows.patch` hold what Windows needs: most of it is from vphone-windows' copies of both libraries (commits 25ea7b9a, 43237754, 3eedec33, 5c359d72 and 33a2d55a, 6d009457), the rest is ours: descriptors that cannot exist (`fd.rs`), so that the
Linux-only ways compile and are never taken; memory that is only reserved gets pages before a driver imports it; and `rvg_dirty_answered_by`, where the engine says which pages were written, in the place of KVM. Linux builds both libraries without the patches.
The driver of a graphics card does not wait for memory to be made at the first touch, so the engine makes what it shows the GPU ready beforehand (`map` in `gpu.cpp`). The system in `systems/full` now also has what `firmware/finish.sh` adds; the driver bundle and
the helpers were fetched with the functions of `firmware/setup.py` in WSL. Tried with a GeForce RTX 4080 SUPER only.

Done: the network. `src/windows/posix/inet.cpp` makes the one that `pasta` makes on Linux: en0 with 10.0.2.15, a router and a name server, DHCP and ARP answers, IPv4 only for the phone (but see "Safari's slow first page"), `IOSRUN_INTERNET=0` for none. What goes out is an ordinary socket of the PC's. What stays inside
uses addresses of the phone's own in 127.0.0.0/8, so that 127.0.0.1 in the phone is not the PC's. A service of the PC's that listens on every address answers there as well; so nothing is sent inside unless one of the phone's sockets is bound at exactly that address, which costs a look at Windows' table of sockets.
`tools/checks/nettest.cpp` checks the way out and that the PC's services on 127.0.0.1, ::1, 10.0.2.2 and 10.0.2.15 cannot be reached. Differences from Linux: programs of the PC can reach what listens inside the phone; a packet device hears only ARP answers; a port that a program of the PC's holds for itself alone
is taken in the phone too; a datagram socket that goes from inside to outside gets a new port. As on Linux, the PC's address in its own network is an address like any other: what the PC offers to its network, the phone reaches there.

Begun: the app. `tools/windows/build.sh app` gets Qt and builds `build/app/vphone.exe`; `ios start` starts a phone and it. What it needs of the system is in `app/src/system_linux.cpp` (moved there from `phone.cpp`, not changed) and `app/src/system_windows.cpp`. It shows and drives a phone that runs already,
drawn by the graphics card. Windows has no way to clean up after a program that ends while it sleeps in the phone's list of sleepers, so the app looks for a new picture every two milliseconds while they come, else every ten. 

Begun: the `ios` command (`ios.cmd`). What it does otherwise here is in `tools/windows/ios.py`, which it reads last: processes, the phone's sockets (`build/win/view.exe relay` goes between, as they are the engine's own), the time zone, starting and ending. A phone's folder is in `devices/`, its system in `systems/`, as on Linux.
`ios setup` works without WSL, FUSE or administrator rights: `tools/windows/setup.py` takes the place of a few functions of `firmware/setup.py`. The decryption is one header for both systems (`firmware/aea.h`; `aea_windows.h` asks bcrypt and
winhttp where Linux asks OpenSSL and curl). `tools/windows/apple.cpp` reads the image with the library of apfs-fuse, in eight programs at once, each passing its share of the files to an `unpack.exe`. iOS 26.6.2 out of the .ipsw takes 6 min 40 s
(before the folders' rights were divided among the programs too) and 23 GB. NTFS cannot share blocks, so a second iOS version costs its full size. `ios create` and `ios delete` go through `view copy` and `view erase` (`tools/windows/disk.cpp`),
which keep owners, rights and links and never follow a link. `ios run` takes an .app or .ipa: installed in 4 s, tapped, closed and removed.

`ios debug` works with an .app or .ipa, with `--attach` and with `--window`. Without Swift installed it is LLVM's own lldb, which knows no Swift: `p` and `po` take C and Objective-C only. lldb speaks to a port on 127.0.0.1, and `view relay` passes that on
to the program's socket. A running program is asked to let the debugger in with `view join`, which borrows the phone's table of processes from it. Tried with a small Objective-C app: start, step, breakpoints, a call, interrupt, end.

The app's window creates, starts, stops and deletes a phone here; its "Download" and "Use a file" buttons were not tried, only `ios setup` itself. `VPHONE_TEST=NAME` opens a second window, apart from the one that may be open.

## Project folders

`ios run` and `ios debug` of a folder with an `xtool.yml` need three things once. There is no xtool for Windows itself, so `tools/windows/project.py` does its steps, with Swift for Windows; no WSL.

How to set them up: [Developing apps](APPS.md#on-windows). They are Swift with what it needs of Microsoft, the iPhone SDK out of Xcode's `.xip` (`tools/windows/sdk.py`, 15 seconds, into `sdk/`; it is Apple's: never in this repository or a package), and xtool's OpenAppleMacros (`tools/windows/build.sh macros`, MIT), without which only code that uses `#Preview`, `@Model` or `#Predicate` does not build.

An Xcode project becomes such a folder first, in its `xtool/xcode` (`tools/xcode.py`, for both systems). What Apple's `actool` does is in `tools/car.py`, which writes `Assets.car`, and `tools/draw.py`, which draws PDF, SVG and `.icon` files. `tools/checks/Xcode` is a project with a bit of everything: `ios run tools/checks/Xcode` must print `XCODE OK`.

It links with the LLVM of `third/win`: the linker that comes with Swift for Windows refuses iOS. With Swift installed `ios debug` uses Swift's own lldb. lldb must not read more than 16 KB at once, a page of iOS: `p` failed with 64.

Tried with Xcode 27.2 and Swift 6.4.4: both `examples/`, and a project with SwiftData, `@Model`, `#Predicate`, `@Entry`, `#Preview`, a package from GitHub, a resource and a widget extension. The very first build takes a minute and a half, as Swift compiles Apple's frameworks (kept in `sdk/modules`, for all projects with the same lowest iOS version), the next project 5 to 10 s, a change 2 s. A crash is shown with functions and lines; `v`, `p` and `po` know Swift. Not tried: the widget on the home screen, binary frameworks, FoundationModels' macros.

lldb ends at a check of its own when it compiles Swift's standard library out of Apple's interface, so `ios debug` hands it what the app's build made of it (`sdk/lldb`). PerfTest `--release` here: 3089 ms in all (sieve 70, sort 713, dict 98, JSON 916, alloc 370, strings 691, mandelbrot 205 and 26).

## Still open

`BackgroundShortcutRunner` (Shortcuts) ends in the background with "object cannot be nil (key: WFLinkEntityContentPropertyUserInfoEnumMetadata)" from WorkflowKit, and
Reminders ended once in 8 openings with an exception under AppIntents; causes unknown, not compared with Linux.

A thread's own current folder (`pthread_chdir_np`, system calls 348 and 349) needs `unshare(CLONE_FS)`, which was missing here: all threads shared one, so `searchd` mixed up the files of its indexes and ended at most starts. `posixtest` checks it now.

Short waits: Windows ends a program's waits with its clock's ticks, every 15.6 ms, and the engine waits for the graphics card in steps of 20 microseconds. `usleep` and `nanosleep` use a timer of the fine kind now (half a millisecond), and every program of the phone asks for ticks of a millisecond, for the other waits.

Still open there: `/proc` (state and processor time of a process, `/proc/self/maps`), a descriptor taken out of another process is written but was never tried, the position in a file and the count of an `eventfd` are not shared
between processes, `poll` looks once a millisecond, `sigwait` and `sigsuspend` were never tried, a file in a socket whose reader never takes it stays open until the phone ends, names that differ only in case, a wait for a file lock looks again every few milliseconds and does not notice two that wait for each other, and `std::filesystem` in the engine with `/c/...` paths.
On Linux too: a signal with a handler does not cut `usleep` short in the phone, as `procprobe` shows (2e00; a real iPhone ought to say 2d00); `getppid` goes on naming a parent that has ended, where a real iPhone says 1; `csfdiagnose` with the small system now and then
ends with an exception at 0x18369530c (4 of 48 runs on Linux, 12 of 48 on Windows), cause unknown.

Not known yet: how the translation image is shared, how fast a new process is with everything in it, and what antivirus does to it.

## Tested on Linux

On December 31, 2026, after pull request 8 (apps by others, the progress bar), same PC, with new phones: iPhone 16 and iPad (A16) with 26.6.2, iPhone Duo with 27.1; the iPad and the Duo slim.

| | |
|---|---|
| Ten minutes of use | Settings, Safari with two sites and a video, Photos, VLC, Home, 11 rounds on a normal iPhone 16: no app crashed, the home screen never started again. Three background programs gave up: `ContactsCoreSpotlightExtension` six times, `BackgroundShortcutRunner` twice (once with 0.2.0 too), `fileproviderd` once |
| As in 0.2.0 | `examples/Hello`, `ios debug` with a breakpoint, `THREADS OK`, `FILES OK`, `XCODE OK`, all 8 programs of `checks.sh` |
| Against the 0.2.0 package | The same on the same phones: Settings scrolls with 117 to 119 frames a second; with Settings, Safari and Photos open 7.4 GB, a slim iPhone 16 4.8 GB (35 % less) |
| VLC | An H.264 video on all three, right colours, the right way up; its sound goes to PipeWire |
| Saber, osu! | On the iPhone 16. Saber: a new note, drawn on. osu!: its welcome 19 s after a first start, the first pages of its setup |
| Safari | Pages on all three; on the iPhone 16 an MP4 with sound, 7 s recorded from PipeWire without a gap |
| Progress bar | The first slim iPad in the app, "Hide" and back: 1 min 59 s. The first slim Duo with `ios create` |
| Intel graphics | UHD 770 of the i7-14700K, Mesa 26.3.1. iPhone 16: home screen, Safari with a video, `OPENGL OK`, VLC, Saber, osu!'s setup; Settings scrolls with 81 and 86 frames a second. iPad: Safari, VLC. Duo: Safari unfolded, VLC opens (no video played). `metalprobe` took a half that Intel rounds up for wrong, and now allows it |
| Not tried | The bar while a system is set up from Apple's download, a song in osu!, Saber and osu! on the Duo and the iPad, Linux without PipeWire |

Later that day, with the changes made on Windows (the pipes, many pages in Safari), on a new normal iPhone 16: 37 pages in Safari, one every 2 to 3 s, then ten minutes of use (Settings, Safari with two pages and an MP4 with sound, Photos, VLC, 12 rounds): no app crashed, the home screen never started again. At first the phone stopped after two minutes; what was wrong is under "Many pages in Safari" below. Settings scrolls with 118 and 119 frames a second. `FILES OK`, `THREADS OK`, `XCODE OK`, `OPENGL OK`, all 8 programs of `checks.sh`, a video with "TOP" and "BOTTOM" upright in VLC with sound, osu!'s welcome 18 s after its first start. A slim Duo and a slim iPad open eight pages in Safari. `analyticsd` (signal 11) and `BackgroundShortcutRunner` (`abort`) give up as on Windows; no harm was seen.

Wrong and changed:

- OpenGL's picture was upside down (VLC). OpenGL has the GPU turn it, by a flag that Apple's driver for virtual devices does not hand on. `AGX_GL_VIEWPORT_INVERT_CONFIG=UPPER_LEFT` (`start` in `src/proc.cpp`) makes OpenGL turn it itself. `tools/checks/OpenGL` checks it. This is for both systems: Windows had it too.
- osu! stayed black for minutes. Realm watches a pipe with `EV_CLEAR`, which tells of new bytes only, and never empties it. The engine told of the old ones again and again, thousands of times a second. On Linux such a pipe is now watched with `EPOLLET` (`src/kq.cpp`); `tools/checks/Files` checks it. Windows' `epoll` (`src/windows/posix/events.cpp`) knows `EPOLLET` for pipes since then, too.

Not new, 0.2.0 does it too: a link opened with `ios url` while a video fills the screen only closes the video; the next one opens.

### For release 0.2.0

On December 30, 2026, the slim devices, video and sound, same PC (Omarchy, i7-14700K, RTX 4080 SUPER, PipeWire), with new phones: iPhone 16 and iPad (A16) with 26.6.2, iPhone Duo with 27.1.

| | |
|---|---|
| Ten minutes of use | Settings, Safari with five sites, an app of ours, Photos, 17 rounds on an iPhone 16: no program crashed, the home screen never started again. `analyticsd` crashes three times in a phone's first start, as with 0.1.0 |
| As in 0.1.0 | `examples/Hello`, `ios debug` with a breakpoint, `THREADS OK`, `FILES OK`, `XCODE OK`, all 8 programs of `checks.sh` |
| Against 0.1.0 | Lock screen after 15 s, both. Memory with three apps opened 6.1 GB, before 5.8. Settings scrolls with 118 frames a second |
| Slim | `create --slim` (the first one took 1 min 47 s), `slim on`, `off`, `--keep photos`, each with a start; the switches in the app. Lock screen after 9 s, memory with the same apps 3.2 GB |
| Video | In Safari H.264 and HEVC (`hvc1`; Safari refuses `hev1`, as on a real iPhone), YouTube |
| Sound | `tools/checks/Sound` through PipeWire: two tones without a gap (in two of three runs the recording ended before the second tone did). YouTube 24 s without a dropout. iPad: a trailer in Safari, 30 s; it is quieter there, and steady tones are turned down to almost nothing. Duo: both tones, and the trailer while unfolded. Heard by ear on a headset, with the package: the trailer on an iPhone 16, no fault |
| The Linux package from GitHub | Checksum, installed in an empty home folder, a new iPhone 16, `examples/Hello`, sound. A phone made with 0.1.0 starts after the update with its app, and `--uninstall` leaves the phones |
| Not tried | A device used for longer with 0.1.0, a full setup from Apple's download with this version, PulseAudio without PipeWire, sound of several devices at once |

Wrong and changed: the phone was silent, as iOS's programs did not know where the computer's sound service is (`XDG_RUNTIME_DIR`, in `src/os_linux.cpp`). `tools/build.sh`, `checks.sh` and `fps.sh` had one folder written in them.

### For release 0.1.0

On December 27 and 28, 2026, same PC (Omarchy, i7-14700K, RTX 4080 SUPER), with new phones: iPhone Duo (iOS 27.1) and iPhone 16 (26.6.2). Compared with `d70a9e8` where something failed.

| | |
|---|---|
| Closing idle programs | 10 minutes of use on two phones: no app closed while in use, no restart of the home screen. Usual limit: 4.5 GB, 94 programs ended, none twice. 3 GB limit: mostly 3 GB, 4.7 at the start, 653 ended, none more than 4 times |
| Stopping threads | `THREADS OK`; breakpoint, `process interrupt`, `thread list`, `continue`, detach |
| Speed against `d70a9e8` | The same: PerfTest 2995 (old), 3047 (new), 3007 and 3064 ms (package); Settings scrolls with 115 to 119 frames a second, before 116 to 119 |
| Xcode projects | `XCODE OK`, the widget on the Home Screen, `ios debug` with a breakpoint, the same with `--release`. Ice Cubes builds unchanged and runs: its timeline with pictures, without an account |
| Files, network | `FILES OK`; Safari loads pages, `mDNSResponder` is quiet at rest |
| The app | Colours in light and dark, output of an .ipa and of a file that is none, "Change…" for the folder and back |
| Commands | `report` without name or email, `tap X Y 2`, an .ipa with a 32-bit part, an address field, the script of `docs/APPS.md` |
| The package | Checksum, install, a new device, `examples/Hello`, `tools/checks/Xcode`, uninstall, all in an empty home folder. The iOS systems came from the checkout |
| Not tried | Setting up a system from nothing (too little disk space), the Visual Studio Code task, a Duo that is folded on the lock screen |

Wrong and changed:

- Safari loaded no page on iOS 27.1 (older than these changes): `mDNSResponder` waited for `wifip2pd`, which ends at once without Wi-Fi. It is no longer started (`no_radio` in `ios`, `RADIOS` in `tools/services.py`).
- A third phone stayed at the Apple logo on a busy PC: `ios` and the app asked it again and again without waiting for the answer (`ready` in `ios`, `askPrefs` in `app/src/phone.cpp`).
- xtool builds in a new way from Swift 6.4 on. That left out a widget's code, and stopped at packages with an image catalog, for want of Apple's `actool`. It is now told of Swift 6.3 and takes its older way, the one that Windows uses (`build` in `ios`). Swift says that this way will be removed one day.
- Projects with packages from the internet did not build: xtool does not hand on the list of versions (`Package.resolved`).
- `@Model` and `#Predicate` did not build: xtool 1.27 still brings an OpenAppleMacros without them. `ios run` now fetches 1.5.0 once (`swiftdata` in `ios`).
- The installed program could neither build projects nor start a new device: `install.sh` left out files of `tools/`.
- `ios url` right after a start tries again, and a device that does not answer gives one line.

Seen and left: `logd` once used a full core (1 of some 15 starts); `PridePosterExtension` stops in a new Duo's first starts; in the first half minute after a start, installing an app can take 30 s; the status bar's clock can disappear in Safari, as on Windows.

### The first round

On December 26, 2026, this branch on Omarchy (Linux 7.3, i7-14700K, RTX 4080 SUPER), with new phones: iPhone 16 (iOS 26.6.2) and iPhone Duo (27.1). What failed was tried on `master` as well, on the same PC, with new phones.

| | |
|---|---|
| Checks | All 8 programs of `tools/checks/checks.sh`, `ostest`, `memtest`, `posixtest` 987 of 987. `dispprobe` hung once in the first run, while the PC was compiling, and never in about 65 more |
| Start | 5.4 s for the iPhone 16 once prepared; the first start after a change of the engine 25 to 85 s |
| Commands | `start`, `stop`, `shot`, `tap`, `home`, `open` by name and by id, `url`, `set`, `fold`, `create`, `delete` |
| The app | Its buttons, a click in the phone, settings, "New device" with its models, two phones at once. The suggested name on the setup page was not tried, nor were keys |
| `ios run`, crash report | With the real xtool; `crash(at:)  HelloApp.swift:21` |
| `ios debug`, `--attach` | Breakpoint by line, stack, detach |
| Speed | PerfTest 2991 ms: sieve 69, sort 672, dict 88, JSON 885, alloc 373, strings 669, mandelbrot 204 and 31 |
| Smoothness, memory | Settings scrolls with 118 frames a second. 4 to 6 GB for a phone |
| Safari | Pages, also after 75 s in the background |
| `cloudd` | No crash |

Two things were wrong and are changed: `build.sh` took the new `dynarmic.patch` only in a fresh checkout, so an old one kept the old translator; and a Duo that was unfolded when it stopped started with a black screen (`refold` in `ios`; to be tried on Windows too).

Not Windows' doing, `master` has them too: `BackgroundShortcutRunner`, `Reminders` (once), `linkd`, `analyticsd` (three times in a phone's first start), `ContactsCoreSpotlightExtension` and the Duo's `PridePosterExtension` stop, the GPU refuses 8
commands in a new Duo's first start, and Wikipedia's headings are now and then cut to one letter.

Video in Safari does not play. On `master` the player goes on loading; here Apple's decoder in `videocodecd` starts and crashes, as on Windows, and the screen is black until Home is pressed.

Not tested: `ios setup` from an .ipsw (no room on the disk), sound (there was none then).

## A good order

1. (Done, but for Qt.) A native build tool chain (clang and lld with CMake; Qt 6 with its own kit). Dynarmic builds and its tests pass.
2. (Done.) Two throwaway programs that answer the two open questions: 16K pieces at fixed addresses, and waiting on shared memory across processes with its speed. The design depends on the answers, so do these before porting anything.
3. A thin platform layer (`src/os_linux.cpp`, `src/os_windows.cpp`): memory, waiting, processes, faults, files. Move Linux behind it first, in small steps that change nothing there.
4. (Done.) One iPhone program that prints a line and ends. Then the test programs of `tools/checks`.
5. `launchd` and the services, then the picture (`gfx.cpp`), then the GPU, then the app window.
6. `ios setup` last (done).

A `long` of 32 bits and `%lx` in the logs are the usual traps: the code uses `u64` with `%lx` in many places.

## What to keep

- The names, commands and window are the same on both systems. Linux must go on working after every change: work on the branch `windows`, not on `master`.
- No file of Apple's and no ready-made file of vphone-cli's in the repository, in its history or in a package. `systems/`, `devices/` and `cache/` stay out of git.
- [vphone-windows](https://github.com/atomsprout/vphone-windows) runs the whole iOS in QEMU on Windows and has solved things we need too (reims-vgpu and metal2vulkan on Windows, shared views, packaging without WSL). Read its license
  before taking code from it; ideas are free.

## Known to be open, on Linux too

The battery icon is empty; a switched-off screen keeps its last picture in the window; two helpers of iOS 26 stop now and then (`BackgroundShortcutRunner`, `ContactsCoreSpotlightExtension`); the package needs a new C library (2.43); iPhones other than
the Duo (iOS 27.1) and the 16 (iOS 26.6.2) are untested.

## Tried again on Windows

On December 31, 2026, what was changed on Linux after pull request 8, same PC (NVIDIA), with new phones: an iPad (A16) and a normal and two slim iPhones 16, all with 26.6.2.

| | |
|---|---|
| Build | The engine and the app, and a second time there is nothing to do |
| OpenGL | Before: `OPENGL WRONG`, and VLC's picture upside down. Now `OPENGL OK` on the iPad and the iPhone, and a video with "TOP" and "BOTTOM" in it is upright in VLC, in the right colours |
| A pipe with old bytes | Before: `FILES BAD: old bytes are told of again`. Now `FILES OK`. osu!'s first page after its first start: 21 s, before 23 s, so it was never black for minutes here. At its first page it keeps 3.6 cores busy instead of 4 |
| As before | `examples/Hello`, `THREADS OK`, `XCODE OK`, Saber, `posixtest` 1206 of 1206; on Linux (WSL) the engine builds and `posixtest` says 1173 of 1173 |
| Ten minutes of use | Settings, Safari with two pages, Home, an app, ten rounds on a normal iPhone 16. The first time the phone stopped, see below; after the fix it ran through. Safari played an MP4 with sound |
| Intel graphics | UHD 770, driver 32.0.101.7085: does not work (since January 1, 2027, most starts do), see below |

**Many pages in Safari ended the whole phone** ("the shared region is full"), in 0.2.0 and on Linux too. Safari keeps 512 MB of the shared region for the code of each page's process, and the allocator, which knew only powers of two, made 1 GB of it: the region has 16. Now a large block takes what it needs (`sh_size`, `src/ipc.cpp`), and with less than
6 GB left the page longest out of sight is ended (`keep_small`, `src/proc.cpp`), as iOS does it; Safari loads it again when it is looked at. 45 pages in a row, one every 4 s, leave more than 3 GB. On Linux 25 pages, one every 3 s, ended eight old ones and left 3.7 GB; the first page loaded again and scrolled.

**Then the phone stopped all the same**, minutes later and at rest: "the shared region is full" again, on Linux, with 6 GB of the region free. Two causes, both older than 0.2.0 and in code for both systems:

- No block of memory that a program asked the kernel for (`mach_make_memory_entry_64`, 4817 in `src/mach.cpp`) was ever freed: the engine kept a hold of its own. Safari's pictures of tabs stayed that way, 14 MB each, and `networkserviceproxy`, which on a normal phone writes to `launchd` some nine times a second for minutes, lost 7 MB a second. `memprobe` checks it.
- What was free were blocks of Safari's ended pages, 512 MB each, which the GPU's part could not use. Now it takes them when less than 1 GB lies between the two parts (`gpu_more`, `src/ipc.cpp`). `memprobe full` checks it, with 3 GB of memory.

Slim devices do not run `networkserviceproxy`.

On Windows, the same day, two new normal iPhones 16 side by side, one with the engine before this change and one with it: 35 pages in Safari, one every 3 s, then left on for 11 minutes.

| | Before | Now |
|---|---|---|
| The GPU's part of the region | grew from 0.2 to 4.8 GB, all the time | at most 1 GB, 0.7 at rest |
| "the shared region is full" | 7 minutes after the last page; the phone stopped | never |
| `memprobe`, `memprobe full` | ends with an error | `0 wrong` both |
| Memory that Windows promises, after 15 pages | 13.3 GB | 11.7 GB |

`posixtest` says 1206 of 1206; `OPENGL OK`, `FILES OK`, `THREADS OK`, `XCODE OK`; the video with "TOP" and "BOTTOM" is upright in VLC; osu! shows its first page some 20 s after its first start. Then ten minutes of use, 13 rounds of Settings, Wikipedia and an MP4 in Safari, Photos and VLC: the GPU's part stays between 1.2 and 1.3 GB from the eighth round on. `fileproviderd` gives up now and then (`abort`), with the engine before too; no harm was seen.

**Intel graphics: the picture stays at the Apple logo.** The first drawings go well, then `vkQueueSubmit` says `ERROR_DEVICE_LOST`. The library makes the device again, but the pictures from before are gone, and iOS does not draw them anew. One of some twenty starts got through. Windows' own log has no hang of the card. It
comes with quite different work (drawing, computing, copying), nearly always with a piece of the iPhone's memory that the card was given just before (`VK_EXT_external_memory_host`); without that extension nothing is lost, but nothing can be shown either. What it is not: the pixel interlock, local reads, or feedback loops; memory that is not there yet; submitting,
allocating and freeing at the same time; the import's alignment. On Linux the same card works, with Mesa's driver. Next: Vulkan's validation layer, a newer driver, and a small program of its own that does nothing but such imports.

**Intel graphics on January 1, 2027: most starts get through, but it is not reliable.** UHD 770, driver 32.0.101.7085. Two changes in the GPU library (`metal2vulkan.windows.patch`):

- Memory that is freed waits until the work submitted before it is done. The library had this for MoltenVK (`FreedAddressMemoryFailsPendingWork`); Intel's Windows driver is now in that table. Waiting for the card before each free, or after each import, made the starts work, a pause of 3 ms did not.
- A `Depth16Unorm` picture with several samples is copied from and to memory. The library refused it, as the driver was not measured, and the GPU's part ended; Maps, and the widget of it, do such copies. Measured now: all 65536 codes are kept, with 2 and with 4 samples.

| Test, on Intel | Card lost |
|---|---|
| Before, slim iPhone 16, start | in nearly every start |
| Slim: start, Settings, Photos, Calendar, Maps, Health | in 2 of 5 runs, once at the Apple logo |
| Normal iPhone 16: start, Settings, Photos, Calendar, Maps | in 6 of 7 runs, mostly as Maps opens |
| The same on the NVIDIA card, twice round | never, in 2 runs |

What is left is a loss by chance, so one good run says nothing: take five or more. With each submission waited for before the next, the loss comes at once (never after a wait of 1.5 s, so it is no endless shader), and in copies: in 3 of 3 such runs in the one of Maps' full picture with 4 samples. By themselves, in a small program, these do no harm: imports of stitched memory, 3000 of them; copies that end at an import's last byte; `vkCmdCopyImage` between pictures with 4 samples and different formats. What does not help: 64 KB or 1 MB more memory
behind each import; the other memory type; a pause of 10 ms after each allocation; no pipeline libraries; no memory priorities; no local reads, feedback loops and pixel interlock (3 of 8 runs lost). A trap: the GPU's part gets only variables whose names begin with `IOSRUN_`, `REIMS_`, `M2V_`, `METAL2VULKAN_` or `VK_`; a switch with another name does nothing. Next: Vulkan's validation layer, a newer driver, and which copies of several samples it is.

### On December 26, 2026

December 26, 2026, on the PC above (iPhone 16, iOS 26.6.2). What had been done on Linux since the last test here, and what came of it:

| What | Result |
|---|---|
| Build | The app did not build: `os_of` stood in a part for Linux. Fixed. The new `setup_runs` compiled and works |
| Start of a phone from before | 86 s once, then as before |
| Settings' icons | All there, Battery too |
| `ios turn` | Safari turns to both sides, whole picture, touches in the right place, 118 pictures a second. Settings and the home screen of an iPhone stay upright. A phone that was stopped while turned starts upright. The frame in the app turns |
| `ios setup` | A second one is refused, and the app shows the one that runs in a terminal |

Not tried: a saved picture and a video while turned, two phones at once with this version, an unfolded iPhone Duo.

`ios open` right after `ios start` can take half a minute: iOS then does not answer the helper for some 25 seconds, once. A touch does not end it. Whether it is so on Linux is not known.

Also known, on Linux too: with a device turned sideways, glass (such as Safari's bar) shows blurred shapes that do not belong there, because iOS reads its background through a second, unturned view of the same picture. An unfolded iPhone Duo
cannot be turned. The battery at the top of the screen is empty, as the device list has none. iPad: several apps side by side were not tried.

### For release 0.1.0

On December 27, 2026, the packaged program (unpacked, not installed) with what Linux had changed, on Windows 11 (i7-14700K, RTX 4080 SUPER, 64 GB), with test phones: iPhone 16 (26.6.2) and new iPhone Duos (27.1).

| | |
|---|---|
| Safari | Pages on both; on the Duo folded and unfolded. A system from before loses `wifip2pd` at its next start |
| The app's look | Light, dark and like the system; the title bar goes along, and the choice is kept |
| Several phones | Three new Duos started one after the other with the app open and 20 busy threads beside them: all came to the lock screen, the third, in its first start, only after 3 to 4 minutes. Its second start under the same load took 137 s, without the load 120 s. One phone alone: 52 to 74 s, on either model |
| Commands | `ios open` for a device that is off gives one line; `ios url` right after a start opens the page, after about 30 s |
| Projects | `examples/Hello`, `XCODE OK` with and without `--release`, and the release build's widget on the Home Screen |

Changed: when a phone did not answer in time, `ios start` could print Python's "Exception ignored ... Invalid argument" although all was well (`Pipe` in `tools/windows/ios.py`).

## The installer

`tools/windows/package.sh` makes `dist/vPhone-Launcher-VERSION-x86_64-setup.exe` (76 MB) and a `.zip` of the same from what `tools/windows/build.sh` built (gpu, engine, app, setup, macros). It takes some two and a half minutes, most of
them for compressing. `tools/checks/noapple.sh` has to pass on it.

- `installer.nsi` is the installer, for NSIS 3.11, which package.sh gets. For one user, without administrator rights, in `AppData\Local\Programs\vPhone Launcher`. Silent: `/S /D=FOLDER` (`/D` last, without quotes).
- An update runs the old version's uninstaller with `/UPDATE` first. That deletes exactly the files on its own list, so nothing else in the folder is touched. It is refused, with exit code 3, while a phone or the app runs.
- `installed.py` does what the installer's language cannot: `PATH`, looking whether something runs, and deleting phones, which `view.exe` has to do.
- The package has Python (the embeddable one), the parts of Qt that the app imports, and LLVM's linker for `ios run`. The debugger is Swift's, so it needs Swift for Windows, as building projects does.
- It is not signed. Windows warns before it until it is, or until many people have run it.

Game recorders and overlays (OBS, Overwolf, RivaTuner, Steam) are loaded by Windows into every program that uses Vulkan. Together with a window that opens at the same moment they crashed the app at its very first start, when it asks for a graphics
card. So `vphone.exe --has-vulkan`, a process of its own, asks now, and there and in the engine these recorders are switched off by the variables that they have for it.

Tested: installing, updating and uninstalling silently, in a folder with a space and an accent; `PATH` is as before afterwards; a phone on the installed engine; phones in a folder with accents (for that, `src/windows/utf8.manifest` makes
arguments, variables and names UTF-8 in the engine's programs). Not tested: a PC without developer tools, Windows 10, graphics cards of AMD and Intel, the installer's pages by hand.

To test on Linux again, small changes: the app's folder button ("Change...", now through `link_folder` and `unlink_folder`), `Phones::root()`, and `ios` finding its data as before.

## Data on another drive

A folder that keeps upper and lower case apart is made by `view case` (`tools/windows/disk.cpp`), for the setup and for each new device. Windows switches a folder only for somebody who may also delete what others put into it ("delete subfolders and files"). In one's own profile one may; on another drive one often has only "Modify", which lacks it, and Windows says "Access is denied" ([issue 3](https://github.com/YahiaAngelo/vphone-launcher/issues/3)). Then the folder's owner gets full rights on it (`OWNER RIGHTS`), and it is tried again. Folders where it works at once keep their rights.

The check before the download passed all the same: Python 3.14 gives its temporary folders rights of their own. It now makes its folder as the real ones are made.

Tried on December 30, 2026, in a folder with only "Modify" for the user, where Windows refused before: a whole setup from an .ipsw (iPhone 16, 26.6.2), a normal and a new slim device made, started and deleted. Safari opened at the first try on the slim one, and a video with sound played for 20 s without a gap. An exFAT drive is refused with Windows' reason. Not tried: a drive other than C:, and the setup in the app.

Do not put a data folder into `Temp`, not even for a test: Windows' Storage Sense ran during a setup there, and 90,000 files of iOS were gone, as they carry Apple's dates and look old. The setup ended without a word, and the slim device made from it switched itself off at each start.

## Memory: 15 GB after ten minutes in the installed program

A phone of the installed program took 15.7 GB, one of the project folder 4.8 GB, with about as many programs of iOS. Two reasons:

1. The translated code that all programs share (`aot/system.a64`) was never made there: `iosrun` ended with c0000005, as `env_or` (`src/mem.cpp`) made a string of `getenv("HOME")`, and Windows has no `HOME`. Git Bash sets one, so every
   test from a terminal passed. Each program then translated iOS for itself, 34 MB instead of 13. **Test what the app starts without `HOME`** (`env -u HOME ...`).
2. Nothing ever ended. launchd tells the kernel which programs may end when they are not busy (`proc_info` call 8), runningboardd puts apps and widgets into bands (`memorystatus_control` 2). The engine now keeps both, and a thread of launchd's
   (`keep_small`, `src/proc.cpp`) ends idle ones, the longest idle first, once the phone has more than 3 GB, 4.5 on Linux (`os_budget`; `IOSRUN_BUDGET`, in GB, 0 for never; `IOSRUN_IDLE=1` tells in `run.log`). With 3 GB: 114 programs ended, none came back and had to be
   ended again, Settings, Safari, Notes and Calendar went on. The graphics process and the shared memory are not in the sum.

This is shared code (`os_used` is the part for each system): **test on Linux again** that a phone runs for some minutes, and with `IOSRUN_BUDGET=3`.

## Memory: slim devices

`tools/slim.py` writes launchd's own list of switched-off services (`var/db/com.apple.xpc.launchd/disabled.plist`) before a device starts; launchd does the rest, and the engine knows nothing of it. Fewer programs is what helps on Windows, which charges some 30 MB
of promised memory for each. A lower `IOSRUN_BUDGET` hardly does: 1.5 and 0.8 instead of 3 gave 0.6 GB, for services that start and are ended again.

Some services must stay, as iOS asks for them again and again when they are missing, thousands of times a second: `sleepd`, `dmd`, `navd`, `intelligentroutingd`. To find others: the lines `failed lookup` in the device's `var/log/com.apple.xpc.launchd/launchd.log`, counted.

A new slim device is a copy of `systems/ID/slim`, which `slim_base` in `ios` makes once from the clean phone. Apple's removable apps are on each device's own disk (`var/containers/Bundle/Application`). The helper in the phone refuses to uninstall them, so their folders are taken away while
it is off, together with LaunchServices' register (`com.apple.LaunchServices-*.csstore`), which iOS makes anew at the next start: two to four minutes, once. With the old register the icons stay, empty.

Those minutes are `lsd`, one thread that asks for some 25,000 files. On Windows such a question takes 40 to 90 µs, and about half of its time is Windows' own.

After its first start iOS also runs its migration (`datamigrator`, the Apple logo with a bar) and notes the end in `com.apple.migration.plist` (`LastSystemVersion`). A clean phone that was stopped before that has no note, so each copy of it shows the logo again, for minutes. Setup and `slim_base` now wait for the note (`settle` in `ios`), and `ios create` finishes a clean phone without it once.

While it finishes, iOS also puts back every one of its apps that is missing, and the full phone saves the picture of its wallpaper, which a slim one only shows (it does not run `PosterBoard`). So a slim system is made only from a finished clean phone; one that is unfinished, or has the apps again, is thrown away and made anew.

Tested on Windows: an iPhone 16 and an iPad (A16), slim from the start and later, Settings, Safari with a page, Photos, Maps, Notes, Calendar, `tools/checks/Xcode`. Not tested: a computer with 16 GB.

## Memory: the shared region

Safari reserves 512 MB for the code of each web page and shares it, though it uses little of it. The engine puts such a block into the region, a power of two with its header, so 1 GB, and Windows was made to promise the 512 MB as soon as they were mapped. A section never gives pages back,
so this stayed after Safari was closed. Now the fault handler brings the pages of large shared blocks when they are touched (`os_map_region`, `on_fault`). Shared memory of one slim iPhone 16, the same steps, in MB:

| | Before | Now |
| --- | --- | --- |
| Wikipedia open | 1482 | 460 |
| Apple's page open too | 2302 | 761 |
| Safari and Maps closed | 2454 | 927 |

What stays after an app is closed: Windows cannot take back a part of a section, so the region keeps its largest size until the phone is switched off, and uses what is free in it again (420 MB of the graphics part in that last row). `IOSRUN_IDLE=1` says every five seconds what of the region is in use and
free, by size of block, and which programs hold the pictures.

The crash of `videocodecd` on pages with video is solved, see "Video".
The rest of this change is in `src/os_windows.cpp` only.

## Files while a phone starts

One start made some five million calls to Windows' file system, and at any moment 14 threads waited in one: 310 to 450 seconds of waiting in all. Reading was a small part. A million calls only asked whether a name exists, at 150 to 250 microseconds each, for `GetFileAttributes` opens the file, and every open passes the antivirus and waits for the others. Three changes in `src/windows/posix/files.cpp`:

- `NtQueryInformationByName` answers without an open: 17 instead of 151 microseconds with 14 threads. Its answers were compared with the old ones for 35,000 names, with links, missing names and the other case: no difference.
- A path with a link of WSL's kind in it was looked at part by part, from `C:\Users` on. Now from the phone's or the system's folder on.
- Rights and owners are streams of the file. Each program remembers them for as long as the file's number and its time of change stay the same.

On the PC of these measurements the lock screen came after 26 to 28 seconds instead of 37 to 41 (iPhone 16, four starts and three, one after the other). Sharing what is remembered between the programs brought nothing that could be measured, and was left out.

What is left: for ten seconds all 28 threads of the processor are busy, with some 560 seconds of work in a start. File calls are about a fifth of it, the antivirus a tenth. So a disk image with a file system of our own could save a few seconds at most, and every tool that reads a phone's folder from outside would have to learn it.

So that the PC stays usable meanwhile, a phone starts below the PC's other programs (`gentle` in `src/windows/posix/spawn.cpp`), and is their equal again when half of the PC has been idle for two seconds, or after a minute. A job of 7 ms in another program took at most 15 ms during two such starts, and up to 49 and 56 ms during two without it. The lock screen came some two seconds later.

Windows' search does not index `AppData`, where the phones are, so it needs no setting.

An antivirus exclusion for the phones' folder halved Defender's work (34 to 42 instead of 64 to 68 seconds of processor time in a start), but the lock screen came no sooner (24.6 to 26.8 seconds with it, 25.8 to 26.5 without). So the guide does not ask for one.

## The Files app and iOS's search

Recents in Files never ended and On My iPhone was missing. Two causes were Windows' (`src/os_windows.cpp`, checked by `tools/checks/shorttest.cpp`):

- A file that is mapped cannot be made shorter. Spotlight empties its index that way. Our own views are taken away meanwhile and placed again; a view in another program still forbids it.
- A file that grows was not seen where it had been mapped beyond its end. So the index was damaged, and `searchd` ended again and again. Damaged indexes are repaired by iOS.

The others were the engine's, on Linux too: who may work for another persona (`persona_may` in `src/proc.cpp`, after Apple's public kernel source), `openbyid_np`, the number of a file's folder, a document's number, and `FSIOC_CAS_BSDFLAGS`.

Tested on January 1, 2027, on Windows with a normal and a slim iPhone 16 (26.6.2): a text file put there from the PC opens, and a new folder is made. On the slim one only that On My iPhone opens; its Recents need `--keep search`. Not done: a change shows only when the folder is opened again, as no list of file changes is given to iOS.

## Safari's slow first page

A first page usually takes 5 to 8 s from nothing (Safari has four programs to start), but sometimes took 14 to 25 s. In a slow one nobody worked: Safari waited for the server's certificate. The phone uses IPv4 only, and on the connection this was measured on IPv4 stalls now and then: of 45 connections
from the PC itself to one site two took 15 s, over IPv6 none. The PC's browsers go over IPv6, so nothing is seen there.

Now `src/windows/posix/inet.cpp` asks Windows for a site's IPv6 address when the phone asks for its IPv4 one, and a TCP connection to it is tried over IPv6 first, over IPv4 as well after 250 ms or when that fails; the first that is there is used. The phone goes on seeing IPv4. Not for addresses of the PC's own
network, and not where two sites share an IPv4 address without sharing an IPv6 one. `IOSRUN_IPV6=0` turns it off. `tools/checks/sixtest.cpp` checks it.

Not proven: the stalls come and go, and in the hours after the change IPv4 had none either (0 of 200), so the phone was not seen to be cured, only not slower (18 pages with it, 6 to 10 s; 9 without, 6.5 to 10 s). Datagrams (QUIC) still go over IPv4. Linux uses `pasta` and is unchanged.

Open: `ios url` right after `ios home` says that all is well, but twice in some 60 times the page was not opened and the phone stayed at its home screen.

## Video

iOS has its own decoders in software for H.264 (`H264SW`) and HEVC (`VCPHEVC`) and takes them when there is no video chip. Three answers of the engine were in their way:

- `thread_info` said policy 0 and knew no priorities (10, 11). H.264's decoder starts no thread then, and crashes while it cleans up: the signal 11 in `videocodecd`.
- A surface was refused when a plane's offset and size together passed its end. HEVC's decoder counts a border around the picture into the size and points inside it. Now what is seen has to fit. A refused surface is said in `run.log`.
- `mach_port_get_refs` of a dead port was an error. WebKit's GPU program ends itself at that, and YouTube's page with it.

Tried on Windows in Safari, muted: H.264 with 360p, 720p in a stream (HLS) and 1080p at 60, HEVC with 8 and 10 bits, Apple's page. AV1: Safari refuses it, as on every iPhone without a chip for it.

Videos that are not muted, YouTube's among them, play since there is sound, see below. After Home and back to Safari the page may load anew; the video then plays again after a tap.

Not tried: full screen, videos in other apps, how smooth it is in numbers.

## Sound

iOS loads drivers for sound devices as plug-ins. Ours is `firmware/sound` (`build.sh` there builds it, without an SDK): one speaker, two channels, 48000 Hz. `ios start` puts it into the system. It hands what iOS plays to the engine (call 9001), `src/sound.cpp` keeps 40 ms of it and gives it to Windows (`waveOut`) or Linux (ALSA, if there is one).

What else was in the way:

- iOS's sound threads wake each other with linked signals (`mach_eventlink`), which the engine did not have. `tools/linkprobe` tests them; it ends with the number of wrong answers.
- Signal 0 to a thread only asks whether it is there. On Windows it ended the program: `mediaplaybackd` was gone without a word.
- `mlock` was refused, and with it the sound buffers.
- Which tuning iOS takes depends on the device's acoustic number. For some numbers, those of the iPads among them, iOS takes a virtual device for a "virtual iPad" without a tuning, and nothing plays. `ios` writes the right number into the setting that iOS has for this (`ProductIDOverride`).
- iOS's real-time threads, and the one that plays, now run with a higher priority.

Tried on Windows, on an iPhone 16 and an iPad (A16) with iOS 26.6.2: a video with a tone in Safari, on the iPhone also at the PC's speakers; on the iPhone YouTube, and an app of ours with `AVAudioPlayer` and `AVAudioEngine`. In runs of 10 to 20 s the iPad had none or one gap of 40 ms, the iPhone now and then one of 10 to 40 ms. `audiomxd` takes about 90 MB, half a core while something plays and nothing when it is quiet.

Open:

- System sounds (`AudioServicesPlaySystemSound`) are not heard; the reason is not known.
- When a video starts again from its beginning there were 1.7 s of silence.
- `failed to run DSP with error 'excp'` in the log with every piece: Apple's protection for the speaker does not run here. The sound passes it unchanged, on the iPad without a gap.
- There is no microphone.

Not tried on Windows: the iPhone Duo. On neither system: volume and mute, sound that a page makes itself (Web Audio), several devices that play at once.

`IOSRUN_SOUND=off` plays nothing, `IOSRUN_SOUND=FILE` writes the samples to a file (32-bit floats, two channels, 48000 Hz).

The parts for both systems are `src/sound.cpp`, `src/mach.cpp`, `src/ipc.cpp`, `src/kern.cpp`, `src/iokit.cpp` and `speaker()` in `ios`; the output on Linux is in `src/os_linux.cpp`. `tools/checks/Sound` plays two tones, and `tools/checks/sound.py` finds the gaps in what `IOSRUN_SOUND=FILE` wrote.

## Apps by others: VLC, Saber, osu!

Three apps from the internet that failed, each for reasons that concern many apps. All of it is needed on both systems.

- **Flutter (Saber): a black picture.** Flutter asks for a surface whose width has a fraction. iOS's own list form gives such numbers another length, and the engine took them for something else.
- **OpenGL ES (VLC): the shader service crashed, then a black picture.** OpenGL on iOS is a layer on Metal. It looks for its driver by a name that the GPU did not say. It makes shaders in Metal's inner form without going through Metal's compiler, so that much of what Metal always writes was missing; `firmware/shaders/plugin.c` adds it. Then nothing was refused and nothing was seen: OpenGL's depth goes from -1 to 1 and Metal's from 0 to 1, and VLC draws at -1. Apple's GPUs have a switch for that. Here the plug-in changes the end of an OpenGL vertex shader, and `reims-vgpu.patch` the viewport of a pass that is OpenGL's (told by its restart index, which only OpenGL sends).
- **.NET (osu!): it ended at once.** A null reference in .NET is a real memory fault, which its signal handler turns into an exception. For that the handler needs the exact instruction and registers, and what it changes has to be taken over. A translated block does not know its instruction any more, so for programs with .NET the translator writes down which instruction of the phone each memory access is from (`fault_pcs` in `dynarmic.patch`). Others are not slowed down.
- **Realm (osu! and very many others): `mkfifo` was missing.** Windows has no pipes that are files. `src/windows/posix/events.cpp` has its own: a marked file, and shared memory that Windows lets go of by itself when its last user is gone.
- .NET also asks dyld for the list of loaded libraries (`task_info`), and on Windows Clang's own `setjmp` came back with a wrong frame pointer (`posix_setjmp`).

Tried on Windows, on a slim iPhone 16 with iOS 26.6.2: VLC plays an H.264 video in the right colours; Saber opens and takes touches; osu! reaches its menu and its first setup, which was clicked through. Not tried: a whole game of osu!, its sound, VLC with other formats or subtitles, other OpenGL apps. On Linux all three run too: see "Tested on Linux".

Three calls of iOS's surfaces, 0x20, 0x28 and 0x29, are still not answered (`surface call … not handled` in the log). No harm was seen.

## Memory: like a PC with 16 GB

On the PC with 64 GB a program held so much memory that 10 GB were left, about what Windows leaves on one with 16 GB.

| | Free at the Home Screen | Least | Programs |
|---|---|---|---|
| Slim, two apps | 7.2 GB | 5.8 GB | 99 |
| Normal, the first start | 4.8 GB | 2.7 GB | 274 |
| Normal, the second start, four apps | 2.1 GB | 0.6 GB | 266 |

Nothing failed, but a normal device leaves no room for an editor and a build beside it. A real PC with 16 GB also has a slower graphics card and a smaller page file; that was not tried.
