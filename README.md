# Another KDE Plasma Taskbar

AKPT is a customizable taskbar for KDE Plasma on Wayland. Start with one bar across all your screens, or give each display its own layout and keep just the parts you want in sync.

![Everyday panel with centered applications, system controls and clock](docs/images/everyday.png)

[Install](#install-for-your-account) · [Try the binary release](docs/RELEASE-NOTES.md#try-it-out) · [Visual guide](docs/GUIDE.md) · [Download layouts and themes](examples/README.md) · [Recovery and removal](docs/INSTALL.md)

Your first panel floats until a window is maximized or tiled. **Nothing is pinned for you.** The screenshots use sample apps to show how each layout fills up.

The tray starts with clipboard history (via Klipper), brightness, audio, networking, power and notifications where available. Use **»|** to fold the tray. The arrow, clock and Show Desktop stay in place. Third-party tray apps start under the arrow.

**Separate the launcher, apps and tray** while keeping one taskbar.

![Islands with wallpaper showing through the gaps](docs/images/islands.png)

**Prefer names next to your icons?** Switch the task display and give the buttons more room.

![Traditional panel with Files, Web and Editor labels](docs/images/labels.png)

**Panel Studio** lets you click a component in the preview, change its settings and see how it fits before applying. You can design a launcher, add widgets and save the result as a preset.

![Panel Studio with the hierarchy, canvas and inspector](docs/images/studio.png)

[Set up displays](docs/GUIDE.md#show-panels-on-multiple-displays) · [Sync components](docs/GUIDE.md#sync-panels) · [Windows key](#open-the-start-menu-with-the-windows-key) · [Design a menu](docs/GUIDE.md#edit-the-application-menu) · [Organize the tray](docs/GUIDE.md#system-tray) · [Place incoming alerts](docs/GUIDE.md#notifications-and-screenshots) · [Create a widget](docs/WIDGETS.md)

<details>
<summary>Notifications, sounds and Do Not Disturb</summary>

**Using AKPT as your only panel?** You can remove the last Plasma panel
without adding a Notifications widget to your desktop. AKPT handles alerts
automatically when the desktop notification service is unavailable.
Plasma takes over again when its service returns.

On KDE, the same fallback also handles Flatpak alerts sent through the
`plasmanotify` portal backend when that endpoint is free. No per-app
D-Bus overrides or changes to your portal configuration are needed.

While AKPT handles alerts, click the bell to turn on **Do Not Disturb**
or switch **Sounds** off. Do Not Disturb silences alerts and hides banners
while keeping ordinary messages in history.

A thin bar shows how much time is left on each timed banner. You can use
the app’s action buttons in the banner or the bell while the alert is active.
When the banner expires, ordinary messages stay in the bell until you dismiss
them or stop the panel.

The bell defaults to **Standard audio**, which plays alerts like regular
application audio. Choose **System notifications** to follow the desktop’s
notification volume instead. Click **Test sound** to hear the default chime
without adding anything to your history. All AKPT panels share this choice.

**Choose a display.** Leave **System tray → Layout → Handle alerts if Plasma
is unavailable** enabled on your preferred panel. With several eligible
panels, only one shows banners. To opt out, uncheck it on every panel and
click **Apply**.

**Position banners.** In Panel Studio, select **System tray → Layout → Incoming alerts · Plasma**.
Choose **Match tray position** to preview the closest of six positions.
**Apply to Plasma** changes banner placement across your desktop.
Plasma controls animation while it handles alerts.

![Incoming alerts with Bottom right selected for a tray at the bottom right](docs/images/banners.png)

</details>

## Install for your account

You'll need Python 3.9 or newer. Run the installer as your regular user.

- **Binary release (x86-64)** — [Verify and extract](docs/RELEASE-NOTES.md#try-it-out)
  the AKPT archive and open a terminal in the folder containing `usr/`
  and `install.sh`. [Skip to installation](#install-and-start-at-login).
  Check the [tested systems and
  runtime requirements](docs/RELEASE-NOTES.md#verification) before downloading.
- **Source checkout or GitHub’s “Source code” download** — [Run the
  installer](#install-and-start-at-login) from the project folder. It reuses
  a current build when available. Before compiling, it checks for missing
  packages on Fedora, Nobara, Debian, Ubuntu, Arch and CachyOS. It shows
  the exact command and asks before installing anything with `sudo`.

### Source build packages

You can skip this section for a prebuilt archive. If you'd rather install
dependencies yourself, use the command for your distribution below.
Only the package manager needs `sudo`. Run AKPT’s scripts as your regular user.

**Fedora and Nobara**

```sh
sudo dnf install python3 gcc-c++ cmake make \
  qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qtwayland-devel \
  layer-shell-qt-devel wayland-devel wayland-protocols-devel
```

If CMake reports a missing `LayerShellQtConfig.cmake`, the package that
provides it is `layer-shell-qt-devel`. You can run the prebuilt panel with
the runtime library alone, but compiling it requires the development files.

<details>
<summary>Arch Linux and CachyOS</summary>

```sh
sudo pacman -S --needed python base-devel cmake qt6-base qt6-declarative \
  layer-shell-qt wayland wayland-protocols
```

</details>

<details>
<summary>Debian and Ubuntu</summary>

Package versions vary by release. Older LayerShellQt packages can lack
the panel APIs AKPT needs even with the development files installed.
Check the [compatibility notes](docs/RELEASE-NOTES.md#verification).

```sh
sudo apt update
sudo apt install python3 build-essential cmake qt6-base-dev qt6-declarative-dev \
  qt6-wayland-dev liblayershellqtinterface-dev libwayland-dev libwayland-bin \
  wayland-protocols qml6-module-qtquick qml6-module-qtquick-controls \
  qml6-module-qtquick-dialogs qml6-module-qtquick-layouts qml6-module-qtquick-templates \
  qml6-module-qtquick-window qml6-module-qtqml qml6-module-qtqml-models \
  qml6-module-qtqml-workerscript
```

</details>

With Python 3 installed, `./install.sh --build-deps` prints the suggested
build packages for your distribution without installing anything.

### Install and start at login

Run this from the extracted binary folder or the source checkout.
In a running Plasma Wayland session, installation also sets the **Windows
key (Meta)** to open AKPT if the key is free or opens Plasma’s launcher.
To keep your current binding, add `--no-start-menu-rebind` to the command.

```sh
./install.sh --autostart
```

On a Wayland desktop, `--autostart` opens **Panel Studio** as soon as the
installation finishes. Choose a free screen edge and click **Apply and Start**.
You'll get the same taskbar on each monitor. At future sign-ins, only your
saved taskbars start. Studio stays closed.

To reopen Studio, choose **Another KDE Plasma Taskbar** in your launcher or
run `akpt-manager`. If your shell can’t find it, use `~/.local/bin/akpt-manager`.
Run `akpt-manager --version` to check which version is on your path.

[Crash recovery](docs/INSTALL.md#crash-recovery) works even with Studio closed. On a fresh
install, leave off `--autostart` to start AKPT manually. You can change
that later under **Desktop → Displays → Start saved panels at login**.
[Back up or upgrade an installation](docs/INSTALL.md#upgrade-with-a-backup).

### Open the Start menu with the Windows key

After starting your panel, press **Meta** to toggle the Start menu on
the display under your pointer. The installer enables the bundled KWin
script for your account. It leaves unrelated Meta bindings and existing
AKPT shortcuts alone.

To skip this setup or undo an automatic assignment, run the installer
again in Plasma. AKPT restores the previous launcher binding if available
and remembers your opt-out during upgrades.

```sh
./install.sh --no-start-menu-rebind
```

Run `./install.sh --start-menu-rebind` to opt back in. Uninstalling also
releases an automatically assigned key. A newer assignment to another
action takes priority.

**Prefer another shortcut, or running directly from the archive?**

1. In Panel Studio, choose **Start menu → Layout → Set keyboard shortcut…**.
2. Press and release the Windows key, or type a combination. If your
   current launcher intercepts the key, click **Use Meta**.
3. Click **Save shortcut**. If another action uses the key, Studio names
   it and asks before you **Reassign** it.

![Start menu settings with Meta ready to save](docs/images/save-key.png)

Studio enables the bundled KWin script and saves the shortcut directly in
KDE. It works on the display under your pointer. You can change the same
binding in KDE’s Shortcuts settings.

**Using an older version without the button?** In **System Settings → KWin
Scripts → Install from File**, choose
`~/.local/lib/akpt/akpt-launcher.kwinscript`. If you extracted the archive
without installing it, use `usr/share/akpt/akpt-launcher.kwinscript` inside
that folder. Enable **Another KDE Plasma Taskbar — Launcher shortcut**,
click **Apply**, then open **System Settings → Shortcuts**. Search for
**Open menu at pointer**, assign **Meta** or another shortcut and click **Apply**.
[Change or remove the shortcut](docs/GUIDE.md#open-the-menu-with-the-windows-key).

### Check that your taskbars are running

AKPT installs one systemd user service, **`akpt.service`**. It runs
`akpt-service`, which supervises the `akpt-panel` processes. Panel Studio
(`akpt-manager`) can stay closed.

If you enabled autostart, your saved panels should appear after you sign
back in, with Studio closed. To check them after login or a manual start,
run this in your desktop session without `sudo`.

```sh
systemctl --user status akpt.service
```

Look for **active (running)**. **Inactive** is normal after you stop the
last panel. AKPT starts the service on demand. The **Start saved panels
at login** setting uses the XDG Autostart entry `org.akpt.StartPanels.desktop`,
so you don’t need to enable the unit manually.

To check each panel individually, ask the supervisor for its current state.
This also works when running from `build/` without an installed unit.

```sh
busctl --user call org.akpt.Supervisor /Supervisor org.akpt.Supervisor panelStates
```

Each panel ID should show `Running`. If you see `Recovering` or `Failed`,
see [Crash recovery](docs/INSTALL.md#crash-recovery).

## Build and run

Want to try it without installing anything in your account? Build it in
the project folder. You'll need a C++23 compiler, CMake 3.22 or newer,
Qt 6.8 or newer, LayerShellQt 6 and the Wayland client development files.

Install the [source build packages](#source-build-packages) before running CMake.

<details>
<summary>Optional desktop features</summary>

Live thumbnails need KWin capture access and the KPipeWire QML plugin.
You can still pick windows by icon and title without them. Volume controls
use `wpctl` and `pactl`. Wi-Fi uses NetworkManager and `nmcli`. Bluetooth
needs BlueZ. Clipboard history comes from Klipper. On Fedora and Nobara,
shortcut setup uses `kf6-kconfig` and `plasma-systemsettings`. Studio uses KDE’s
`kreadconfig6` and `kwriteconfig6` for the optional desktop-wide
[notification banner position](docs/GUIDE.md#notifications-and-screenshots).

</details>

```sh
cmake -S . -B build -DAKPT_REQUIRE_GUI=ON -DAKPT_REQUIRE_PANEL=ON
cmake --build build -j4
ctest --test-dir build --output-on-failure
./build/akpt-manager
```

Running from `build/` leaves your login settings alone. Studio saves your
layout when you apply it. You can close Studio and keep the panel running.

## Share your setup

Built a dock, custom menu or workflow panel? Share a screenshot and your [layout or theme](examples/README.md) in your own repository. Include the AKPT version, import steps, required widgets or providers and a license for anything you redistribute. Check shortcuts, artwork and account details before sharing.

[Portable widgets](docs/WIDGETS.md#portable-widgets) and [provider examples](sdk/provider-example/README.md) can travel separately. A link to the provider and its setup instructions helps others reproduce your setup.

## Development and licensing

[Report a problem or contribute](CONTRIBUTING.md). Include your Plasma and
Qt versions, monitor setup and steps to reproduce. Remove private details
from screenshots and terminal output.

[Architecture and tests](docs/ARCHITECTURE.md) · [Widget format](docs/WIDGETS.md) ·
[Provider SDK](sdk/provider-example/README.md) · [Release notes](docs/RELEASE-NOTES.md)

AKPT is [MIT licensed](LICENSE). It uses shared system libraries.
See [External licenses and credits](ExternalLicenses.md) for details.

### AI Usage Disclaimer
This project makes heavy use of AI-assisted development guided by a real system software engineer's architectural design decisions.
AI use is welcome on the project as well from contributors, provided the AI use has definite purpose and direction instead of the sole-point of generating bloated code.
Contributors are responsible for their code regardless of how it was generated, and so the code must be understood, testable, and maintainable from the perspective of a human-being so if AI was lost tomorrow, a human could still understand and maintain the code itself.
