# Another KDE Plasma Taskbar 1.0.4 — System Tray Activation and Icon Consistency Fixes

This maintenance release fixes issues with restoring windows from the
system tray and keeping taskbar icons consistent. Testing Discord’s
Flatpak installation first exposed these issues.

## System tray window activation

Double-click an app icon in the tray or under **All System Tray Apps** to
bring its window forward. AKPT now treats the double-click as one request,
so apps that toggle visibility no longer open and immediately hide again.
The drag handler in the overflow menu also no longer intercepts clicks.

AKPT now checks for an existing window when you choose a recognized
**Open** or **Show** action from an app’s tray menu. If Discord is running
without a window, AKPT can reopen it through its installed launcher.

Built-in controls such as volume, Wi-Fi and notifications still respond
to a single click.

## Consistent task icons

Reopening an app from the tray could replace its themed taskbar icon with
the artwork supplied by its window. AKPT now keeps the launcher’s themed
icon or custom image when available. Window artwork remains a fallback
for apps without a usable launcher icon.

## Upgrading

Save your work and close Panel Studio. Verify and extract the archive
as shown below, then run `./install.sh` from the extracted folder as your
regular user. Your saved layout stays in place and previously running
supervised panels restart.

## Try it out

Put the archive and its matching checksum in the same folder. Run these
commands there, using a fresh folder for the extracted files.

```sh
sha256sum -c akpt-1.0.4.tar.gz.sha256
mkdir akpt-1.0.4
tar -xzf akpt-1.0.4.tar.gz -C akpt-1.0.4
./akpt-1.0.4/usr/bin/akpt-manager --version
./akpt-1.0.4/usr/bin/akpt-manager
```

The version check should print `AKPT 1.0.4`. In Studio, choose a free edge
and click **Apply and Start**. You can close Studio
and leave the taskbar running. To stop it, reopen Studio and select
**Stop Panel**.

## Install and start at login

From the directory containing `akpt-1.0.4`, run these commands as your regular user.
The installer needs Python 3.9 or newer and uses the prebuilt binaries.

```sh
cd akpt-1.0.4
./install.sh --autostart
```

To leave the Windows key with your current launcher, add
`--no-start-menu-rebind` to the install command.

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

All 30 tests passed in the clean Fedora 44 build. The same production
archive passed [isolated checks](ARCHITECTURE.md#repeatable-distribution-checks)
on Fedora 44 and 45. These covered all four binaries, offscreen rendering
of eight example layouts, installation, upgrades, backups and removal.
The automated Discord test used a simulated launcher. The tray fix was
also confirmed on a Plasma desktop with the Discord Flatpak.

SHA-256 for `akpt-1.0.4.tar.gz`

```text
31ec8d679ffc819910c832c2fad4ee0b9b576a372ed58c11f728e0eb02a8d85b
```
