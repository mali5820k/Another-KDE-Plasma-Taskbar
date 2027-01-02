# Panel Studio visual guide

[Install](../README.md#install-for-your-account) · [Tasks](#arrange-apps-and-the-tray) · [Tray](#system-tray) · [Sync](#sync-panels) · [Menus](#edit-the-application-menu) · [Examples](../examples/README.md) · [Settings](#settings-at-a-glance)

Open **Another KDE Plasma Taskbar** or run `akpt-manager`. The screenshots use isolated profiles, sample apps and test notifications. Studio can show sample icons even when your actual list of pins is empty.

## Make your first change

![First launch with shared display settings](images/first-run.png)

The left side shows what's on your panel. The middle shows how it fits on
your screen. The controls on the right change with your selection.

Select the clock in the panel preview. The hierarchy on the left follows your
selection. Expand **Clock** and choose **Time** or **Date** to change its
format. Select the parent clock for typography. Drag a percentage marker to
give the clock more room. **Component** isolates the selection.

![New panel and display choices](images/new-panel.png)

Use **+** for a new panel or **Clone** to copy the selected panel. In the
Clone dialog, check **Keep all components in sync with the original** to
link every existing component in one step. Edits work in both directions.
Already linked components join their existing sets. Display, position,
component order and later additions or removals stay independent. You can
unlink any individual component in the hierarchy’s **Sync** column.

![Clone with an option to link components](images/clone.png)

**Apply and Start** saves the draft, updates running panels in place and
starts every stopped panel. When all panels are running, the button reads
**Apply Changes**. **Stop Panel** stops only the selected panel.
**Start Saved Panel** brings it back with the last saved settings and
leaves your draft alone. New panels get this option after the first save.
**Revert** discards pending edits.

To keep maximized windows clear of the taskbar, select the panel and check
**Layout → Reserve space for this panel**. AKPT also tells Plasma to keep
desktop icons clear of the panel. That space includes the floating margin
even when the panel docks, so maximizing a window keeps the icon grid stable. **Layout → Float until a window is maximized or tiled** adds
an 8 px gap by default. A full-length floating panel leaves the same gap at both ends.
The panel docks on the affected display and floats
again when the window is restored. **Style → Taskbar and popup theme → Glass
gradient** adds a translucent tint using the panel background color.

**Behavior → Visibility** also offers auto-hide and dodge.

![Visibility options for the panel](images/behavior.png)

To change the launcher artwork, select **Start menu** in the hierarchy.
**Layout → Start button icon** offers a symbol or initials, desktop icons, **Use image** and
**Restore default**. The button and the menu it opens have separate designs.

![Start button symbol, theme icon or file](images/start-icon.png)

After installing with `install.sh`, choose **Desktop → Displays → Start
saved panels at login**. This takes effect immediately for future sign-ins.
Studio leaves externally managed entries and build folders alone.

In the hierarchy use arrows to move, Enter to select and F2 to rename.
Control with Up or Down moves a component within its region or a nested
item among its siblings. Earlier and Later in the inspector do the same.

Drag a library item into the hierarchy to add it. Drop it on a compatible container to change its parent. Use **Duplicate** to try a variation and **Remove** to discard it. Undo and redo let you compare edits before applying.

## Show panels on multiple displays

![Display previews and shared taskbar settings](images/displays.png)

Select a display card above the canvas to preview its layout. The green
bars mark the selected taskbar on every display it covers. The outline
marks the display being previewed. If a monitor has several taskbars,
choose one in its card. Select a card without a taskbar to open display
settings. Previewing a display leaves assignments unchanged.

For identical taskbars, select the panel and enable **Layout → Same taskbar
on all displays**. This is the default for new layouts. Choose **Apply and Start**.
New displays join automatically. Uncheck a display to leave it out.
**Show apps from all displays** includes windows from every monitor.
Turn it off to see just the windows on each display while keeping shared
pins, tray placement and styling.

Use **Clone** for separate layouts. A clone on another display takes the
place of the original panel’s mirror there. To restore the shared panel
after removing a clone, recheck the display on the original panel.
Previously saved layouts keep their display settings.

## Browse the calendar

Click the clock. The inner arrows move one month and the outer double
arrows move one year. **Today** returns to the current month. Escape
closes the calendar.

![Month and year navigation above the date grid](images/calendar.png)

## Remove a panel or clear history

Choose the panel in the top bar and click **−**. Check the name and display.
**Stop and Remove** stops a running panel immediately, then removes it from
the draft. Choose **Apply** to save the removal. Undo restores the definition
and Apply starts it again. After removing the last panel, choose **Create
panel** to start again.

**Clear History** beside **Revert** clears undo and redo for all panels
after confirmation. It keeps the current draft. Revert still restores the
last applied layout.

## Arrange apps and the tray

![Tasks inspector and canvas showing twenty sample tasks](images/tasks.png)

Select **Tasks** and increase **Preview only · Sample apps** under the
canvas to test a busy panel. Choose **Use pins** to reset the sample. For faster or slower window
cards, adjust **Hover delay** and apply. Click a thumbnail to focus that
window. Left-click a grouped app to choose a window immediately. With previews
disabled, a list of window titles opens instead. Right-click for app actions.

The center row leaves one icon slot before the tray. Once it reaches that
gap, adding an app extends the row toward the launcher. Adjust **Tasks →
Layout → Icon spacing** to spread the icons out or bring them closer.
When the icons fill that space, use the up and down arrows after the last
icon to switch rows. Vertical panels use left and right arrows for columns.
The taskbar stays the same height as you switch rows.

Under **Tasks → Style**, **Highlight the focused app** keeps a rounded
background behind the active window’s icon. **Active underline** changes the
light-blue line under that icon independently of the background. Other open
apps keep a gray line. **Show speaker on apps playing
audio** marks active playback streams and indicates muted streams with a
crossed speaker. Both settings default on. Matching depends on the audio
service reporting a process or application ID that AKPT can associate with
a window.

**Tasks → Style → Show notification counts on apps** is on by default.
Look for a blue number in the top right of an app icon. It moves left
when the speaker is visible. If an app publishes a launcher count, the
app controls that number. Reading messages in the app can clear it.

Otherwise, the badge counts cards in AKPT’s notification history.
Dismissing a card lowers that count. AKPT matches the desktop entry first,
then a unique sender name. Unmatched messages still appear under the bell.

![A sample Files notification adds a blue 1 to the app and a dot to the bell](images/task-badge.png)

**Tasks → Style → Show grouped window count** adds a small number
when two or more windows share an icon. It defaults off. Studio uses the
running panel’s counts for real pins. Explicit sample apps simulate groups.

![Two Studio windows in a grouped hover preview](images/windows.png)

### Choose a hover effect

Select **Tasks → Style → Hover effects**. Pick a tile in **Open apps** for
apps with a window, including minimized windows. Pick a tile in **Closed
pins** for shortcuts waiting to launch. The enlarged preview shows your
choice immediately. Choose **Off** in either row to disable its effect.

![Task hover gallery with Tab selected for open apps and Glow for closed pins](images/task-hover.png)

**Tab** has a straight edge facing the workspace and rounded corners by
the running indicator. **Glow** lights the area behind the icon. **Box**
rounds all four corners and **Light** brightens the icon itself. The
intensity slider applies to both rows. Tab and Box share a corner radius.

Existing layouts with one saved effect keep it for both rows. **Reset**
restores Tab for open apps and Glow for closed pins. Choose **Apply**
to update your taskbars.

### Reorder and pin apps

On the running panel, drag an app with the left button. Drop on the left
half of another icon to insert before it, or the right half to insert after
it. Drag past either end of the row to place the app first or last.
On a vertical panel use the top or bottom half. Dragging preserves the
app’s pinned or unpinned status. To keep its position across restarts,
right-click the app and choose **Pin**.

For an app opened by another launcher, **Pin application…** lets you
review the executable that owns the window. Choose **Pin** to keep its
window icon and reopen that program directly. AKPT saves the shortcut
locally and leaves out the original launch arguments. If the program
needs a launcher, script, or project file, choose **Custom shortcut…**
and specify how to start it. This option also helps when the window
belongs to a shared runtime.

Pin requests open in the existing Studio window for your session. If you're
already filling out a shortcut, finish or cancel it to see the next request.
Your draft stays open.

For a running AppImage without a desktop entry, choose **Pin AppImage…**
when available. Check the executable path and leave **Save a copy of the
AppImage icon** checked to keep the bundled artwork after the app closes.
Choose **Create shortcut**, then **Apply** to save the pin.

If the AppImage moved before you pinned it or since you last launched it,
AKPT looks for possible locations when the shortcut window opens. Check
the full path, especially for a **Filename only** match. A size and sample
match can help identify renamed files but cannot establish trust.
**Use this file** fills in the path for review. Choose **Create shortcut**
for a new pin or **Save changes** for an existing one.

AKPT checks saved AppImage paths, the original folder, common application
and download folders, and the top levels of local data drives. Choose
**Search folder…** to check a different folder or **Browse…** to select
the file directly. Searches have depth and entry limits and run only
on demand.

The shortcut stays in AKPT unless you opt into desktop registration.
Creating it saves the launch arguments in plain text immediately, even if
you revert the panel draft. Keep passwords and tokens out of those fields.
If AKPT cannot identify the bundle, use **Create application shortcut…**
and choose the original executable.

Right-click a pin created through AKPT and choose **Edit shortcut…** to
change the executable, launch arguments, working directory or icon. If you
try to launch a missing executable, the same window opens automatically.
Paste the path or choose **Browse…**. Put double quotes around each
argument that contains spaces. For the icon, choose an image or enter a
theme icon name. **Save changes** updates every panel using this shortcut
and keeps the pin in place. The new launch settings take effect next time
you open the app. AKPT leaves desktop entries supplied by other apps alone.

New panels start with the selected panel’s pins. **Tasks → Layout → Sync
pins and tray across panels** is on by default. Pinning or unpinning updates
all participating panels. Dragging changes the order of
apps the panels have in common. Other pins remain in place and windows
stay on their own displays. Turn this off for independent ordering.

**System tray → Style → Hover effect** also controls the clock, overflow
arrow and Show Desktop. The filled circle indicates Show Desktop is active.

When you launch an app, AKPT requests startup feedback from KWin if available.
Plasma controls the cursor animation. Focusing an existing window skips the
launch request. A blue ring animates while AKPT waits for the app’s window.
It disappears when a matching window opens or after 12 seconds.

Use **More** for window actions. Extra launch commands come from the application's desktop entry, so the list varies by app.

![Grouped windows and More options in a task context menu](images/task-menu.png)

Use **Add custom application** to create a launcher without a desktop entry. Set the window association if a running app appears beside its pin.

![Shortcut editor with executable, arguments and window association](images/shortcut.png)

If the file has moved, check any suggested location before accepting it. Use **Browse** if the search returns no match.

![Choosing a new location when an AppImage cannot be found](images/relocate.png)

## System tray

![Small tray menu with two hidden controls](images/tray-grid.png)

New panels start with 20 px tray icons and **Visible apps** at zero. Third-party tray apps go under the arrow until you choose which to show. Clipboard, brightness, sound, networking, power and notifications depend on the available desktop services.

Double-click an app in the tray or under **All System Tray Apps** to bring
its window forward. If Discord is running in the background, you can also
right-click its icon and choose **Open Discord**. Built-in controls such
as volume and Wi-Fi open with a single click.

Drag a tray icon along the strip to reorder it. The insertion line marks the
drop. Drop an icon on the arrow or in its popup to move it into the menu. Open the arrow and
drag an icon back to a specific gap. You can also Shift-right-click a hidden
icon to show it. Synchronized panels share these changes. Apps that support the StatusNotifier tray protocol can start with their window hidden. Legacy XEmbed icons need a bridge.

Open the tray arrow and choose the gear to place each app or system control.
**Panel** puts the icon on the taskbar, **Menu** keeps it under the arrow,
and **Hide** removes it from both places while the app keeps running.
Choose **Panel** or **Menu** to bring it back. Changes take effect immediately
on panels sharing tray settings.

![Panel, Menu and Hide choices for tray items](images/tray-settings.png)

Choose **Quit** from a tray menu to hide the icon immediately. If the app
has no menu, AKPT can offer its own for apps reported by the desktop portal
that support opening their window.

**Save your work first.** An action marked **Force after 3s** gives the app
three seconds to exit before AKPT stops it automatically. If AKPT can’t
verify the original process, the icon can return. Apps that draw their own
menus handle quitting themselves.

![Tray size, spacing and visible app limit](images/tray.png)

The **Clipboard** icon opens KDE’s existing Klipper history. Klipper controls
which text and images are saved. AKPT keeps no copy. The icon appears while
Klipper is available and can be turned off under **System tray → System controls**.

**System tray → Layout → System controls → Bluetooth** controls the Bluetooth
icon. By default you can switch Bluetooth on or off from the network menu.
Enable the separate icon if you want it on the panel too. Hardware blocks
and system permissions can prevent changes.

The collapse button is on by default. Click **»|** beside the arrow to fold
the visible icons into the popup. Click **|«** to restore them. To hide the
button, turn off **System tray → Layout → Show tray collapse button**.
Folding and expanding the tray keeps app icons on the same row and in the
same positions. The arrow, clock and Show Desktop stay available. Hovering highlights each
icon and shows its name.

### Desktop controls

The next three views use simulated devices and connections.

**Sound** marks the default device. Choose a different output or adjust individual levels without changing the others.

![Sound devices and default selection](images/sound.png)

**Networks** separates connected and available networks. The waves show strength and the lock means a password is required. The password field stays open during scans. Bluetooth is available here too.

![Network cards with signal, lock and radio controls](images/network.png)

**Power** lets you trade performance for lower energy use when the system offers profiles.

![Available power profiles](images/power.png)

## Notifications and screenshots

**Using AKPT as your only panel.** AKPT handles new notifications automatically
when no desktop notification service is running. You can remove the last Plasma
panel without adding a separate Notifications widget. When Plasma takes over
again, AKPT returns to showing its messages in the bell.

**Flatpak alerts.** On KDE systems that use `plasmanotify`, the same panel
can receive alerts from the desktop portal. They use the same bell, banner
settings and action buttons as other alerts. The portal still checks each
app’s permission. AKPT leaves an existing backend alone and releases its
fallback when Plasma takes over. There’s no separate service to enable.

If one app is missing, check its desktop notification settings and run
`flatpak permission-show APP_ID` with the app’s Flatpak ID. A `no` entry for
notifications blocks delivery before the alert reaches AKPT.

**Choose a display.** Under **System tray → Layout**, leave **Handle alerts if
Plasma is unavailable** checked on the panel you prefer. If several panels are
eligible, one shows banners and the others receive messages in their bells.
Another eligible panel can take over when you stop the first. To disable the
fallback entirely, uncheck the option on every panel and apply.

**When AKPT handles alerts**, open the bell to change **Do Not Disturb** or
**Sounds**. Do Not Disturb silences all alerts and hides banners while keeping
ordinary messages in history. Turning it off leaves past messages in the bell.
Sounds can be muted independently. AKPT remembers both choices across panels
and restarts. Plasma keeps its own settings.

Up to three banners appear at once. A thin line along the bottom shrinks as
the banner approaches its timeout. Alerts that stay open until dismissed
have no countdown. While an alert is active, buttons in its
banner and history card send the chosen action to the app. Once the alert
expires, the buttons disappear. Ordinary messages stay in memory until you
dismiss them or stop the panel. Transient alerts disappear when they expire.

**Choose a sound channel.** When AKPT handles alerts, open the bell and
choose **Standard audio** (the default) for normal application playback or
**System notifications** to use the desktop’s notification volume and mute
settings. The selection applies across panels and survives restarts. It
doesn’t change the system mixer or sounds played directly by an app.

Click **Test sound** to preview the default chime without creating a banner
or history entry. Turn **Sounds** on and **Do Not Disturb** off to enable
the button. If only Standard audio is audible, check the desktop’s notification
volume. AKPT uses the Ocean message chime when installed, with the freedesktop
chime as a fallback. Playback requires `pw-play` or `canberra-gtk-play`.
Apps can request a specific sound or silence.

**Incoming alerts.** To put new banners near the bell, open **System tray →
Layout → Incoming alerts · Plasma** in Studio.

1. Choose **Match tray position**. Studio finds the bell in the preview, or uses the tray if the bell is hidden. You can also choose left, center or right along the top or bottom edge.
2. Check the highlighted position. In this example Plasma currently uses **Top left** and the tray is at **Bottom right**.
3. Click **Apply to Plasma** to change incoming alerts across your desktop. If you have `notify-send` installed, try `notify-send "Banner test" "Check the position"`.

![Current position Top left with Bottom right selected and Apply to Plasma ready](images/banners.png)

The position stays fixed until you change it. If you move the tray, match
it again. Choose **Near Plasma widget** and apply to restore automatic
placement by Plasma’s own notification widget. AKPT also reads the six fixed
positions. In automatic mode it uses the right end of a horizontal panel
or the lower end of a vertical panel. Plasma controls animation while its
service is active. Panel presets, Undo and Revert leave this desktop
setting alone.

**Notification history.** Click the bell to open the right sidebar. For a
smaller view, select **System tray → Layout → Bell opens → Compact popup** and apply.
Long messages start collapsed. Select **Read more** on a card to expand
it and **Show less** to collapse it. Other messages keep their current size.
The blue dot stays until the history is empty. Dismiss a message with **×**
or use **Clear all** to remove ordinary notifications.

![Compact popup with a collapsed Files message](images/notification-popup.png)

A warning symbol marks critical alerts, including system errors and crash
reports identified by the desktop. These stay in history after their popup
expires or the reporting app withdraws it. AKPT receives new messages while
the panel is running. Earlier Plasma history and system logs stay separate.

![Right-hand sidebar with sample notifications](images/notifications.png)

When Spectacle saves a screenshot, the bell shows a thumbnail. Click the
card or **Edit in Spectacle** to reopen the file. **Clear others** keeps
screenshot cards until you dismiss each with **×** or stop the panel.
Dismissing a card leaves the file intact. Enable automatic saving in
Spectacle to include GUI captures. Clipboard-only images have no saved
file to reopen.

## Sync panels

A single shared taskbar keeps its components together automatically.
For separate panels, use the **Sync** column in the hierarchy. A dash means
some components are linked. Check a panel or region to link all its local
components, including those in collapsed rows. Existing links keep their
groups. Review the destination panels, replacements and new components
before confirming. Unchecking a fully linked branch releases its links
across groups. Either operation takes one Undo step.

![A clock linked to the Desk clocks group in the panel hierarchy](images/sync.png)

1. Select the panel with the settings you want to share. Check **Clock** in
   the hierarchy. **Default · All panels** includes the panels listed
   at the time you link them. The selected clock supplies the initial
   settings. Rechecking a disconnected clock works the same way.
2. To choose a different group, select the component and open **Sync**
   in the inspector. When several clocks match, pick the destination
   clock on each panel. Choose **Sync with** and confirm the initial copy.
3. Choose **Apply**. Future edits to the clock’s
   settings, template, bindings and actions travel both ways. Its position
   and order stay local. Repeat for any other component, using the same
   group or a different one.
4. Uncheck a component to unlink it and keep its current settings. Undo
   restores the link before Apply. With only one peer left, it becomes local.

**Edit group** changes panel membership. After adding a panel, select each
linked component and confirm its match before sharing settings with the
new panel. Removing a panel from a group releases its links in that group.

Select the panel name and open **Sync** to manage **Pins and tray**. The
checked panels share pinned apps, task order, tray order and hidden items.
This is independent of component presentation. For a one-time transfer,
expand **Direct links and one-time copies** on a component, or choose
optional copy settings in the group editor and **Review group copy** on
the panel. Copying all components replaces the destination component list.

## Panel and popup colors

Select the panel and open **Style**. **Background** sets the color of the
panel and its popups. Popups keep at least 90% opacity for readability.
Under **Taskbar and popup theme**, primary is the accent, secondary fills
cards, and tertiary fills buttons and highlights. **Derive shades from
background** makes the last two follow your background again.

**Slide menus from the taskbar** opens menus from the panel edge and slides them back when dismissed. The notification sidebar uses the right edge. New panels start with this enabled. Turn it off for the desktop effect.

To change one popup, select the Start menu, Tasks, System tray or Clock
and open **Style → Popup colors**. **Use panel colors** removes that
component’s overrides. **Reset all popup colors to panel** clears them
across the panel, including custom task preview fills. Linked components
share these edits. You can undo the reset before applying.

![Shared colors and motion settings in the Style inspector](images/style.png)

## Panel artwork

Select the panel in the hierarchy, then **Style → Artwork and reactive borders**.
For a shaped panel, set the background alpha to zero and border width to zero.
Choose a transparent PNG as the base. Add hover and pressed images to
change patterns when the pointer enters or clicks. **Glow follows pointer**
uses the accent color.

For a frame, choose a border image with a transparent center. With a PNG, set **Preserve edges** to the corner
width in pixels to keep corners intact while stretching the middle. In
distributed mode each occupied region gets its own artwork. Transparency leaves
the input area and reserved screen space unchanged. Select the panel and
turn on **Guides** to see the input
outline and reserved edge. The preview enlarges thin panels for editing.
Panel themes reference local files. Choose **Relink** if artwork moves.

## Separate the regions

![Distributed surfaces around three regions](images/islands.png)

Select the panel and enable **Style → Distributed**. Each background
fits the visible items in its region. Hidden dividers and empty space at
either end stay outside the background. The panel keeps one display
assignment and one set of visibility rules. For a dock, shorten the panel, center it and set a
floating margin. Choose **Tasks → Style → Motion → Magnify near pointer** to
enlarge icons and **Move neighboring icons** to make room.

## Open the menu with the Windows key

The optional KWin shortcut opens the Start menu on the display under your
pointer. Press the shortcut again on that display to close it. If several
panels have Start buttons on one display, the first to register handles the
shortcut. A display without a Start button ignores it.

Select the Start button in Panel Studio and choose **Layout → Set keyboard
shortcut…**. Press and release **Meta** (the Windows key) or enter a key
combination. **Use Meta** works even if another launcher catches the key.
Press **Esc** to cancel, or **Record again** to try a different key.

| Record a shortcut | Review before saving |
| --- | --- |
| ![Studio listening for a key, with Use Meta and Cancel buttons](images/record-key.png) | ![Meta selected and ready to save in Studio](images/save-key.png) |

**Save shortcut** installs and enables the bundled KWin script for your
account and replaces the launcher’s shortcuts in KDE immediately. If the
key belongs to another action, review its name and choose **Reassign** or
**Cancel**. Reassigning removes that key from the other action. Any other
keys for that action stay in place.

To remove the binding, click **Set keyboard shortcut… → Clear → Clear
shortcut**. The script stays installed. You can also edit the same action
in KDE’s Shortcuts settings under **Open menu at pointer**.

**Manual setup for older versions**

1. Open **System Settings → KWin Scripts → Install from File**. Choose
   `build/akpt-launcher.kwinscript` or the copy that `install.sh` places in
   `~/.local/lib/akpt/akpt-launcher.kwinscript`.
2. Enable **Another KDE Plasma Taskbar — Launcher shortcut** and apply.
3. In **System Settings → Shortcuts**, search for **Open menu at pointer**.
   Assign **Meta** (the Windows key) if available. Plasma may already use
   Meta for its own launcher. Keep that binding and choose a free shortcut
   such as **Meta+Space** if you prefer.

The script reads the pointer position only when triggered. To undo the
setup, clear the shortcut, restore any previous binding, then disable and
remove the script under **KWin Scripts**. Uninstalling leaves the script and manual assignments in place.
For [automatic setup](../README.md#open-the-start-menu-with-the-windows-key),
uninstalling or running `./install.sh --no-start-menu-rebind` in Plasma
releases the installer-managed Meta binding and restores the previous
launcher if the key is still available.

## Edit the application menu

![Menu hierarchy and preview of a three-column application grid](images/menu.png)

Right-click the Start button to edit its menu. In Studio you can also select
**Start menu → Layout → Edit open menu**. Select **Menu container** and
choose a starting point under **Menu templates**. Classic list provides
categories and descriptions. Pinned home puts favorites above a grid.
App gallery uses five columns. Quick search gives you compact rows.
Each choice updates ordinary editable options in one undo step. Custom
application items, header pictures, actions and extra elements are preserved.

Three more templates show your account name and picture, with initials as a
fallback. Click your profile picture or name to open KDE’s **Users** settings.
**Power** opens a small menu over your results. Press Escape or click elsewhere
in the launcher to return to your search. Available actions depend on your
session and hardware. In **Session buttons**, select **Lock** or **Switch User**
to add them to an existing menu. Switch User locks the current session and
opens the login screen when the display manager supports switching.

**Classic duo** puts favorites beside the list and search at the bottom.
**More options** opens categories.

![Classic duo with favorites beside the list](images/classic-duo.png)

**Tile board** places pinned tiles beside the app list.

![Tile board with a grid of application buttons](images/tile-board.png)

**Centered pins** is the starter menu. It shows all apps until you add favorites, then opens on your favorites. **All apps** shows the full list.

![Centered pins template with account controls](images/centered-pins.png)

**Tab** and **Shift+Tab** cycle through the open menu in either direction.
Each list or grid takes one stop. Arrow keys move between its items.

Typing in search highlights the first match. **Enter** opens the highlighted
app. **Down** moves to the next item in a list or the next row in a grid.

Under **Header**, turn off **Show title** to keep just your profile. Turning
off the account name and picture as well frees the header space.

Select **Application grid** and
choose the grid layout. Adjust columns and row height. Expand **Template
Application Item** to edit the icon or name repeated in every cell. Select
**Header** to change the title or add account information.

Drag an image onto **Menu container** to show it once, or into **Template Application Item** to repeat it. Use **Free** to position it by hand, or anchor it to a corner or edge. Lower its z-index to place it behind its siblings. A general **Grid** holds a fixed set of children. Adjust cell dimensions and gaps to align your own buttons. See [menu buttons and layers](WIDGETS.md#menu-buttons-and-layers) for nested menus and snapping.

![Menu header and account picture settings](images/header.png)

![Power choices over the open launcher](images/power-overlay.png)

## Make a widget

Click **+** in the library and give your widget a unique ID. Start with a
row, then add an icon and some text. Select the text and open **Data** to
choose what it displays. Use **Actions** on a button to choose what a
click does. The preview lets you try the layout without running the action.

Changes to a widget on your panel stay local unless you've linked it.
Use **Reuse** to make an independent copy or publish the design to everyone
using that library entry. Publishing updates the library immediately.
Panel Undo won't undo a library change.

## Save and share

The [example layouts](../examples/README.md) include a floating dock, separate
regions, named tasks, a shared taskbar, a system monitor and a conventional
panel. From a source build you can preview one in a window with
`./build/akpt-panel --preview-window --layout examples/layouts/islands.json --panel-id islands`.
The filename without `.json` is the panel ID in each example.

- Use **Save Preset** for a layout and **Desktop → Presets** to restore it.
- For appearance alone, choose **Style → Taskbar and popup theme → Save Theme**.
  Export to a new file for another installation.
- **Reuse → Open in widget library** locates a shared definition. Check the
  version and data sources before replacing a package.
- Use **Library → Manage** for [portable widgets](WIDGETS.md#portable-widgets).
  For a custom action button, select **Actions → Action → Sequence** and
  [simulate the steps](WIDGETS.md#action-sequences) before applying.

![Saved layouts under Desktop presets](images/presets.png)

## Settings at a glance

Select an item in the hierarchy to see its controls. **Apply** saves the draft.
Reordering pins and tray icons on a running panel takes effect immediately.

| Selection | Control | Effect |
| --- | --- | --- |
| Start menu → Header | Show title | Hide the heading while keeping the profile and custom title text available. |
| System tray → Layout | Show tray collapse button | Fold visible icons into the overflow grid without changing saved icon placement. |
| Panel → Sync | Pins and tray | Choose all participating panels in one place. Apply to publish. |
| Panel → Sync | Review group copy | Check changed destinations and lost overrides before copying into the draft. |
| Desktop → Displays | Start saved panels at login | Change the managed per-user startup entry immediately. Available with the script installation. |
| Tasks → Layout | Hover delay | Wait 100–3,000 ms before showing cards. Default 500 ms. |
| Tasks → Layout | Show hover previews | Turn off to prevent the popup and capture requests. |
| Tasks → Layout | Live window previews | Turn off to keep icons and titles without video. An unavailable stream also falls back to an icon. |
| Tasks → Layout | Preview appearance | Horizontal groups by default. Change orientation, card size, background, corners and close buttons. Scroll through groups larger than three. |
| Tasks → Layout | Task display | Choose icons, names or a combination. |
| Tasks or System tray → Layout | Icon spacing | Set the gap in pixels independently for each strip. At 44 px thickness, tasks start at 12 px spacing and the tray at 11 px. |
| Tasks or System tray → Layout | Manual icon size | Enables Icon height. Automatic tray artwork is capped at 18 px. Turning manual sizing off clears individual pin sizes too. |
| Tasks → Style | [Hover effects](#choose-a-hover-effect) | Choose Tab, Glow, Box, Light or Off separately for open apps and closed pins. |
| System tray → Style | Hover effect | Choose a rounded background, brighten the icon or turn the effect off. |
| Icon → Layout | Icon name | A name in the current desktop icon theme, such as `folder`. Leave an item-bound icon blank to follow each app. |
| Panel → Style | Refresh system icons | Reload the desktop icon theme after a theme change. |
| Component → Reuse | Local or shared presentation | Publishing changes the shared library immediately. Make an independent copy to diverge. |

For a standard app icon, automatic sizing follows the panel thickness even
if a previous Studio edit saved its 24 px template default. A 50 px panel
requests 32 px artwork. For an exact 24 px icon, set **Manual icon size**
and **Icon height**. Nested icon primitives keep their own sizes.

See [Backup and removal](INSTALL.md#local-installation-and-removal) for the
layout, widget and tray files to keep when moving to another computer.
