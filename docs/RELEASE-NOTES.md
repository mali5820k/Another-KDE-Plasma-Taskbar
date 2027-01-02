# Another KDE Plasma Taskbar 1.0.3

## Open the Start menu with the Windows key

When you run `./install.sh` in Plasma on Wayland, AKPT sets up the Windows
key (**Meta**) automatically if it’s free or assigned to Plasma’s launcher.
Press Meta to open or close the menu on the display under your pointer.
The installer keeps custom AKPT shortcuts and unrelated Meta bindings.

- **Keep your current launcher or undo automatic setup** with
  `./install.sh --no-start-menu-rebind`. Upgrades remember this choice.
- **Opt back in** with `./install.sh --start-menu-rebind`.
- **Uninstalling** releases the automatic binding and restores Plasma’s
  previous launcher shortcut if the key is available.

## Choose a different shortcut in Panel Studio

Select **Start menu → Layout → Set keyboard shortcut…**. Press and release
the Windows key (**Meta**) or type a key combination, then choose **Save
shortcut**. If another launcher catches the Windows key, choose **Use Meta**.

Studio installs and enables the bundled KWin script for your account and
saves the shortcut in KDE. If the key is taken, Studio shows which action
uses it and asks before reassigning it. The shortcut toggles the menu on
the display under your pointer.

You can change the same binding in KDE under **Open menu at pointer**.
To remove it in Studio, choose **Clear → Clear shortcut**. Saving takes
effect immediately. Setup requires KWin and KDE’s `kwriteconfig6` utility.
[Shortcut guide](GUIDE.md#open-the-menu-with-the-windows-key)

## Fewer surprises when building from source

On Fedora, Nobara, Arch, CachyOS, Debian and Ubuntu, `./install.sh` checks
for missing development packages before starting a source build. It shows
the package command and asks before running it. Only the package manager
needs administrator privileges. Press Enter to decline.

Run `./install.sh --build-deps` to preview the package list. The binary
archive and reusable builds skip this step. [Source installation](INSTALL.md)

## Upgrading

Save your work and close Panel Studio before updating. Extract the new archive into a fresh folder and run
`./install.sh` inside it as your regular user. Your saved layout stays
in place and previously running supervised panels restart. Reopen Studio
to see the new shortcut editor.

## Try it out

Put the archive and its matching checksum in the same folder. Run these
commands there, using a fresh folder for the extracted files.

```sh
sha256sum -c akpt-1.0.3.tar.gz.sha256
mkdir akpt-1.0.3
tar -xzf akpt-1.0.3.tar.gz -C akpt-1.0.3
./akpt-1.0.3/usr/bin/akpt-manager --version
./akpt-1.0.3/usr/bin/akpt-manager
```

The version check should print `AKPT 1.0.3`. In Studio, choose a free edge
and click **Apply and Start**. You can close Studio
and leave the taskbar running. To stop it, reopen Studio and select
**Stop Panel**.

## Install and start at login

From the directory containing `akpt-1.0.3`, run these commands as your regular user.
The installer needs Python 3.9 or newer and uses the prebuilt binaries.

```sh
cd akpt-1.0.3
./install.sh --autostart
```

To reopen Studio, choose **Another KDE Plasma Taskbar** from the launcher or run
`~/.local/bin/akpt-manager`. The next time you sign in to KDE, the XDG
login entry starts your saved panels with Studio closed. Change this under
**Desktop → Displays → Start saved panels at login**. Run `./uninstall.sh`
from the same folder to remove the installation and keep your settings.

For startup and crash recovery details, see the [installation guide](INSTALL.md#crash-recovery).

## Package details

The x86-64 archive targets KDE Plasma on Wayland and uses the system Qt
and LayerShellQt libraries. It includes Panel Studio, the panel, supervisor,
CLI, installation scripts, systemd user unit, desktop entries, Studio icon,
optional KWin shortcut and [license notices](../ExternalLicenses.md).
Live thumbnails need KWin capture access and KPipeWire.

## Verification

The prebuilt x86-64 archive requires Qt 6.11 or newer and LayerShellQt 6.
The clean Fedora 44 build passed all 30 tests. A separate production
build produced the archive without test binaries.

| Same archive tested on | System Qt | LayerShellQt | Result |
| --- | --- | --- | --- |
| Fedora 44 | 6.11.3 | 6.8.4 | Passed |
| Fedora 45 | 6.12.1 | 6.8.4 | Passed |

The [isolated checks](ARCHITECTURE.md#repeatable-distribution-checks)
verified all four binaries reported `AKPT 1.0.3` and had no version-specific
private Qt dependencies. Studio opened offscreen and the panel rendered
all eight example layouts. Installation, upgrades, login settings, backup
and removal passed in temporary accounts. These checks used offscreen
rendering and did not exercise a full Plasma login or physical keyboard.

SHA-256 for `akpt-1.0.3.tar.gz`

```text
dfdf7549caea5307f84bc1b95d333bb8db4d9c3e72c65cacde6139a1b0bfd7e6
```
