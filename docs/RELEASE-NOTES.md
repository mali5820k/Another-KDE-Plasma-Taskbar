# Another KDE Plasma Taskbar 1.0.0 for Fedora 44

This x86-64 build runs on Fedora 44 with KDE Plasma and Wayland.
You can try it directly from the extracted folder. Keep your Plasma panel where it is
and try AKPT on another edge while you get a feel for it.

## What’s new in 1.0.0

- A new layout starts with one 50 px bottom panel on every display. Running
  apps appear in the center. There are no preset pins. Third-party tray icons
  start under the arrow. Existing saved layouts keep their settings.
- The starter panel uses the Centered pins menu and an 8 px floating margin
  that disappears when a window is maximized or tiled. Tray icons start at
  20 px with the [collapse button](GUIDE.md#system-tray) enabled.
- The tray includes clipboard history, brightness, audio, networking, power
  and notifications where available. The clock and Show Desktop sit at the end.
  Clock updates align with each system second, including after a delayed frame.
- A light-blue underline marks the focused app. Change its color under
  **Tasks → Style → Active underline**.
- Task icons leave a slot before the tray and grow toward the launcher.
  Folding or expanding the tray keeps the task row in place. Both ends
  of the row have room for the full highlight.
  When the row fills up, arrows switch rows without resizing the panel.
- Menus slide out from the taskbar and back on dismissal by default.
  **Glass gradient** is optional. Full-length floating panels leave equal
  gaps at both ends and hold their position while menus open and close.
  Show Desktop keeps the panel available.
- Updates restart the previously running supervised panels. On Wayland,
  `--autostart` opens Studio after installation. Only saved panels start at login.
- Studio can cancel a pending restart. A crash during an intentional
  stop leaves the taskbar closed. Starting a panel while it closes waits
  for the previous process to exit.
- Studio requests service activation asynchronously. One activation serves
  all panels started by Apply.
- Distributed panels leave the spaces between occupied regions out of
  their input area. Screen reservation still follows the whole edge.
- The installer checks for running copies and keeps rollback files until
  an update completes. See [upgrade and recovery](INSTALL.md#upgrade-with-a-backup).
- The fallback tray menu warns when quitting can force a background app
  to stop after three seconds.

## Try it out

Put the archive and its matching checksum in the same folder. Run these
commands there, using a fresh folder for the extracted files.

```sh
sha256sum -c akpt-1.0.0.tar.gz.sha256
mkdir akpt-1.0.0
tar -xzf akpt-1.0.0.tar.gz -C akpt-1.0.0
./akpt-1.0.0/usr/bin/akpt-manager --version
./akpt-1.0.0/usr/bin/akpt-manager
```

The version check should print `AKPT 1.0.0`. In Studio, choose a free edge
and click **Apply and Start**. You can close Studio
and leave the taskbar running. To stop it, reopen Studio and select
**Stop Panel**.

## Install and start at login

From the directory containing `akpt-1.0.0`, run these commands as your regular user.
The installer needs Python 3.9 or newer and uses the prebuilt binaries.

```sh
cd akpt-1.0.0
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

## What's included

- **Panel Studio.** Click an item in the preview to change it. Save whole
  layouts as presets or keep a theme to use on a different layout.
- **Multiple monitors.** Start with one taskbar across all displays or
  [link individual components](GUIDE.md#sync-panels) on separate panels.
- **Start menu.** Pick a [menu layout](GUIDE.md#edit-the-application-menu),
  change the icon and add a profile picture or power controls. The optional
  shortcut in `usr/share/akpt/akpt-launcher.kwinscript` opens the menu
  [under the pointer](GUIDE.md#open-the-menu-with-the-windows-key).
- **Apps and windows.** Reorder pins, choose a window from a hover preview
  and [repair a moved AppImage](GUIDE.md#reorder-and-pin-apps) without losing its place.
- **System tray.** Move icons between the panel and the overflow menu.
  Supported background apps without their own menu get a [Quit option](GUIDE.md#system-tray).
  Recognized Quit actions hide the icon immediately. AKPT gives the app
  three seconds to exit, then stops the verified tray process or Flatpak
  instance automatically. Unsaved changes can be lost.
- **Notifications.** App icons show the app’s own launcher count when
  available and otherwise count matching notification cards. Turn badges
  off under **Tasks → Style**. Critical alerts and reported crashes stay
  in the sidebar after their popups expire.
  Under **System tray → Layout → Incoming alerts · Plasma**, use
  [Match tray position](GUIDE.md#notifications-and-screenshots) or choose
  one of six positions. **Apply to Plasma** sets the desktop-wide position.
  The bell opens a sidebar or a small popup. Expand long messages
  individually and reopen saved Spectacle captures from their cards.

The archive includes `akpt-manager`, `akpt-panel`, `akpt-service`, `akpt-cli`,
the installer and uninstaller, the user service unit, two desktop entries,
the Studio icon, the optional shortcut and both license files.
It uses the system's Qt and LayerShellQt packages. Live thumbnails also
need KWin capture access and the KPipeWire QML plugin. See
[external licenses and credits](../ExternalLicenses.md).

## Package verification

The Fedora 44 x86-64 archive is `akpt-1.0.0.tar.gz`.
Its SHA-256 is `9f7637bcf4496097147fd35c25743398235f29ffbdab6de6cb0f14733bf750d6`.

All 28 tests passed locally and in the clean Fedora 44 build. The production
build has tests disabled. All four extracted executables report `AKPT 1.0.0`.
Installation, login preferences, upgrades, backup and removal passed in
temporary homes.

The [layouts and themes](../examples/README.md) are separate downloads.
Hardware acceleration, mixed scaling, suspend and extended desktop use
still need physical testing.
