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

[Set up displays](docs/GUIDE.md#show-panels-on-multiple-displays) · [Sync components](docs/GUIDE.md#sync-panels) · [Design a menu](docs/GUIDE.md#edit-the-application-menu) · [Organize the tray](docs/GUIDE.md#system-tray) · [Place incoming alerts](docs/GUIDE.md#notifications-and-screenshots) · [Create a widget](docs/WIDGETS.md)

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
  and `install.sh`. This skips compilation. Check the [tested systems and
  runtime requirements](docs/RELEASE-NOTES.md#verification) before downloading.
- **Source checkout** — The installer looks for a current local build first.
  If it needs to compile, it prints the [build requirements](#build-and-run)
  and suggested packages for your distribution. Run `./install.sh --build-deps`
  to see them ahead of time. You choose which packages to install.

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

<details>
<summary>Packages and optional desktop features</summary>

On Fedora the build packages are `gcc-c++`, `cmake`, `make`,
`qt6-qtbase-devel`, `qt6-qtdeclarative-devel`, `qt6-qtwayland-devel`,
`layer-shell-qt-devel`, `wayland-devel` and `wayland-protocols-devel`.
If CMake can't find LayerShellQt on Fedora or Nobara, install the development
package with `sudo dnf install layer-shell-qt-devel`. The runtime library
alone can run AKPT but lacks the headers needed to compile it.

On Debian-based systems, look for `qt6-base-dev`, `qt6-declarative-dev`,
`qt6-wayland-dev`, `liblayershellqtinterface-dev` and `libwayland-dev`.
Check the Qt version and install the Qt Wayland platform plugin, LayerShellQt
shell integration and Qt Quick runtime modules for Controls, Dialogs,
Layouts, Window and QtQml.Models.

Live thumbnails need KWin capture access and the KPipeWire QML plugin.
You can still pick windows by icon and title without them. Volume controls
use `wpctl` and `pactl`. Wi-Fi uses NetworkManager and `nmcli`. Bluetooth
needs BlueZ. Clipboard history comes from Klipper. Studio uses KDE’s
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
