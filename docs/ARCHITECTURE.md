# Architecture

Another KDE Plasma Taskbar uses one standalone Wayland process per running
panel. The manager can exit independently. An individual crash leaves other
surfaces running. Processes duplicate application catalogs and provider samples.
A shared service could reduce that cost, but would also become a shared failure
point. Measure startup time and memory on representative multi-output systems
before changing this boundary.

## State and lifecycle

PanelState owns the validated layout and up to 100 undo steps. LayoutFile is
the shared Qt codec for the manager and runtime. Version 1 loads with default
regions. Writes use version 2. Optional style settings contain an ARGB or RGB
hex background, an empty or hex accent and a radius from -1 (automatic) to 128.
Older builds can drop the style fields and reject style sync groups.

A writer takes a short QLockFile lock and compares the last successfully read
bytes with disk before committing through QSaveFile. A panel rebases pin edits
on the latest layout only when that panel's prior pin list still matches.
Atomic directory and file changes trigger validation and live reconfiguration.
Loading a new external layout clears local history. Invalid content leaves the
current model intact. The layout limit is 4 MiB, 128 panels, 128 groups, 256
elements, 128 regions and 512 pins per panel. Named copies are saved separately
under akpt/presets. Restore requires stopped panels.

Session-bus names derived from panel IDs provide singleton ownership and stop
controls. The manager tracks changes in service ownership. The runtime reacts to
screen and geometry changes and temporarily uses the primary output when the
configured one is missing. A valid layout that removes its ID ends the process.
A crashed panel can be started again from Manager. No automatic respawn occurs.

## Interoperability

- LayerShellQt supplies the panel and bounded application menu surfaces.
  The menu uses a separate non-reserving layer for compositor shortcuts.
- TaskAdapter binds version 17 of KWin's window-management protocol when
  offered. It enumerates by UUID, tracks per-window keys, groups by normalized
  application ID and filters by window center. Missing geometry is accepted.
  With no compatible global, only launchers remain. The protocol is specific
  to KWin. See https://invent.kde.org/libraries/plasma-wayland-protocols.
- The tray consumes StatusNotifierWatcher, attempting ownership only when the
  name is free. Item properties are requested asynchronously. TrayMenu loads
  one com.canonical.dbusmenu level at a time and falls back to ContextMenu.
- WidgetNode.qml renders both Studio and panel trees. WidgetStore validates and
  saves data. WidgetProvider shares samples within one process. ProviderBridge
  contacts explicitly registered session services with auto-activation disabled.
- The system accent comes from the desktop appearance portal when available.
  Manual panel styles and explicit widget colors override defaults.

Sync is an explicit operation. Groups can own pins, geometry, behavior, regions,
elements or styles. A panel cannot join competing groups for the same property.
Display assignment stays local. Elements referencing one widget ID use the same
saved document across panels, independently of sync membership.
