# Troubleshooting

Most answers are in the device's log. In the window: **Open folder** on the device's page, then `run.log`. The folder is `devices/NAME` in [the place for your system](INSTALL.md#where-files-are-kept).

## Installing on Windows

**"Windows protected your PC".** The installer is not signed yet. If it came from this project, choose **More info**, then **Run anyway**. On a PC with Smart App Control switched on there may be no such choice.

**The installer says that something still runs.** Turn off your devices and close the app, then try again.

**"The iPhone SDK is missing", "Swift, which is not installed".** Set up [the Swift tools](APPS.md#on-windows), and open a new terminal after installing them.

## Setting up iOS

**It stopped in the middle.** Start it again, in the app or with the same `ios setup`. The download goes on where it was.

**Not enough space.** Setting up needs more than it keeps: [the numbers](INSTALL.md#requirements). **Change…** puts the devices on another disk.

**"Windows cannot keep upper and lower case apart there".** Version 0.1.0 says so on many drives other than C:. Update, then start the setup again: what was downloaded stays. If a newer version says it too, the reason is behind it; the drive has to be an NTFS one, not exFAT.

**An untested model does not start.** That can happen; only [these](../README.md#what-was-tried) were tried. Take one marked "Tested".

## A device

**It is slow for the first minute.** iOS starts hundreds of programs at first. After an update, the first start also translates iOS again.

**A new device shows the Apple logo with a bar for minutes.** The system it is a copy of was not finished: version 0.1.0 could stop it too early. The next `ios create` finishes it, once, and the devices made after that start at once.

**It uses a lot of memory.** About 5 GB on Linux and 8 to 9 GB on Windows is normal after some minutes, more with heavy apps open. If it is much more, look into `systems/ID/aot`: without `system.a64` there, every program translates iOS for itself. Turn all devices off and start one from a terminal to see why it was not made:

```sh
ios -d my-phone start
```

If your computer has little memory, make the device [slim](COMMANDS.md#slim-devices).

**It does not start, or the screen stays black.** Check that your graphics driver is new and has Vulkan. On Windows, Intel graphics (tried: UHD 770) is not reliable yet: the picture can stop, at the Apple logo or when an app opens, and `run.log` says that the `VkDevice was lost`. Stop the device and start it again; a slim device has the best chance. Then look at the end of `run.log`.

**There is no sound on Linux.** The program plays through ALSA's `default` device: `speaker-test -c 2 -l 1` should be heard. With PipeWire that needs the package `pipewire-alsa`. If `run.log` says `this computer plays no sound`, the device was not found; turn the phone off and on after a change.

**Windows says it is out of memory.** Windows counts what programs were promised, some 16 GB for a device. Close other programs, or let Windows choose the size of the page file. A [slim](COMMANDS.md#slim-devices) device was promised 8 GB.

## An app

**"encrypted".** It is from the App Store. Use a build of your own, or one that its makers publish as a plain `.ipa`.

**It opens and ends at once.** `ios run` shows why. If there is no message, look at the end of `run.log`.

**Its output is missing.** `ios logs APP --all` adds the messages of Apple's libraries.

**It works here and not on a real iPhone.** The sandbox is not enforced here, so permissions and file access can differ. Always try on a real one.

## Telling us

Open an [issue](https://github.com/YahiaAngelo/vphone-launcher/issues/new/choose) and choose the form that fits. It asks for a report, which this prints:

```sh
ios report
```

It names your system, processor, graphics card and devices, and ends with the last lines of the log. Your user name and email addresses are taken out. Read it first all the same: it can hold names of files and apps of yours.
