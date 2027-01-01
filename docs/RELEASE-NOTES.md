# Another KDE Plasma Taskbar 1.0.2

## Fedora 45 startup fix

Panel Studio could fail before opening on Fedora 45 with Qt 6.12. The
terminal showed `Qt_6.11_PRIVATE_API` missing from `libQt6Qml.so.6`.

The 1.0.1 archive contained QML compiled ahead of time with Qt 6.11.
That generated code depended on private Qt interfaces tied to the build
machine’s Qt version. Fedora 45’s Qt 6.12 did not provide those symbols.

The release build now embeds the QML source and lets the installed Qt
compile it at load time. This removes that private dependency. You can
keep Fedora 45’s system Qt packages and use the prebuilt archive. We also
resolved the QML type and naming warnings reported by Qt 6.12.

## Upgrade from 1.0.0 or 1.0.1

Verify and extract the archive into a fresh directory, then run
`./install.sh` there as your regular user. This keeps your saved layout
and restarts previously running supervised panels. Close and reopen
Studio to use the new version. If you run directly from the archive,
launch Studio from the new directory.

## Try it out

Put the archive and its matching checksum in the same folder. Run these
commands there, using a fresh folder for the extracted files.

```sh
sha256sum -c akpt-1.0.2.tar.gz.sha256
mkdir akpt-1.0.2
tar -xzf akpt-1.0.2.tar.gz -C akpt-1.0.2
./akpt-1.0.2/usr/bin/akpt-manager --version
./akpt-1.0.2/usr/bin/akpt-manager
```

The version check should print `AKPT 1.0.2`. In Studio, choose a free edge
and click **Apply and Start**. You can close Studio
and leave the taskbar running. To stop it, reopen Studio and select
**Stop Panel**.

## Install and start at login

From the directory containing `akpt-1.0.2`, run these commands as your regular user.
The installer needs Python 3.9 or newer and uses the prebuilt binaries.

```sh
cd akpt-1.0.2
./install.sh --autostart
```

To reopen Studio, choose **Another KDE Plasma Taskbar** from the launcher or run
`~/.local/bin/akpt-manager`. The next time you sign in to KDE, the XDG
login entry starts your saved panels with Studio closed. Change this under
**Desktop → Displays → Start saved panels at login**. Run `./uninstall.sh`
from the same folder to remove the installation and keep your settings.

## Automatic crash recovery

If a taskbar crashes, `akpt-service` restarts it after two seconds. Other
panels keep running. **Stop Panel** closes a panel deliberately, so it
stays closed for the current session. **Apply and Start** or signing in
again with login startup enabled starts all saved panels. After five failures in 30 seconds, retries stop for that
panel. You can restart it from Studio.

The installer adds one systemd user service for all panels. If the
supervisor itself crashes, systemd restarts it after two seconds and the
supervisor restores the panels that were running. Check its status with
`systemctl --user status akpt.service` while a panel is open.

Running directly from the archive or without a systemd user manager still
gives you panel recovery. In those cases, if the supervisor itself exits,
use Studio to [start the panels again](INSTALL.md#crash-recovery).

## Package details

The x86-64 archive targets KDE Plasma on Wayland and uses the system Qt
and LayerShellQt libraries. It includes Panel Studio, the panel, supervisor,
CLI, installation scripts, systemd user unit, desktop entries, Studio icon,
optional KWin shortcut and [license notices](../ExternalLicenses.md).
Live thumbnails need KWin capture access and KPipeWire.

Built on Nobara 44 with Qt 6.11.2. All 28 tests passed in a separate
build. The production archive excludes test binaries.

## Verification

The same x86-64 archive passed on Fedora 44 with Qt 6.11.3 and Fedora 45
with Qt 6.12.1. The [isolated checks](ARCHITECTURE.md#repeatable-distribution-checks)
covered startup, offscreen rendering of all eight example layouts,
installation, upgrade, backup and removal. A full Plasma login session
was outside the scope of these checks.

The archive still requires the public Qt 6.11 API. It fails to start
with the older Qt libraries in Debian 13 (6.8.2) and Ubuntu 26.04 (6.10.2).

SHA-256 for `akpt-1.0.2.tar.gz`

```text
b886298dfb36bbc9b600bee8f53fcdb187485329735327a75eaaa4eb845647cf
```
