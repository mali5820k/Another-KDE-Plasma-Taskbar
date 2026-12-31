// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

InspectorOptions {
    required property var inspector
    id: page
    InspectorOptions {
        visible: page.inspector.current === "Displays"
        Layout.fillWidth: true
        Label { text: "KDE login"; font.bold: true }
        StudioCheck {
            id: login
            objectName: "loginStartup"
            property string mode: page.inspector.backend.loginState()
            text: "Start saved panels at login"
            enabled: ["on", "off"].includes(mode)
            checked: mode === "on"
            onClicked: {
                page.inspector.backend.setLoginEnabled(checked);
                mode = page.inspector.backend.loginState();
                checked = Qt.binding(() => mode === "on");
            }
        }
        InspectorControls.Note {
            text: login.mode === "external" ? "Use install.sh for this setting. For a distribution package, manage startup in KDE System Settings."
                : login.mode === "modified" ? "The login entry was changed outside Studio. Manage it in KDE System Settings."
                : "Changes immediately. All saved panels start at the next Wayland login."
        }
        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: page.inspector.workspace.line }
        Repeater {
            model: page.inspector.backend.displayNames
            ColumnLayout {
                id: displayRow
                required property string modelData
                Layout.fillWidth: true
                Label {
                    text: displayRow.modelData
                    font.bold: true
                }
                Repeater {
                    model: page.inspector.workspace.panels.filter(p => p.display === displayRow.modelData)
                    InspectorControls.Full {
                        required property var modelData
                        text: modelData.name
                        onClicked: page.inspector.workspace.choosePanel(modelData.id)
                    }
                }
                Repeater {
                    model: page.inspector.workspace.panels.filter(p => p.mirrorDisplays && p.display !== displayRow.modelData)
                    StudioCheck {
                        required property var modelData
                        Layout.fillWidth: true
                        text: "Show " + modelData.name + " here"
                        checked: !modelData.excludedDisplays.includes(displayRow.modelData)
                        onClicked: page.inspector.backend.applyPanel(modelData.id, Object.assign({}, modelData, modelData.style,
                            {margin: modelData.floatingMargin, excludedDisplays: page.inspector.toggle(modelData.excludedDisplays, displayRow.modelData)}))
                    }
                }
                InspectorControls.Full {
                    text: "Clone current panel here…"
                    enabled: !!page.inspector.selectedPanel
                    onClicked: page.inspector.workspace.prompt("Clone panel", displayRow.modelData)
                }
                InspectorControls.Full {
                    text: "Assign current panel"
                    enabled: !!page.inspector.selectedPanel
                    onClicked: page.inspector.backend.setPanelDisplay(page.inspector.selectedPanel.id, displayRow.modelData)
                }
            }
        }
        InspectorControls.Full {
            text: "New panel"
            onClicked: page.inspector.workspace.prompt("New panel")
        }
        InspectorControls.Full {
            text: "Stop all panels"
            enabled: page.inspector.backend.runtimeActive
            onClicked: page.inspector.backend.stopAllPanels()
        }
    }
    InspectorOptions {
        visible: page.inspector.current === "Presets"
        Layout.fillWidth: true
        InspectorControls.Full {
            text: "Save Preset"
            onClicked: page.inspector.workspace.prompt("Save Preset")
        }
        Repeater {
            model: page.inspector.backend.presets
            InspectorControls.Full {
                required property string modelData
                text: "Restore   " + modelData
                onClicked: if (page.inspector.backend.restorePreset(modelData))
                    page.inspector.workspace.select()
            }
        }
        InspectorControls.Full {
            text: "Reload applied layout"
            onClicked: page.inspector.reloadConfirmControl.open()
        }
        InspectorControls.Full {
            text: "Clear saved files…"
            onClicked: page.inspector.clearConfirmControl.open()
        }
    }
    InspectorOptions {
        visible: page.inspector.current === "Sync" && page.inspector.workspace.panels.length === 1
        Layout.fillWidth: true
        Label { text: page.inspector.selectedPanel?.mirrorDisplays ? "Shared across displays" : "One display"; font.bold: true }
        InspectorControls.Note {
            text: page.inspector.selectedPanel?.mirrorDisplays
                ? "This is one taskbar. Changes to its components, layout, pins and tray appear on every included display."
                : "Turn on Same taskbar on all displays in Layout to share this panel automatically."
        }
        InspectorControls.Full { text: "Choose displays"; onClicked: { page.inspector.workspace.select(); page.inspector.tab = "Layout"; } }
        InspectorControls.Note { text: "For different layouts, clone this panel. You can then link individual components in the Sync column." }
        InspectorControls.Full { text: "Clone panel…"; onClicked: page.inspector.workspace.prompt("Clone panel") }
    }
    InspectorOptions {
        visible: page.inspector.current === "Sync" && page.inspector.workspace.panels.length > 1
        Layout.fillWidth: true
        InspectorOptions {
            Layout.fillWidth: true
            visible: !page.inspector.source
            Label { visible: page.inspector.workspace.panels.length > 1; text: page.inspector.liveName; font.bold: true }
            GridLayout {
                id: liveCoverage
                Layout.fillWidth: true
                columns: 2
                rowSpacing: 0
                visible: !!page.inspector.selectedPanel?.syncTaskOrder && page.inspector.liveMembers.length > 1
                Repeater {
                    model: ["Pinned apps", "Task order", "Tray order", "Hidden items"]
                    StudioCheck {
                        required property string modelData
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        text: modelData
                        checked: true
                        enabled: false
                        opacity: 1
                        Accessible.description: "Shared by all checked panels"
                    }
                }
            }
            InspectorControls.Note {
                visible: page.inspector.workspace.panels.length > 1
                text: liveCoverage.visible ? "All four settings are shared by the checked panels."
                    : "Check this panel and at least one other to share pins, task order and tray placement."
            }
            Repeater {
                model: page.inspector.workspace.panels.length > 1 ? page.inspector.workspace.panels : []
                StudioCheck {
                    required property var modelData
                    Layout.fillWidth: true
                    objectName: "liveSync-" + modelData.id
                    text: modelData.name + "  ·  " + modelData.display
                    checked: modelData.syncTaskOrder !== false
                    onClicked: page.inspector.backend.applyPanel(modelData.id, Object.assign({}, modelData, modelData.style,
                        {margin: modelData.floatingMargin, syncTaskOrder: checked}))
                }
            }
            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: page.inspector.workspace.line }
        }
        Label {
            visible: !page.inspector.source
            text: "Component sync"
            font.bold: true
            textFormat: Text.PlainText
            Layout.fillWidth: true
            elide: Text.ElideRight
        }
        InspectorControls.Note {
            text: !page.inspector.source ? "Check a panel, region or component in the hierarchy to sync it both ways."
                : page.inspector.source.syncId ? "Linked · " + (page.inspector.assignedGroup?.name || "Direct link") + " · "
                  + page.inspector.workspace.panels.filter(p => p.elements.some(e => e.syncId === page.inspector.source?.syncId)).map(p => p.name).join(", ")
                : "Edit on any linked panel to update the others. Each keeps its own position."
            color: page.inspector.source?.syncId ? page.inspector.workspace.green : page.inspector.workspace.muted
        }
        RowLayout {
            Layout.fillWidth: true
            StudioCombo {
                objectName: "componentGroup"
                visible: page.inspector.workspace.panels.length > 1
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Accessible.name: "Sync group for selected component"
                model: page.inspector.syncGroups.map(g => g.id ? g.name : "Default · All panels")
                currentIndex: page.inspector.groupIndex
                onActivated: i => page.inspector.groupIndex = i
            }
            StudioButton {
                objectName: "newGroup"
                text: "New group…"
                Layout.fillWidth: page.inspector.workspace.panels.length < 2
                onClicked: page.inspector.groupEditor.begin(null)
            }
        }
        InspectorOptions {
            visible: !!page.inspector.group
            Layout.fillWidth: true
            InspectorControls.Note {
                text: !page.inspector.group?.members.includes(page.inspector.selectedPanel?.id) ? "Edit this group to include the selected panel."
                    : page.inspector.workspace.panels.filter(p => page.inspector.group.members.includes(p.id)).map(p => p.name).join("  ·  ")
            }
            Repeater {
                model: page.inspector.targets
                ColumnLayout {
                    id: destinationChoice
                    required property var modelData
                    Layout.fillWidth: true
                    InspectorControls.Note {
                        text: destinationChoice.modelData.panel.name + " · " +
                            (!destinationChoice.modelData.items.length ? "No available match" :
                            destinationChoice.modelData.existing ? "Already linked" :
                            destinationChoice.modelData.items.length > 1 ? "Choose a match" :
                            page.inspector.workspace.label(destinationChoice.modelData.selected))
                    }
                    StudioCombo {
                        visible: destinationChoice.modelData.items.length > 1 && !destinationChoice.modelData.existing
                        Layout.fillWidth: true
                        model: destinationChoice.modelData.items.map((e,i) => page.inspector.workspace.label(e) + " " + (i + 1) + " · " + e.regionId)
                        currentIndex: destinationChoice.modelData.items.findIndex(e => e.id === destinationChoice.modelData.selected?.id)
                        onActivated: i => page.inspector.choices = Object.assign({}, page.inspector.choices,
                            {[destinationChoice.modelData.panel.id]: destinationChoice.modelData.items[i].id})
                    }
                }
            }
            InspectorControls.Full {
                visible: !!page.inspector.source
                objectName: "assignSyncGroup"
                enabled: page.inspector.canAssign
                text: page.inspector.assignedGroup && page.inspector.assignedGroup.id === page.inspector.group?.id && !page.inspector.canAssign
                      ? "Assigned to " + page.inspector.group.name : "Sync with " + (page.inspector.group?.name || "group") + "…"
                onClicked: page.inspector.assignmentDialog.open()
            }
            RowLayout {
                visible: !!page.inspector.group?.id
                InspectorControls.Full { text: "Edit group…"; onClicked: page.inspector.groupEditor.begin(page.inspector.group) }
                InspectorControls.Full { text: "Remove group…"; onClicked: page.inspector.removeGroupDialogControl.open() }
            }
        }
        InspectorControls.Full {
            visible: !!page.inspector.source?.syncId
            text: "Unlink this component"
            onClicked: page.inspector.backend.unlinkComponent(page.inspector.selectedPanel.id, page.inspector.source.id)
        }
        InspectorControls.Section {
            id: directSection
            visible: !!page.inspector.source
            caption: "Direct links and one-time copies"
            open: !page.inspector.backend.groups.length
        }
        InspectorOptions {
            Layout.fillWidth: true
            visible: !!page.inspector.source && directSection.open
            Repeater {
                model: page.inspector.workspace.panels.filter(p => p.id !== page.inspector.selectedPanel?.id)
                ColumnLayout {
                    id: destination
                    required property var modelData
                    Layout.fillWidth: true
                    readonly property var matches: modelData.elements.filter(e => e.type === page.inspector.source?.type && e.plugin === page.inspector.source?.plugin)
                    InspectorControls.Note {
                        visible: !destination.matches.length
                        text: destination.modelData.name + " has no matching component."
                    }
                    Repeater {
                        model: destination.matches
                        ColumnLayout {
                            id: peer
                            required property var modelData
                            required property int index
                            Layout.fillWidth: true
                            readonly property string key: destination.modelData.id + "-" + modelData.id
                            readonly property bool linked: !!modelData.syncId && modelData.syncId === page.inspector.source?.syncId
                            readonly property bool occupied: !!page.inspector.source?.syncId && destination.matches.some(e => e.syncId === page.inspector.source.syncId)
                            InspectorControls.Note {
                                text: destination.modelData.name + (destination.matches.length > 1 ? " · " + page.inspector.workspace.label(peer.modelData) + " " + (peer.index + 1) : "")
                                    + (peer.linked ? " · Linked" : peer.modelData.syncId ? " · Linked elsewhere" : "")
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                InspectorControls.Full {
                                    objectName: "copyTo-" + peer.key
                                    visible: !peer.modelData.syncId
                                    text: "Copy once"
                                    onClicked: {
                                        const name = destination.modelData.name;
                                        page.inspector.workspace.notice = page.inspector.backend.copyComponent(page.inspector.selectedPanel.id, page.inspector.source.id, destination.modelData.id, peer.modelData.id)
                                            ? "Copied to " + name + " · Apply to publish" : "Could not copy this component";
                                    }
                                }
                                InspectorControls.Full {
                                    objectName: "linkTo-" + peer.key
                                    visible: peer.linked || (!page.inspector.assignedGroup && !peer.modelData.syncId && !peer.occupied)
                                    text: peer.linked ? "Unlink" : "Keep in sync"
                                    onClicked: {
                                        if (peer.linked) {
                                            page.inspector.backend.unlinkComponent(destination.modelData.id, peer.modelData.id);
                                            return;
                                        }
                                        page.inspector.linkDialog.source = page.inspector.selectedPanel.id;
                                        page.inspector.linkDialog.element = page.inspector.source.id;
                                        page.inspector.linkDialog.target = destination.modelData.id;
                                        page.inspector.linkDialog.peerId = peer.modelData.id;
                                        page.inspector.linkDialog.summary = "Replace " + page.inspector.workspace.label(peer.modelData) + " on " + destination.modelData.name +
                                            " with the settings and actions from " + page.inspector.selectedPanel.name + "? Future edits on either panel update the shared draft. Apply publishes it.";
                                        page.inspector.linkDialog.open();
                                    }
                                }
                            }
                        }
                    }
                }
            }
            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: page.inspector.workspace.line }
        }
        InspectorOptions {
            visible: !page.inspector.source && !!page.inspector.group?.properties.length
            Layout.fillWidth: true
            Label { text: "Optional one-time copy"; font.bold: true }
            InspectorControls.Note { text: (page.inspector.group?.properties || []).map(k => page.inspector.categories[k]).join(" · ") }
            InspectorControls.Note {
                text: !page.inspector.group?.members.includes(page.inspector.selectedPanel?.id) ? "Include the source panel above." :
                    page.inspector.group.members.length < 2 ? "Choose another panel above." :
                    !page.inspector.group.properties.length ? "Choose settings to copy." :
                    !page.inspector.groupChanges.length ? "No differences to copy." : "Review changes before copying."
            }
            InspectorControls.Full {
                text: "Review group copy…"
                enabled: page.inspector.groupChanges.length > 0
                onClicked: page.inspector.groupDialog.open()
            }
        }
    }
}
