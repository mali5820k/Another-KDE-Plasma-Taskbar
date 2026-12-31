# Widget format v1

A JSON object has integer version 1, a unique id and a root node. Use letters,
digits, underscores, dots and hyphens in IDs. Start with a letter or digit.
Keep IDs within 64 characters. Files live under the AKPT widgets directory
as ID.json. Limits are 256 KiB, 128 nodes and 12 nested levels.

A layout, a widget and a portable package each have their own version.
Updating a panel layout leaves the shared widget definition intact. Keep
the original package when testing a replacement. For a working example,
see the [counter sequence](../examples/counter-sequence.akptwidget).

## Studio

Try [Desktop clock](../examples/desktop-clock.json) with the import arrow beside **Library**. The row places an icon next to a column. Each text element reads one clock field. Change `fontSize` or `spacing` to make it your own. The built-in clock supplies updates automatically.

![Widget library with an installed example](images/library.png)

For live data from another process, [Provider counter](../examples/provider-counter.json) binds to the [example service](../sdk/provider-example/README.md). Register its manifest and run the service separately. **Library → Manage → Extensions** shows the provider identity and availability. A registered provider can still be offline.

![Registered example provider in Extensions](images/extensions.png)

![Counter offline in the Studio preview](images/widget.png)


Use the library + button for a new widget, or the import arrow for a local
JSON document. Enter a unique ID. Both operations write a new library entry.
New widgets are also placed in the panel draft. Select a library entry to
place a linked instance. Export requires an unused filename. Local images and
provider registrations remain external.

Select a container and choose a primitive in the library. Adding a primitive
to a leaf root wraps the original in a row. Use Earlier and Later for siblings.
Edits create a complete local presentation on the panel element. Undo, redo,
presets, cloning and component synchronization include that presentation.
Apply saves the panel layout. Revert discards pending panel edits.

Under Reuse, reset the override to follow the shared definition again.
Use factory template to recover a bundled widget even after publishing.
An independent copy creates a new library entry and adds it to the draft.
Publishing writes the selected design immediately for all linked instances.
This separate operation is outside panel undo. Changed shared files require
reloading or saving an independent copy before publishing again.
On replacement, the library keeps one validated prior revision in ID.previous.
Use **Load previous revision locally** under Reuse to try it in the draft.
Publishing the recovered version is a separate operation.

A customized task or tray repeats one item template per native item. The item
provider exposes iconName and title. Tasks also expose name, count, running,
active, attention and grouped. Native delegates keep input and grouping responsibilities.
Studio uses samples for these items.

## Menu and status editing

Select Start menu, then **Menu** to work on the open launcher. **Button**
returns to its panel surface. Select Search, Favorites, Categories or
Application grid to narrow the inspector. The list, compact and grid presets
use installed desktop entries. Favorites come from panel pins. The preview
filters real entries but never launches them. Click a result to edit the
repeated application item. Fields include name, genericName, id and iconName.
Reset the application item to restore the default for the current layout.

**Template Application Item** repeats for every result. Pick an icon, tile or
detailed row in Application grid, then click a name or icon in the preview to
edit it. Drag a primitive onto Menu container to show it once. Drop it on a
section to place it before that section, or use Position in the inspector.
Dragging between containers and the template is a single undoable edit.

Double-click a hierarchy name or select the row and press F2 to rename it.
Enter saves the name and Escape cancels. Renaming a row leaves the widget’s
displayed text and data binding unchanged.

A general Grid arranges its own children.
Set either cell dimension to zero for automatic sizing. Row and column gaps,
cell fill, outline and rounding belong to the grid. Hide an individual child
with Show element and select it in the hierarchy to restore it.

In Panel → Style, Distributed paints a separate surface behind each occupied
region. Reservation and visibility still apply to the entire panel.
In Tasks → Layout, choose icons, names, both or details. Use Flat with
**Style → Hover effects → Light** to brighten the icon. The `openHover`
and `closedHover` options accept `tab`, `glow`, `highlight` (Box), `brighten`
(Light) and `none`. Each falls back to the legacy `hoverEffect` if set.
Otherwise open apps use Tab and closed pins use Glow. **Icon name** is an optional desktop
theme lookup such as `folder`. On an item-bound icon, leave this empty to
use each application's own artwork. Labelled tasks keep their size while icons-only tasks
can magnify. Drag a task along the panel to reorder it. Pinned order is saved
with the panel. Unpinned groups stay unpinned after a move.

