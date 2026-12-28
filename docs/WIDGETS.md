# Widget format v1

A JSON object has integer version 1, a unique id and a root node. Use letters,
digits, underscores, dots and hyphens in IDs. Start with a letter or digit.
Keep IDs within 64 characters. Files live under the AKPT widgets directory
as ID.json. Limits are 256 KiB, 128 nodes and 12 nested levels.

## Studio

Choose **New** with a unique ID or import a local JSON file. Leave the new-ID
box empty to retain the imported ID. Enter another ID to import a copy. Import
loads a document for review. Only **Save widget** installs it. Export uses a
new filename. Existing local images and provider registrations stay external.

Select a container, choose a primitive and use **Add child**. You can also
drag the add control onto a container in the tree or onto the preview for the
current selection. Move sibling nodes up and down. Apply property changes
before saving. Undo and redo keep up to 64 edits for the current document.
Loading another document starts a new history. If another editor changed the
file, export your work to a new file or reload before saving.

Add the saved ID with **Widget** in the manager. Running panels watch saved
files. The standard Clock element uses org.akpt.clock. Load that ID to edit
the time and date separately, change column to row, or remove a line. Saving
overrides the default for all references to the ID. Back up the override and
move its JSON file out of the widget directory to restore the built-in design.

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
  follow the panel accent. Studio uses the desktop accent.
- Button actions are none, launch or provider. For launch, target is an
  installed desktop ID. For provider, set provider, target action ID and
  optional argument. External actions require a trusted registration. See
  ../sdk/provider-example/README.md. The renderer does not evaluate scripts,
  shell commands or QML from the document. Studio suppresses action dispatch.
