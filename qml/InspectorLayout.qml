// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import "Presentation.js" as Presentation

InspectorOptions {
    required property var inspector
    id: page
    visible: page.inspector.current === "Layout"
    Layout.fillWidth: true
    InspectorControls.Full {
        visible: page.inspector.selectedElement?.type === "menu"
        text: page.inspector.workspace.menuScope ? "Menu layout" : "Edit open menu…"
        onClicked: page.inspector.workspace.openMenuEditor()
    }
    InspectorOptions {
        visible: page.inspector.selectedElement?.type === "menu" && !page.inspector.workspace.menuScope && !page.inspector.workspace.path
        Layout.fillWidth: true
        LauncherShortcutEditor { shortcut: page.inspector.backend.launcherShortcut }
        Label { text: "Start button icon"; font.bold: true }
        InspectorControls.Input {
            visible: ["text", "icon", "image"].includes(page.inspector.selectedNode.type)
            caption: "Symbol or initials"
            value: page.inspector.selectedNode.text || ""
            onEdited: v => {
                if (page.inspector.selectedNode.type === "text") page.inspector.workspace.patch({text: v});
                else if (v) page.inspector.workspace.storeTemplate({type: "text", text: v, fontSize: 20});
            }
        }
        InspectorControls.Note {
            visible: !!page.inspector.selectedNode.children?.length
            text: "Choosing an icon replaces the current button design. Undo restores it."
        }
        StudioCombo {
            id: startIcons
            objectName: "startIconChoice"
            Layout.fillWidth: true
            displayText: "Choose a desktop icon…"
            readonly property var symbols: ["start-here", "view-app-grid", "applications-all", "system-search", "user-home", "applications-system"]
            model: ["Start", "App grid", "All applications", "Search", "Home", "System"]
            delegate: ItemDelegate {
                required property string modelData
                width: parent?.width || 200
                text: modelData
                required property int index
                icon.name: startIcons.symbols[index]
                icon.color: "transparent"
            }
            onActivated: i => page.inspector.workspace.storeTemplate({type: "icon", icon: symbols[i], size: 28})
        }
        RowLayout {
            InspectorControls.Full { text: "Use image…"; onClicked: startImage.open() }
            InspectorControls.Full { text: "Restore default"; enabled: !!page.inspector.selectedElement?.presentation?.type
                onClicked: page.inspector.backend.setPresentation(page.inspector.selectedPanel.id, page.inspector.selectedElement.id, {}) }
        }
        FileDialog {
            id: startImage
            nameFilters: ["Images (*.jpg *.png *.webp *.gif *.svg *.jpeg)"]
            onAccepted: page.inspector.workspace.storeTemplate({type: "image", source: selectedFile.toString(), size: 28})
        }
    }
    InspectorControls.Section {
        id: headerSection
        visible: ["tray", "clock"].includes(page.inspector.selectedElement?.type) && !page.inspector.workspace.path
        caption: page.inspector.selectedElement?.type === "clock" ? "Calendar header" : "Tray popover headers"
        open: false
    }
    Loader {
        active: headerSection.visible && headerSection.open
        visible: active
        Layout.fillWidth: true
        sourceComponent: Component {
            InspectorHeaderEditor { inspector: page.inspector }
        }
    }
    InspectorOptions {
        visible: ["launchers", "tray"].includes(page.inspector.selectedElement?.type) && !page.inspector.workspace.path
        Layout.fillWidth: true
        readonly property bool tray: page.inspector.selectedElement?.type === "tray"
        readonly property int natural: tray ? Presentation.traySize({}, Math.min(42, Math.max(22, page.inspector.selectedPanel.height - 10))) : Presentation.taskExtent({}, {}, page.inspector.selectedPanel.height) - 8
        InspectorControls.Adjustment {
            caption: "Icon spacing"
            amount: page.inspector.workspace.options.iconSpacing ?? (parent.tray ? Presentation.traySpacing({}) : Presentation.taskSpacing({}, page.inspector.selectedPanel.height))
            onEdited: v => page.inspector.workspace.changeOptions({
                    iconSpacing: v
                })
        }
        StudioCheck {
            text: "Manual icon size"
            checked: !!page.inspector.workspace.options.iconSize
            onClicked: page.inspector.workspace.changeOptions({
                iconSize: checked ? parent.natural : null,
                iconSizes: null
            })
        }
        InspectorControls.Adjustment {
            visible: !!page.inspector.workspace.options.iconSize
            caption: "Icon height"
            low: 12
            high: Math.min(64, Math.max(14, parent.tray ? Math.min(42, page.inspector.selectedPanel.height - 10) - 4 : page.inspector.selectedPanel.height - 12))
            amount: page.inspector.workspace.options.iconSize || parent.natural
            onEdited: v => page.inspector.workspace.changeOptions({
                    iconSize: v
                })
        }
        InspectorControls.Section {
            id: perApp
            visible: !parent.tray && !!page.inspector.workspace.options.iconSize && !!page.inspector.selectedPanel?.launchers.length
            caption: "Individual pinned apps"
            open: false
        }
        Repeater {
            model: perApp.visible && perApp.open ? page.inspector.selectedPanel.launchers : []
            InspectorControls.Adjustment {
                required property string modelData
                caption: page.inspector.catalog.taskMetadata(modelData).name || modelData
                low: 12
                high: Math.min(64, Math.max(14, page.inspector.selectedPanel.height - 12))
                amount: page.inspector.workspace.options.iconSizes?.[modelData] || page.inspector.workspace.options.iconSize || 24
                onEdited: v => {
                    const sizes = Object.assign({}, page.inspector.workspace.options.iconSizes);
                    sizes[modelData] = v;
                    page.inspector.workspace.changeOptions({
                        iconSizes: sizes
                    });
                }
            }
        }
        InspectorControls.Pick {
            visible: parent.tray
            caption: "Bell opens"
            choices: ["sidebar", "popover"]
            names: ["Right sidebar", "Compact popup"]
            choice: page.inspector.workspace.options.notificationView || "sidebar"
            onEdited: v => page.inspector.workspace.changeOptions({notificationView: v})
        }
        StudioCheck {
            visible: parent.tray
            text: "Handle alerts if Plasma is unavailable"
            checked: page.inspector.workspace.options.notificationFallback !== false
            onClicked: page.inspector.workspace.changeOptions({notificationFallback: checked})
        }
        InspectorControls.Note {
            visible: parent.tray
            text: "For desktops without Plasma’s Notifications widget. One running panel shows banners until Plasma takes over again."
        }
        PlasmaBannerSettings {
            visible: parent.tray
            settings: page.inspector.backend.plasmaBanners
            trayPosition: () => page.inspector.workspace.trayPosition()
        }
        StudioCheck {
            visible: page.inspector.workspace.panels.length > 1
            text: "Sync pins and tray across panels"
            checked: page.inspector.selectedPanel?.syncTaskOrder !== false
            onClicked: page.inspector.workspace.change({syncTaskOrder: checked})
        }
        InspectorControls.Full {
            text: "Hover effects in Style  ›"
            onClicked: page.inspector.tab = "Style"
        }
        InspectorControls.Full {
            text: "Reset size and spacing"
            onClicked: page.inspector.workspace.changeOptions({
                iconSizes: null,
                iconSize: null,
                iconSpacing: null
            })
        }
    }
    InspectorOptions {
        visible: page.inspector.selectedElement?.type === "launchers"
        Layout.fillWidth: true
        InspectorControls.Pick {
            caption: "Task display"
            choices: ["icons", "icons and names", "names only", "details"]
            names: ["Icons only", "Icons and names", "Names only", "Icons and details"]
            choice: page.inspector.workspace.options.displayMode || "icons"
            onEdited: v => page.inspector.workspace.changeOptions({displayMode: v})
        }
        InspectorControls.Pick {
            caption: "Icon style"
            choices: ["flat", "boxed"]
            choice: page.inspector.workspace.options.style || "flat"
            onEdited: v => page.inspector.workspace.changeOptions({
                    style: v
                })
        }
        StudioCheck {
            text: "Show hover previews"
            checked: page.inspector.workspace.options.showPreviews !== false
            onClicked: page.inspector.workspace.changeOptions({showPreviews: checked})
        }
        StudioCheck {
            visible: page.inspector.workspace.options.showPreviews !== false
            text: "Live window previews"
            checked: page.inspector.workspace.options.livePreviews !== false
            onClicked: page.inspector.workspace.changeOptions({
                livePreviews: checked
            })
        }
        InspectorControls.Section {
            id: previewSection
            visible: page.inspector.workspace.options.showPreviews !== false
            caption: "Preview appearance"
            open: false
        }
        InspectorOptions {
            visible: previewSection.visible && previewSection.open
            Layout.fillWidth: true
            InspectorControls.Pick {
                caption: "Group direction"
                choices: ["horizontal", "vertical"]
                choice: page.inspector.workspace.options.previewDirection || "horizontal"
                onEdited: v => page.inspector.workspace.changeOptions({previewDirection: v})
            }
            InspectorControls.Pick {
                visible: page.inspector.workspace.options.livePreviews !== false
                caption: "Card layout"
                choices: ["stacked", "compact"]
                choice: page.inspector.workspace.options.previewLayout || "stacked"
                onEdited: v => page.inspector.workspace.changeOptions({previewLayout: v})
            }
            InspectorControls.NumberField {
                caption: "Card width"
                low: 240
                high: 520
                amount: page.inspector.workspace.options.previewWidth ?? (page.inspector.workspace.options.livePreviews === false ? 330 : page.inspector.workspace.options.previewLayout === "compact" ? 392 : 300)
                onEdited: v => page.inspector.workspace.changeOptions({previewWidth: v})
            }
            InspectorControls.NumberField {
                visible: page.inspector.workspace.options.livePreviews !== false && page.inspector.workspace.options.previewLayout !== "compact"
                caption: "Image height"
                low: 80
                high: 260
                amount: page.inspector.workspace.options.previewHeight ?? 132
                onEdited: v => page.inspector.workspace.changeOptions({previewHeight: v})
            }
            InspectorControls.Tint {
                accent: page.inspector.workspace.panelAccent
                caption: "Background"
                value: page.inspector.workspace.options.previewFill || page.inspector.popupTheme.background.toString()
                onEdited: v => page.inspector.workspace.changeOptions({previewFill: v})
            }
            InspectorControls.NumberField {
                caption: "Corners"
                high: 28
                amount: page.inspector.workspace.options.previewRadius ?? 8
                onEdited: v => page.inspector.workspace.changeOptions({previewRadius: v})
            }
            StudioCheck {
                text: "Show close buttons"
                checked: page.inspector.workspace.options.previewClose !== false
                onClicked: page.inspector.workspace.changeOptions({previewClose: checked})
            }
        }
        InspectorControls.NumberField {
            visible: page.inspector.workspace.options.showPreviews !== false
            caption: "Hover delay"
            unit: " ms"
            low: 100
            high: 3000
            amount: page.inspector.workspace.options.hoverDelay ?? Presentation.defaultHoverDelay
            onEdited: v => page.inspector.workspace.changeOptions({
                    hoverDelay: v
                })
        }
        InspectorControls.Full {
            text: "Add custom application…"
            onClicked: page.inspector.workspace.addApplication("")
        }
    }
    StudioCheck {
        visible: page.inspector.selectedElement?.type === "separator"
        text: "Draw divider"
        checked: !page.inspector.workspace.options.hidden
        onClicked: page.inspector.workspace.changeOptions({
            hidden: !checked
        })
    }
    InspectorOptions {
        visible: page.inspector.selectedElement?.type === "tray" && !page.inspector.workspace.path
        Layout.fillWidth: true
        StudioCheck {
            Layout.fillWidth: true
            text: "Show tray collapse button"
            checked: !!page.inspector.workspace.options.collapser
            onClicked: page.inspector.workspace.changeOptions({collapser: checked})
        }
        InspectorControls.NumberField {
            caption: "Visible apps"
            low: 0
            high: 32
            unit: ""
            amount: page.inspector.workspace.options.limit ?? 8
            onEdited: v => page.inspector.workspace.changeOptions({
                    limit: v
                })
        }
        InspectorControls.Section {
            id: systemSection
            caption: "System controls"
        }
        Repeater {
            model: systemSection.open ? ["notifications", "sound", "clipboard", "network", "bluetooth", "brightness", "power", "desktop"] : []
            StudioCheck {
                required property string modelData
                text: ({desktop: "Show Desktop", bluetooth: "Separate Bluetooth icon", network: "Wi-Fi & Bluetooth",
                        power: "Power management"})[modelData] || page.inspector.workspace.titleCase(modelData)
                checked: page.inspector.workspace.options[modelData] ?? (modelData !== "bluetooth" || page.inspector.workspace.options.network === false)
                onClicked: page.inspector.workspace.changeOptions({
                    [modelData]: checked
                })
            }
        }
        InspectorControls.Note {
            text: "Open the tray arrow and choose the gear to move icons between the panel and menu or hide them. Clipboard uses KDE’s Klipper service."
        }
    }
    InspectorControls.Pick {
        visible: !page.inspector.workspace.path && !page.inspector.workspace.menuScope
        caption: "Region"
        choices: (page.inspector.selectedPanel?.regions || []).map(r => r.id)
        names: (page.inspector.selectedPanel?.regions || []).map(r => page.inspector.workspace.regionLabel(r))
        choice: page.inspector.selectedRegion?.id || ""
        onEdited: v => page.inspector.backend.setElementRegion(page.inspector.selectedPanel.id, page.inspector.selectedElement.id, v)
    }
    InspectorControls.Section {
        id: placementSection
        visible: !!page.inspector.workspace.path || page.inspector.workspace.container(page.inspector.selectedNode)
        caption: "Position and layers"
        open: false
    }
    InspectorOptions {
        visible: placementSection.visible && placementSection.open
        Layout.fillWidth: true
        InspectorControls.Pick {
            visible: !!page.inspector.workspace.path
            caption: "Placement"
            choices: ["flow", "anchored", "free"]
            choice: page.inspector.selectedNode.placement || "flow"
            onEdited: v => page.inspector.workspace.patch({placement: v})
        }
        InspectorAnchorPad {
            visible: !!page.inspector.workspace.path && ["anchored", "free"].includes(page.inspector.selectedNode.placement)
            enabled: !page.inspector.selectedNode.locked
            px: page.inspector.selectedNode.positionX ?? 5000
            py: page.inspector.selectedNode.positionY ?? 5000
            onChosen: (px, py) => page.inspector.workspace.patch({positionX: px, positionY: py})
        }
        Repeater {
            model: ["positionX", "positionY"]
            InspectorControls.NumberField {
                required property string modelData
                visible: page.inspector.selectedNode.placement === "free"
                enabled: !page.inspector.selectedNode.locked
                caption: modelData === "positionX" ? "X" : "Y"
                unit: "%"
                high: 100
                amount: Math.round((page.inspector.selectedNode[modelData] ?? 5000) / 100)
                onEdited: v => page.inspector.workspace.patch({[modelData]: v * 100})
            }
        }
        InspectorControls.NumberField {
            visible: !!page.inspector.workspace.path
            caption: "Z-index"
            unit: ""
            low: -100
            high: 100
            amount: page.inspector.selectedNode.zIndex ?? (["anchored", "free"].includes(page.inspector.selectedNode.placement) ? 1 : 0)
            onEdited: v => page.inspector.workspace.patch({zIndex: v})
        }
        StudioCheck {
            visible: page.inspector.selectedNode.placement === "free"
            text: "Lock position"
            checked: !!page.inspector.selectedNode.locked
            onClicked: page.inspector.workspace.patch({locked: checked})
        }
        StudioCheck {
            visible: page.inspector.selectedNode.placement === "free"
            text: "Snap to guides"
            checked: page.inspector.selectedNode.snap !== false
            onClicked: page.inspector.workspace.patch({snap: checked})
        }
        StudioCheck {
            visible: !!page.inspector.workspace.path
            text: "Receive pointer input"
            checked: page.inspector.selectedNode.hitTest !== false
            onClicked: page.inspector.workspace.patch({hitTest: checked})
        }
        StudioCheck {
            visible: page.inspector.workspace.container(page.inspector.selectedNode)
            text: "Clip children"
            checked: page.inspector.selectedNode.clipChildren ?? (page.inspector.selectedNode.widthMode === "fixed" || page.inspector.selectedNode.heightMode === "fixed")
            onClicked: page.inspector.workspace.patch({clipChildren: checked})
        }
    }
    StudioCheck {
        visible: page.inspector.selectedNode.type === "avatar"
        text: "Use account picture when available"
        checked: !!page.inspector.selectedNode.accountPicture
        onClicked: page.inspector.workspace.patch({accountPicture: checked})
    }
    InspectorControls.Pick {
        visible: page.inspector.selectedNode.type === "popup"
        caption: "Open menu"
        choices: ["custom", "applications", "session", "shared"]
        names: ["Custom children", "All applications", "Session actions", "Shared widget"]
        choice: page.inspector.selectedNode.menuType || "custom"
        onEdited: v => page.inspector.workspace.patch({menuType: v})
    }
    InspectorControls.Pick {
        visible: page.inspector.selectedNode.type === "popup" && page.inspector.selectedNode.menuType === "shared"
        caption: "Definition"
        choices: page.inspector.store.ids
        choice: page.inspector.selectedNode.menuId || ""
        onEdited: v => page.inspector.workspace.patch({menuId: v})
    }
    InspectorControls.Pick {
        visible: page.inspector.workspace.container(page.inspector.selectedNode)
        caption: "Container"
        choices: ["row", "column", "grid", "popup"]
        choice: page.inspector.selectedNode.type || ""
        onEdited: v => page.inspector.workspace.patch({
                type: v
            })
    }
    InspectorControls.NumberField {
        visible: page.inspector.selectedNode.type === "grid"
        caption: "Columns"
        low: 1
        high: 12
        unit: ""
        amount: page.inspector.selectedNode.columns || 2
        onEdited: v => page.inspector.workspace.patch({
                columns: v
            })
    }
    InspectorControls.NumberField {
        visible: page.inspector.workspace.container(page.inspector.selectedNode) && page.inspector.selectedNode.type !== "grid"
        caption: "Spacing"
        high: 128
        amount: page.inspector.selectedNode.spacing ?? 4
        onEdited: v => page.inspector.workspace.patch({
                spacing: v
            })
    }
    InspectorOptions {
        visible: page.inspector.selectedNode.type === "grid"
        Layout.fillWidth: true
        InspectorControls.Note { text: "Set a dimension to zero to fit the content." }
        Repeater {
            model: [["Cell width", "cellWidth", 1024], ["Cell height", "cellHeight", 1024],
                    ["Column gap", "columnSpacing", 128], ["Row gap", "rowSpacing", 128],
                    ["Cell border", "cellBorderWidth", 16], ["Cell radius", "cellRadius", 64]]
            InspectorControls.NumberField {
                required property var modelData
                caption: modelData[0]
                high: modelData[2]
                amount: page.inspector.selectedNode[modelData[1]] ?? (modelData[1].endsWith("Spacing") ? page.inspector.selectedNode.spacing ?? 4 : 0)
                onEdited: v => page.inspector.workspace.patch({[modelData[1]]: v})
            }
        }
        InspectorControls.Tint {
            accent: page.inspector.workspace.panelAccent
            caption: "Cell fill"
            value: page.inspector.selectedNode.cellFill || "transparent"
            onEdited: v => page.inspector.workspace.patch({cellFill: v})
        }
        InspectorControls.Tint {
            accent: page.inspector.workspace.panelAccent
            caption: "Cell outline"
            value: page.inspector.selectedNode.cellBorderColor || "#627184"
            onEdited: v => page.inspector.workspace.patch({cellBorderColor: v})
        }
    }
    StudioCheck {
        visible: !!page.inspector.workspace.path
        text: "Show element"
        checked: !page.inspector.selectedNode.hidden
        onClicked: page.inspector.workspace.patch({hidden: !checked})
    }
    InspectorControls.NumberField {
        caption: "Padding"
        high: 32
        amount: page.inspector.selectedNode.padding || 0
        onEdited: v => page.inspector.workspace.patch({
                padding: v
            })
    }
    InspectorControls.NumberField {
        visible: ["icon", "image", "avatar"].includes(page.inspector.selectedNode.type)
                 && !(page.inspector.selectedElement?.type === "launchers" && !page.inspector.workspace.path && page.inspector.selectedNode.provider === "item"
                      && (page.inspector.workspace.options.iconSize || !page.inspector.selectedNode.size || page.inspector.selectedNode.size === 24))
        caption: "Size"
        low: 1
        high: 1024
        amount: page.inspector.selectedNode.size || 24
        onEdited: v => page.inspector.workspace.patch({
                size: v
            })
    }
    InspectorControls.Section {
        id: dimensions
        caption: "Size constraints"
        open: false
    }
    InspectorControls.Pick {
        visible: dimensions.open
        caption: "Width"
        choices: page.inspector.workspace.path ? ["fit", "fixed", "fill"] : ["fit", "fixed"]
        choice: page.inspector.selectedNode.widthMode || "fit"
        onEdited: v => page.inspector.workspace.patch({
                widthMode: v,
                width: v === "fixed" ? (page.inspector.selectedNode.width || 64) : 0
            })
    }
    InspectorControls.Pick {
        visible: dimensions.open
        caption: "Height"
        choices: page.inspector.workspace.path ? ["fit", "fixed", "fill"] : ["fit", "fixed"]
        choice: page.inspector.selectedNode.heightMode || "fit"
        onEdited: v => page.inspector.workspace.patch({
                heightMode: v,
                height: v === "fixed" ? (page.inspector.selectedNode.height || 32) : 0
            })
    }
    InspectorControls.Pick {
        visible: dimensions.open
        caption: "Alignment"
        choices: ["start", "center", "end"]
        choice: page.inspector.selectedNode.alignment || "center"
        onEdited: v => page.inspector.workspace.patch({
                alignment: v
            })
    }
    InspectorControls.NumberField {
        visible: dimensions.open && !!page.inspector.workspace.path
        caption: "Margin"
        high: 64
        amount: page.inspector.selectedNode.margin || 0
        onEdited: v => page.inspector.workspace.patch({
                margin: v
            })
    }
    InspectorControls.NumberField {
        visible: dimensions.open && (page.inspector.selectedNode.widthMode === "fill" || page.inspector.selectedNode.heightMode === "fill")
        caption: "Weight"
        low: 1
        high: 100
        unit: ""
        amount: page.inspector.selectedNode.weight || 1
        onEdited: v => page.inspector.workspace.patch({
                weight: v
            })
    }
    InspectorControls.NumberField {
        visible: dimensions.open
        caption: page.inspector.selectedNode.widthMode === "fixed" ? "Width" : "Min width"
        amount: page.inspector.selectedNode.width || 0
        onEdited: v => page.inspector.workspace.patch({
                width: v
            })
    }
    InspectorControls.NumberField {
        visible: dimensions.open
        caption: page.inspector.selectedNode.heightMode === "fixed" ? "Height" : "Min height"
        amount: page.inspector.selectedNode.height || 0
        onEdited: v => page.inspector.workspace.patch({
                height: v
            })
    }
    InspectorControls.Section {
        id: typography
        caption: "Typography"
        visible: page.inspector.textNode || (page.inspector.selectedNode.children || []).some(c => c.type === "text")
    }
    Repeater {
        model: typography.visible && typography.open ? (page.inspector.selectedNode.children || []).map((c, i) => ({
                    c,
                    i
                })).filter(x => x.c.type === "text") : []
        InspectorControls.NumberField {
            required property var modelData
            caption: modelData.c.field === "date" ? "Date" : modelData.c.provider === "clock" ? "Time" : "Text " + (modelData.i + 1)
            amount: modelData.c.fontSize || 14
            low: 8
            high: 96
            onEdited: v => page.inspector.workspace.mutate(() => page.inspector.store.setNode((page.inspector.workspace.path ? page.inspector.workspace.path + "/" : "") + modelData.i, {
                        fontSize: v
                    }), page.inspector.workspace.path)
        }
    }
    InspectorOptions {
        visible: page.inspector.textNode && typography.open
        Layout.fillWidth: true
        InspectorControls.NumberField {
            caption: "Font size"
            amount: page.inspector.selectedNode.fontSize || 14
            low: 8
            high: 96
            onEdited: v => page.inspector.workspace.patch({
                    fontSize: v
                })
        }
        InspectorControls.Full {
            text: page.inspector.selectedNode.fontFamily || "Choose font…"
            onClicked: page.inspector.fontDialogControl.open()
        }
        StudioCheck {
            text: "Bold"
            checked: !!page.inspector.selectedNode.bold
            onClicked: page.inspector.workspace.patch({
                bold: checked
            })
        }
    }
    InspectorControls.Input {
        visible: page.inspector.textNode && (!page.inspector.selectedNode.provider || page.inspector.selectedNode.type === "button")
        caption: "Text"
        value: page.inspector.selectedNode.text || ""
        onEdited: v => page.inspector.workspace.patch({
                text: v
            })
    }
    StudioCombo {
        visible: page.inspector.selectedNode.type === "icon"
        Layout.fillWidth: true
        displayText: "Browse application icons…"
        model: page.inspector.apps
        textRole: "name"
        delegate: ItemDelegate {
            required property var modelData
            width: parent?.width || 180
            text: modelData.name
            icon.name: modelData.iconName
            icon.color: "transparent"
        }
        onActivated: i => page.inspector.workspace.patch({
                icon: page.inspector.apps[i].iconName
            })
    }
    InspectorControls.Input {
        visible: page.inspector.selectedNode.type === "icon"
        caption: "Icon name"
        value: page.inspector.selectedNode.icon || ""
        onEdited: v => page.inspector.workspace.patch({
                icon: v
            })
    }
    InspectorControls.Note {
        visible: page.inspector.selectedNode.type === "icon"
        text: "Use a name from your desktop icon theme, such as folder." +
              (page.inspector.selectedNode.provider === "item" ? " Leave blank to use each item’s own icon." : "")
    }
    InspectorControls.Full {
        visible: page.inspector.selectedNode.type === "image"
        text: "Choose image…"
        onClicked: page.inspector.assetControl.open()
    }
    StudioCheck {
        visible: page.inspector.selectedNode.type === "image"
        text: "Play animated image"
        checked: !!page.inspector.selectedNode.animate
        onClicked: page.inspector.workspace.patch({
            animate: checked
        })
    }
    RowLayout {
        visible: !page.inspector.workspace.path
        InspectorControls.Full {
            text: "Earlier"
            onClicked: page.inspector.workspace.shiftComponent(-1)
        }
        InspectorControls.Full {
            text: "Later"
            onClicked: page.inspector.workspace.shiftComponent(1)
        }
    }
    RowLayout {
        visible: !!page.inspector.workspace.path
        InspectorControls.Full {
            text: "Earlier"
            onClicked: page.inspector.workspace.moveNode(-1)
        }
        InspectorControls.Full {
            text: "Later"
            onClicked: page.inspector.workspace.moveNode(1)
        }
    }
    InspectorControls.Full {
        text: "Focus component"
        visible: !page.inspector.workspace.isolated
        onClicked: page.inspector.workspace.isolated = true
    }
}
