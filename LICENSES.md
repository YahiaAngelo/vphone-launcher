# Licenses

The program's own files are under the MIT license ([LICENSE](LICENSE)). It uses these projects, each under its own terms; the texts are in `licenses/`.

| Project | How | License |
|---|---|---|
| [dynarmic](https://github.com/x86sim/dynarmic) c247e625, changed by `dynarmic.patch` | part of `iosrun` | 0BSD |
| fmt, mcl, zycore, zydis, robin-map (MIT), xbyak (BSD-3-Clause), Boost (BSL-1.0) | through dynarmic | as named |
| [reims-vgpu](https://github.com/YahiaAngelo/reims-vgpu) 7d9718ab2 and [metal2vulkan](https://github.com/YahiaAngelo/metal2vulkan) 2d97c7519 | the library `libreims_vgpu_c.so`, loaded at run time, changed by `reims-vgpu.patch`. On Windows `reims_vgpu_c.dll`, changed by the same, `reims-vgpu.windows.patch` and `metal2vulkan.windows.patch`: mostly the work of the authors of [vphone-windows](https://github.com/atomsprout/vphone-windows) in their copies of both, under the same licenses | GPL-2.0-or-later OR LGPL-3.0-or-later |
| [apfs-fuse](https://github.com/sgan81/apfs-fuse) 66b86bd5 | `apfsfuse`, a program of its own | GPL-2.0-or-later |
| lzfse | part of `aeafs` and `apfsfuse` | BSD-3-Clause |
| [Qt](https://www.qt.io) 6.12.1 with ICU 73, unchanged, as its makers build it | in the package for older Linux systems, as libraries in `build/qt`, and in the one for Windows (there without ICU), in `build/app`: they can be exchanged for others. Sources: <https://download.qt.io/official_releases/qt/6.12/6.12.1/> | LGPL-3.0 (with GPL-3.0), Unicode for ICU |
| OpenSSL 3.5.4, curl 8.16.0, libfuse 3.14, zlib, bzip2 | in that package part of `aeafs` and `apfsfuse`, which `tools/linux/old.sh` builds again with any other version | Apache-2.0, curl, LGPL-2.1, zlib, bzip2 |
| xcb-util's libraries, libxcb, Wayland | in that package beside Qt, as Ubuntu 24.04 has them | MIT |
| Qt 6, libcurl, OpenSSL, zlib, libfuse 3 | otherwise the system's libraries | LGPL-3.0, curl, Apache-2.0, zlib, LGPL-2.1 |
| zlib 1.3.1, bzip2 1.0.8 | on Windows part of `apple.exe`, which reads Apple's disk images there | zlib, bzip2 |
| [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) 20261215 | on Windows the compiler, whose runtime libraries (LLVM's libc++, libunwind and compiler-rt, and mingw-w64's) are part of the programs. `ios run` links apps with its linker, which is in the package for Windows with LLVM's library | ISC for llvm-mingw, Apache-2.0 with LLVM exceptions for LLVM, several free ones for mingw-w64 (`mingw-w64.txt`) |
| [Python](https://www.python.org) 3.14.11, unchanged, the embeddable package | in the package for Windows, in `python`; it runs the command `ios` | PSF-2.0, and those of the libraries in it (`python.txt`) |
| [Bricolage Grotesque](https://github.com/ateliertriay/bricolage), one weight of it | part of the app, for its headlines (`app/ui/bricolage.ttf`) | OFL-1.1 (`bricolage.txt`) |
| [NSIS](https://nsis.sourceforge.io) 3.11 | makes the installer for Windows, whose first part is NSIS's own | zlib/libpng, CPL-1.0 for its LZMA |
| [OpenAppleMacros](https://github.com/xtool-org/OpenAppleMacros) 4c5d7cad, with swift-syntax and Swift's standard library | on Windows a program of its own, for Apple's macros in `ios run`; built only by `tools/windows/build.sh macros`. On Linux not included: `ios run` takes version 1.5.0 from its release | MIT, Apache-2.0 with a runtime library exception for Swift |
| [simslim](https://github.com/MobAI-App/simslim) | its list of services that a slim device goes without, in `tools/slim.py` | MIT (`simslim.txt`) |
| [vphone-cli](https://github.com/Lakr233/vphone-cli) | not included: `ios setup` takes helper programs from its release | MIT |

`build.sh` names the exact version of every source, which is also the offer of the source for the GPL parts. Nothing of Apple's is included; `ios setup` downloads it from Apple to the user's own computer.
