// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

InspectorOptions {
    required property var inspector
    id: page
    readonly property var panel: page.inspector.selectedPanel
    InspectorOptions {
        Layout.fillWidth: true
        visible: page.inspector.current === "Layout"
        InspectorControls.Input {
            caption: "Name"
            value: page.inspector.selectedPanel?.name || ""
            onEdited: v => page.inspector.workspace.change({
                    name: v
                })
        }
        Label { text: "Displays"; font.bold: true }
        StudioCheck {
            objectName: "mirrorDisplays"
            Layout.fillWidth: true
            text: "Same taskbar on all displays"
            checked: !!page.inspector.selectedPanel?.mirrorDisplays
            onClicked: page.inspector.workspace.change({mirrorDisplays: checked})
        }
        InspectorControls.Note {
            text: page.inspector.selectedPanel?.mirrorDisplays
                ? "Apply once to share the layout, pins and tray. New displays join automatically. Uncheck a display below to leave it out."
                : "This panel uses one display. Choose Clone for a separate layout on another display."
        }
        InspectorControls.Pick {
            caption: page.inspector.selectedPanel?.mirrorDisplays ? "Main display" : "Display"
            choices: page.inspector.backend.displayNames
            choice: page.inspector.selectedPanel?.display || ""
            onEdited: v => page.inspector.backend.setPanelDisplay(page.inspector.selectedPanel.id, v)
        }
        Repeater {
            model: page.inspector.selectedPanel?.mirrorDisplays ? page.inspector.backend.displayNames.filter(d => d !== page.inspector.selectedPanel.display) : []
            StudioCheck {
                required property string modelData
                Layout.fillWidth: true
                text: modelData
                checked: !page.inspector.selectedPanel?.excludedDisplays.includes(modelData)
                onClicked: page.inspector.workspace.change({excludedDisplays: page.inspector.toggle(page.inspector.selectedPanel.excludedDisplays, modelData)})
            }
        }
        StudioCheck {
            objectName: "allDisplayTasks"
            Layout.fillWidth: true
            text: "Show apps from all displays"
            checked: !!page.inspector.selectedPanel?.allDisplayTasks
            onClicked: page.inspector.workspace.change({allDisplayTasks: checked})
        }
        InspectorControls.Note {
            text: page.inspector.selectedPanel?.allDisplayTasks ? "Every taskbar for this panel shows the same open apps."
                : "Each display shows its own open apps and the shared pins."
        }
        InspectorControls.Full {
            visible: page.inspector.workspace.panels.length > 1
            text: "Sync separate panels…"
            onClicked: page.inspector.workspace.openSync()
        }
        InspectorControls.Note { visible: page.inspector.workspace.panels.length > 1; text: page.inspector.membershipSummary() }
        StudioCheck {
            Layout.fillWidth: true
            text: "Reserve space for this panel"
            visible: ["always", "overlay"].includes(page.inspector.selectedPanel?.visibility)
            checked: page.inspector.selectedPanel?.visibility === "always"
            onClicked: page.inspector.workspace.change({visibility: checked ? "always" : "overlay"})
        }
        InspectorControls.Note {
            visible: page.inspector.selectedPanel?.visibility === "overlay"
            text: "Overlay is on. Maximized windows can extend behind this panel."
        }
        InspectorControls.Pick {
            caption: "Edge"
            choices: ["bottom", "left", "top", "right"]
            choice: page.inspector.selectedPanel?.edge || ""
            onEdited: v => page.inspector.workspace.change({
                    edge: v
                })
        }
        InspectorControls.NumberField {
            caption: "Thickness"
            low: 16
            high: 256
            amount: page.inspector.selectedPanel?.height || 44
            onEdited: v => page.inspector.workspace.change({
                    height: v
                })
        }
        InspectorControls.Pick {
            caption: "Length"
            choices: ["fill", "percent", "fixed", "fit"]
            names: ["Full display", "Percentage", "Fixed", "Fit content"]
            choice: page.inspector.selectedPanel?.lengthMode || ""
            onEdited: v => page.inspector.workspace.change({
                    lengthMode: v,
                    lengthValue: v === "fixed" ? 800 : 10000
                })
        }
        InspectorControls.NumberField {
            visible: page.inspector.selectedPanel?.lengthMode === "fixed"
            caption: "Length"
            low: 64
            high: 16384
            amount: page.inspector.selectedPanel?.lengthValue || 800
            onEdited: v => page.inspector.workspace.change({
                    lengthValue: v
                })
        }
        InspectorControls.NumberField {
            visible: page.inspector.selectedPanel?.lengthMode === "percent"
            caption: "Length"
            unit: "%"
            low: 10
            high: 100
            amount: (page.inspector.selectedPanel?.lengthValue || 10000) / 100
            onEdited: v => page.inspector.workspace.change({
                    lengthValue: v * 100
                })
        }
        StudioCheck {
            text: "Float until a window is maximized or tiled"
            visible: page.inspector.selectedPanel?.visibility === "always"
            checked: page.inspector.selectedPanel?.style.adaptiveFloat ?? false
            onClicked: page.inspector.workspace.change({
                adaptiveFloat: checked,
                margin: checked ? page.inspector.selectedPanel.floatingMargin || 8 : 0
            })
        }
        InspectorControls.NumberField {
            caption: "Margin"
            low: page.inspector.selectedPanel?.style.adaptiveFloat && page.inspector.selectedPanel?.visibility === "always" ? 1 : 0
            high: 256
            amount: page.inspector.selectedPanel?.floatingMargin || 0
            onEdited: v => page.inspector.workspace.change({
                    margin: v
                })
        }
        InspectorControls.Pick {
            caption: "Alignment"
            choices: ["start", "center", "end"]
            choice: page.inspector.selectedPanel?.alignment || ""
            onEdited: v => page.inspector.workspace.change({
                    alignment: v
                })
        }
    }
    InspectorOptions {
        Layout.fillWidth: true
        visible: page.inspector.current === "Style"
        StudioCheck {
            text: "Distributed"
            checked: page.inspector.selectedPanel?.style.distributed ?? false
            onClicked: page.inspector.workspace.change({distributed: checked})
        }
        InspectorControls.Note {
            visible: !!page.inspector.selectedPanel?.style.distributed
            text: "Each occupied region has its own surface. Adjust the corners below or select a region to tint it."
        }
        InspectorControls.Section {
            id: colorSection
            caption: "Taskbar and popup theme"
            open: true
        }
        InspectorOptions {
            visible: colorSection.open
            Layout.fillWidth: true
            StudioCheck {
                text: "Glass gradient"
                checked: page.inspector.selectedPanel?.style.glass ?? false
                onClicked: page.inspector.workspace.change({glass: checked})
            }
            StudioCheck {
                text: "Slide menus from the taskbar"
                checked: page.inspector.selectedPanel?.style.slidePopups ?? false
                onClicked: page.inspector.workspace.change({slidePopups: checked})
            }
            InspectorControls.Tint {
                accent: page.inspector.workspace.panelAccent
                caption: "Background"
                value: page.inspector.selectedPanel?.style.background || "#ed1a1d24"
                onEdited: v => page.inspector.workspace.change({
                        background: v
                    })
            }
            InspectorControls.Note { text: "Menus use the panel background. Secondary colors fill cards and tertiary colors fill buttons and highlights." }
            InspectorControls.Tint {
                accent: page.inspector.workspace.panelAccent
                caption: "Primary · Accent"
                value: page.inspector.selectedPanel?.style.accent || page.inspector.desktopAppearance.accent.toString()
                onEdited: v => page.inspector.workspace.change({
                        accent: v
                    })
            }
            StudioCheck {
                text: "Follow system accent"
                checked: !page.inspector.selectedPanel?.style.accent
                onClicked: page.inspector.workspace.change({
                    accent: checked ? "" : page.inspector.desktopAppearance.accent.toString()
                })
            }
            InspectorControls.Tint {
                accent: page.inspector.workspace.panelAccent
                caption: "Secondary"
                value: page.inspector.theme.secondary.toString()
                onEdited: v => page.inspector.workspace.change({secondary: v})
            }
            InspectorControls.Tint {
                accent: page.inspector.workspace.panelAccent
                caption: "Tertiary"
                value: page.inspector.theme.tertiary.toString()
                onEdited: v => page.inspector.workspace.change({tertiary: v})
            }
            InspectorControls.Full {
                text: "Derive shades from background"
                enabled: !!page.inspector.selectedPanel?.style.secondary || !!page.inspector.selectedPanel?.style.tertiary
                onClicked: page.inspector.workspace.change({secondary: "", tertiary: ""})
            }
            InspectorControls.Full {
                text: "Reset all popup colors to panel"
                onClicked: page.inspector.workspace.change({resetPopupColors: true})
            }
            InspectorControls.Note { text: "Reset removes custom popup and preview colors, including on linked components. Undo restores them." }
            InspectorControls.Note {
                text: "Save panel colors, region fills, icon sizing, spacing and highlights. Use Save Preset for a complete layout."
            }
            InspectorControls.Full {
                text: "Save Theme"
                onClicked: page.inspector.workspace.prompt("Save Theme")
            }
            RowLayout {
                InspectorControls.Full {
                    text: "Import…"
                    onClicked: {
                        page.inspector.themeFileControl.fileMode = FileDialog.OpenFile;
                        page.inspector.themeFileControl.open();
                    }
                }
                InspectorControls.Full {
                    text: "Export…"
                    onClicked: {
                        page.inspector.themeFileControl.fileMode = FileDialog.SaveFile;
                        page.inspector.themeFileControl.open();
                    }
                }
            }
            Repeater {
                model: page.inspector.backend.themes
                InspectorControls.Full {
                    required property string modelData
                    text: "Use " + modelData
                    onClicked: page.inspector.backend.loadTheme(page.inspector.selectedPanel.id, modelData)
                }
            }
        }
        InspectorControls.Section {
            id: artworkSection
            caption: "Artwork and reactive borders"
            open: !!page.inspector.selectedPanel?.style.artwork
        }
        InspectorOptions {
            id: art
            Layout.fillWidth: true
            visible: artworkSection.open
            readonly property var settings: page.inspector.selectedPanel?.style.artwork ?? ({})
            function edit(key, value) {
                const next = Object.assign({}, settings);
                if (value) next[key] = value;
                else delete next[key];
                page.inspector.workspace.change({artwork: next});
            }
            InspectorControls.Note { text: "Use a transparent background and zero border width for a shaped PNG or GIF. Artwork stays inside the panel." }
            InspectorPicturePicker {
                inspector: page.inspector
                label: "base image"
                picture: art.settings.image || ""
                onEdited: url => art.edit("image", url)
            }
            InspectorPicturePicker {
                inspector: page.inspector
                label: "hover image"
                picture: art.settings.hover || ""
                onEdited: url => art.edit("hover", url)
            }
            InspectorPicturePicker {
                inspector: page.inspector
                label: "pressed image"
                picture: art.settings.pressed || ""
                onEdited: url => art.edit("pressed", url)
            }
            InspectorControls.Pick {
                caption: "Image fit"
                choices: ["cover", "fit", "stretch", "tile"]
                choice: art.settings.fit || "cover"
                onEdited: v => art.edit("fit", v)
            }
            InspectorPicturePicker {
                inspector: page.inspector
                label: "border image"
                picture: art.settings.frame || ""
                onEdited: url => art.edit("frame", url)
            }
            InspectorControls.NumberField {
                visible: /\.png$/i.test(art.settings.frame || "")
                caption: "Preserve edges"
                high: 128
                amount: art.settings.slice ?? 0
                onEdited: v => art.edit("slice", v)
            }
            InspectorControls.Note {
                visible: !!art.settings.frame
                text: "Use a frame with a transparent center. For PNGs, preserve the corners by setting the edge width in pixels."
            }
            StudioCheck {
                text: "Glow follows pointer"
                checked: !!art.settings.follow
                onClicked: art.edit("follow", checked)
            }
            StudioCheck {
                visible: ["image", "hover", "pressed", "frame"].some(k => /\.gif$/i.test(art.settings[k] || ""))
                text: "Pause GIF playback"
                checked: !!art.settings.paused
                onClicked: art.edit("paused", checked)
            }
        }
        InspectorControls.Tint {
            accent: page.inspector.workspace.panelAccent
            caption: "Border color"
            value: page.inspector.selectedPanel?.style.borderColor || "#686f80"
            onEdited: v => page.inspector.workspace.change({
                    borderColor: v
                })
        }
        InspectorControls.NumberField {
            caption: "Border"
            high: 16
            amount: page.inspector.selectedPanel?.style.borderWidth ?? 1
            onEdited: v => page.inspector.workspace.change({
                    borderWidth: v
                })
        }
        InspectorControls.NumberField {
            caption: "Corner radius"
            low: -1
            high: 128
            amount: page.inspector.selectedPanel?.style.radius ?? -1
            onEdited: v => page.inspector.workspace.change({
                    radius: v
                })
        }
        InspectorControls.Note {
            text: "Use −1 for automatic corners. Choose background transparency in the color picker."
        }
        InspectorControls.Full {
            text: "Refresh system icons"
            onClicked: {
                page.inspector.backend.refreshIcons();
                page.inspector.catalog.refresh();
            }
        }
        InspectorControls.Full {
            text: "Restore appearance"
            onClicked: page.inspector.workspace.change({
                distributed: false, glass: false, adaptiveFloat: false, slidePopups: false, secondary: "", tertiary: "",
                radius: -1,
                borderColor: "#686f80",
                borderWidth: 1,
                accent: "",
                background: "#ed1a1d24"
            })
        }
    }
    InspectorOptions {
        Layout.fillWidth: true
        visible: page.inspector.current === "Behavior"
        InspectorControls.Pick {
            caption: "Visibility"
            choices: ["always", "overlay", "autohide", "dodge-windows"]
            names: ["Always visible · Reserve space", "Overlay", "Auto-hide", "Dodge windows"]
            choice: page.inspector.selectedPanel?.visibility || ""
            onEdited: v => page.inspector.workspace.change({
                    visibility: v
                })
        }
        InspectorControls.Note {
            text: page.inspector.selectedPanel?.visibility === "always" ? "Reserves space along the whole display edge, including the floating margin." : "Windows can use the full display. Floating margins still apply."
        }
        InspectorControls.NumberField {
            visible: ["autohide", "dodge-windows"].includes(page.inspector.selectedPanel?.visibility)
            caption: "Reveal delay"
            amount: page.inspector.selectedPanel?.revealDelay ?? 0
            low: 0
            high: 2000
            unit: " ms"
            onEdited: v => page.inspector.workspace.change({
                    revealDelay: v
                })
        }
        InspectorControls.NumberField {
            visible: page.inspector.selectedPanel?.visibility === "autohide"
            caption: "Hide delay"
            amount: page.inspector.selectedPanel?.concealDelay ?? 650
            low: 100
            high: 5000
            unit: " ms"
            onEdited: v => page.inspector.workspace.change({
                    concealDelay: v
                })
        }
        InspectorControls.Section {
            id: pinEditor
            caption: "Advanced pin list"
            open: false
        }
        InspectorControls.Input {
            visible: pinEditor.open
            caption: "Pinned apps"
            value: page.inspector.selectedPanel?.launchersText || ""
            onEdited: v => page.inspector.backend.setLaunchers(page.inspector.selectedPanel.id, v)
        }
        InspectorControls.Note {
            visible: pinEditor.open
            text: "Enter desktop app IDs separated by commas. You can also pin apps from the running panel."
        }
    }
}
