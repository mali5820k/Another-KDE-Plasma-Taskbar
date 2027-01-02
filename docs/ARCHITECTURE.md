# Architecture

Another KDE Plasma Taskbar uses one standalone Wayland process per running
panel. The manager can exit independently. An individual crash leaves other
surfaces running. Processes duplicate application catalogs and provider samples.

## QML ownership

`StudioInspector.qml` owns selection, page loading and dialogs. Its pages
receive the inspector as a required property. The fields in
`InspectorControls.qml` display values and emit edits to those pages.

`Panel.qml` owns one set of popups per panel. `PanelRegions.qml` lays out
the regions and `PanelElement.qml` handles component input and task
reordering. `WindowPreviews.qml` owns both hover timers and the thumbnail
delegates. Closing the preview releases its streams. The task menu and
tray overflow share the positioning and animation in `PanelFlyout.qml`
and `MenuSurface.qml`.

Distributed panels keep one layer surface per output. The input mask combines
the occupied region rectangles and Show Desktop. Gaps between them pass input
through. Rounded corners keep rectangular hit targets. An empty mask restores
the normal panel or concealed reveal strip. Workspace reservation still
applies along the output edge.

## State and lifecycle

PanelState owns the validated layout and up to 100 undo steps. LayoutFile is
the shared Qt codec for the manager and runtime. Version 1 loads with default
regions. Writes use version 2. Optional style settings contain an ARGB or RGB
hex background, an empty or hex accent and a radius from -1 (automatic) to 128.
Panel style also includes borderColor and borderWidth. Regions have an optional
background. Elements may carry a presentation object validated against the
widget root schema. Omitting it retains the existing widget or native default.
Older builds can drop these optional fields and reject style sync groups.

Panel Studio keeps a working PanelState and the last applied layout separately.
The visual hierarchy, inspector and preview share panel and component IDs
plus a child path. A dirty session retains its edits on external changes.
A named preset preserves draft edits across a reload of an external layout.

An optional element `syncId` identifies a persistent set of peers. Each
panel can contribute one element per set. Type, widget ID, options and
presentation must match. Studio propagates changes before committing one
undo step. Element IDs, regions, ordering and runtime state stay local.
A named group stores an optional `componentLinks` array of peer-set IDs.
Each set belongs to at most one group and only includes member panels.
Direct links omit this association. Multiple components can share a group
without sharing a peer set. Group copy properties remain independent.
Removing the penultimate peer releases the last one. Group copies detach
replaced peers and never enroll new members. Apply writes one layout and
the existing Qt file watchers reload it in each process. No separate
broker or polling loop is required. Live pin and tray operations use their
own membership setting.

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

Studio and the XDG login entry request panel IDs over the session bus from
`org.akpt.Supervisor`. The supervisor validates IDs against the saved layout
and owns a QProcess for each panel. A clean exit ends supervision of that ID.
A failed exit schedules a retry after two seconds. The fifth failure in a
rolling 30-second window stops retries. Mirrors use the same policy under
their primary panel. Each child receives SIGTERM when its parent dies.

Studio queues panel IDs during asynchronous service activation. The supervisor
reports changes through `statesChanged` and exposes a `panelStates` snapshot.
An absent ID is stopped. During recovery the ID remains requested even though
there is no live process. Stop clears that intent and cancels the timer before
asking the child to quit. A start during shutdown waits for the old PID to
exit. Failed children leave the recovery set when they exhaust their budget.

The per-user installation starts a single on-demand `akpt.service` through
systemd. Its private runtime directory holds the requested IDs across service
restarts. A session stop clears the directory. Direct launches without
systemd use the same supervisor and skip that checkpoint. The supervisor
exits when the last panel closes and no retries remain.

A panel with `mirrorDisplays` starts one secondary runtime per additional
output except those in `excludedDisplays`. The primary runtime reconciles
surfaces on configuration and output changes. Each secondary has a unique
session-bus name, watches the primary owner's lifetime and exits when its
output or membership disappears. All use the original layout ID for pins
and tray placement. Session task order travels over D-Bus to each mirror.
The optional `allDisplayTasks` flag includes windows from every output.
Older layouts without this field retain per-display filtering. One shared
panel with both flags enabled is the default for fresh layouts. Cloning
onto a different display excludes that display from the source’s mirrors.

Studio observes the selected runtime's task changes via the session bus.
It requests a map of application identities to window counts asynchronously
and discards replies for superseded selections. Preview clicks resolve the
selected row in the preview window before clearing its delegate model.

## Launcher shortcuts

