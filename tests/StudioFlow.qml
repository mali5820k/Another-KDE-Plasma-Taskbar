// SPDX-License-Identifier: MIT
import QtQuick
import QtQuick.Controls
import QtTest 1.2

Timer {
    required property var studioWindow
    required property var manager
    required property var studioRequests
    required property var widgetStore
    required property url samplePackage
    interval: 65
    running: true
    repeat: false
    property int step: 0
    property bool completedFlow: false
    property TestEvent events: TestEvent {}
    function find(item, name) {
        if (item.objectName === name)
            return item;
        for (let child of item.children) {
            let match = find(child, name);
            if (match)
                return match;
        }
        return null;
    }
    function center(name) {
        let item = find(studioWindow.contentItem, name) || find(studioWindow.Overlay.overlay, name);
        check(!!item, name);
        return item.mapToItem(studioWindow.contentItem, item.width / 2, item.height / 2);
    }
    function drag(from, to) {
        let item = studioWindow.contentItem;
        events.mousePress(item, from.x, from.y, Qt.LeftButton, 0, 1);
        for (let i = 1; i <= 6; i++)
            events.mouseMove(item, from.x + (to.x - from.x) * i / 6, from.y + (to.y - from.y) * i / 6, 5, Qt.LeftButton, 0);
        events.mouseRelease(item, to.x, to.y, Qt.LeftButton, 0, 5);
    }
    function check(ok, reason) {
        if (!ok)
            throw new Error(reason);
    }
    // Only entered by the private two-output KWin fixture.
    function runtimeCycle() {
        const button = find(studioWindow.contentItem, "panelPower");
        if (step >= 4) {
            if (manager.pendingPanelIds.length)
                return;
            if (step === 4) {
                check(manager.runtimePanelIds.length === studioWindow.panels.length && studioWindow.panels.length > 1, "Apply did not start all panels");
                studioWindow.patch({fontSize: 22});
                check(studioWindow.panels[1].elements.find(e => e.type === "clock").presentation.children[0].fontSize === 22, "Linked clock edit");
                check(manager.applyLayout() && !manager.pendingPanelIds.length, "Apply restarted a live panel");
                studioWindow.choosePanel(studioWindow.panels[1].id);
                const remove = center("removePanel");
                events.mouseClick(studioWindow.contentItem, remove.x, remove.y, Qt.LeftButton, 0, 1);
            } else if (step === 5) {
                const confirm = center("confirmStudioAction");
                events.mouseClick(studioWindow.contentItem, confirm.x, confirm.y, Qt.LeftButton, 0, 1);
            } else if (step === 6) {
                check(studioWindow.panels.length === 1 && manager.runtimePanelIds.length === 1 && button.running, "Remove did not stop just the selected panel");
                check(manager.applyLayout() && manager.stopAllPanels() === 1, "Save removal and stop");
            } else {
                check(!manager.runtimePanelIds.length, "Panel still running");
                completedFlow = true;
            }
            ++step;
            return;
        }
        if (button.pending)
            return;
        const running = step === 1 || step === 3;
        check(step === 0 ? !button.visible : button.visible && button.enabled && button.text === (running ? "Stop Panel" : "Start Saved Panel"), "Toolbar state at step " + step + ": " + manager.status);
        if (step === 0) {
            const secondOutput = manager.displayNames[1];
            const card = find(studioWindow.contentItem, "monitor:" + secondOutput);
            check(card && card.visible, "Second display preview");
            events.mouseClick(card, 18, 20, Qt.LeftButton, 0, 1);
            const canvas = find(studioWindow.contentItem, "studioCanvas");
            check(canvas.output.name === secondOutput && !manager.dirty, "Display preview changed the layout");
            studioWindow.select("right", "clock", "0");
        }
        check(studioWindow.elementId === "clock" && studioWindow.path === "0", "Selection lost on start or stop");
        if (step === 2)
            studioWindow.patch({
                fontSize: 21
            });
        if (step === 3) {
            check(manager.dirty && studioWindow.node.fontSize === 21, "Restart discarded or applied draft");
            check(studioWindow.panels.length === 1 && studioWindow.panel.mirrorDisplays && studioWindow.panel.allDisplayTasks, "Shared starter panel");
            const second = manager.clonePanel(studioWindow.panel.id, "Independent", manager.displayNames[1]);
            check(!!second && studioWindow.panel.excludedDisplays.includes(manager.displayNames[1]), "Clone replaces mirror");
            if (!studioWindow.panels[1].elements.some(e => e.type === "clock"))
                check(manager.addElement(second, "clock", "Clock", "", "right"), "Second clock");
            const clock = studioWindow.panels[1].elements.find(e => e.type === "clock");
            const group = manager.saveGroup("", "Display clocks", [studioWindow.panel.id, second], []);
            check(group && manager.assignComponentGroup(studioWindow.panel.id, "clock", group, {[second]: clock.id}), "Link second clock");
            const apply = center("applyLayout");
            events.mouseClick(studioWindow.contentItem, apply.x, apply.y, Qt.LeftButton, 0, 1);
            check(!manager.dirty && studioWindow.path === "0", "Apply from nested selection");
            ++step;
            return;
        }
        const point = center(step === 0 ? "applyLayout" : "panelPower");
        events.mouseClick(studioWindow.contentItem, point.x, point.y, Qt.LeftButton, 0, 1);
        check(button.pending || button.running !== running, "Power button click failed: " + manager.status);
        ++step;
    }
    onTriggered: {
        if (Qt.application.arguments.includes("--runtime-cycle")) {
            runtimeCycle();
            if (!completedFlow)
                restart();
            return;
        }
        switch (step++) {
        case 0:
            check(!studioWindow.element && studioWindow.panels.length === 1, "Start with panel settings");
            const mirror = find(studioWindow.contentItem, "mirrorDisplays");
            const allApps = find(studioWindow.contentItem, "allDisplayTasks");
            check(mirror.checked && allApps.checked, "Default shared taskbar");
            allApps.click();
            check(!studioWindow.panel.allDisplayTasks && studioWindow.panel.mirrorDisplays, "Local apps preserve shared layout");
            check(manager.undo() && studioWindow.panel.allDisplayTasks, "Restore all apps");
            studioWindow.select("right", "clock", "0");
            check(studioWindow.node.provider === "clock", "Nested selection");
            studioWindow.patch({
                fontSize: 22,
                states: {
                    hover: {
                        opacityPercent: 50
                    }
                },
                duration: 0
            });
            check(studioWindow.node.fontSize === 22 && manager.dirty, "Local edit");
            check(widgetStore.load("org.akpt.clock").root.children[0].fontSize !== 22, "Shared template changed");
            studioWindow.simulated = "hover";
            break;
        case 1:
            check(studioWindow.rootNode.children[0].states.hover.opacityPercent === 50, "Hover override");
            studioWindow.history(false);
            check(!manager.dirty, "Undo");
            studioWindow.history(true);
            check(studioWindow.rootNode.children[0].fontSize === 22, "Redo");
            studioWindow.append("button");
            check(studioWindow.node.type === "button", "Insert child");
            studioWindow.patch({
                action: "launch",
                target: "example.desktop"
            });
            studioWindow.removeSelected();
            studioWindow.select("center", "tasks");
            break;
        case 2:
            check(studioWindow.previewItem.visualState === "active", "Active overrides running");
            studioWindow.simulated = "pressed";
            check(studioWindow.previewItem.visualState === "pressed", "Pressed preview overrides active");
            studioWindow.patch({
                reducedMotion: true,
                states: {
                    running: {
                        borderWidth: 2,
                        fill: "#101010"
                    },
                    active: {
                        fill: "#202020"
                    },
                    pressed: {
                        radius: 8
                    }
                }
            });
            check(studioWindow.previewItem.motion === 0, "Reduced motion");
            const resolved = studioWindow.previewItem.style;
            check(resolved.radius === 8 && resolved.fill === "#202020" && resolved.borderWidth === 2, "Per-property state precedence");
            studioWindow.append("text");
            check(studioWindow.rootNode.children[0].provider === "item", "Task template");
            studioWindow.patch({
                provider: "item",
                field: "title"
            });
            studioWindow.duplicate();
            studioWindow.removeSelected();
            studioWindow.select("left");
            studioWindow.insert({
                type: "separator",
                name: "Rule"
            }, "left", "menu");
            check(studioWindow.panel.elements[0].id === studioWindow.elementId, "Palette placement");
            studioWindow.history(false);
            check(studioWindow.panel.elements[0].id === "menu", "Single undo for insertion");
            studioWindow.select("left");
            break;
        case 3:
            check(manager.updateRegion(studioWindow.panel.id, 0, 3000, "center"), "Region edit");
            check(studioWindow.panel.regions[1].start === 3000, "Adjacent guide");
            studioWindow.select();
            studioWindow.change({
                edge: "left",
                lengthMode: "fit"
            });
            break;
        case 4:
            check(studioWindow.vertical, "Vertical preview");
            studioWindow.desktop = true;
            break;
        case 5:
            manager.revert();
            studioWindow.select("right", "clock");
            check(!manager.dirty && !studioWindow.vertical, "Revert");
            break;
        case 6:
            {
                let point = center("tile:menu");
                events.mouseClick(studioWindow.contentItem, point.x, point.y, Qt.LeftButton, 0, 1);
                check(studioWindow.elementId === "menu", "Click menu tile");
                const picker = find(studioWindow.contentItem, "startIconChoice");
                check(picker.visible, "Start icon picker");
                check(find(studioWindow.contentItem, "setLauncherShortcut").visible, "Launcher shortcut setup");
                picker.activated(0);
                check(studioWindow.rootNode.icon === "start-here" && manager.undo(), "Set and undo menu icon");
                let handle = center("boundary:1");
                drag(handle, Qt.point(handle.x + 32, handle.y));
                check(studioWindow.panel.regions[0].end > 2000, "Drag boundary");
                break;
            }
        case 7:
            drag(center("library:clock"), center("tile:menu"));
            check(studioWindow.panel.elements[0].type === "clock", "Drop library entry");
            break;
        case 8:
            drag(center("tile:menu"), center("tile:tasks"));
            check(studioWindow.panel.elements.find(e => e.id === "menu").regionId === "center", "Drag across regions");
            manager.revert();
            studioWindow.select("right", "clock");
            break;
        case 9:
            {
                let item = studioWindow.previewItem;
                events.mouseClick(item, item.width / 2, item.height / 4, Qt.LeftButton, 0, 1);
                check(studioWindow.path === "0", "Click nested time text");
                // Selecting a child rebuilds the inspector. Let the canvas settle
                // before measuring the resize handle in window coordinates.
                step = 300;
                break;
            }
        case 300:
            {
                step = 10;
                const handle = center("sizeHandle:3");
                drag(handle, Qt.point(handle.x + 36, handle.y));
                check(studioWindow.rootNode.width > 40, "Resize component");
                manager.revert();
                studioWindow.select("left", "menu");
                studioWindow.openMenuEditor();
                const menu = find(studioWindow.contentItem, "menuPreview");
                menu.applications = ["Clock", "Editor", "Files", "Notes", "Terminal"].map(name => ({
                    name, id: name + ".desktop", iconName: "utilities-terminal", categories: ["Utility"]
                }));
                menu.categories = ["Utility"];
                find(studioWindow.contentItem, "menuStarter-4").click();
                check(menu.color.toString() === studioWindow.panel.style.background, "Menu starter inherits panel background");
                find(menu, "launcherMore").click();
                step = 709;
                break;
            }
        case 709:
            {
                const menu = find(studioWindow.contentItem, "menuPreview");
                const category = find(menu, "launcherCategories").itemAtIndex(0);
                check(!!category, "Missing application category");
                category.click();
                check(!menu.showCategories && menu.selectedCategory === "Utility" &&
                      find(menu, "launcherEntries").activeFocus, "Category returns focus to apps");
                menu.reset();
                check(manager.undo(), "Undo category template");
                step = 10;
                const starters = [1, 3, 5, 1, 1, 1, 5];
                for (let i = 0; i < starters.length; ++i) {
                    const tile = find(studioWindow.contentItem, "menuStarter-" + i);
                    check(!!tile, "Missing launcher template");
                    tile.click();
                    check(studioWindow.options.columns === starters[i], "Menu starter " + i);
                    if (i >= 4) {
                        check(studioWindow.options.favoritesLayout === ["side","tiles","home"][i-4], "Favorites layout");
                        check(studioWindow.options.searchBottom === (i === 4), "Search position");
                    }
                    if (i >= 4) {
                        const preview = find(studioWindow.contentItem, "menuPreview");
                        check(preview.header.user === "Alex Morgan" && preview.header.monogram === "AM",
                              "Account not resolved in preview");
                        check(!studioWindow.options.header.user && !studioWindow.options.header.picture, "Saved personal details");
                        check(find(preview, "launcherSearch").searchField, "Missing search icon");
                        check(studioWindow.changeOptions({header: Object.assign({}, studioWindow.options.header, {showTitle:false})}),
                              "Hide menu title");
                        check(!find(preview, "headerTitle").visible && find(preview, "profileInitials").visible, "Profile without title");
                        check(manager.undo(), "Restore title");
                        if (i === 4) {
                            const query = find(preview, "launcherSearch");
                            const matches = find(preview, "launcherEntries");
                            query.forceActiveFocus();
                            query.text = "e";
                            check(matches.currentItem?.focused && matches.currentItem.modelData.name === "Editor", "Selected first filtered app");
                            events.keyClick(Qt.Key_Down, Qt.NoModifier, 5);
                            check(matches.currentItem?.focused && matches.currentItem.modelData.name === "Files", "Down to second app");
                            events.keyClick(Qt.Key_Return, Qt.NoModifier, 5);
                            check(studioWindow.menuSection === "entry", "Enter selects the result safely in Studio");
                            query.clear();
                            studioWindow.menuSection = "container";
                            const more = find(preview, "launcherMore");
                            check(more.visible, "Missing More options");
                            more.click();
                            check(preview.showCategories, "Category navigation");
                            more.click();
                        }
                        const power = find(preview, "launcherPower");
                        check(power.visible, "No power prompt");
                        power.click();
                        const choices = find(preview, "powerPopover");
                        check(choices.visible && !find(preview, "nestedMenus").visible, "Power replaced launcher");
                        for (const action of ["lock","logout","switchUser","sleep","hibernate","restart","shutdown"])
                            check(find(choices, "session:" + action)?.visible, "Missing " + action);
                        preview.closePower();
                        check(!choices.visible, "Power did not dismiss");
                    }
                    check(manager.undo(), "Undo menu template");
                }
                check(studioWindow.changeOptions({
                    columns: 3,
                    header: {
                        title: "Programs",
                        size: 23,
                        user: "Sample User", initials: true, pictureSide: "free", pictureSize: 96,
                        position: "above",
                        align: "center"
                    },
                    rowHeight: 84
                }), "Grid options");
                find(studioWindow.contentItem, "librarySearch").text = "Image";
                break;
            }
        case 10:
            {
                const body = find(studioWindow.contentItem, "menuBody");
                const avatar = find(studioWindow.contentItem, "floatingAvatar");
                check(avatar.initials === "SU", "Initials avatar");
                drag(center("floatingAvatar"), body.mapToItem(studioWindow.contentItem, body.width - 1, body.height - 2));
                check(studioWindow.options.header.pictureX === 10000 && studioWindow.options.header.pictureY === 10000, "Snap to bottom right " + JSON.stringify(studioWindow.options.header));
                studioWindow.history(false);
                check(studioWindow.options.header.pictureX === undefined, "Undo drag");
                step = 101;
                break;
            }
        case 101:
            {
                const grid = find(studioWindow.contentItem, "launcherEntries");
                check(grid && grid.cellHeight === 84 && grid.cellWidth < grid.width / 2, "Menu grid");
                const field = find(studioWindow.contentItem, "launcherSearch");
                field.forceActiveFocus();
                events.keyClick(Qt.Key_E, Qt.NoModifier, 5);
                check(grid.count >= 4 && grid.currentIndex === 0 && grid.currentItem?.focused, "First search match");
                events.keyClick(Qt.Key_Down, Qt.NoModifier, 5);
                check(grid.currentIndex === 3 && grid.currentItem?.focused, "Down from first match in a grid");
                field.forceActiveFocus();
                field.text = "no-such-app-xyz";
                check(grid.count === 0 && grid.currentIndex === -1, "Empty results");
                field.text = "e";
                check(grid.currentIndex === 0 && grid.currentItem?.focused, "Reset search highlight");
                field.clear();
                const card = find(grid.itemAtIndex(0), "applicationItem");
                events.mouseClick(card, card.width / 2, 12, Qt.LeftButton, 0, 1);
                check(studioWindow.menuSection === "entry" && studioWindow.path === "0", "Click repeated icon " + studioWindow.path);
                events.mouseClick(card, card.width / 2, card.height - 6, Qt.LeftButton, 0, 1);
                check(studioWindow.path === "1", "Click repeated name " + studioWindow.path);
                const heading = find(studioWindow.contentItem, "headerTitle");
                check(heading && heading.text === "Programs" && heading.font.pixelSize === 23, "Header preview");
                studioWindow.menuSection = "container";
                studioWindow.path = "";
                step = 100;
                break;
            }
        case 100:
            {
                step = 11;
                drag(center("library:image"), center("menuRow:container"));
                check(studioWindow.options.content?.children[0].type === "image" && !studioWindow.options.entry, "Image belongs to menu");
                studioWindow.patch({menuSlot: "search", size: 36});
                check(studioWindow.options.content.children[0].menuSlot === "search", "Position below header");
                studioWindow.menuSection = "container";
                studioWindow.path = "";
                studioWindow.append("row");
                break;
            }
        case 11:
            {
                check(!!find(studioWindow.contentItem, "menuContent:0"), "Missing menu image");
                const imageRow = find(studioWindow.contentItem, "menuRow:content/0");
                events.mouseClick(imageRow, imageRow.width / 2, 12, Qt.LeftButton, 0, 1);
                events.keyClick(Qt.Key_F2, Qt.NoModifier, 1);
                const rename = find(imageRow, "rename:content/0");
                check(rename.activeFocus, "Inline rename");
                rename.text = "Brand mark";
                events.keyClick(Qt.Key_Return, Qt.NoModifier, 1);
                check(studioWindow.options.content.children[0].studioName === "Brand mark", "Retain hierarchy name");
                drag(center("menuRow:content/0"), center("menuRow:content/1"));
                check(studioWindow.options.content.children[0].children?.[0].type === "image", "Reparent image under row");
                studioWindow.placeMenuNode({menuPart:"content",menuPath:"0/0"}, "entry");
                check(studioWindow.options.entry.children[2].studioName === "Brand mark", "Move into template");
                studioWindow.history(false);
                check(!studioWindow.options.entry && studioWindow.options.content.children[0].children[0].studioName === "Brand mark", "Undo scope change");
                studioWindow.menuSection = "container";
                studioWindow.path = "";
                studioWindow.append("grid");
                studioWindow.patch({cellWidth: 66, cellHeight: 42, columnSpacing: 6, rowSpacing: 8, cellFill: "#334455", cellRadius: 7});
                studioWindow.append("text");
                studioWindow.append("icon");
                check(studioWindow.options.content.children[1].children.length === 2, "Custom grid children");
                break;
            }
        case 12:
            {
                const customGrid = find(studioWindow.contentItem, "menuContent:1");
                check(customGrid && customGrid.implicitWidth === 138 && customGrid.implicitHeight === 42, "Cell dimensions " + customGrid?.implicitWidth + " x " + customGrid?.implicitHeight);
                studioWindow.path = "1/1";
                studioWindow.patch({placement: "anchored", positionX: 10000, positionY: 0, zIndex: -1, hitTest: false});
                step = 102;
                break;
            }
        case 102:
            {
                const grid = find(studioWindow.contentItem, "menuContent:1");
                check(grid.implicitWidth === 66, "Anchored icon still consumes a grid cell " + grid.implicitWidth);
                const layer = grid.children.find(child => child.item?.nodePath === "1/1");
                check(layer && layer.z === -1 && layer.x + layer.width === grid.width, "Anchored icon geometry");
                studioWindow.path = "1";
                studioWindow.patch({placement: "free", positionX: 5000, positionY: 5000});
                step = 103;
                break;
            }
        case 103:
            {
                const body = find(studioWindow.contentItem, "menuBody");
                drag(center("menuContent:1"), body.mapToItem(studioWindow.contentItem, body.width / 4, body.height / 2));
                check(Math.abs(studioWindow.node.positionX - 2500) < 60 && studioWindow.node.positionY === 5000, "Free grid placement " + studioWindow.node.positionX);
                studioWindow.menuSection = "entry";
                studioWindow.path = "1";
                step = 13;
                studioWindow.patch({
                    fontSize: 19
                });
                check(studioWindow.options.entry?.children[1].fontSize === 19, "Application template edit " + studioWindow.notice);
                studioWindow.history(false);
                check(!studioWindow.options.entry && studioWindow.options.columns === 3, "Undo item edit");
                studioWindow.history(true);
                check(studioWindow.options.entry?.children[1].fontSize === 19, "Redo item edit");
                manager.revert();
                studioWindow.select("right", "clock");
                const sample = {
                    type: "text",
                    provider: "ext.example",
                    field: "text",
                    fallback: "Offline"
                };
                check(widgetStore.exportPackage(samplePackage, "studio.counter", sample), "Export package");
                studioWindow.libraryDialog.open();
                studioWindow.libraryDialog.inspect(samplePackage);
                break;
            }
        case 13:
            {
                const dialog = studioWindow.libraryDialog;
                check(dialog.confirmationDialog.visible && dialog.review.providers.includes("ext.example"), "Package review");
                dialog.confirmationDialog.accept();
                check(widgetStore.ids.includes("studio.counter"), "Package install " + dialog.message);
                dialog.close();
                studioWindow.insert({
                    type: "widget",
                    name: "Counter",
                    plugin: "studio.counter"
                }, "left");
                check(studioWindow.rootNode.fallback === "Offline", "Insert installed widget");
                studioWindow.patch({
                    fontSize: 21
                });
                check(studioWindow.node.fontSize === 21 && !widgetStore.load("studio.counter").root.fontSize, "Instance override");
                check(manager.removeWidgetReferences("studio.counter") && !studioWindow.panel.elements.some(e => e.plugin === "studio.counter"), "Remove references");
                check(manager.undo() && studioWindow.panel.elements.some(e => e.plugin === "studio.counter" && e.presentation.fontSize === 21), "Restore instance");
                manager.revert();
                studioWindow.select("right", "clock");
                studioWindow.append("button");
                studioWindow.patch({
                    text: "Quick action",
                    action: "sequence",
                    sequence: {version: 1, steps: [{kind: "delay", ms: 350},
                            {kind: "launch", target: "example.desktop"}]}
                });
                find(studioWindow.contentItem, "studioInspector").tab = "Actions";
                break;
            }
        case 14:
            {
                const editor = find(studioWindow.contentItem, "sequenceEditor");
                check(editor && editor.visible && editor.steps.length === 2, "Sequence inspector");
                editor.simulate();
                check(find(editor, "sequenceSimulation").text.includes("example.desktop"), "Simulated action");
                editor.move(1);
                check(studioWindow.node.sequence.steps[0].kind === "launch", "Move step");
                const selected = studioWindow.path;
                studioWindow.history(false);
                studioWindow.path = selected;
                find(studioWindow.contentItem, "studioInspector").tab = "Actions";
                check(studioWindow.node.sequence.steps[0].ms === 350, "Undo step move");
                studioWindow.select("center", "tasks");
                const inspector = find(studioWindow.contentItem, "studioInspector");
                inspector.tab = "Style";
                check(!inspector.tabs.includes("Motion"), "Motion still separate");
                break;
            }
        case 15:
            {
                check(find(studioWindow.contentItem, "motionSection")?.visible, "Motion missing from Style");
                const corners = find(studioWindow.contentItem, "highlightCorners");
                check(studioWindow.changeOptions({hoverEffect:"highlight", itemRadius:13}) && corners.visible, "Background corners");
                for (const effect of ["glow", "brighten", "none"])
                    check(studioWindow.changeOptions({hoverEffect:effect}) && !corners.visible, "Unexpected corners for " + effect);
                check(studioWindow.changeOptions({hoverEffect:"highlight"}) && corners.visible && corners.amount === 13, "Restore corner preference");
                const open = find(studioWindow.contentItem, "openHover-tab");
                const closed = find(studioWindow.contentItem, "closedHover-glow");
                open.click();
                closed.click();
                check(open.checked && closed.checked && studioWindow.options.openHover === "tab" &&
                    studioWindow.options.closedHover === "glow", "Separate task hover settings");
                find(studioWindow.contentItem, "openHover-none").click();
                check(!open.checked && closed.checked && !corners.visible, "Independent hover switch");
                check(manager.undo() && open.checked && corners.visible, "Undo open app style");
                find(studioWindow.contentItem, "resetTaskHover").click();
                check(open.checked && closed.checked && !studioWindow.options.hoverEffect &&
                    !studioWindow.options.openHover && !studioWindow.options.closedHover, "Restore hover defaults");
                const clear = center("clearHistory");
                events.mouseClick(studioWindow.contentItem, clear.x, clear.y, Qt.LeftButton, 0, 1);
                break;
            }
        case 16:
            {
                const confirm = center("confirmStudioAction");
                events.mouseClick(studioWindow.contentItem, confirm.x, confirm.y, Qt.LeftButton, 0, 1);
                check(manager.dirty && !manager.canUndo && !manager.canRedo, "Clear history preserves draft");
                break;
            }
        case 17:
            {
                const remove = center("removePanel");
                events.mouseClick(studioWindow.contentItem, remove.x, remove.y, Qt.LeftButton, 0, 1);
                break;
            }
        case 18:
            {
                const confirm = center("confirmStudioAction");
                events.mouseClick(studioWindow.contentItem, confirm.x, confirm.y, Qt.LeftButton, 0, 1);
                check(!studioWindow.panel && manager.canUndo, "Remove last panel");
                break;
            }
        case 19:
            {
                studioWindow.history(false);
                check(studioWindow.panel?.id === "panel-1", "Restore removed panel");
                check(!!manager.clonePanel("panel-1", "Other", studioWindow.panel.display), "Clone for sync");
                const bulk = find(studioWindow.contentItem, "studioInspector").bulkDialog;
                studioWindow.toggleSyncBranch("", "All", false);
                check(bulk.visible && bulk.group.id === "" && bulk.plan.changed > 0, "Default without setup");
                bulk.accept();
                check(studioWindow.panel.elements.every(e => e.syncId) && !manager.groups.length, "Default links");
                studioWindow.toggleSyncBranch("", "All", true);
                bulk.accept();
                studioWindow.toggleSyncBranch("", "All", false);
                bulk.accept();
                check(studioWindow.panel.elements.every(e => e.syncId) && manager.undo(), "Default reconnect");
                check(studioWindow.panel.elements.every(e => !e.syncId), "Undo reconnect");
                studioWindow.select("center", "tasks");
                check(studioWindow.changeOptions({iconSpacing: 17}), "Set spacing");
                step = 199;
                break;
            }
        case 199:
            {
                const sync = center("syncPanels");
                events.mouseClick(studioWindow.contentItem, sync.x, sync.y, Qt.LeftButton, 0, 1);
                step = 20;
                break;
            }
        case 20:
            {
                const other = studioWindow.panels[1].id;
                find(studioWindow.contentItem, "panelTree").positionViewAtBeginning();
                step = 200;
                break;
            }
        case 200:
            {
                check(!studioWindow.desktop && find(studioWindow.contentItem,"studioInspector").current === "Sync", "Sync shortcut");
                const panelRow = center("syncRow:panel");
                events.mouseClick(studioWindow.contentItem, panelRow.x, panelRow.y, Qt.LeftButton, 0, 1);
                step = 201;
                break;
            }
        case 201:
            {
                const other = studioWindow.panels[1].id;
                const toggle = center("liveSync-" + other);
                events.mouseClick(studioWindow.contentItem, toggle.x, toggle.y, Qt.LeftButton, 0, 1);
                check(!studioWindow.panels[1].syncTaskOrder, "Opt out of live sync");
                const tree = find(studioWindow.contentItem, "panelTree");
                tree.positionViewAtIndex(tree.model.findIndex(r => r.e === "tasks"), ListView.Center);
                step = 198;
                break;
            }
        case 198:
            {
                const taskRow = center("syncRow:e:tasks");
                events.mouseClick(studioWindow.contentItem, taskRow.x, taskRow.y, Qt.LeftButton, 0, 1);
                check(studioWindow.elementId === "tasks", "Hierarchy task sync selection");
                studioWindow.openSync("tasks");
                step = 21;
                break;
            }
        case 21:
            {
                const other = studioWindow.panels[1].id;
                const target = () => studioWindow.panels[1].elements.find(e => e.type === "launchers");
                const id = target().id;
                const copy = center("copyTo-" + other + "-" + id);
                events.mouseClick(studioWindow.contentItem, copy.x, copy.y, Qt.LeftButton, 0, 1);
                check(target().options.iconSpacing === 17, "Component copy");
                check(manager.undo() && target().options.iconSpacing !== 17, "Undo component copy");
                check(!manager.copyComponent("panel-1", "clock", other, id), "Reject mismatched component copy");
                break;
            }
        case 22:
            {
                const other = studioWindow.panels[1].id;
                const id = studioWindow.panels[1].elements.find(e => e.type === "launchers").id;
                const link = center("linkTo-" + other + "-" + id);
                events.mouseClick(studioWindow.contentItem, link.x, link.y, Qt.LeftButton, 0, 1);
                break;
            }
        case 23:
            {
                const dialog = find(studioWindow.contentItem,"studioInspector").linkDialog;
                check(dialog.visible, "Link confirmation");
                dialog.accept();
                const task = i => studioWindow.panels[i].elements.find(e => e.type === "launchers");
                const other = studioWindow.panels[1].id;
                check(!!task(0).syncId && task(0).syncId === task(1).syncId && task(1).options.iconSpacing === 17, "Component linked");
                check(manager.setOptions(other, task(1).id, {iconSpacing: 9}) && task(0).options.iconSpacing === 9, "Reverse propagation");
                check(manager.undo() && task(0).options.iconSpacing === 17 && task(1).options.iconSpacing === 17, "Atomic undo");
                check(manager.redo() && task(1).options.iconSpacing === 9, "Atomic redo");
                check(manager.unlinkComponent(other, task(1).id) && !task(0).syncId && !task(1).syncId, "Unlink and clean up");
                check(manager.setOptions(other, task(1).id, {iconSpacing: 12}) && task(0).options.iconSpacing === 9, "Independent after unlink");
                const editor = find(studioWindow.contentItem, "studioInspector").groupEditor;
                editor.begin(null);
                check(!editor.members.length && !editor.fields.length, "New group must start empty");
                editor.members = ["panel-1", other];
                editor.fields = ["elements"];
                find(studioWindow.Overlay.overlay, "syncGroupName").text = "Test group";
                find(studioWindow.Overlay.overlay, "saveSyncGroup").click();
                check(manager.groups[0]?.name === "Test group" && !editor.visible, "Save group");
                editor.begin(manager.groups[0]);
                check(editor.members.length === 2 && editor.fields[0] === "elements", "Edit existing group");
                editor.fields = [];
                editor.reject();
                check(manager.groups[0].properties.length === 1, "Cancel group edit");
                find(studioWindow.contentItem, "panelTree").positionViewAtEnd();
                step = 202;
                break;
            }
        case 202:
            {
                const inspector = find(studioWindow.contentItem,"studioInspector");
                const box = center("syncComponent-clock");
                events.mouseClick(studioWindow.contentItem, box.x, box.y, Qt.LeftButton, 0, 1);
                check(inspector.assignmentDialog.visible && studioWindow.elementId === "clock", "Check clock to assign");
                inspector.assignmentDialog.accept();
                check(inspector.assignedGroup?.name === "Test group", "Named link on hierarchy row");
                step = 203;
                break;
            }
        case 203:
            {
                const box = find(studioWindow.contentItem,"syncComponent-clock");
                check(box.checked, "Linked clock checked");
                const tree = find(studioWindow.contentItem, "panelTree");
                tree.positionViewAtIndex(tree.model.findIndex(r => r.key === "r:right"), ListView.Center);
                step = 204;
                break;
            }
        case 204:
            {
                const inspector = find(studioWindow.contentItem, "studioInspector");
                const region = find(studioWindow.contentItem, "syncBranch-r:right");
                check(region.checkState === Qt.PartiallyChecked, "Partial region");
                events.mouseClick(region, 8, region.height / 2, Qt.LeftButton, 0, 1);
                check(inspector.bulkDialog.visible && inspector.bulkDialog.plan.changed > 0, "Review local siblings");
                inspector.bulkDialog.accept();
                check(studioWindow.panel.elements.filter(e => e.regionId === "right").every(e => e.syncId), "Region synced");
                studioWindow.openSync("");
                find(studioWindow.contentItem, "panelTree").positionViewAtBeginning();
                step = 205;
                break;
            }
        case 205:
            {
                const inspector = find(studioWindow.contentItem, "studioInspector");
                const panel = find(studioWindow.contentItem, "syncBranch-panel");
                check(panel.checkState === Qt.PartiallyChecked, "Partial panel");
                events.mouseClick(panel, 8, panel.height / 2, Qt.LeftButton, 0, 1);
                check(inspector.bulkDialog.visible && inspector.bulkDialog.plan.changed > 0, "Panel review");
                inspector.bulkDialog.accept();
                check(studioWindow.panel.elements.every(e => e.syncId), "Panel synced");
                step = 206;
                break;
            }
        case 206:
            {
                const inspector = find(studioWindow.contentItem, "studioInspector");
                const panel = find(studioWindow.contentItem, "syncBranch-panel");
                check(panel.checkState === Qt.Checked, "Full panel");
                panel.click();
                check(inspector.bulkDialog.unlink, "Bulk unlink");
                inspector.bulkDialog.accept();
                check(studioWindow.panel.elements.every(e => !e.syncId), "All released");
                check(manager.undo() && studioWindow.panel.elements.every(e => e.syncId), "Undo bulk unlink");
                check(manager.undo() && manager.undo() && manager.groups[0].links.length === 1, "Undo both branches");
                studioWindow.openSync("clock");
                find(studioWindow.contentItem, "panelTree").positionViewAtEnd();
                step = 207;
                break;
            }
        case 207:
            {
                const box = find(studioWindow.contentItem,"syncComponent-clock");
                box.click();
                check(!manager.groups[0].links.length, "Uncheck releases link");
                studioWindow.openSync("");
                step = 24;
                break;
            }
        case 24:
            {
                const inspector = find(studioWindow.contentItem,"studioInspector");
                check(inspector.groupChanges.length === 1 && inspector.groupChanges[0].overrides > 0, "Group warning");
                inspector.groupDialog.open();
                break;
            }
        case 25:
            {
                const inspector = find(studioWindow.contentItem,"studioInspector");
                check(inspector.groupDialog.visible, "Review group copy");
                inspector.groupDialog.reject();
                check(studioWindow.panels[1].elements.find(e => e.type === "launchers").options.iconSpacing === 12, "Cancelled group copy");
                break;
            }
        case 26:
            {
                const clone = center("clonePanel");
                events.mouseClick(studioWindow.contentItem, clone.x, clone.y, Qt.LeftButton, 0, 1);
                break;
            }
        case 27:
            {
                const overlay = studioWindow.Overlay.overlay;
                const link = find(overlay, "linkCloneComponents");
                const name = find(overlay, "dialogName");
                check(link.visible && !link.checked, "Cloning defaults to independent");
                events.mouseClick(link, 8, link.height / 2, Qt.LeftButton, 0, 1);
                check(link.checked, "Select linked clone");
                name.text = "Linked copy";
                name.forceActiveFocus();
                events.keyClick(Qt.Key_Return, Qt.NoModifier, 1);
                break;
            }
        case 28:
            {
                const source = studioWindow.panels[0];
                const copy = studioWindow.panel;
                check(copy.name === "Linked copy" && copy.elements.length === source.elements.length, "Clone dialog");
                check(copy.elements.every((e,i) => !!e.syncId && e.syncId === source.elements[i].syncId), "All cloned components linked");
                check(manager.setOptions(copy.id, "tasks", {iconSpacing: 13}), "Edit linked clone");
                check(studioWindow.panels[0].elements.find(e => e.id === "tasks").options.iconSpacing === 13, "Clone edit propagated");
                check(manager.undo() && manager.undo() && studioWindow.panels.length === 2, "Undo linked clone");
                check(studioWindow.panels[0].elements.every(e => !e.syncId), "Undo restored source");
                const target = studioWindow.panels[1].id;
                const draft = JSON.stringify(studioWindow.panels);
                const request = {panel: target, pin: true, identity: "Example", pid: 0, menu: ""};
                studioRequests.requested(request);
                const field = find(studioWindow.Overlay.overlay, "shortcutName");
                check(field && field.text === "Example" && studioWindow.panel.id === target, "Pin in existing Studio");
                field.text = "Unfinished edit";
                studioRequests.requested(request);
                check(field.text === "Unfinished edit" && !studioWindow.queuedRequests.length, "Repeated pin preserved form");
                check(JSON.stringify(studioWindow.panels) === draft, "Pin request preserved draft");
                completedFlow = true;
                return;
            }
        }
        restart();
    }
}
