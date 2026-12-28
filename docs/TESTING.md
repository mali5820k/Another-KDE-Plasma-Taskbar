# Validation and KDE Wayland acceptance

Keep the stock Plasma panel running. Choose a different edge for the first test.
Before testing an upgrade, close AKPT and copy the entire AKPT configuration
directory to a safe location. The default is ~/.config/akpt. A layout preset
contains references to widgets. It does not back up their files.

## Build and automated tests

Install the development packages in README.md, including the LayerShellQt
headers and CMake package. On Fedora-family systems these are in
`layer-shell-qt-devel`. Studio also uses the QtQuick.Dialogs QML module.
Run the following from the checkout.

```sh
cmake -S . -B build -DAKPT_REQUIRE_GUI=ON -DAKPT_REQUIRE_PANEL=ON
cmake --build build -j4
ctest --test-dir build --output-on-failure
cmake -S sdk/provider-example -B build/sdk
cmake --build build/sdk -j4
```

Check the test list. The two *.bus tests require dbus-run-session and permission
to create a private Unix socket. They exercise manager discovery, tray menus,
the example provider and provider restart. The four panel tests check rendered
frames, component identities and task button bounds. The manager test captures
both windows. Offscreen tests fail on QML engine warnings.

For an isolated compositor test on systems with KWin's virtual backend, Python 3,
gdbus and dbus-run-session, run `python3 tests/virtual_kwin.py build/akpt-panel`.
The companion manager must be in the same directory. This launches a private
session and two virtual outputs in a temporary home. It expects KWin task access,
the virtual output names in Wayland client traces and two 1280 × 800 outputs.
It closes only its own fixture windows, kills and restarts a test panel, and
discards the temporary configuration. A compositor that withholds task access
will fail the discovery check. Test the pinned-only fallback separately.

## Physical desktop checklist

1. Start `./build/akpt-manager`. Create and rename a panel. Save a named copy
   under **Saved files**. Start one panel, close and reopen Manager, then stop
   it. Expect a single surface per ID and released workspace on stop. Confirm
   that Plasma remains unchanged. Repeat with two panels and **Stop all**.
2. Try every edge, thickness, alignment, fill, percentage, fixed length, fit,
   floating gap and radius. Maximize a window. Always-visible panels should
   reserve their thickness and gap. Auto-hide and dodge should release space.
   Move the pointer back to the reveal strip. Keep a menu open while leaving
   the panel and check that it stays accessible.
3. Narrow a region containing multiple elements. Drag the scrollbar to reach
   the last element. Compare start, center, end and stretch on both axes.
   Check that neighboring regions retain their boundaries. Verify separators.
4. Clone to a second display. Check that the clone starts independent. Add it
   to a group, select a subset of settings and review the source and targets
   before applying. Cancel first, then apply and undo. Display assignment and
   unselected settings should stay local. Repeat with all properties selected.
5. Move a running panel between mixed-DPI outputs, rotate one, disconnect it
   and reconnect it. Check fallback to the primary screen, return to the saved
   screen, task filtering, menu placement and text sharpness. Verify the old
   output releases reserved space.
6. Search by localized name and keyword. Test categories, arrows, Enter,
   Escape, application actions, missing pins and middle-click. Open multiple
   windows of one application, select each, minimize, restore, move and close
   them. Repeat with an XWayland client. Pin with Manager closed, restart the
   panel and confirm the saved order.
7. To test a keyboard shortcut, assign a KDE command shortcut to the absolute
   path of `akpt-manager` followed by `--open-menu panel-1`. Substitute the
   ID shown in the inspector. Try an unused combination such as Meta+Space.
   The command toggles that running panel's menu. Check keyboard focus, outside
   dismissal and launch on every edge. A bare Meta binding depends on KDE's
   shortcut support and may conflict with Plasma. AKPT does not change it.
8. Compare the tray with Plasma. Check attention, passive items, icon updates,
   primary, middle and secondary click, wheel, submenus and dynamic menu changes.
   Quit and restart a tray app. Existing watcher ownership should stay intact.
   Only test watcher loss inside a disposable session.
9. In Studio load org.akpt.clock. Change the time and date formats, font size,
   color and weight independently. Switch between column and row. Apply the
   properties and save. Check the standard clock updates without restarting.
   Import examples/desktop-clock.json, add a child by dragging onto a container,
   reorder, undo, redo, export, save and add the widget through the inspector.
   Compare preview and panel. Preview actions must have no external effect.
10. Follow sdk/provider-example/README.md. Test increment and reset in the
    panel, disconnect/reconnect, remove the manifest and verify action denial.
    Test a missing battery, CPU/RAM fields, unavailable data and formatting.
11. Toggle desktop accent, try a manual hex accent, fill and radius, then
    check hover, pressed, leave transitions and animated local images.
    If the portal does not export a color, expect the Qt palette fallback.
12. Stop all panels. Restore the saved copy and undo. Delete a disposable
    running definition and confirm it closes and stays absent after reopening.
    In a disposable copy try invalid JSON. AKPT should retain its last usable
    state and refuse to overwrite the damaged file. Repair it or restore a
    known-good copy while the processes are stopped.

## Rollback

Use **Stop panel**, **Stop all** or the panel's right-click close action.
If a process is unresponsive, identify its exact PID and panel ID with
`ps -C akpt-panel -o pid,args` and terminate only that process. Close Manager.
Restore the AKPT directory backup if needed. Remove only the optional shortcut
and example manifest you added. The build and tests install no services.
