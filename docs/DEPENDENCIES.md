# Dependency policy
Project-authored source is MIT. No Qt binaries, KDE code, third-party build
dependencies or precompiled executables are included in the source archive.
System packages remain independently installed and dynamically linked.

Expected dependencies:
- Qt 6 Core, Gui, Qml, Quick, DBus, Quick Controls and Layouts, Qt Wayland:
  use their LGPL-eligible system builds (Qt is multi-licensed).
- LayerShellQt Interface and Wayland shell plugin: LGPL-eligible KDE library
  (Debian 6.3.4 copyright lists LGPL-3.0-or-later and LGPL-3+KDEeV).
  This is not Plasma Workspace, libtaskmanager or plasmashell.
- libwayland-client: MIT.
- standard system C/C++ runtime.

No GPL-only Qt component is requested. Qt's QML runtime plugins and Qt platform
plugins are dynamically loaded. The build does not bundle a Qt distribution.
This is a direct dependency audit, not a certification of every distribution's
transitive packages and plugins. Users and downstream redistributors should
check the licenses of chosen system packages. Dynamic linkage alone does not
eliminate all possible redistribution obligations.

## Runtime inspection

Studio uses QtQuick.Dialogs from the system Qt Declarative distribution for
file selection. No Qt binaries or protocol implementation sources are vendored.
Inspect both executables with `readelf -d`. Check loaded libraries separately,
for example with `/proc/PID/maps` during a preview and a Wayland session.
Include the selected Qt Quick style, image codecs, platform integration and
Wayland shell integration when reviewing a distribution.

On Nobara 44 the layer-shell plugin and interface were supplied by layer-shell-qt
(BSD-3-Clause, CC0-1.0, LGPL-3.0-or-later and MIT package metadata). The offscreen
preview also loaded system KF6 image format plugins and Qt's PDF image handler.
These are discovered by Qt and may vary across installations. Review the chosen
codec packages separately before redistribution, especially the mixed-license
Qt PDF package. The project does not request Qt PDF or ship those plugins.
