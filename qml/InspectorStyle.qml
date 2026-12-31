// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Presentation.js" as Presentation

InspectorOptions {
    required property var inspector
    id: page
    visible: page.inspector.current === "Style"
    Layout.fillWidth: true
    InspectorControls.Section {
        id: popupSection
        visible: !page.inspector.workspace.path && ["menu", "launchers", "tray", "clock"].includes(page.inspector.selectedElement?.type)
        caption: "Popup colors"
        open: false
    }
    InspectorOptions {
        Layout.fillWidth: true
        visible: popupSection.visible && popupSection.open
        InspectorControls.Note { text: "Changes here override the panel theme for this component’s popups." }
        Repeater {
            model: ["background", "primary", "secondary", "tertiary"]
            InspectorControls.Tint {
                accent: page.inspector.workspace.panelAccent
                required property string modelData
                caption: modelData[0].toUpperCase() + modelData.slice(1)
                value: page.inspector.popupTheme[modelData].toString()
                onEdited: v => page.inspector.workspace.changeOptions({[modelData]: v})
            }
        }
        InspectorControls.Full {
            text: "Use panel colors"
            onClicked: page.inspector.workspace.changeOptions({background: null, primary: null, secondary: null, tertiary: null, previewFill: null})
        }
    }
    Loader {
        id: taskEffects
        Layout.fillWidth: true
        active: page.inspector.current === "Style" && page.inspector.selectedElement?.type === "launchers" && !page.inspector.workspace.path
        visible: active
        readonly property string openStyle: Presentation.taskHover(page.inspector.workspace.options, true)
        readonly property string closedStyle: Presentation.taskHover(page.inspector.workspace.options, false)
        readonly property bool corners: [openStyle, closedStyle].some(v => v === "tab" || v === "highlight")
        sourceComponent: ColumnLayout {
            spacing: 10
            StudioCheck {
                text: "Highlight the focused app"
                checked: page.inspector.workspace.options.highlightActive !== false
                onClicked: page.inspector.workspace.changeOptions({highlightActive: checked})
            }
            InspectorControls.Tint {
                caption: "Active underline"
                accent: page.inspector.workspace.panelAccent
                value: Presentation.activeUnderline(page.inspector.workspace.options)
                onEdited: v => page.inspector.workspace.changeOptions({activeUnderlineColor: v})
            }
            StudioCheck {
                text: "Show notification counts on apps"
                checked: page.inspector.workspace.options.showNotificationBadge !== false
                onClicked: page.inspector.workspace.changeOptions({showNotificationBadge: checked})
            }
            StudioCheck {
                text: "Show speaker on apps playing audio"
                checked: page.inspector.workspace.options.showAudioBadge !== false
                onClicked: page.inspector.workspace.changeOptions({showAudioBadge: checked})
            }
            RowLayout {
                Layout.fillWidth: true
                Label { text: "Hover effects"; font.bold: true; Layout.fillWidth: true }
                StudioButton {
                    objectName: "resetTaskHover"
                    text: "Reset"
                    hint: "Restore Tab for open apps and Glow for closed pins"
                    subtle: true
                    onClicked: page.inspector.workspace.changeOptions({openHover:null, closedHover:null, hoverEffect:null,
                                                   itemRadius:null, hoverOpacity:null})
                }
            }
            HoverGallery { studio: page.inspector.workspace; provider: page.inspector.provider; running: true }
            HoverGallery { studio: page.inspector.workspace; provider: page.inspector.provider; running: false }
        }
    }
    InspectorControls.Pick {
        visible: page.inspector.selectedElement?.type === "tray" && !page.inspector.workspace.path
        caption: "Hover effect"
        choices: ["highlight", "brighten", "none"]
        names: ["Background", "Brighten icon", "None"]
        choice: page.inspector.workspace.options.hoverEffect || "highlight"
        onEdited: v => page.inspector.workspace.changeOptions({hoverEffect: v})
    }
    InspectorControls.Adjustment {
        visible: taskEffects.active ? taskEffects.corners :
                 page.inspector.selectedElement?.type === "tray" && !page.inspector.workspace.path && (page.inspector.workspace.options.hoverEffect ?? "highlight") === "highlight"
        objectName: "highlightCorners"
        caption: "Highlight corners"
        high: 32
        amount: page.inspector.workspace.options.itemRadius ?? (page.inspector.selectedElement?.type === "tray" ? 5 : 8)
        onEdited: v => page.inspector.workspace.changeOptions({
                itemRadius: v
            })
    }
    InspectorControls.Adjustment {
        visible: taskEffects.active ? taskEffects.openStyle !== "none" || taskEffects.closedStyle !== "none" :
                 page.inspector.selectedElement?.type === "tray" && !page.inspector.workspace.path && page.inspector.workspace.options.hoverEffect !== "none"
        caption: taskEffects.active ? "Hover intensity" : page.inspector.workspace.options.hoverEffect === "brighten" ? "Icon brightness" : "Hover highlight"
        high: 100
        unit: "%"
        amount: taskEffects.active ? Presentation.taskHoverIntensity(page.inspector.workspace.options) :
                page.inspector.workspace.options.hoverOpacity ?? (page.inspector.workspace.options.hoverEffect === "brighten" ? 32 : 12)
        onEdited: v => page.inspector.workspace.changeOptions({
                hoverOpacity: v
            })
    }
    InspectorPicturePicker {
        inspector: page.inspector
        picture: page.inspector.selectedNode.backgroundImage || ""
        onEdited: url => page.inspector.workspace.patch({backgroundImage: url})
    }
    InspectorOptions {
        visible: !!page.inspector.selectedNode.backgroundImage
        Layout.fillWidth: true
        InspectorControls.Pick {
            caption: "Image fit"
            choices: ["cover", "fit", "stretch", "tile"]
            choice: page.inspector.selectedNode.backgroundFit || "cover"
            onEdited: v => page.inspector.workspace.patch({backgroundFit: v})
        }
        InspectorAnchorPad {
            caption: "Image alignment"
            px: (page.inspector.selectedNode.backgroundAnchor ?? 4) % 3 * 5000
            py: Math.floor((page.inspector.selectedNode.backgroundAnchor ?? 4) / 3) * 5000
            onChosen: (px, py) => page.inspector.workspace.patch({backgroundAnchor: (px + py * 3) / 5000})
        }
        InspectorControls.Adjustment {
            caption: "Image opacity"
            high: 100
            unit: "%"
            amount: page.inspector.selectedNode.backgroundOpacity ?? 100
            onEdited: v => page.inspector.workspace.patch({backgroundOpacity: v})
        }
    }
    StudioCheck {
        visible: page.inspector.selectedElement?.type === "launchers" && !page.inspector.workspace.path
        text: "Show grouped window count"
        checked: page.inspector.workspace.options.showWindowCount === true
        onClicked: page.inspector.workspace.changeOptions({showWindowCount: checked})
    }
    InspectorControls.Section {
        id: motionSection
        objectName: "motionSection"
        caption: "Motion"
    }
    InspectorOptions {
        visible: motionSection.open
        Layout.fillWidth: true
        InspectorOptions {
            visible: page.inspector.selectedElement?.type === "launchers" && !page.inspector.workspace.path
            Layout.fillWidth: true
            StudioCheck {
                text: "Magnify near pointer"
                checked: !!page.inspector.workspace.options.magnification
                onClicked: page.inspector.workspace.changeOptions({
                    magnification: checked ? 135 : null
                })
            }
            StudioCheck {
                visible: !!page.inspector.workspace.options.magnification
                text: "Move neighboring icons"
                checked: page.inspector.workspace.options.displace !== false
                onClicked: page.inspector.workspace.changeOptions({
                    displace: checked
                })
            }
            InspectorControls.Adjustment {
                visible: !!page.inspector.workspace.options.magnification
                caption: "Maximum zoom"
                low: 100
                high: 200
                unit: "%"
                amount: page.inspector.workspace.options.magnification ?? 135
                onEdited: v => page.inspector.workspace.changeOptions({
                        magnification: v
                    })
            }
            InspectorControls.Adjustment {
                visible: !!page.inspector.workspace.options.magnification
                caption: "Nearby icons"
                low: 0
                high: 5
                unit: ""
                amount: page.inspector.workspace.options.influence ?? 2
                onEdited: v => page.inspector.workspace.changeOptions({
                        influence: v
                    })
            }
            InspectorControls.Note {
                visible: !!page.inspector.workspace.options.magnification
                text: "Zoom stays inside the panel. Smaller icons and wider spacing leave more room to grow."
            }
        }
        InspectorControls.Note {
            text: "Switch preview states to play transitions."
        }
        InspectorControls.NumberField {
            caption: "Duration"
            unit: " ms"
            high: 2000
            amount: page.inspector.selectedNode.duration ?? 140
            onEdited: v => page.inspector.workspace.patch({
                    duration: v
                })
        }
        InspectorControls.Pick {
            caption: "Easing"
            choices: ["linear", "soft", "out"]
            names: ["Linear", "Ease in and out", "Ease out"]
            choice: page.inspector.selectedNode.easing || "linear"
            onEdited: v => page.inspector.workspace.patch({
                    easing: v
                })
        }
        StudioCheck {
            text: "Disable transitions"
            checked: !!page.inspector.selectedNode.reducedMotion
            onClicked: page.inspector.workspace.patch({
                reducedMotion: checked
            })
        }
    }
    StudioCheck {
        visible: !page.inspector.workspace.simulated
        text: "Use panel accent"
        checked: page.inspector.selectedNode.fill === "accent"
        onClicked: page.inspector.workspace.patch({
            fill: checked ? "accent" : "transparent"
        })
    }
    InspectorControls.Tint {
        accent: page.inspector.workspace.panelAccent
        caption: "Background"
        value: page.inspector.activeStyle.fill || page.inspector.selectedNode.fill || "transparent"
        onEdited: v => page.inspector.styleEdit("fill", v)
    }
    InspectorControls.Tint {
        accent: page.inspector.workspace.panelAccent
        caption: "Foreground"
        visible: page.inspector.textNode || page.inspector.selectedNode.type === "separator"
        value: page.inspector.activeStyle.color || page.inspector.selectedNode.color || "#f3f5f7"
        onEdited: v => page.inspector.styleEdit("color", v)
    }
    InspectorControls.NumberField {
        caption: "Opacity"
        unit: "%"
        high: 100
        amount: page.inspector.activeStyle.opacityPercent ?? page.inspector.selectedNode.opacityPercent ?? 100
        onEdited: v => page.inspector.styleEdit("opacityPercent", v)
    }
    InspectorControls.NumberField {
        caption: "Corner radius"
        high: 32
        amount: page.inspector.activeStyle.radius ?? page.inspector.selectedNode.radius ?? 0
        onEdited: v => page.inspector.styleEdit("radius", v)
    }
    InspectorControls.NumberField {
        caption: "Border"
        high: 16
        amount: page.inspector.activeStyle.borderWidth ?? page.inspector.selectedNode.borderWidth ?? 0
        onEdited: v => page.inspector.styleEdit("borderWidth", v)
    }
    InspectorControls.Tint {
        accent: page.inspector.workspace.panelAccent
        caption: "Border color"
        value: page.inspector.activeStyle.borderColor || page.inspector.selectedNode.borderColor || page.inspector.workspace.panelAccent.toString()
        onEdited: v => page.inspector.styleEdit("borderColor", v)
    }
    InspectorControls.NumberField {
        visible: !!page.inspector.workspace.simulated
        caption: "Scale"
        unit: "%"
        low: 25
        high: 200
        amount: page.inspector.activeStyle.scalePercent ?? 100
        onEdited: v => page.inspector.styleEdit("scalePercent", v)
    }
    InspectorControls.NumberField {
        visible: !!page.inspector.workspace.simulated
        caption: "Offset X"
        low: -128
        high: 128
        amount: page.inspector.activeStyle.offsetX || 0
        onEdited: v => page.inspector.styleEdit("offsetX", v)
    }
    InspectorControls.NumberField {
        visible: !!page.inspector.workspace.simulated
        caption: "Offset Y"
        low: -128
        high: 128
        amount: page.inspector.activeStyle.offsetY || 0
        onEdited: v => page.inspector.styleEdit("offsetY", v)
    }
    InspectorControls.Full {
        text: "Reset state"
        visible: !!page.inspector.workspace.simulated
        onClicked: {
            let states = Object.assign({}, page.inspector.selectedNode.states);
            delete states[page.inspector.workspace.simulated];
            page.inspector.workspace.patch({
                states
            });
        }
    }
}
