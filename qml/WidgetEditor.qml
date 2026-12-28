// SPDX-License-Identifier: MIT
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

Window {
    id: editor
    width: 920
    height: 680
    title: "Widget Studio | Another KDE Plasma Taskbar"
    property string selection: ""
    property var selected: ({})
    FileDialog {
        id: importer
        title: "Import widget for review"
        nameFilters: ["Widget file (*.json)"]
        onAccepted: if (widgetStore.importWidget(selectedFile, newId.text.trim())) {
            editor.selection = "";
            editor.refresh();
        }
    }
    FileDialog {
        id: exporter
        title: "Export widget to a new file"
        nameFilters: ["Widget file (*.json)"]
        fileMode: FileDialog.SaveFile
        defaultSuffix: "json"
        onAccepted: widgetStore.exportWidget(selectedFile)
    }
    function insertChild(path) {
        const index = (widgetStore.node(path).children || []).length;
        if (widgetStore.addNode(path, primitive.currentText)) {
            selection = (path ? path + "/" : "") + index;
            refresh();
        }
    }
    function refresh() {
        selected = widgetStore.node(selection);
        txt.text = selected.text || "";
        provider.currentIndex = Math.max(0, Array.from(provider.model).indexOf(selected.provider || ""));
        field.editText = selected.field || "";
        formatText.text = selected.format || "";
        family.text = selected.fontFamily || "";
        bold.checked = !!selected.bold;
        hideUnavailable.checked = !!selected.hideUnavailable;
        borderColor.text = selected.borderColor || "";
        borderWidth.value = selected.borderWidth || 0;
        opacityPercent.value = selected.opacityPercent ?? 100;
        fill.text = selected.fill || "";
        hoverFill.text = selected.hoverFill || "";
        pressedFill.text = selected.pressedFill || "";
        color.text = selected.color || "";
        hint.text = selected.hint || "";
        target.text = selected.target || "";
        actionType.currentIndex = Math.max(0, actionType.model.indexOf(selected.action || "none"));
        argument.text = selected.argument || "";
        iconName.text = selected.icon || "";
        imageSource.text = selected.source || "";
        size.value = selected.fontSize || 14;
        radius.value = selected.radius || 0;
        padding.value = selected.padding || 0;
        gap.value = selected.spacing ?? 4;
        columns.value = selected.columns || 2;
        extent.value = selected.width || 0;
        duration.value = selected.duration ?? 140;
        animate.checked = selected.animate === true;
    }
    function move(delta) {
        if (!widgetStore.moveNode(selection, delta))
            return;
        const path = selection.split("/");
        path[path.length - 1] = Number(path[path.length - 1]) + delta;
        selection = path.join("/");
        refresh();
    }
    onVisibleChanged: if (visible && !widgetStore.document.id) {
        widgetStore.select("org.akpt.clock");
        refresh();
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 14
        RowLayout {
            ComboBox {
                id: ids
                model: widgetStore.ids
                Layout.preferredWidth: 240
            }
            Button {
                text: "Load"
                onClicked: {
                    if (widgetStore.select(ids.currentText)) {
                        selection = "";
                        refresh();
                    }
                }
            }
            TextField {
                id: newId
                placeholderText: "my.widget"
                Layout.fillWidth: true
            }
            Button {
                text: "New"
                onClicked: {
                    if (widgetStore.create(newId.text)) {
                        selection = "";
                        refresh();
                    }
                }
            }
            Button {
                text: "Undo"
                enabled: widgetStore.canUndo
                onClicked: {
                    widgetStore.undo();
                    selection = "";
                    refresh();
                }
            }
            Button {
                text: "Redo"
                enabled: widgetStore.canRedo
                onClicked: {
                    widgetStore.redo();
                    selection = "";
                    refresh();
                }
            }
            Button {
                text: "Save widget"
                highlighted: true
                onClicked: widgetStore.save()
            }
        }
        RowLayout {
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: widgetStore.error || widgetStore.document.id || "Choose a widget"
                color: widgetStore.error ? "#dc735e" : palette.windowText
            }
            Button {
                text: "Import…"
                onClicked: importer.open()
            }
            Button {
                text: "Export…"
                enabled: !!widgetStore.document.id
                onClicked: exporter.open()
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            ColumnLayout {
                Layout.preferredWidth: 220
                Layout.fillHeight: true
                Label {
                    text: "Component tree"
                    font.bold: true
                }
                ListView {
                    Layout.fillHeight: true
                    Layout.fillWidth: true
                    clip: true
                    model: {
                        const doc = widgetStore.document;
                        return widgetStore.tree();
                    }
                    delegate: ItemDelegate {
                        id: branch
                        required property var modelData
                        width: ListView.view.width
                        text: modelData.label
                        highlighted: editor.selection === modelData.path || insertion.containsDrag
                        onClicked: {
                            editor.selection = modelData.path;
                            editor.refresh();
                        }
                        DropArea {
                            id: insertion
                            anchors.fill: parent
                            keys: ["akpt-primitive"]
                            onDropped: drop => {
                                const path = branch.modelData.path;
                                drop.acceptProposedAction();
                                Qt.callLater(editor.insertChild, path);
                            }
                        }
                    }
                }
                ComboBox {
                    id: primitive
                    model: ["row", "column", "grid", "text", "icon", "button", "spacer", "separator", "progress", "image", "popup"]
                    Layout.fillWidth: true
                }
                Item {
                    Layout.fillWidth: true
                    implicitHeight: addButton.implicitHeight
                    Button {
                        id: addButton
                        width: parent.width
                        text: "Add child or drag into tree"
                        onClicked: editor.insertChild(editor.selection)
                        Drag.keys: ["akpt-primitive"]
                        Drag.hotSpot.x: width / 2
                        Drag.hotSpot.y: height / 2
                        DragHandler {
                            onActiveChanged: {
                                if (active)
                                    addButton.Drag.active = true;
                                else {
                                    addButton.Drag.drop();
                                    addButton.x = 0;
                                    addButton.y = 0;
                                }
                            }
                        }
                    }
                }
                RowLayout {
                    Button {
                        text: "Move up"
                        enabled: editor.selection !== ""
                        onClicked: editor.move(-1)
                    }
                    Button {
                        text: "Move down"
                        enabled: editor.selection !== ""
                        onClicked: editor.move(1)
                    }
                }
                Button {
                    text: "Delete selected"
                    enabled: editor.selection !== ""
                    Layout.fillWidth: true
                    onClicked: {
                        if (widgetStore.removeNode(editor.selection)) {
                            editor.selection = "";
                            editor.refresh();
                        }
                    }
                }
            }
            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                ColumnLayout {
                    width: parent.width
                    Label {
                        text: "Properties · " + (editor.selected.type || "")
                        font.bold: true
                    }
                    ComboBox {
                        id: containerType
                        visible: model.indexOf(editor.selected.type) >= 0
                        model: ["row", "column", "grid", "popup"]
                        currentIndex: model.indexOf(editor.selected.type)
                        onActivated: if (widgetStore.setNode(editor.selection, {
                            type: currentText
                        }))
                            editor.refresh()
                    }
                    TextField {
                        id: txt
                        placeholderText: "Text"
                        Layout.fillWidth: true
                    }
                    Label {
                        text: "Data source and field"
                    }
                    ComboBox {
                        id: provider
                        model: previewProvider.providerIds
                        Layout.fillWidth: true
                    }
                    ComboBox {
                        id: field
                        editable: true
                        Layout.fillWidth: true
                        property var schema: previewProvider.fields(provider.currentText)
                        model: [""].concat(Object.keys(schema))
                    }
                    Label {
                        text: field.schema[field.editText] || "Default field"
                        color: palette.mid
                    }
                    TextField {
                        id: formatText
                        placeholderText: provider.currentText === "clock" ? "Time or date format, e.g. HH:mm" : "Format, e.g. CPU {value}%"
                        Layout.fillWidth: true
                    }
                    CheckBox {
                        id: hideUnavailable
                        text: "Hide when unavailable"
                    }
                    Button {
                        text: "Reload providers"
                        onClicked: previewProvider.reloadProviders()
                    }
                    TextField {
                        id: family
                        placeholderText: "Font family"
                        Layout.fillWidth: true
                    }
                    CheckBox {
                        id: bold
                        text: "Bold"
                    }
                    TextField {
                        id: borderColor
                        placeholderText: "Border color"
                        Layout.fillWidth: true
                    }
                    Label {
                        text: "Style (CSS color or accent)"
                    }
                    TextField {
                        id: fill
                        placeholderText: "Background"
                        Layout.fillWidth: true
                    }
                    TextField {
                        id: hoverFill
                        placeholderText: "Hover background"
                        Layout.fillWidth: true
                    }
                    TextField {
                        id: pressedFill
                        placeholderText: "Pressed background"
                        Layout.fillWidth: true
                    }
                    TextField {
                        id: color
                        placeholderText: "Text color"
                        Layout.fillWidth: true
                    }
                    TextField {
                        id: hint
                        placeholderText: "Tooltip"
                        Layout.fillWidth: true
                    }
                    TextField {
                        id: iconName
                        placeholderText: "Theme icon name"
                        Layout.fillWidth: true
                    }
                    TextField {
                        id: imageSource
                        placeholderText: "file:///… (image/GIF)"
                        Layout.fillWidth: true
                    }
                    ComboBox {
                        id: actionType
                        model: ["none", "launch", "provider"]
                        Layout.fillWidth: true
                    }
                    ComboBox {
                        visible: actionType.currentText === "provider"
                        model: previewProvider.actions(provider.currentText)
                        Layout.fillWidth: true
                        onActivated: target.text = currentText
                    }
                    TextField {
                        id: target
                        placeholderText: "Desktop ID or provider action"
                        Layout.fillWidth: true
                    }
                    TextField {
                        id: argument
                        placeholderText: "Provider argument"
                        Layout.fillWidth: true
                    }
                    GridLayout {
                        columns: 2
                        Label {
                            text: "Border"
                        }
                        SpinBox {
                            id: borderWidth
                            to: 16
                        }
                        Label {
                            text: "Opacity %"
                        }
                        SpinBox {
                            id: opacityPercent
                            to: 100
                            value: 100
                        }
                        Label {
                            text: "Font size"
                        }
                        SpinBox {
                            id: size
                            from: 8
                            to: 96
                        }
                        Label {
                            text: "Radius"
                        }
                        SpinBox {
                            id: radius
                            to: 32
                        }
                        Label {
                            text: "Padding"
                        }
                        SpinBox {
                            id: padding
                            to: 32
                        }
                        Label {
                            text: "Spacing"
                        }
                        SpinBox {
                            id: gap
                            to: 128
                        }
                        Label {
                            text: "Grid columns"
                        }
                        SpinBox {
                            id: columns
                            from: 1
                            to: 12
                        }
                        Label {
                            text: "Min width"
                        }
                        SpinBox {
                            id: extent
                            to: 4096
                        }
                        Label {
                            text: "Transition ms"
                        }
                        SpinBox {
                            id: duration
                            to: 2000
                            stepSize: 20
                        }
                    }
                    CheckBox {
                        id: animate
                        text: "Animate image"
                    }
                    Button {
                        text: "Apply properties"
                        Layout.fillWidth: true
                        onClicked: {
                            widgetStore.setNode(editor.selection, {
                                text: txt.text,
                                provider: provider.currentText,
                                field: field.editText,
                                format: formatText.text,
                                fontFamily: family.text,
                                bold: bold.checked,
                                hideUnavailable: hideUnavailable.checked,
                                borderColor: borderColor.text,
                                borderWidth: borderWidth.value,
                                opacityPercent: opacityPercent.value,
                                fill: fill.text,
                                hoverFill: hoverFill.text,
                                pressedFill: pressedFill.text,
                                color: color.text,
                                hint: hint.text,
                                icon: iconName.text,
                                source: imageSource.text,
                                target: target.text,
                                action: actionType.currentText,
                                argument: argument.text,
                                fontSize: size.value,
                                radius: radius.value,
                                padding: padding.value,
                                spacing: gap.value,
                                columns: columns.value,
                                width: extent.value,
                                duration: duration.value,
                                animate: animate.checked
                            });
                            editor.refresh();
                        }
                    }
                }
            }
            ColumnLayout {
                Layout.preferredWidth: 300
                Layout.fillHeight: true
                Label {
                    text: "Live preview"
                    font.bold: true
                }
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    color: "#24262b"
                    radius: 10
                    clip: true
                    DropArea {
                        anchors.fill: parent
                        keys: ["akpt-primitive"]
                        onDropped: drop => {
                            drop.acceptProposedAction();
                            Qt.callLater(editor.insertChild, editor.selection);
                        }
                        Rectangle {
                            anchors.fill: parent
                            visible: parent.containsDrag
                            color: "transparent"
                            border.width: 2
                            border.color: appearance.accent
                        }
                    }
                    WidgetNode {
                        anchors.centerIn: parent
                        node: widgetStore.document.root || ({})
                        dataSource: previewProvider
                        revision: previewProvider.revision
                        preview: true
                    }
                }
                Label {
                    text: "Save, then choose its ID in the panel’s Widget picker. Saved designs update live."
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }
        }
    }
}
