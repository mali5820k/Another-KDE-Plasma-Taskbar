# Another KDE Plasma Taskbar

Another KDE Plasma Taskbar (AKPT) is a MIT-licensed independent taskbar for KDE Plasma on Wayland.<br>
KDE is the target desktop. The project itself uses its own Qt Quick panel, application launcher, 
task model, StatusNotifier host, widgets and editor.<br>
**It does not load plasmoids, modify Plasma configuration or link Plasma Workspace libraries.**<br>
The manager and independent panel processes are built from one project.

### Build and run

Requirements: Linux, C++23 compiler, CMake 3.22+, **Qt 6.8+** shared Core, Gui,
Quick, Qml, DBus, Qt Quick Controls, Layouts, Qt Wayland platform plugin,
LayerShellQt 6 (Interface and shell integration), and libwayland-client.
Install development and runtime packages using your distribution. On Debian-like
systems the relevant development packages are qt6-base-dev, qt6-declarative-dev,
qt6-wayland-dev, liblayershellqtinterface-dev and libwayland-dev (names vary).
Qt Quick QML runtime modules must also be installed, including QtQuick,
QtQuick.Controls, QtQuick.Layouts, QtQuick.Window and QtQml.Models.

```sh
cmake -S . -B build -DAKPT_REQUIRE_GUI=ON -DAKPT_REQUIRE_PANEL=ON
cmake --build build -j4
ctest --test-dir build --output-on-failure
./build/akpt-manager
```

Use the Manager to create a panel, place and size it, add components, save, and
start it. The panel is a real Wayland layer-shell surface; stop it from Manager
or its own right-click menu. Deleting a definition stops that panel first.
Never remove your working desktop panel until you have confirmed the replacement.
No installation, autostart, Plasma edits or privileged operations are performed
by the build. Optional local installation: `cmake --install build --prefix ~/.local`.

For a non-Wayland test window:
```sh
./build/akpt-panel --preview-window --layout tests/runtime-layout.json --panel-id integration-panel
```

### AI Usage Disclaimer
This project makes heavy use of AI-assisted development guided by a real system software engineer's architectural design decisions.
AI use is welcome on the project as well from contributors, provided the AI use has definite purpose and direction instead of the sole-point of generating bloated code.
Contributors are responsible for their code regardless of how it was generated, and so the code must be understood, testable, and maintainable from the perspective of a human-being so if AI was lost tomorrow, a human could still understand and maintain the code itself.

### Widget Studio

Click Widget Studio in the Manager toolbar. Create a widget ID, select a node in
the tree, add child primitives, set properties, Apply properties, and Save widget.
Select its ID when adding a Widget component to your panel. Restart the panel
to pick up edits. Built-in providers expose live clock, CPU/RAM and battery data.
Widgets cannot execute shell commands. An opt-in external provider SDK is in
`sdk/provider-example/`.

Configuration is under `${XDG_CONFIG_HOME:-~/.config}/akpt/`:
- layout.json: panel definitions and sync groups
- widgets/*.json: component trees, bindings, visual states and action declarations
- providers/*.json: explicit provider permissions and service identifiers

See docs/ARCHITECTURE.md, docs/WIDGETS.md, docs/DEPENDENCIES.md, and
docs/TESTING.md.
