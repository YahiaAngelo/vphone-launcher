# Commands

`ios help` prints a short version of this page.

`ios -d DEVICE COMMAND` says which device a command is for. Without `-d`, it is the one that runs, or else the one that ran last. Several can run at once.

## Devices

| | |
|---|---|
| `ios devices [--json]` | The devices here |
| `ios systems [--all] [--json]` | The iPhones and iPads that a device can be, and which are ready. `--all`: with every iOS version |
| `ios setup [MODEL \| FILE.ipsw] [--ios VERSION] [--model MODEL]` | Gets a model and its iOS ready, from Apple's download or a file. Once for each |
| `ios create NAME [--model MODEL] [--ios VERSION]` | A new device, with the newest iOS that is ready, or VERSION |
| `ios create NAME --slim [--keep search,photos] [--all-apps]` | A new [slim device](#slim-devices). `--all-apps`: with all of Apple's apps |
| `ios create NAME --from DEVICE` | A copy of a device that is off |
| `ios rename DEVICE NAME` | |
| `ios delete DEVICE [--yes]` | Deletes it with everything on it. `--yes`: without asking |

## On and off

| | |
|---|---|
| `ios start [--no-window]` | Starts the device and opens its window |
| `ios stop`, `ios status` | |
| `ios app` | The app: all devices in one window |
| `ios report` | What to put into an [issue](TROUBLESHOOTING.md#telling-us): the versions, this computer, and the last messages of the device, without your name or email |

## Slim devices

A slim device needs less memory and starts faster, as some 230 services that an app under test seldom needs do not start. In the app it is a switch in "New device" and in a device's Info.

| | |
|---|---|
| `ios slim on` | From the next start of the device on |
| `ios slim on --keep search,photos` | The same, but these categories stay |
| `ios slim off` | A device with everything again |
| `ios slim` | How it is, the categories, and what does not work without each |

Measured on Windows with one iPhone 16 and five of Apple's apps opened, in both cases the same device:

| | Everything | Slim |
|---|---|---|
| Memory of the computer | 8.7 GB | 5.1 GB |
| Promised by Windows | 13.4 GB | 8.3 GB |
| Programs | 232 | 111 |
| Ready after | 25 s | 13 s |

Without `--keep`, widgets stay empty, and push notifications, Siri, Spotlight, iCloud, in-app purchases, universal links, HealthKit and what needs contacts or calendars may not work. Keep the category if your app uses it.
A **new** slim device also comes without most of Apple's apps, about as Xcode's simulator, and takes some 860 MB less of the disk. Safari, Photos, Files, Contacts, Calendar, Reminders, Maps, Health, Wallet, Messages, Phone, Shortcuts, Passwords, Preview and Settings stay.
The first one of an iOS version takes some minutes longer, as that system is prepared once and kept (some 3 GB). A bar tells how far it is; the time left is an estimate. `ios slim off` brings the services back, not the apps: for those make a new device. A device that is made slim later keeps its apps.

The categories are from [simslim](https://github.com/MobAI-App/simslim), which does this for Apple's simulators; `hardware` is our own.

## Your apps

WHAT is an Xcode project or its folder, a folder with an `xtool.yml`, an `.app` or an `.ipa`. APP is an app's name or its bundle identifier.

| | |
|---|---|
| `ios run WHAT [--release] [--target NAME] [--all]` | Builds, installs, opens, and follows it until it ends or Ctrl-C. Ends with 1 if the app crashed. `--target`: which app, if an Xcode project has several. `--all`: with the messages of Apple's libraries |
| `ios debug WHAT [-- LLDB ARGUMENTS]` | The same in lldb, stopped before the app's own code |
| `ios debug WHAT --attach` | lldb on an app that already runs |
| `ios debug WHAT --window` | lldb in a terminal window of its own |
| `ios logs APP [--all]` | Follows an app that is open |
| `ios apps [--all] [--json]` | The apps that are not Apple's. `--all`: every app |
| `ios open APP [--follow]` | |
| `ios close APP`, `ios remove APP` | `remove` deletes its data too |
| `ios files APP` | The folder on this computer with the app's data |
| `ios url URL` | Opens a link |

## Screen and touch

X and Y go from 0 to 1, from the upper left, in the picture as `ios shot` shows it.

| | |
|---|---|
| `ios shot [FILE.png]` | A picture of the screen |
| `ios tap X Y [SECONDS]` | With SECONDS the finger stays down that long |
| `ios drag X Y X2 Y2`, `ios home` | |
| `ios turn [right \| left \| upside-down \| upright \| next \| back]` | Turns the device. Without a word: how it is |
| `ios fold [open \| half \| closed]` | A device that folds. Without a word: how it is |

## Settings

`ios set` lists them, `ios set NAME VALUE` changes one at once.

| Name | Value |
|---|---|
| `appearance` | `light`, `dark` |
| `text-size` | `1` to `12`; `4` is normal |
| `bold-text`, `contrast`, `reduce-motion`, `reduce-transparency` | `on`, `off` |
| `auto-lock` | `on` (after a minute), `off` (a new device), or the seconds, 30 or more |

## Keys in the window

| | |
|---|---|
| Esc | Home |
| F1 | Lock or wake |
| F2 | Show or hide the panel on the right |
| F3 | Fold or unfold |
| F4 | Only the device, in a small window |
| F5 | Run the last app again |
| Ctrl+Right, Ctrl+Left | Turn the device |

## Variables

| | |
|---|---|
| `VPHONE_LAUNCHER_DATA` | Another folder for devices and iOS versions |
| `IOSRUN_BUDGET` | From how many GB on idle programs of iOS are ended: 4.5 on Linux, 3 on Windows; 0 for never |

More of them, for work on the engine: [Working on this program](DEVELOPING.md#look-inside-a-device).
