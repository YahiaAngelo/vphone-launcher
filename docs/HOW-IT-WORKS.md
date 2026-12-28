# How it works

An iPhone program knows the world through system calls, Mach messages and drivers. `iosrun` loads Apple's programs as they are, `dyld` and `libSystem` included, and answers all three itself with what
Linux or Windows has. Every iPhone program is a process of its own on your computer. Apple's `launchd` is the first one and starts the rest, as on a phone.

| Part | Where |
|---|---|
| ARM code to x86 code | [dynarmic](https://github.com/x86sim/dynarmic) with our changes (`dynarmic.patch`). The system's libraries are translated once per PC and shared by all programs (`src/aot.cpp`). |
| System calls, threads, events, processes | `src/kern.cpp`, `threads.cpp`, `kq.cpp`, `proc.cpp`, `files.cpp` |
| Mach ports and messages | `src/ipc.cpp`, `mach.cpp`, in one region of memory that all programs of a phone share |
| Device registry | `src/iokit.cpp`, answered from our own list (`firmware/devices.txt`: only what iOS asks for) and from the device tree in Apple's firmware, which `ios setup` reads (`firmware/devicetree.py`) |
| Graphics | Apple's Metal and its driver for virtual GPUs run in the apps. `src/gpu.cpp` takes the driver's commands; `src/gpuhost.cpp` gives them to [reims-vgpu](https://github.com/YahiaAngelo/reims-vgpu) and [metal2vulkan](https://github.com/YahiaAngelo/metal2vulkan), which draw with Vulkan |
| Screen, touch, keys | `src/gfx.cpp`, `hid.cpp`; the window is `app/` |
| Memory | iOS says which of its programs have nothing to do. From 4.5 GB on (3 GB on Windows) the engine ends them, services before apps and the longest idle first, and `launchd` starts them again when somebody asks (`keep_small` in `src/proc.cpp`) |
| Network | `src/net.cpp`, through [passt](https://passt.top) on Linux, without root; on Windows the engine does it itself. The phone sees the internet, not this PC. |

## Where iOS comes from

`ios setup` reads three disk images out of Apple's `.ipsw` for the iPhone. Apple publishes the keys of the encrypted ones. Files are copied to an ordinary folder; two of Apple's change (one list of
feature switches, one answer of the activation service). Apple ships its driver for virtual GPUs with macOS, so it is read out of Apple's macOS download, some megabytes of it, and marked for iOS. The
helper programs on the phone come from [vphone-cli](https://github.com/Lakr233/vphone-cli)'s release.

## Where things are

In `~/.local/share/vphone-launcher` (Windows: `%LOCALAPPDATA%\vphone-launcher`; in a git checkout: beside the program):

- `systems/ID`: one version of iOS or iPadOS for one model, shared by its phones (IDs and downloads are in `firmware/versions.json`; what iOS asks its hardware about the model is in `firmware/models.json`). `sys` is its disk, `new` the clean phone that new ones copy.
- `devices/NAME`: a phone. `data` is its disk (on btrfs a subvolume); `run.log` its log.

Set `VPHONE_LAUNCHER_DATA` to use another folder.
