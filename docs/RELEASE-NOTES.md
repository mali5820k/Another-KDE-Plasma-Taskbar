# Another KDE Plasma Taskbar 1.0.1 · Notification hotfix

If your notifications stopped appearing after removing the last Plasma
panel, this update lets AKPT handle them directly. You can keep a single
taskbar without adding a desktop widget.

## What changed

- AKPT automatically handles incoming alerts when the desktop notification
  service is unavailable. Plasma takes over when its service returns.
  One running panel displays banners, even with multiple monitors.
- Flatpak alerts sent through KDE’s `plasmanotify` backend now reach the
  same banners and bell when AKPT handles notifications and the backend
  is available. AKPT steps aside when Plasma returns.
- While AKPT handles alerts, open the bell for **Do Not Disturb** and
  **Sounds**. Quiet alerts still reach history. Action buttons on active
  notifications send your choice back to the app.
- **Standard audio** is the default for AKPT alerts. Choose **System
  notifications** in the bell to use the desktop’s notification volume.
  **Test sound** previews the chime without creating a notification.
  All panels remember the same channel across restarts.
- Timed AKPT banners show a thin countdown bar. When it runs out, the
  banner disappears and ordinary messages stay in the bell.
- History stays in memory when Plasma takes over. Messages missed before installing the fix cannot be recovered.
- **Reserve space for this panel** now tells Plasma to keep desktop icons
  and banners clear of the taskbar, including its floating margin.
- Fixed tray tooltips that showed `xdg-dbus-proxy` for some Flatpak apps.
  AKPT now checks the app’s Flatpak ID and tray tooltip when the title is missing.

New and existing layouts use the fallback by default. To opt out, clear
**System tray → Layout → Handle alerts if Plasma is unavailable** on each
panel. [Notification settings](GUIDE.md#notifications-and-screenshots)
cover banner placement and sound playback. Sounds use the installed
`canberra-gtk-play` or `pw-play` and local audio assets.

## Upgrade from 1.0.0

Verify and extract the download below, then run `./install.sh` inside
the new folder. This keeps your layout and restarts previously running
supervised panels. Reopen Studio to use the new controls. Use
`./install.sh --autostart` if you also want the panels to start at login.

## Try it out

Put the archive and its matching checksum in the same folder. Run these
commands there, using a fresh folder for the extracted files.

```sh
sha256sum -c akpt-1.0.1.tar.gz.sha256
mkdir akpt-1.0.1
tar -xzf akpt-1.0.1.tar.gz -C akpt-1.0.1
./akpt-1.0.1/usr/bin/akpt-manager --version
./akpt-1.0.1/usr/bin/akpt-manager
```

The version check should print `AKPT 1.0.1`. In Studio, choose a free edge
and click **Apply and Start**. You can close Studio
and leave the taskbar running. To stop it, reopen Studio and select
**Stop Panel**.

## Install and start at login

From the directory containing `akpt-1.0.1`, run these commands as your regular user.
The installer needs Python 3.9 or newer and uses the prebuilt binaries.

```sh
cd akpt-1.0.1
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

Built on Nobara 44 with tests disabled in the production binaries. All
28 tests passed in a separate build. Installation, upgrade, backup and
removal passed in disposable homes.

SHA-256 for `akpt-1.0.1.tar.gz`

```text
dda58d8cc77e5c37ebbd3263185c5a7162676928e562065ad898d7042d76ee60
```