Panel runtimes with a Start button queue for a session-bus name matching
`org.akpt.Launcher.o` plus the hex-encoded UTF-8 output name. D-Bus selects
one owner per display. Moving a panel or removing its Start button releases
its claim. The optional [KWin script](../packaging/kwin-launcher/contents/code/main.js)
resolves the pointer output when invoked and calls that owner's `openMenu`
slot. The fixed-panel command `akpt-manager --open-menu PANEL_ID` continues
to use the panel's own bus name.

## Interoperability

- LayerShellQt supplies the panel and bounded application menu surfaces.
  The launcher, task actions, tray menus, overflow and panel actions use
  bounded non-reserving layers on the assigned output. KWin owns Show Desktop
  state. Clients observe its protocol event and request the opposite state.
- LauncherView, TaskFace and StatusStrip share rendering between Studio and
  runtime. The application catalog and native adapters own data and actions.
  Studio uses sample tasks and tray entries and supplies no action handlers.
- TaskAdapter binds version 17 of KWin's window-management protocol when
  offered. It enumerates by UUID, tracks per-window keys, groups by normalized
  application ID and uses the window center for display-local filtering.
  Windows without geometry remain visible. Shared task lists skip this filter.
  For window-supplied artwork, TaskAdapter requests the icon from KWin over
  a nonblocking pipe. Each window owns its pending read and temporary PNG.
  Confirming a direct pin rechecks the window identity and executable, then
  stores a separate icon copy with the AKPT shortcut. Direct pins omit
  process arguments and use the program directory only when it matches
  the process working directory.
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

Live pin and tray edits propagate to participating panels. A one-time
component or group copy updates the Studio draft. For each property, a
panel can belong to one copy group. Available properties include pins,
geometry, behavior, regions, elements and styles.
Display assignment stays local. Elements referencing one widget ID use the same
saved document across panels, independently of sync membership.

## Background applications

PanelController matches portal entries to activatable applications. A native
tray item takes precedence. For a recognized exit action in a D-Bus menu,
AKPT hides the item and sends the original event to the same unique bus
owner. After three seconds it can send SIGKILL through a pidfd if the tray
registration, owner, PID and desktop entry executable still match.

The fallback menu checks for a GTK quit action
or a desktop entry Quit action. For a single Flatpak instance it can open
a Linux pidfd for the app, following a single child through known sandbox
and shell wrappers. Ambiguous branches stop the request. AKPT rechecks the
mapping before SIGTERM when no native action is available. Successful
delivery of a native action still starts the exit check. The panel hides the selected tray entry before
dispatching the quit request and keeps the portal record for recovery.
Each request owns its exit notifier and three-second timer. If the process
survives, AKPT checks its pidfd and the Flatpak mapping again before
calling `flatpak kill` with the instance ID. A failed stop restores the
icon. A replacement instance has its own identity and remains visible.

## Dependencies and licensing

