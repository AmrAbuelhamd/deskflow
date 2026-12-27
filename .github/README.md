# Deskflow with file copy

A fork of [Deskflow](https://github.com/deskflow/deskflow), the free and open-source app that lets one keyboard and mouse control several computers. It follows Deskflow's releases and adds:

- **Copy and paste files between computers.** Copy files or folders in Finder and paste them in Explorer, or the other way round, with the usual ⌘C/Ctrl+C and ⌘V/Ctrl+V. Copying sends only names and sizes; the content moves when you paste, over its own encrypted connection, so the pointer never waits for it.
- **No pointer freeze after copying something big.** A large clipboard, such as a big image, is sent in the background instead of holding up the keyboard and mouse.
- **One monitor for both computers.** For a monitor cabled to both, the computer it doesn't show stops using it, so that computer's pointer and windows don't disappear onto it. A menu item switches the monitor between the computers. See [Sharing a monitor](#sharing-a-monitor).
- **An Android phone as one more screen.** Move the pointer onto a phone that's plugged into the server, and click, type, copy and paste there. It works over USB, with no app on the phone. See [Using an Android phone](#using-an-android-phone).
- **A name that always leads to the cable.** With a network cable plugged in and Wi-Fi on, a Mac's name can lead to either. A Mac that's the server gets a second name that only leads to its cable, for Deskflow and for shared folders. See [Always using the cable](#always-using-the-cable).

Everything else works as in Deskflow; see [Deskflow's README](https://github.com/deskflow/deskflow#readme) for setting it up.

## Download

The [latest release](https://github.com/AmrAbuelhamd/deskflow/releases/latest) has:

| Computer | File |
|---|---|
| Mac with Apple silicon | `deskflow-<version>-macos-arm64.dmg` |
| Windows (x64) | `deskflow-<version>-win-x64.msi`, or the portable `.zip` |

Releases are named after the Deskflow release they're built on, plus `-amr.<n>`, e.g. `1.27.0-amr.4`.

Apple and Microsoft haven't signed these builds, so the first install asks for confirmation:

- **Mac:** if macOS can't check Deskflow for malware, open System Settings → Privacy & Security and click **Open Anyway**. Then allow Deskflow under **Accessibility**, as any Deskflow needs.
- **Windows:** if SmartScreen says it protected your PC, click **More info**, then **Run anyway**.

## Copying files

Install this fork on each computer you want to copy files between, and keep TLS on, as it is by default. Computers running stock Deskflow still work with it, just without file copying.

- **Mac to Windows:** Explorer reads the files from the Mac while it pastes, with its usual progress window and Cancel button.
- **Windows to Mac:** files in a Windows shared folder that the Mac has mounted are copied by Finder straight from the share; macOS asks once whether Deskflow may access network volumes. Other files are downloaded when you paste, and Finder waits until they're there, so items over about 10 GB are refused; copy those from a shared folder.
- Only files you've copied can be read, and they're read as the person signed in on the computer they come from.
- File content uses the port after Deskflow's own (24801 by default) on the server, so a firewall there has to allow it.

Tested with a Mac as the server and a Windows PC as the client. File copying isn't available on Linux.

Known limits on Windows: a file whose path inside a copied folder is 260 characters or longer is skipped, and two names that differ only in characters Windows doesn't allow can end up the same.

## Sharing a monitor

This is for one monitor cabled to both computers, for example by DisplayPort to the Mac and HDMI to Windows. A monitor keeps every input connected while it shows one of them. So the computer it doesn't show keeps using it, and that computer's pointer and windows go where nobody can see them. With this turned on:

- **While the monitor shows the other computer,** the Mac stops using it. The Mac's windows move to its own screen and come back when the monitor shows the Mac again. The Mac asks the monitor once a second, over DDC/CI, which computer it shows.
- **While the monitor shows the Mac,** Windows uses only its own screen. When the monitor shows Windows again, Windows goes back to the Win+P mode it had.
- **To switch from the menu,** open Deskflow's menu, in the menu bar or the tray. It shows **Show the other computer on the monitor** or **Show this computer on the monitor**, whichever computer the monitor doesn't show. The monitor's own buttons work too.

To turn it on:

1. In the monitor's own menu, turn on DDC/CI.
2. On both computers, open **Preferences** and check **Stop using a shared monitor while it shows the other computer**.

It's made for a Mac with Apple silicon as the server and a Windows PC as the client. The Mac's input is taken to be the monitor's DisplayPort input, or its USB-C input if it has no DisplayPort. If that's wrong, set `sharedMonitorInput` and `sharedMonitorOtherInput` under `[core]` in Deskflow's settings file to the VCP 0x60 values of the two inputs, for example `0x11` for HDMI-1.

## Using an Android phone

The pointer moves onto a phone plugged into the server as it does onto another computer, and the server's keyboard types there. Text copied on the phone can be pasted on the computers, and the other way round.

Nothing is installed on the phone. Deskflow copies a small helper to it through the cable and starts it, and both are gone from the phone when Deskflow stops, the cable is pulled out or the phone is switched off in the menu.

To set it up:

1. The server needs Android's `adb`, which comes with Android Studio or the [platform tools](https://developer.android.com/tools/releases/platform-tools).
2. On the phone, turn on **USB debugging** in the developer options. Plug it into the server and allow debugging when the phone asks.
3. In Deskflow's menu, in the menu bar or the tray, check **Use the phone**. The phone becomes a screen beside the server's. To move it to another side, use **Configure Server**.

How it works there:

- A click is a tap, and dragging is a swipe. A right click goes back, and a middle click goes to the home screen.
- Command and Ctrl both work as Ctrl, so ⌘C and Ctrl+C both copy.
- Only text is copied to and from the phone.

**Testing apps on the same phone:** `deskflow-core phone off` makes Deskflow leave the phone alone, and `deskflow-core phone on` ends that. If you forget to, it ends by itself after two hours; `deskflow-core phone off 30` makes it 30 minutes. The other computers stay connected. On a Mac, the command is in `/Applications/Deskflow.app/Contents/MacOS`.

Tested with a Mac as the server, on a phone with Android 13 and in emulators with Android 14 and 17. It needs Android 10 or later. From Android 14 on, letters of other languages than English are pasted one at a time, so typing them is slower.

## Always using the cable

A Mac that has both a network cable and Wi-Fi answers to its name, such as `MyMac.local`, on both. Another computer that looks the name up gets either of them, so its connection may go over Wi-Fi.

While Deskflow runs on the Mac as the server, the Mac also has a second name: its own with `-cable` added, such as `MyMac-cable.local`. Only the cable answers to it, and it stays the same when the router hands out new addresses, or when macOS changes `MyMac` to `MyMac-2` because another device has that name.

1. Start Deskflow on the Mac. If macOS asks whether Deskflow may find devices on your local network, click **Allow**. Deskflow's window then shows the **Cable-only name**.
2. On the other computer, enter that name in Deskflow under **Connect to**.
3. For the Mac's shared folders, use it in place of the Mac's name too, for example `\\MyMac-cable.local\share` in Explorer. Windows keeps a password for each name, so it asks for the Mac's user name and password once more.

Good to know:

- Nothing falls back to Wi-Fi. While the cable is out, or Deskflow isn't running on the Mac, the name leads nowhere.
- When the Mac's address changes, Windows can take up to two minutes to use the new one.
- If two Macs on the network run Deskflow as the server, give them names that differ in more than a number at the end.
- The other computer doesn't need this fork for it, or a new version of it.

## Updating

Install a newer release over the old one; your settings stay. On a Mac, [`deskflow-update.sh`](https://github.com/AmrAbuelhamd/deskflow/blob/amr/main/.github/fork/deskflow-update.sh) installs the latest release in one step, and can also put the Windows installer in a Windows folder the Mac has mounted.

## How this fork stays current

GitHub Actions in this repository build and test both installers for every pull request, and:

- **Fork sync** (daily) merges each new Deskflow release, builds and tests it, and publishes it here. If a release doesn't merge cleanly, it opens an issue instead.
- **Fork canary** (weekly) tries Deskflow's unreleased changes and opens an issue if they would break this fork.

They use these repository secrets:

| Secret | What it's for |
|---|---|
| `FORK_CODESIGN_P12` (base64), `FORK_CODESIGN_P12_PWD`, `FORK_CODESIGN_ID` | Signing the Mac app with one certificate, so macOS keeps Deskflow's permissions across updates. Without them the app is signed ad hoc, and each update needs its permissions granted again. |
| `FORK_DEPLOY_KEY` | A deploy key with write access, for pushing upstream changes that touch workflow files. |

## License

The same as Deskflow: GPL-2.0 with the OpenSSL exception. See [LICENSE](https://github.com/AmrAbuelhamd/deskflow/blob/amr/main/LICENSE).
