# Developing apps

Write code on Linux or Windows, run it on an iPhone in a window, read what it prints, and debug it with `lldb`.

- [Set up the Swift tools](#set-up-the-swift-tools): [Linux](#on-linux), [Windows](#on-windows)
- [Your first project](#your-first-project)
- [Run](#run) · [Read the output](#read-the-output) · [Debug](#debug) · [Crashes](#crashes)
- [Try your app under other settings](#try-your-app-under-other-settings)
- [Look at the app's files](#look-at-the-apps-files)
- [Scripts and automatic tests](#scripts-and-automatic-tests)
- [Known limits](#known-limits)

All commands are listed in [Commands](COMMANDS.md).

## Set up the Swift tools

Only for projects that are built here. For ready `.app` and `.ipa` files, go to [Run](#run).

### On Linux

1. Install Swift 6 with [swiftly](https://www.swift.org/install/linux/). The debugger comes with it.
2. Install [xtool](https://github.com/xtool-org/xtool), and let `xtool setup` add the iOS SDK.

The first `ios run` of a project fetches a small helper (5 MB, OpenAppleMacros) for `@Model` and `#Predicate`, if xtool's SDK does not hold it.

### On Windows

Everything runs natively, without WSL. xtool itself is not needed: `ios run` does its steps.

**1. Swift, and what it needs from Microsoft.** Some 10 GB; the first command asks for administrator rights. In PowerShell:

```powershell
winget install --id Microsoft.VisualStudio.2022.Community --exact --force --custom "--add Microsoft.VisualStudio.Component.Windows11SDK.22621 --add Microsoft.VisualStudio.Component.VC.Tools.x86.x64" --source winget
winget install --id Swift.Toolchain -e --source winget --custom "OptionsInstallNoAssertsToolchain=1"
```

The option adds a second compiler, which `ios run` prefers. The usual one for Windows has checks of its own that Xcode's does not have, and ends at some packages with `Assertion failed` (`Defaults`, for one). To add it to a Swift that is there already, start Swift's installer again and choose the *NoAsserts* tool chain.

**2. The iPhone SDK.** Apple gives it out only inside Xcode. Get the `.xip` of Xcode 27.2 from [Apple's downloads](https://developer.apple.com/download/all/) with a free Apple account. Then, in a new PowerShell window:

```powershell
$v = "$env:LOCALAPPDATA\Programs\vPhone Launcher"
& "$v\python\python.exe" "$v\tools\windows\sdk.py" add "$HOME\Downloads\Xcode_27.2.xip"
```

It takes out only what building an app needs. The `.xip` is not needed after that.

<details><summary>In a git checkout, or with the SDK from a Linux PC</summary>

In a git checkout, use your own Python, and build the macros behind `#Preview`, `@Model` and `#Predicate` once (the installer has them already):

```sh
python tools/windows/sdk.py add Xcode_27.2.xip
tools/windows/build.sh macros
```

A Linux PC where `xtool setup` was done can hand its SDK over: `python3 tools/windows/sdk.py pack iphone-sdk.tar.gz` there, then `add iphone-sdk.tar.gz` here.
</details>

The SDK is Apple's, for your own computers: do not put it into a repository or pass it on.

**3. Check it** with the example in [Your first project](#your-first-project). The very first build takes a minute or two, because Swift compiles Apple's frameworks once. After that a change takes seconds.

## Your first project

A project is a folder with a Swift package and a small `xtool.yml`. The quickest start is a copy of [`examples/Hello`](../examples/Hello), which shows a button, prints in three ways, and can crash on purpose:

```
Hello/
  Package.swift              one library product, which is the app
  xtool.yml                  the app's identifier
  Sources/Hello/HelloApp.swift
```

```yaml
# xtool.yml
version: 1
bundleID: com.example.Hello
```

Change the bundle identifier for an app of your own. `xtool.yml` can also hold:

| Key | |
|---|---|
| `product` | which library is the app, if the package has several |
| `iconPath` | the app's icon, a `.png` |
| `infoPath` | an `Info.plist` with more entries |
| `resources` | files to copy into the app |
| `extensions` | app extensions such as widgets, each with its own `product`, `infoPath` and `resources` |

On Linux, `xtool new` makes an empty project too.

### An app that has an Xcode project

Give the project's folder, or the `.xcodeproj` itself, to the window or to `ios run`. No Mac and no changes to the project are needed:

```sh
ios run IceCubesApp
ios run IceCubesApp --target "My other app"     # when the project has several
```

The project is read each time, so what you change in Xcode counts at the next run. What is made from it stands in `xtool/` beside the project, which Git ignores, and can be deleted at any time.

| Taken | |
|---|---|
| Targets | The app, its app extensions (widgets, share, notifications…), frameworks and static libraries |
| Code | Swift, Objective-C, C and C++, with a bridging header |
| Packages | Swift packages, from the web and from folders, in the versions of the project's `Package.resolved` |
| Settings | Those of the project and the targets, `.xcconfig` files, `Info.plist` and what Xcode writes into it. `Debug`, or `Release` with `--release` |
| Asset catalogs | Colours, pictures (PNG, JPEG, HEIC, PDF, SVG) for light and dark, symbols, data, app icons, and the names that Xcode makes for them in Swift |
| Icon Composer | `.icon` files, drawn flat: without the glass effects |
| Texts | `.strings`, `.stringsdict` and string catalogs, with plurals |

| Not supported | |
|---|---|
| Storyboards and XIB files | An app that starts with a storyboard is refused |
| CocoaPods | Refused |
| Core Data models, Metal shaders, Core ML models | Left out. Shaders written as text in the code work |
| Build scripts and build plugins | Not run |
| Objective-C that uses the app's Swift (`App-Swift.h`) | Does not build |
| Watch apps, and App Intents in Shortcuts | Left out |
| Swift macros of packages that build only on a Mac | They run on your computer while it builds, so they must build there |

The build says what it left out. [Ice Cubes](https://github.com/Dimillian/IceCubesApp), a Mastodon app of some 45,000 lines with 13 packages of its own and four extensions, runs this way on Linux and Windows straight from its Xcode project. Reading Xcode projects is new: if one of yours does not build, [tell us](TROUBLESHOOTING.md#telling-us).

If a project cannot be read, a `Package.swift` and an `xtool.yml` beside it work too. A folder with an `xtool.yml` is always built from that one, not from its Xcode project. The versions are kept if you copy the project's `Package.resolved` (in `NAME.xcodeproj/project.xcworkspace/xcshareddata/swiftpm`) beside `Package.swift`.

## Run

Drop the project's folder on the window, or choose **Run an app…**. In a terminal:

```sh
ios run Hello                  # a project, an .app or an .ipa
ios run Hello --release        # optimised
```

It builds, installs, opens the app, and shows what it prints until the app ends or you press Ctrl-C. The app stays open after Ctrl-C. **F5** in the window runs the last one again.

Use `--release` to judge speed: a debug build of Swift is many times slower. [`examples/PerfTest`](../examples/PerfTest) measures it.

In Visual Studio Code, tasks do it; the first is on Ctrl+Shift+B. Put this into `.vscode/tasks.json`:

```json
{
  "version": "2.0.0",
  "tasks": [
    { "label": "Run on vPhone", "type": "shell", "command": "ios run .", "group": { "kind": "build", "isDefault": true }, "problemMatcher": [] },
    { "label": "Debug on vPhone", "type": "shell", "command": "ios debug .", "problemMatcher": [] }
  ]
}
```

With several devices, `-d` says which: `ios -d daily-build run Hello`. Without it, it is the one that runs.

## Read the output

`print`, `NSLog` and `Logger` all show up, in the window under **Output** and in the terminal of `ios run`.

```sh
ios logs Hello                 # follow an app that is already open
ios logs Hello --all           # with the messages of Apple's libraries in it
ios open Hello --follow        # open it again and follow
```

What the system itself says is in the device's log, `run.log`, in [its folder](INSTALL.md#where-files-are-kept).

## Debug

```sh
ios debug Hello
```

This opens Apple's debugger, `lldb`, before your code runs. Set breakpoints, then continue:

```
(lldb) b ContentView.swift:20
(lldb) c
```

| | |
|---|---|
| `b File.swift:20` | stop at a line |
| `c` | go on |
| `n`, `s`, `finish` | next line, into a function, out of it |
| `v` | the variables here |
| `p name`, `po name` | one value, or how the object describes itself |
| `bt` | how the program got here |
| Ctrl-C | stop the app where it is |
| `q` | leave |

Join an app that already runs. It stops where it is, and goes on when you leave the debugger:

```sh
ios debug Hello --attach
```

`--window` opens the debugger in a terminal of its own. In the app, **Debug** does the same. What follows `--` goes to lldb: `ios debug Hello -- -o "b crash" -o c`.

## Crashes

`ios run` shows a crash with functions and source lines, and ends with the exit code 1. In `ios debug`, the app stops at the line that caused it.

For an `.ipa` or `.app`, lines need its debug symbols. Without them you see the names of functions only.

## Try your app under other settings

They take effect at once, in every app. In the window: the settings on the right.

```sh
ios set appearance dark
ios set text-size 9            # 1 to 12, 4 is normal
ios set bold-text on
ios set reduce-motion on
ios set                        # how they are now
ios turn right                 # rotate; `ios turn upright` turns it back
ios fold open                  # unfold an iPhone Duo; also half, closed
```

## Look at the app's files

A device's disk is an ordinary folder. This prints where your app keeps its data, to open a database or change a file:

```sh
ios files Hello
```

`ios remove Hello` takes the app off the device, with its data.

## Scripts and automatic tests

Every step is a command, so a script can drive a device without a window:

```sh
#!/bin/sh
set -e
ios -d clean-install start --no-window
ios -d clean-install set appearance dark
ios -d clean-install run Hello.ipa &        # stays until the app ends
sleep 20
ios -d clean-install tap 0.5 0.58           # from 0 to 1: across, then down
sleep 1
ios -d clean-install shot after-tap.png
ios -d clean-install close Hello            # `ios run` ends too
wait $!                                     # 1 if the app crashed
ios -d clean-install stop
```

- `ios devices`, `ios systems`, `ios apps` and `ios set` take `--json`.
- Commands end with 0 when they worked, and with another code when not.
- `ios create test --from clean-install` copies a device that is off, for a fresh start each time.
- `ios url myapp://page` opens a link, to test your own URL schemes.

## Known limits

- `v` and `p` print a whole Swift array as "0 values". `po array`, `p array.count` and `p array[1]` are right.
- The sandbox is not enforced, so test permissions on a real iPhone.
- Not tried on Windows: a widget on the home screen, binary frameworks, FoundationModels' macros.

Something else? See [Troubleshooting](TROUBLESHOOTING.md).