Menu and tray settings are optional per-element options in layout version 2.
The menu entry template is independent of the button presentation. The tray
uses compact icons and moves extra or passive items into the arrow menu.
Right-click a system control to collapse it. Shift-right-click an application
icon to collapse it while keeping its usual right-click menu available. Use
Shift-right-click or Space on a focused icon in All System Tray Apps
to bring it back. You can also drag icons between this grid and the tray or along the tray to reorder
them. Drop at the insertion line. Placement preferences are
shared when pin and tray synchronization is enabled. Limited space can still cause overflow.

Sound offers device and application controls, wheel volume and middle-click
mute. Networks shows signal strength and nearby access points when available.
Connection prompts depend on the desktop's NetworkManager secret agent.
Notifications shows the sender, summary and plain-text message supplied by
the KDE watcher while the panel is running. Identical messages share one
card. Each panel keeps up to 100 entries in memory. Ordinary messages
survive popup expiration. Transient messages expire with the popup.
Clearing history only affects this panel. The tray option `notificationView`
accepts `sidebar` (default) or `popover`.
Click the clock to open the calendar. Single arrows change the month,
double arrows change the year and **Today** returns to the current month.
The end button uses KWin Show Desktop. Disable it in the tray inspector.

## Panel appearance and behavior

Right-click an empty area of a running panel to open Panel Studio. The
launcher’s **Menu options** opens its own editing scope. In the panel's
**Style** tab, **Refresh system icons** reloads the desktop icon theme and
application catalog while preserving system settings.

**Save Preset** saves a whole layout. **Style → Taskbar and popup theme** saves appearance
only. A version 1 theme contains the panel fill, accent, border, radius,
region colors, and applicable task, tray and menu appearance options.
Regions match by ID. Components match by type and order within that type.
Pins, application-specific sizes, widget definitions, actions, screen
assignments and panel geometry stay with the original panel. Import previews
a local JSON file as one undoable edit. Apply updates the running panel.
Export writes to a new file. Saved themes live next to the layout in
`themes/`. Each application of a theme creates an independent copy.

Use **Behavior** to reserve space, overlay windows, auto-hide or dodge
intersecting windows. A floating margin works with any policy. Reservation
applies across the display edge even for a short panel. A concealed panel
leaves a three-pixel strip at the display edge. Dodge depends on KWin
reporting window geometry. Reveal and auto-hide delays use milliseconds.

