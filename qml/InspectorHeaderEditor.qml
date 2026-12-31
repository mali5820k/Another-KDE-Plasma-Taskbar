// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs

InspectorOptions {
    required property var inspector
    id: editor
    Layout.fillWidth: true
    readonly property var h: editor.inspector.workspace.options.header || ({})
    readonly property bool clock: editor.inspector.selectedElement?.type === "clock"
    readonly property bool menu: editor.inspector.selectedElement?.type === "menu"
    function change(delta) {
        const next = Object.assign({}, h, delta);
        for (const key of Object.keys(next))
            if (next[key] === null)
                delete next[key];
        if (!editor.inspector.workspace.changeOptions({
            header: next
        }))
            editor.inspector.workspace.notice = "Check the header values and image format";
    }
    PopoverHeader {
        visible: !editor.menu
        settings: editor.h
        title: editor.clock ? new Date().toLocaleDateString(Qt.locale(), "MMMM yyyy") : "Sound"
        defaultAlign: editor.clock ? "center" : "left"
    }
    StudioCheck {
        id: titleSwitch
        text: editor.clock ? "Show custom title" : "Show title"
        checked: editor.h.showTitle !== false
        onClicked: editor.change({showTitle: checked})
    }
    InspectorControls.Input {
        visible: titleSwitch.checked
        caption: "Title"
        value: editor.h.title || ""
        onEdited: v => editor.change({
                title: v.trim()
            })
    }
    InspectorControls.Note {
        visible: titleSwitch.checked
        text: "Leave the title blank to use the default heading."
    }
    InspectorControls.Pick {
        caption: "Alignment"
        choices: ["left", "center", "right"]
        choice: editor.h.align || (editor.clock ? "center" : "left")
        onEdited: v => editor.change({
                align: v
            })
    }
    InspectorControls.Full {
        text: editor.h.family || "Choose font…"
        onClicked: headerFont.open()
    }
    FontDialog {
        id: headerFont
        onAccepted: editor.change({
            family: selectedFont.family,
            bold: selectedFont.bold,
            italic: selectedFont.italic
        })
    }
    InspectorControls.NumberField {
        visible: titleSwitch.checked
        caption: "Title size"
        low: 10
        high: 36
        amount: editor.h.size ?? (editor.menu ? 20 : 18)
        onEdited: v => editor.change({
                size: v
            })
    }
    StudioCheck {
        visible: titleSwitch.checked
        text: "Bold title"
        checked: editor.h.bold !== false
        onClicked: editor.change({
            bold: checked
        })
    }
    InspectorControls.Tint {
        accent: editor.inspector.workspace.panelAccent
        visible: titleSwitch.checked
        caption: "Title color"
        value: editor.h.color || "#eff2f7"
        onEdited: v => editor.change({
                color: v
            })
    }
    InspectorControls.Tint {
        accent: editor.inspector.workspace.panelAccent
        caption: "Background"
        value: editor.h.fill || "transparent"
        onEdited: v => editor.change({
                fill: v
            })
    }
    InspectorControls.NumberField {
        caption: "Corners"
        high: 24
        amount: editor.h.radius ?? 8
        onEdited: v => editor.change({
                radius: v
            })
    }
    InspectorControls.NumberField {
        caption: "Padding"
        high: 16
        amount: editor.h.padding ?? 0
        onEdited: v => editor.change({
                padding: v
            })
    }
    InspectorControls.NumberField {
        caption: "Minimum height"
        high: 108
        amount: editor.h.height ?? 0
        onEdited: v => editor.change({
                height: v
            })
    }
    StudioCheck {
        visible: editor.menu
        text: "Use current account name"
        checked: !!editor.h.accountName
        onClicked: editor.change({accountName: checked})
    }
    StudioCheck {
        visible: editor.menu
        text: "Use account picture with initials fallback"
        checked: !!editor.h.accountPicture
        onClicked: editor.change({accountPicture: checked, initials: checked})
    }
    StudioCheck {
        visible: editor.menu && !editor.h.accountPicture
        text: "Use initials when no picture is set"
        checked: !!editor.h.initials
        onClicked: editor.change({initials: checked})
    }
    InspectorControls.Input {
        visible: !editor.h.accountName
        caption: "Display name"
        value: editor.h.user || ""
        onEdited: v => editor.change({
                user: v.trim()
            })
    }
    InspectorControls.Pick {
        visible: !!editor.h.user || !!editor.h.accountName
        caption: "Name position"
        choices: ["above", "below", "left", "right"]
        choice: editor.h.position || "below"
        onEdited: v => editor.change({
                position: v
            })
    }
    InspectorControls.NumberField {
        visible: !!editor.h.user
        caption: "Name size"
        low: 10
        high: 28
        amount: editor.h.userSize ?? 14
        onEdited: v => editor.change({
                userSize: v
            })
    }
    InspectorControls.Tint {
        accent: editor.inspector.workspace.panelAccent
        visible: !!editor.h.user
        caption: "Name color"
        value: editor.h.userColor || editor.h.color || "#eff2f7"
        onEdited: v => editor.change({
                userColor: v
            })
    }
    InspectorControls.Full {
        text: editor.h.picture ? "Change profile picture…" : "Add profile picture…"
        onClicked: picture.open()
    }
    FileDialog {
        id: picture
        nameFilters: ["Images (*.png *.jpg *.jpeg *.webp)"]
        onAccepted: editor.change({
            picture: selectedFile.toString()
        })
    }
    InspectorControls.Pick {
        visible: !!editor.h.picture || !!editor.h.initials
        caption: "Picture position"
        choices: editor.menu ? ["left", "right", "free"] : ["left", "right"]
        names: editor.menu ? ["Inline left", "Inline right", "Free position"] : ["Left", "Right"]
        choice: editor.h.pictureSide || "left"
        onEdited: v => editor.change({pictureSide: v, pictureSize: v === "free" ? editor.h.pictureSize ?? 96 : Math.min(72, editor.h.pictureSize ?? 36)})
    }
    InspectorControls.NumberField {
        visible: !!editor.h.picture || !!editor.h.initials
        caption: "Picture size"
        low: 16
        high: editor.h.pictureSide === "free" ? 160 : 72
        amount: editor.h.pictureSize ?? (editor.h.pictureSide === "free" ? 96 : 36)
        onEdited: v => editor.change({
                pictureSize: v
            })
    }
    InspectorOptions {
        visible: editor.menu && (!!editor.h.picture || !!editor.h.initials) && editor.h.pictureSide === "free"
        Layout.fillWidth: true
        InspectorControls.Note { text: "Drag the picture in the preview. Hold Shift to bypass snapping." }
        InspectorAnchorPad {
            enabled: !editor.h.pictureLocked
            px: editor.h.pictureX ?? 5000
            py: editor.h.pictureY ?? 0
            onChosen: (px, py) => editor.change({pictureX: px, pictureY: py})
        }
        StudioCheck {
            text: "Lock position"
            checked: !!editor.h.pictureLocked
            onClicked: editor.change({pictureLocked: checked})
        }
        StudioCheck {
            text: "Snap to guides"
            checked: editor.h.snap !== false
            onClicked: editor.change({snap: checked})
        }
        InspectorControls.Pick {
            caption: "Layer"
            choices: ["behind", "front"]
            names: ["Behind content", "In front"]
            choice: (editor.h.pictureZ ?? 1) < 0 ? "behind" : "front"
            onEdited: v => editor.change({pictureZ: v === "behind" ? -1 : 1})
        }
        InspectorControls.NumberField {
            caption: "Z-index"
            unit: ""
            low: -100
            high: 100
            amount: editor.h.pictureZ ?? 1
            onEdited: v => editor.change({pictureZ: v})
        }
        InspectorControls.NumberField {
            caption: "Ring width"
            high: 8
            amount: editor.h.ringWidth ?? 3
            onEdited: v => editor.change({ringWidth: v})
        }
        InspectorControls.Tint {
            accent: editor.inspector.workspace.panelAccent
            caption: "Ring color"
            value: editor.h.ringColor || String(editor.inspector.workspace.panelAccent)
            onEdited: v => editor.change({ringColor: v})
        }
    }
    InspectorControls.Full {
        visible: !!editor.h.picture
        text: "Remove picture"
        onClicked: editor.change({
            picture: null
        })
    }
    InspectorControls.Full {
        text: "Reset header"
        onClicked: editor.inspector.workspace.changeOptions({
            header: null
        })
    }
}