[External licenses and credits](../ExternalLicenses.md) lists the system
libraries and generated protocol notices. See the [build instructions](../README.md#build-and-run)
for package names.

### Optional window thumbnails

The panel discovers KWin's unstable screencast interface at runtime and
requires version 6 for PipeWire object serials. Its hidden desktop entry
declares the window management and screencast interfaces. The compositor
decides whether to expose them. AKPT requests individual window UUIDs with
the cursor hidden. It does not request an output capture or elevate access.
The protocol can change. Missing support leaves the window chooser usable.

The optional system QML type is `org.kde.pipewire.PipeWireSourceItem`.
The panel loads it on demand. Without it the window chooser shows icons
and titles. The panel does not record the streams.

## Testing

The [build commands](../README.md#build-and-run) include CTest. The Studio
tests use QtTest QML and the software renderer. The bus fixtures use
`dbus-run-session` and private Unix sockets.

| Command from the repository root | Coverage |
| --- | --- |
| `python3 tests/virtual_kwin.py build/akpt-panel` | Two virtual outputs, surface geometry, window management, keyboard navigation and launcher routing. Requires KWin’s virtual backend and gdbus. |
| `AKPT_TEST_LIVE=1 python3 tests/virtual_kwin.py` | Window streams, grouped previews and cleanup with private PipeWire and WirePlumber services. |
| `AKPT_TEST_LIVE=disconnected python3 tests/virtual_kwin.py` | Recovery when the PipeWire remote is unavailable. |
| `python3 tests/user_install.py build` | Installation, backup, login and removal in temporary home and XDG directories. |
| `sh packaging/check-distribution.sh /verification` | Clean builds, staged files, dynamic dependencies and smoke tests in a disposable build environment. |

### Regenerate the guide

Use a test-enabled build with Qt Test, `qml-qt6` and ImageMagick. The first command renders Studio and panel views with temporary profiles and exports the showcase themes into `examples/themes`. The second set uses the virtual KWin test dependencies above, two virtual displays and live capture. Run from the checkout root.

```sh
AKPT_GUIDE_OUTPUT=build/stills python3 tests/capture_guide.py build/akpt-manager
mkdir -p build/guide-kwin
AKPT_TEST_PORTAL=unregistered AKPT_TEST_LIVE=1 AKPT_TEST_PREVIEWS="$PWD/build/guide-kwin" \
  setsid --wait python3 tests/virtual_kwin.py build/akpt-panel
```

Pass scene names after the manager path to refresh a subset. For example, append `banners tray task-hover` to the Studio command. The banners scene uses KDE’s `kreadconfig6` and `kwriteconfig6` with an isolated profile. It selects the position nearest the preview bell and leaves **Apply to Plasma** untouched. The status views use sample devices and notifications. To isolate the app badge and bell in the virtual panel capture, run `magick build/guide-kwin/task-badge.png -crop 365x44+510+0 +repage -strip build/stills/task-badge.png`. Review the PNGs for clipping and private data, then copy only referenced images to `docs/images/`. Capture scripts are separate from the installed application.

For a longer run, set `AKPT_PROFILE=1 AKPT_TEST_LIVE=1 AKPT_TEST_CYCLES=50`
before the virtual KWin command. `python3 tests/profile_panels.py build`
samples one through four panels under two virtual outputs. CPU percentages
use one core as 100%. Startup ends at bus registration. RSS counts shared
pages in each process, while PSS divides them among users.

The supervisor fixture can also use a temporary systemd user unit. It runs
stand-in children on a private bus and removes the unit on exit.

```sh
TEST_USER_BUS="$DBUS_SESSION_BUS_ADDRESS" dbus-run-session -- python3 tests/supervisor.py build/akpt-service --systemd
```

### Repeatable distribution checks

Run from the checkout on an x86-64 Linux host with unprivileged user
namespaces, Bash, Bubblewrap, Skopeo, bsdtar, jq, flock and GNU coreutils.
Run as your regular user. The first run downloads an official container
image and the build dependencies. Allow a few gigabytes per version.

**Build and verify a release**

```sh
./packaging/release.sh
```

The script builds the current checkout in clean Fedora 44 test and
production directories. It uses the CMake project version for the filename,
then tests the same tarball on Fedora 44 and 45. Set `JOBS` to limit
parallel compilation. If a build or check fails, the previous release
stays in place.

After verification, the script replaces `build/akpt-X.Y.Z.tar.gz` and its
`.sha256` file and removes older numbered AKPT archives and checksums
in that directory. Move any copies you want to keep elsewhere first.
The script leaves installed panels, Git and GitHub untouched.

**Check an individual distribution**

```sh
./packaging/check-distribution.sh --list
./packaging/check-distribution.sh fedora 45 --prepare
./packaging/check-distribution.sh fedora 45
./packaging/check-distribution.sh fedora 45 --archive build/akpt-1.0.4.tar.gz
./packaging/check-distribution.sh ubuntu 26.04 --source --cleanup
./packaging/check-distribution.sh debian 13 --cleanup
```

| Option | Effect |
| --- | --- |
| No option or `--source` | Run clean test and production builds, then check the staged installation. Set `JOBS=2` to limit parallel compilation. |
| `--package DIR` | Run the source checks and save the staged release as a tarball in an existing empty directory. |
| `--archive PATH` | Test the exact tarball without recompiling it. Check startup, example layouts, installation, updates and removal. |
| `--prepare` | Download and set up dependencies without running tests. |
| `--refresh` | Refresh package metadata and resolve dependencies again using the cached base image. |
| `--cleanup` alone | Remove the selected distro and version from the checkout’s ignored `.cache/` directory. No downloads or tests. |
| `--source --cleanup` or `--archive PATH --cleanup` | Remove that cache after the check, even on failure. Keep the exit code and original archive. |

Use a release number for Fedora or Debian and a year and month for Ubuntu.
Available tags, package names, Qt versions and compiler support vary.
A distro listed by the script can still fail a compatibility check. Include
the distro, release, Qt version and first error in a report.

Fedora uses DNF. Ubuntu and Debian use APT to resolve and download packages,
then extract them without running service setup scripts. The test phase
runs offline with a read-only system and checkout, temporary home, private
processes and offscreen Qt rendering. A Plasma login and compositor behavior
require separate desktop tests.

The distribution build embeds QML source and lets the installed Qt
compile it to avoid linking to private QML symbols tied to one Qt minor
version. The public Qt version and library requirements still apply.

To keep a staged distribution for packaging, run
`sh packaging/check-distribution.sh /verification` inside a disposable
build environment with the same dependencies. Archive the contents of
`/verification/stage`, including both scripts and the packaging directory.
