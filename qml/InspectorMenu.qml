// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Presentation.js" as Presentation

InspectorOptions {
    required property var inspector
    id: page
    readonly property string part: page.inspector.workspace.menuSection
    readonly property bool all: part === "container" || part === "content"
    readonly property bool gridOptions: all || part === "grid"
    InspectorControls.Section {
        id: starters
        caption: "Menu templates"
        visible: parent.all
    }
    GridLayout {
        visible: starters.visible && starters.open
        Layout.fillWidth: true
        columns: 2
        columnSpacing: 8
        rowSpacing: 8
        Repeater {
            model: Presentation.menuStarters
            StudioButton {
                id: starter
                required property var modelData
                required property int index
                objectName: "menuStarter-" + index
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                implicitHeight: 92
                text: modelData.name
                hint: modelData.hint
                onClicked: page.inspector.workspace.applyMenuStarter(modelData)
                contentItem: Column {
                    spacing: 5
                    topPadding: 5
                    Rectangle {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: Math.min(parent.width, 103)
                        height: 53
                        color: page.inspector.popupTheme.background
                        radius: 6
                        Column {
                            anchors.fill: parent
                            anchors.margins: 6
                            spacing: 4
                            Rectangle {
                                width: parent.width
                                height: 6
                                radius: 3
                                color: "#36ffffff"
                            }
                            Rectangle {
                                visible: starter.modelData.layout.categories || starter.modelData.layout.favorites
                                width: parent.width * .62
                                height: 4
                                radius: 2
                                color: starter.modelData.tint
                            }
                            Grid {
                                id: exampleCells
                                columns: starter.modelData.layout.columns
                                spacing: 3
                                width: parent.width
                                Repeater {
                                    model: exampleCells.columns * (starter.index === 3 ? 4 : 2)
                                    Rectangle {
                                        width: (exampleCells.width + 3) / exampleCells.columns - 3
                                        height: starter.index === 3 ? 5 : starter.index === 2 ? 13 : 9
                                        radius: 2
                                        color: Qt.alpha(starter.modelData.tint, .42)
                                    }
                                }
                            }
                        }
                    }
                    Label {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: starter.text
                        font.pixelSize: 13
                    }
                }
            }
        }
    }
    InspectorControls.Note {
        visible: starters.visible && starters.open
        text: "Choose a starting layout, then customize it below. Custom items and actions stay in place. Undo restores your previous layout."
    }
    InspectorControls.Full {
        visible: parent.all
        text: "Edit header…"
        onClicked: page.inspector.workspace.menuSection = "header"
    }
    InspectorPicturePicker {
        inspector: page.inspector
        readonly property string part: parent.part === "content" ? "container" : parent.part
        picture: page.inspector.workspace.options.sectionImages?.[part] || ""
        onEdited: url => {
            const images = Object.assign({}, page.inspector.workspace.options.sectionImages);
            if (url) images[part] = url;
            else delete images[part];
            page.inspector.workspace.changeOptions({sectionImages: images});
        }
    }
    InspectorHeaderEditor {
        inspector: page.inspector
        visible: parent.part === "header"
    }
    InspectorControls.Full {
        visible: !parent.all
        text: "All menu settings"
        onClicked: page.inspector.workspace.menuSection = "container"
    }
    InspectorControls.Full {
        visible: parent.gridOptions
        text: "▦   Edit Application Items"
        onClicked: {
            page.inspector.workspace.menuSection = "entry";
            page.inspector.workspace.path = "";
        }
    }
    InspectorControls.Pick {
        visible: parent.part === "grid"
        caption: "Item template"
        choices: ["custom", "icon", "tile", "row"]
        names: ["Current template", "Icon only", "Icon and name", "Detailed row"]
        choice: "custom"
        onEdited: v => {
            if (v !== "custom")
                page.inspector.workspace.changeOptions({entry: v === "icon" ? {type: "icon", size: 30, provider: "item"} :
                    Presentation.applicationItem({columns: v === "tile" ? 3 : 1, background: page.inspector.workspace.options.background})});
        }
    }
    InspectorControls.Note {
        visible: parent.part === "grid"
        text: "One template repeats for every application. Choose a preset to replace it, or click an icon or name in the preview to edit that part."
    }
    InspectorControls.Pick {
        visible: parent.gridOptions
        caption: "Layout"
        choices: ["list", "grid", "compact"]
        choice: (page.inspector.workspace.options.columns || 1) > 1 ? "grid" : (page.inspector.workspace.options.rowHeight || 52) < 48 ? "compact" : "list"
        onEdited: v => page.inspector.workspace.changeOptions({
                columns: v === "grid" ? 3 : 1,
                rowHeight: v === "grid" ? 82 : v === "compact" ? 38 : 52,
                descriptions: v === "list"
            })
    }
    InspectorControls.NumberField {
        visible: parent.gridOptions
        caption: "Columns"
        low: 1
        high: 5
        unit: ""
        amount: page.inspector.workspace.options.columns || 1
        onEdited: v => page.inspector.workspace.changeOptions({
                columns: v
            })
    }
    InspectorControls.NumberField {
        visible: parent.gridOptions
        caption: "Row height"
        low: 36
        high: 144
        amount: page.inspector.workspace.options.rowHeight || ((page.inspector.workspace.options.columns || 1) > 1 ? 82 : 52)
        onEdited: v => page.inspector.workspace.changeOptions({
                rowHeight: v
            })
    }
    InspectorControls.NumberField {
        visible: parent.all
        caption: "Menu width"
        low: 300
        high: 960
        amount: page.inspector.workspace.options.width || 520
        onEdited: v => page.inspector.workspace.changeOptions({
                width: v
            })
    }
    InspectorControls.NumberField {
        visible: parent.all
        caption: "Menu height"
        low: 300
        high: 1000
        amount: page.inspector.workspace.options.height || 560
        onEdited: v => page.inspector.workspace.changeOptions({
                height: v
            })
    }
    InspectorControls.Tint {
        accent: page.inspector.workspace.panelAccent
        visible: parent.all
        caption: "Background"
        value: page.inspector.workspace.options.background || page.inspector.theme.background.toString()
        onEdited: v => page.inspector.workspace.changeOptions({
                background: v
            })
    }
    InspectorControls.Full {
        visible: parent.all && !!page.inspector.workspace.options.background
        text: "Use panel background"
        onClicked: page.inspector.workspace.changeOptions({background: null})
    }
    InspectorControls.Section {
        id: sessionSection
        visible: parent.all
        caption: "Session buttons"
        open: false
    }
    InspectorOptions {
        visible: sessionSection.visible && sessionSection.open
        StudioCheck {
            text: "Group under a Power button"
            checked: !!page.inspector.workspace.options.powerMenu
            onClicked: page.inspector.workspace.changeOptions({powerMenu: checked})
        }
        Repeater {
            model: Object.keys(Presentation.sessionLabels)
            StudioCheck {
                required property string modelData
                text: Presentation.sessionLabels[modelData]
                checked: (page.inspector.workspace.options.sessionActions || []).includes(modelData)
                onClicked: {
                    const list = (page.inspector.workspace.options.sessionActions || []).filter(id => id !== modelData);
                    if (checked) list.push(modelData);
                    const order = Object.keys(Presentation.sessionLabels);
                    list.sort((a, b) => order.indexOf(a) - order.indexOf(b));
                    page.inspector.workspace.changeOptions({sessionActions: list});
                }
            }
        }
    }
    StudioCheck {
        visible: parent.all || parent.part === "search"
        text: "Search field"
        checked: page.inspector.workspace.options.search !== false
        onClicked: page.inspector.workspace.changeOptions({
            search: checked
        })
    }
    StudioCheck {
        visible: (parent.all || parent.part === "search") && page.inspector.workspace.options.search !== false
        text: "Place search at the bottom"
        checked: !!page.inspector.workspace.options.searchBottom
        onClicked: page.inspector.workspace.changeOptions({searchBottom: checked})
    }
    InspectorControls.Pick {
        visible: (parent.all || parent.part === "favorites") && !!page.inspector.workspace.options.favorites
        caption: "Favorites layout"
        choices: ["strip", "side", "tiles", "home"]
        names: ["Top row", "Side list", "Side tiles", "Pinned page"]
        choice: page.inspector.workspace.options.favoritesLayout || "strip"
        onEdited: v => page.inspector.workspace.changeOptions({favoritesLayout: v})
    }
    InspectorControls.Input {
        visible: parent.part === "search"
        caption: "Prompt"
        value: page.inspector.workspace.options.placeholder || "Search applications"
        onEdited: v => page.inspector.workspace.changeOptions({
                placeholder: v.slice(0, 80)
            })
    }
    InspectorControls.NumberField {
        visible: parent.part === "favorites" && !["side", "home"].includes(page.inspector.workspace.options.favoritesLayout)
        caption: "Tile width"
        low: 64
        high: 180
        amount: page.inspector.workspace.options.favoriteWidth || 94
        onEdited: v => page.inspector.workspace.changeOptions({
                favoriteWidth: v
            })
    }
    StudioCheck {
        visible: parent.all || parent.part === "favorites"
        text: "Pinned favorites"
        checked: !!page.inspector.workspace.options.favorites
        onClicked: page.inspector.workspace.changeOptions({
            favorites: checked
        })
    }
    StudioCheck {
        visible: parent.all || parent.part === "categories"
        text: "More options · Browse categories"
        checked: page.inspector.workspace.options.categories !== false
        onClicked: page.inspector.workspace.changeOptions({
            categories: checked
        })
    }
    StudioCheck {
        visible: parent.gridOptions && (page.inspector.workspace.options.columns || 1) === 1
        text: "Descriptions"
        enabled: !page.inspector.workspace.options.entry && (page.inspector.workspace.options.columns || 1) === 1
        checked: page.inspector.workspace.options.descriptions !== false
        onClicked: page.inspector.workspace.changeOptions({
            descriptions: checked
        })
    }
    InspectorControls.Note {
        visible: parent.part === "favorites"
        text: "Favorites use the panel’s pinned applications. Right click a task on the running panel to pin it."
    }
    InspectorControls.Note {
        visible: parent.gridOptions
        text: page.inspector.workspace.options.entry ? "This menu uses a custom application item. Reset it to use the layout’s default item." : "Search and category filters work in the preview. Click an app to edit all application items."
    }
    InspectorControls.Full {
        visible: parent.gridOptions
        text: "Reset application template"
        enabled: !!page.inspector.workspace.options.entry
        onClicked: page.inspector.workspace.changeOptions({
            entry: null
        })
    }
    InspectorControls.Full {
        visible: parent.all
        text: "Reset menu"
        onClicked: page.inspector.backend.setOptions(page.inspector.selectedPanel.id, page.inspector.selectedElement.id, {})
    }
}
