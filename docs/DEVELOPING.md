# Working on this program

For the engine, the app and the `ios` command themselves. To write iPhone apps: [Developing apps](APPS.md).

## Build

| | Linux | Windows, in Git Bash |
|---|---|---|
| Everything, once | `./build.sh` | `for part in gpu engine app setup; do tools/windows/build.sh $part \|\| break; done` |
| The engine | `ninja -C build` | `tools/windows/build.sh engine` |
| The app | `app/build.sh` | `tools/windows/build.sh app` |
| The small helper `view` | with the engine | `tools/windows/view.sh` |
| A package, in `dist/` | `./package.sh` | `tools/windows/build.sh macros`, then `tools/windows/package.sh` |

Other projects are fetched at fixed versions, on Windows into `third/win`; nothing is installed. On Linux, `ios start` builds the engine by itself in a git checkout. On Windows, turn all devices off before you build the engine: a program that runs cannot be replaced.

After a change to the engine, the next start makes the shared translation of iOS again (20 to 90 seconds), and that device starts slowly once.

`./package.sh` fits systems whose C library is as new as yours or newer, and uses their Qt. `tools/linux/old.sh FOLDER` makes the package for others: built in Ubuntu 24.04 with `podman`, with Qt inside, for glibc 2.39 or newer. `WORK=` keeps its files for the next time, `JOBS=` sets how many compilers run.

## Packages from GitHub, and a release

`.github/workflows/packages.yml` builds both packages on GitHub's machines with the scripts above: `tools/linux/old.sh`, and `tools/windows/build.sh` with `tools/windows/package.sh`. So neither needs a PC with that system.

- **To try something:** on GitHub, Actions, Packages, **Run workflow**, and choose the branch. A pull request that changes more than documents starts it too. The packages are at the end of the run's page.
- **A release:** put the version into `VERSION`, commit, then `git tag v$(cat VERSION)` and push the tag. That builds both from nothing and makes a **draft** release with their checksums. Write its text, try the packages, and publish it by hand.

Each package is installed, opened and uninstalled on a clean system by `tools/linux/try.sh` and `tools/windows/try.sh`. No phone starts there, for iOS is Apple's and never goes to a build machine, so before publishing start one on Linux and one on Windows and run `examples/Hello`.

## Where things are

| | |
|---|---|
| `src/` | The engine. What differs between the systems is behind `src/os.h`, in `os_linux.cpp` and `os_windows.cpp`; `src/windows/posix/` gives Windows the Linux calls that the engine uses |
| `app/` | The window, in Qt Quick: `src/` in C++, `ui/` in QML. Colours are in `ui/Theme.qml` |
| `ios` | The command, in Python. `tools/windows/ios.py` replaces what is different on Windows |
| `firmware/` | How iOS gets out of Apple's download |
| `tools/`, `dev/` | Tests, probes and helpers. Many in `dev/` are from the time this was made, and expect Linux, the checkout in `~/ios-native` and a device called `duo` |

[How it works](HOW-IT-WORKS.md) explains the parts. What the port to Windows found is in [WINDOWS.md](WINDOWS.md).

## Look inside a device

Variables for one start. What they print goes to the device's `run.log`:

```sh
IOSRUN_TRACE=1 IOSRUN_TRACE_ONLY=locationd ios start
```

| Variable | |
|---|---|
| `IOSRUN_TRACE=1`, `IOSRUN_TRACE_ONLY=NAME,NAME` | Every call that these programs make |
| `IOSRUN_OSLOG=NAME,NAME` | The programs' own system log messages; `all` for everybody's |
| `IOSRUN_FPS=1` | How long each picture took |
| `IOSRUN_IDLE=1` | Memory, idle programs, which were ended, and what of the shared region is in use |
| `IOSRUN_BUDGET=2` | From how many GB on idle programs are ended: 4.5 on Linux, 3 on Windows; 0 for never |
| `IOSRUN_IPV6=0` | Windows: connect over IPv4 only |
| `IOSRUN_SOUND=off`, `IOSRUN_SOUND=FILE` | No sound, or the samples into a file |
| `IOSRUN_NOAOT=1` | Without the shared translation: slow, and with far more memory |

In PowerShell: `$env:IOSRUN_FPS = 1; ios start`. They stay for that terminal.

| Tool | |
|---|---|
| `python3 -I dscsym.py ADDRESS` | The function at an address of the system's libraries |
| `dev/where.sh NAME` | On Linux: the live stacks of a program, the first thing to look at when something hangs |
| `build/view` (`build/win/view.exe`) | Pictures, touches, keys, log messages, and on Windows the device's programs (`ps`). `IOSRUN_DEVICE` names the device's folder. The start of `tools/view/view.cpp` lists it all |

With two graphics cards the faster kind is taken. For another one on Linux, name its Vulkan driver at the start: `VK_DRIVER_FILES=/usr/share/vulkan/icd.d/intel_icd.json ios start` (the name differs between distributions). On Windows it is the full path of the driver's `.json`, for Intel's `igvk64.json` in a folder `iigd_dch.inf_…` of `C:\Windows\System32\DriverStore\FileRepository`.

## Test

| | |
|---|---|
| `tools/checks/checks.sh` | On Linux: the test programs, without starting a device. They have to be on a device's disk; `tools/build.sh NAME` builds one |
| `tools/windows/build.sh os` | On Windows: the platform layer, memory, processes and network |
| `tools/windows/programs.sh` | On Windows: programs of iOS, without starting a device. It needs a part of a system in `systems/mini`; see [WINDOWS.md](WINDOWS.md) |
| `tools/linkprobe` | Linked signals, inside a running device; the exit code is the number of wrong answers. See 'Sound' in [WINDOWS.md](WINDOWS.md) |
| `tools/checks/Threads`, `Files`, `Xcode`, `OpenGL` | Apps for `ios run`: each says `OK`, or what is wrong |
| `tools/checks/noapple.sh` | That nothing of Apple's is in the repository. Run it before each commit |

Then with a device of your own for tests: start it, open Settings and Safari, turn it, run `examples/Hello`, let it crash.

- **Shared code** (everything outside `os_windows.cpp`, `src/windows` and `tools/windows`) needs a test on both systems.
- **On Windows, start the app from the Start menu too.** A terminal like Git Bash sets variables that Windows does not have, such as `HOME`, and hides faults that everybody else gets.

## Lessons that cost the most time

- A made-up "success, all zeros" does more harm than "not supported".
- When a program vanishes without a word, look in `run.log` for `unknown instruction`, `exception` and `signal`.
- Memory that the GPU has seen must keep its pages.
- No Apple file belongs in the repository or a package, no data recorded from one, and no ready-made file of vphone-cli's.
