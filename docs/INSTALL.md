# Install

## Requirements

| | Linux | Windows |
|---|---|---|
| System | x86-64 with glibc 2.39 or newer: Ubuntu 24.04, Debian 13, Fedora 40 or later | Windows 11, x86-64 |
| Processor | Intel or AMD with AVX2 and F16C | the same |
| Graphics | a Vulkan driver; tried with NVIDIA and Intel | the same; tried with NVIDIA. With Intel's UHD 770 it is not reliable yet: the picture can stop |
| Memory | about 5 GB for each running device. Tried with 64 GB only; 16 GB should do for one | 8 to 9 GB for each running device (the app shows only the part that its programs hold, 4 to 5 GB). Tried with 64 GB only. Windows also counts what is only promised, some 16 GB: 32 GB, or a large page file |
| Disk, to set up | 37 GB, or 26 GB if you have Apple's file. Another model with the same version: 22 GB, or 11 GB. Disks other than btrfs and XFS: 8 GB more | 45 GB, or 34 GB if you have Apple's file |
| Disk, afterwards | 24 GB for each iOS version; on btrfs or XFS some 8 GB for another model with the same version. A device costs almost nothing at first on btrfs or XFS, 3 to 6 GB on others | 23 GB for each iOS version, and 3 to 6 GB for each device |
| Programs | `python`, `passt`, `fuse3`, `curl`; `btrfs-progs` on btrfs. The app names what is missing. For sound ALSA's library (`alsa-lib`, `libasound2t64`), and with PipeWire its bridge `pipewire-alsa` | none, the installer brings what it needs |

From 4.5 GB on (3 GB on Windows, which adds some memory of its own for every program), programs of iOS that have nothing to do are ended, as on a real iPhone.

With less memory, make the device [slim](COMMANDS.md#slim-devices): on Windows it took 5 GB instead of 8.7, and 8.3 GB of what is promised instead of 13.4; on Linux 4.8 GB instead of 7.4 with the same three apps opened. The app suggests it on a computer with less than 24 GB. Not tried yet on one with 16 GB, but like one: on Windows with all but 10 GB of the memory taken away, a slim device with two apps left 6 GB free. A normal one ran too, with four apps, but left less than 1 GB.

## Windows

Download `vPhone-Launcher-VERSION-x86_64-setup.exe` from [Releases](https://github.com/YahiaAngelo/vphone-launcher/releases) and run it. It needs no administrator rights, brings its own Python and Qt, and puts the app into the Start menu and the command `ios` into new terminals.

Windows may say that it protected your PC, because the installer is not signed. If it came from this project: **More info**, then **Run anyway**. The `.sha256` file beside it lets you check the download first:

```powershell
Get-FileHash .\vPhone-Launcher-VERSION-x86_64-setup.exe
```

The `.zip` is the same without an installer: open `build\app\vphone.exe` in it.

### Build it on Windows

You need Git for Windows and Python 3. In Git Bash, in the project's folder; everything lands in `third/win` and `build`, and nothing is installed:

```sh
for part in gpu engine app setup; do tools/windows/build.sh $part || break; done
./ios.cmd app
```

To make the installer and the `.zip`, in `dist/`:

```sh
tools/windows/build.sh macros
tools/windows/package.sh
```

## Linux

Download `vphone-launcher-VERSION-x86_64.tar.zst` from [Releases](https://github.com/YahiaAngelo/vphone-launcher/releases). It brings its own Qt. Then, in the folder it is in:

```sh
sha256sum -c vphone-launcher-*.sha256      # optional: checks the download, with the .sha256 file beside it
tar -xf vphone-launcher-*-x86_64.tar.zst
cd vphone-launcher-*-x86_64
./install.sh                               # puts it into your app launcher, and `ios` into ~/.local/bin, without root
```

### Build it on Linux

```sh
./build.sh           # once: fetches the other projects and builds everything; needs Qt 6.7 or newer
build/vphone         # the app
./install.sh         # puts it into your app launcher, and `ios` into ~/.local/bin, without root
```

In the app, **Add** does the same as `install.sh`.

## The first device

1. Open the app. It checks this computer and names what is missing.
2. Choose a model and a version. The ones marked "Tested" are the safest.
3. Choose **Download** (11 GB from Apple; it can stop and go on later), or **Use a file…** for an `.ipsw` you have.
4. Wait. iOS is unpacked and starts for the first time, which takes some 10 minutes, and your first device is there.

This is done once for each model and iOS version. After that, a new device takes seconds on btrfs or XFS and about a minute on Windows. It starts in about half a minute on Linux and in about a minute on Windows.

In a terminal:

```sh
ios systems                          # the models, and what is ready
ios setup "iPhone 16"                # or --ios VERSION, or a file: ios setup FILE.ipsw
ios create "My phone"
ios -d my-phone start
```

## Where files are kept

| | |
|---|---|
| Linux | `~/.local/share/vphone-launcher` |
| Windows | `%LOCALAPPDATA%\vphone-launcher` |
| In a git checkout | beside the program |

`devices/` holds the devices and `systems/` the iOS versions. **Change…** on the setup page keeps them on another disk; `VPHONE_LAUNCHER_DATA` does so for one start.

## Update

Turn off your devices and close the app. Then run the newer installer (Windows) or `./install.sh` of the newer version (Linux). Devices and iOS versions stay. The first start after an update takes longer, as iOS is translated again for the new version.

## Remove

- **Windows:** Settings, Apps, vPhone Launcher, Uninstall. It asks whether to delete the devices too.
- **Linux:** `./install.sh --uninstall`. It leaves `~/.local/share/vphone-launcher`: delete the devices first with `ios delete`, then that folder.