Task appearance, pinning and launch settings are covered in the
[taskbar guide](GUIDE.md#arrange-apps-and-the-tray).

## Layout and state resolution

Width and height default to minimum content dimensions. Each axis can use
fixed sizing with clipping. Nested children can fill surplus container space
using a stretch weight. Child margins, alignment and container padding are
independent. Layout overrides use the same renderer in Studio and the panel.

Resolve each property from the base node, then running, active and attention.
Overlay the interaction state last. Disabled, pressed, hover and keyboard
focus take priority in that order where supported. A forced preview replaces
the interaction state. Unspecified properties keep their earlier values. Legacy hoverFill and pressedFill remain supported.
State overrides include fill, color, borderColor, borderWidth, radius,
opacityPercent, scalePercent, offsetX and offsetY. Transitions use duration
in milliseconds and linear, soft or out easing. reducedMotion disables the
node's transitions. Scale and translation leave layout allocation unchanged.

## Components and bindings

- row, column, grid and popup accept children. Set spacing and grid columns.
- text, icon, button, progress, image, separator and spacer are leaves.
  Images use absolute local file URLs. Set animate for animated images.
- Set provider and field on a data component. Built-ins include clock.text,
  clock.date, system.cpu, system.memory, system.percent, system.text,
  battery.percent and battery.text. CPU, memory and battery use percentages.
  A missing text field shows a dash. hideUnavailable hides an absent field.
- Text format substitutes the literal token `{value}`. For the clock use a
  Qt date/time pattern such as `HH:mm` or `ddd, MMM d`. Example documents
  are in examples/desktop-clock.json and examples/provider-counter.json.
- Style properties include width, height, padding, radius, fontFamily,
  fontSize, bold, color, fill, hoverFill, pressedFill, borderColor, borderWidth,
  opacityPercent, duration in milliseconds and hint. Use fill "accent" to
  follow the panel accent. Studio uses the selected panel accent.
- Button triggers are click, secondary, double or keyboard.
  Actions are none, launch, provider or sequence. For launch, target is an
  installed desktop ID. For provider, set actionProvider (defaults to provider), target action ID and
  optional argument. External actions require a trusted registration. See
  ../sdk/provider-example/README.md. The renderer does not evaluate scripts,
  shell commands or QML from the document. Studio suppresses action dispatch.

## Action sequences

[Open Files](../examples/open-files.json) is a small local widget. Import it from the library and select its button. It waits 350 ms and opens Dolphin. Replace the launch target with another installed desktop entry if needed.

![Editing the pause before an application launch](images/actions.png)

Select a **Button** in a widget and choose **Actions → Action → Sequence**.
Choose an operation for the first step. **Add step** appends a pause. Select
a step to change it, move it with the arrows or remove it. Add a second
step before turning the first into a condition. Use a **Popup** containing
several buttons for a menu of independent sequences.

**Simulate with current values** previews the sequence using a snapshot of
provider data. The preview stops at the first unmet wait condition and
skips delays. It sends no commands and leaves external state unchanged.
Check that the desktop entry is installed before testing a real launch.

After Apply, click the panel button. Review the full list, including
application IDs, providers and arguments. Choose **Run once** to authorize
that invocation. Package installation and panel startup never approve a
sequence. Dismissing the review, pressing Escape or clicking Cancel stops
future steps. Actions already sent may finish. Keep the review open while
the sequence runs. A newly focused application can dismiss the review,
so put a focus-taking launch last. Avoid storing secrets in arguments.
They appear in plain text in the widget, package and review.

Try [Counter actions](../examples/counter-sequence.akptwidget) with the
[Provider1 example](../sdk/provider-example/README.md) registered and
running. The first menu entry resets the counter, waits for zero, pauses
for half a second and increments. The second sets it to 42. The package
contains only declarative data. The service is installed and run separately.

### Sequence format and limits

A button with `action` set to `sequence` has a `sequence` object containing
`version` 1 and a `steps` array. The widget and package versions stay at 1.
Older readers that reject unknown actions cannot load these buttons.

| Step kind | Fields | Completion |
| --- | --- | --- |
| launch | target | The application catalog accepts the desktop entry launch request. Window creation is asynchronous. |
| provider | provider, target, argument | A registered action returns a successful D-Bus reply. Use a wait to verify the external result. |
| delay | ms | A single-shot timer expires. |
| wait | provider, field, argument, ms | The selected field matches immediately or after a provider update. A timeout fails the run. |
| if | provider, field, argument | Skip exactly the next step when the field is missing or differs. |

Values for comparisons use exact string equality. Provider arguments
use the existing manifest types and wire format. Use an empty string
for an action without an argument. There are 1–32 ordered steps, 1–30000 ms
per timer and a combined timer budget of 120000 ms. Each panel supports
one pending review or run. Repeated triggers do not queue work. Failure
stops the sequence. Changes to panel configuration or widget files cancel
pending work, as does a change of owner or registration for a remaining
provider. A wait for an already offline provider can time out. No persistent
authorization, loops, nested sequences or embedded script execution are
provided.

## Single-file discovery

A version 1 file can include an optional top-level `metadata` object.
Studio displays `metadata.name` as plain text in the library and searches
by both name and widget ID. Shared edits preserve metadata. See
[the desktop clock example](../examples/desktop-clock.json).

Use Studio import or place a validated definition in
`$XDG_CONFIG_HOME/akpt/widgets/<id>.json` (by default under `~/.config`).
The file name must match the ID. Malformed definitions and symbolic links
are excluded from discovery. A running panel keeps its last valid definition
in memory during an incomplete edit. Removal clears that fallback. Editors
always check the current file before writing. Use atomic replacement to
avoid publishing a partially written file.

## Portable widgets

![Counter package review identifying a missing provider](images/package.png)

Review the ID, license, version, dependencies and actions before installing. A missing provider means the widget cannot fetch its live data yet. Use **Reuse** on a placed instance to find its library definition.

![Reuse options for a linked widget](images/reuse.png)

Open **Library → Manage** (the **Library…** button in a narrow sidebar).
Try **Install / Update…** with [the counter](../examples/counter.akptwidget).
The review shows the widget ID, author metadata when present, image count,
bindings, actions and affected instances in the current panel draft.
Compare those actions with what you expect before accepting. This is a local
file format with no publisher signatures. A package cannot install a service.
The counter shows its fallback until you register and start the independent
[provider example](../sdk/provider-example/README.md).

Click the installed widget in the palette to add it. **Apply** saves the panel.
**Reuse → Export portable package…** saves the selected design, including
local changes. Export from the library to share the published version.
A built-in exported from the library receives a separate ID starting with
`copy.`. Choose **Save independent widget…** first for a specific new ID.
Export includes the original PNG or JPEG bytes, which may contain metadata.
Check your rights to redistribute the images.

To update, install a revised package with the same ID. Review the replacement
and use **Reuse → Load previous revision locally** to try the earlier template.
Removal keeps panel references by default. Check the removal option to
delete the listed instances and overrides in one undoable draft edit.
Apply separately to persist that change. Undoing the panel edit cannot
reinstall a package. Reinstall its file to restore missing linked instances.
Presets outside the current layout are not scanned. Keep backups.

### Authoring and limits

Use **Folder…** to review a directory with `widget.json` and an optional
`assets/` directory. The widget uses schema 1. An image node can have
`"source": "assets/avatar.png"`. Use flat image filenames made of ASCII
letters, digits, underscores and hyphens ending in a supported image extension.
Import snapshots the referenced files. Edit the source and reimport to
publish a new version. Unreferenced directory files are ignored.

An `.akptwidget` is a UTF-8 JSON container with three members.

- `akptWidget` is the integer container version, currently 1.
- `widget` holds the widget document with id, version, root and optional
  metadata. Use strings for name, author, version, license and description.
  The author's version is descriptive. Schema versions determine compatibility.
- `assets` maps each referenced relative name to its Base64 image data.
  Use an empty object when no images are needed.

Limits are 12 MiB per package, 256 KiB per installed definition, 32 images,
2 MiB per image, 4096 pixels per side, 8 MiB and 16 million pixels across
image references. A repeated reference counts toward decode limits.
Animated images are limited to 240 frames and each frame counts toward the pixel budget. SVG remains local. Package import
checks the image format and decodes the image before publication. The data
is validated again on confirmation. A changed definition or asset requires
a new review. Installed images use content-derived names in `widgets/assets/`.
The definition is published last using the normal lock and atomic save.
Images and the previous revision are retained on removal because local
overrides, presets or other widgets can still reference them. A failed
write can leave an unused image. Back up the entire AKPT configuration.

## Menu and popover headers

Right-click the panel's start button and choose **Application menu options…**.
Right-clicking the open launcher's heading also opens Studio. Choose **Header**
in the menu hierarchy. Use **Clock → Layout → Calendar header** or
**System tray → Layout → Tray popover headers** for the other surfaces.
Tray settings are shared by that instance's status controls and overflow.
A blank title follows the current month or control name. A custom title
replaces that dynamic text. Display name and profile image are optional
per-instance settings. The name is entered manually and the image uses a
local file URL. These settings can travel with a saved layout. Review them
before sharing. Use reset to restore the default header.

In the launcher header, choose **Free position** for a local picture or
enable the initials or account picture option. Drag the portrait in Studio,
or choose one of nine snap positions. Shift bypasses snapping. A negative
Z-index places the picture behind the content. The menu window includes
transparent space for the portrait. Its input area stays on the menu body.

For text, choose **Data → Current user** and select name, login or initials.
The account provider also exposes the local avatar URL and availability.
It reads the local account record and checks the AccountsService icon and
home directory face files once per process. The Initials avatar primitive
can use that picture when present. Account bindings store the field choice.
A manually entered name or a custom image path is part of the layout.

## Menu buttons and layers

Add **Menu button** to a widget or menu container, then choose **Open menu**
in Layout. Custom children form a new page. Add another menu button inside
it to create another level. All applications searches the application
catalog. Session actions uses desktop services. Shared widget references
a separately installed definition by ID. Back returns to the previous page.
The menu stack allows up to twelve pages.

Enable individual buttons under **Menu container → Session buttons**.
Logout, restart and shutdown open KDE confirmation prompts. Sleep and
hibernate check logind capabilities and require confirmation. Session
actions are inactive in Studio.

Use **Position and layers** on children of rows, columns and grids. Flow
uses the container layout. Anchored places the element inside its parent.
Free positions the element's center relative to the parent. Set a parent
size when all children are out of flow. The Z-index, input and clipping
controls are independent. Only the launcher portrait automatically reserves
extra surface space. Other artwork stays within the compositor surface.

Under **Style**, a background image can cover, fit, stretch or tile. The
image has its own opacity and alignment. For portable packages choose PNG
or JPEG files within the normal asset limits. Menu section images are local
layout settings.
