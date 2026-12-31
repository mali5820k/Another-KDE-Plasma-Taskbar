// SPDX-License-Identifier: MIT
import QtQuick
import QtTest 1.2

Timer {
    required property var testedPanel
    required property bool testLive
    required property bool testDisconnected
    required property url testPackage
    required property int testCycles
    readonly property var panelController: testedPanel.panelController
    readonly property var desktopStatus: testedPanel.desktopStatus
    readonly property var sequenceRunner: testedPanel.sequenceRunner
    readonly property var widgetStore: testedPanel.widgetStore
    property string expandedRow
    function taskPositions() {
        const first = find(testedPanel.contentItem, "taskButton");
        return JSON.stringify(Array.from(first.parent.children)
            .filter(item => item.objectName === "taskButton")
            .map(item => {
                const point = item.mapToItem(testedPanel.contentItem, 0, 0);
                return [item.modelData.appId, point.x, point.y];
            }));
    }
    property Item firstSlot
    property Item clockSlot
    property point slotPosition
    property bool singleWindowMenu: false
    property real moreBottom
    property TestEvent events: TestEvent {}
    interval: 220
    running: true
    function find(item, name) {
        if (item.objectName === name && item.visible)
            return item;
        for (let child of item.children) {
            const match = find(child, name);
            if (match)
                return match;
        }
        return null;
    }
    function checkTaskEdges(first) {
        const row = first.parent;
        const strip = row.parent;
        const buttons = Array.from(row.children).filter(item => item.objectName === "taskButton");
        for (const button of [first, buttons[buttons.length - 1]]) {
            const highlight = find(button, "taskHighlight");
            const bounds = highlight.mapToItem(strip, 0, 0, highlight.width, highlight.height);
            const start = strip.vertical ? bounds.y : bounds.x;
            const end = start + (strip.vertical ? bounds.height : bounds.width);
            if (start < -0.01 || end > (strip.vertical ? strip.height : strip.width) + 0.01)
                throw new Error("Task highlight exceeds its strip " + [bounds, strip.width, strip.height]);
        }
    }
    function group(item) {
        if (item.objectName === "taskButton" && item.modelData.windows.length === 2)
            return item;
        for (let c of item.children) {
            const found = group(c);
            if (found)
                return found;
        }
        return null;
    }
    function fixtures() {
        const out = [];
        function visit(item) {
            if (item.objectName === "taskButton" && item.modelData.appId.startsWith("org.akpt.PreviewFixture"))
                out.push(item);
            for (let c of item.children)
                visit(c);
        }
        visit(testedPanel.contentItem);
        return out;
    }
    function hover(button) {
        events.mouseMove(button, button.width / 2, button.height / 2, 10, Qt.NoButton, Qt.NoModifier);
    }
    function checkPage(start) {
        const list = find(testedPanel.hoverSurface.contentItem, "previewList");
        if (list.orientation !== ListView.Horizontal || list.itemAtIndex(start + 1).x <= list.itemAtIndex(start).x)
            throw new Error("Group previews must run left to right");
        for (let i = start; i < start + 3; ++i) {
            const card = list.itemAtIndex(i);
            if (!card || !find(card, "windowVideo")?.streaming)
                throw new Error("Missing preview at index " + i);
        }
        return list;
    }
    function video() {
        const item = find(testedPanel.hoverSurface.contentItem, "windowVideo");
        if (!testedPanel.hoverSurface.visible || !item?.streaming)
            throw new Error("No live video at step " + step + " " + item?.item?.state);
        return item;
    }
    property int selectedWindow: -1
    property int cycle: 0
    property int stage: 0
    function packageControl(item) {
        if (item.visible && item.node?.target === "increment" && item.node?.provider === "ext.example")
            return item;
        for (const c of item.children) {
            const found = packageControl(c);
            if (found)
                return found;
        }
        return null;
    }
    function packageFlow() {
        const id = "sample.counter";
        const button = packageControl(testedPanel.contentItem);
        const root = {
            type: "button",
            text: "Counter",
            provider: "ext.example",
            field: "text",
            fallback: "Offline",
            action: "sequence",
            sequence: {
                version: 1,
                steps: [
                    {kind: "provider", provider: "ext.example", target: "increment", argument: ""},
                    {kind: "wait", provider: "ext.example", field: "text", argument: "Count: 1", ms: 3000}
                ]
            },
            target: "increment"
        };
        function publish(url) {
            if (!widgetStore.exportPackage(url, id, root))
                throw new Error(widgetStore.error);
            const review = widgetStore.reviewPackage(url);
            if (!review.id || !widgetStore.installPackage(url, review.token))
                throw new Error(widgetStore.error);
        }
        if (stage === 0) {
            publish(testPackage);
            objectName = "package-installed";
        } else if (stage === 1) {
            if (button?.value !== "Offline")
                return;
            objectName = "package-offline";
        } else if (stage === 2) {
            if (button?.value !== "Count: 0")
                return;
            events.mouseClick(button, button.width / 2, button.height / 2, Qt.LeftButton, 0, 5);
        } else if (stage === 3) {
            if (sequenceRunner.ready) {
                const approve = find(testedPanel.openFlyout.contentItem, "approveSequence");
                if (!approve || button.value !== "Count: 0")
                    throw new Error("No approval boundary");
                events.mouseClick(approve, 12, 12, Qt.LeftButton, 0, 5);
                return;
            }
            if (sequenceRunner.status !== "Completed" || button?.value !== "Count: 1")
                return;
            testedPanel.openFlyout.hide();
            root.fontSize = 17;
            root.sequence.steps = [
                {kind: "wait", provider: "ext.example", field: "text", argument: "Count: 99", ms: 10000},
                {kind: "provider", provider: "ext.example", target: "increment", argument: ""}
            ];
            publish(testPackage.toString() + ".updated.akptwidget");
        } else if (stage === 4) {
            if (button?.node.fontSize !== 17 || button.value !== "Count: 1")
                return;
            if (!sequenceRunner.ready) {
                events.mouseClick(button, button.width / 2, button.height / 2, Qt.LeftButton, 0, 5);
                return;
            }
            const run = find(testedPanel.openFlyout.contentItem, "approveSequence");
            events.mouseClick(run, 12, 12, Qt.LeftButton, 0, 5);
            if (!sequenceRunner.running)
                throw new Error("Wait did not start");
            objectName = "package-updated";
        } else if (stage === 5) {
            if (button?.value !== "Offline")
                return;
            if (sequenceRunner.running || !sequenceRunner.status.includes("disconnected"))
                throw new Error("Provider loss failed to cancel the waiting sequence");
            testedPanel.openFlyout.hide();
            objectName = "package-lost";
        } else if (stage === 6) {
            if (button?.value !== "Count: 0")
                return;
            const nested = Object.assign({}, root);
            root.type = "popup";
            delete root.sequence;
            delete root.action;
            root.children = [
                {
                    type: "text",
                    text: "Connected"
                }, nested
            ];
            publish(testPackage.toString() + ".popover.akptwidget");
        } else if (stage === 7) {
            const trigger = find(testedPanel.contentItem, "widgetPopoverButton");
            if (!trigger)
                return;
            events.mouseClick(trigger, trigger.width / 2, trigger.height / 2, Qt.LeftButton, 0, 5);
        } else if (stage === 8) {
            dismiss("akpt-widget");
        } else if (stage === 9) {
            const trigger = find(testedPanel.contentItem, "widgetPopoverButton");
            events.mouseClick(trigger, trigger.width / 2, trigger.height / 2, Qt.LeftButton, 0, 5);
        } else if (stage === 10) {
            const nested = packageControl(testedPanel.openFlyout.contentItem);
            if (!nested)
                throw new Error("Missing sequence inside menu");
            events.mouseClick(nested, nested.width / 2, nested.height / 2, Qt.LeftButton, 0, 5);
        } else if (stage === 11) {
            if (!sequenceRunner.ready)
                throw new Error("Menu bypassed review");
            dismiss("akpt-sequence");
            if (sequenceRunner.ready || sequenceRunner.running || button.value !== "Count: 0")
                throw new Error("Dismissal did not cancel sequence");
            if (!widgetStore.uninstall(id, widgetStore.load(id)))
                throw new Error(widgetStore.error);
        } else if (stage === 12) {
            if (button)
                return;
            objectName = "package-removed";
        }
        ++stage;
    }
    property int step: testPackage.toString() ? -4 : 0
    function dragTask(from, to, fraction = .25, hold = false) {
        const surface = testedPanel.contentItem;
        const a = from.mapToItem(surface, from.width / 2, from.height / 2);
        const b = to.mapToItem(surface, to.width * fraction, to.height / 2);
        events.mousePress(surface, a.x, a.y, Qt.LeftButton, 0, 5);
        if (hold) {
            events.mouseMove(surface, a.x, a.y, Qt.styleHints.mousePressAndHoldInterval + 100, Qt.LeftButton, 0);
            if (testedPanel.openFlyout)
                throw new Error("Left hold opened a menu");
        }
        for (let i = 1; i <= 6; ++i)
            events.mouseMove(surface, a.x + (b.x - a.x) * i / 6, a.y + (b.y - a.y) * i / 6, 12, Qt.LeftButton, 0);
        events.mouseRelease(surface, b.x, b.y, Qt.LeftButton, 0, 5);
    }
    function dismiss(expected) {
        const layer = testedPanel.dismissSurface;
        if (!layer.visible || testedPanel.openFlyout?.objectName !== expected)
            throw new Error("Missing " + expected);
        events.mouseClick(layer.contentItem, 5, 5, Qt.LeftButton, 0, 5);
        if (layer.visible || testedPanel.openFlyout)
            throw new Error("Failed to dismiss " + expected);
    }
    onTriggered: {
        if (step === -4) {
            const first = find(testedPanel.contentItem, "taskButton");
            const buttons = Array.from(first.parent.children).filter(item => item.objectName === "taskButton");
            const last = buttons[buttons.length - 1];
            if (first.x !== 0 || last.x + last.width !== first.parent.width)
                throw new Error("Task grid reserved extra space after its last icon");
            firstSlot = first;
            clockSlot = find(testedPanel.contentItem, "calendarButton");
            slotPosition = first.parent.mapToItem(testedPanel.contentItem, 0, 0);
            if (Math.abs(slotPosition.x + first.parent.width / 2 - testedPanel.width / 2) > 1)
                throw new Error("Task icons are off center " + [slotPosition.x, first.parent.width, testedPanel.width]);
            dragTask(first, first.parent.children[1], .8, true);
        } else if (step === -3) {
            const first = find(testedPanel.contentItem, "taskButton");
            if (firstSlot !== first || clockSlot !== find(testedPanel.contentItem, "calendarButton") ||
                    Math.abs(slotPosition.x - first.parent.mapToItem(testedPanel.contentItem, 0, 0).x) > 0.01)
                throw new Error("Reorder rebuilt or shifted panel slots " + [firstSlot === first, clockSlot === find(testedPanel.contentItem, "calendarButton"), slotPosition.x,first.parent.mapToItem(testedPanel.contentItem,0,0).x]);
            if (first.modelData.appId !== "org.mozilla.firefox.desktop")
                throw new Error("Pin drag failed " + first.modelData.appId);
            hover(find(testedPanel.contentItem, "trayOverflow"));
            hover(find(testedPanel.contentItem, "status:sound"));
            interval = 550;
        } else if (step === -2) {
            const hint = testedPanel.hintSurface;
            if (!hint.visible || !find(hint.contentItem, "hintText")?.text.startsWith("Sound"))
                throw new Error("Missing sound hint");
            const surface = find(hint.contentItem, "hintBackground");
            if (hint.color.a !== 0 || !surface || surface.radius <= 0 || surface.radius >= hint.height / 2)
                throw new Error("Tray hint needs a transparent window and gently rounded background");
            hover(find(testedPanel.contentItem, "trayOverflow"));
        } else if (step === -1) {
            const hint = testedPanel.hintSurface;
            if (!hint.visible || find(hint.contentItem, "hintText")?.text !== "More status items")
                throw new Error("Stale tray hint");
            events.mouseMove(testedPanel.contentItem, 2, 2, 5, Qt.NoButton, Qt.NoModifier);
            interval = 180;
        } else if (step === 1) {
            dismiss("akpt-task-actions");
            const launcher = find(testedPanel.contentItem, "launcherButton");
            events.mouseClick(launcher, 10, 10, Qt.RightButton, 0, 5);
            if (testedPanel.openFlyout?.objectName !== "akpt-menu-options")
                throw new Error("Launcher context menu missing");
            dismiss("akpt-menu-options");
            testedPanel.showApplicationMenu(testedPanel.contentItem);
            const sheet = find(testedPanel.openFlyout.contentItem, "popupSheet");
            if (!sheet || sheet.x !== 0 || sheet.y !== (testedPanel.panelModel.style.slidePopups ? sheet.height : 0))
                throw new Error("Unexpected launcher opening position");
            interval = 300;
        } else if (step === 2) {
            interval = 180;
            const launcher = testedPanel.openFlyout;
            if (launcher.remaining !== 0)
                throw new Error("Launcher did not finish opening");
            const portrait = find(launcher.contentItem, "floatingAvatar");
            const body = find(launcher.contentItem, "menuBody");
            const power = find(launcher.contentItem, "launcherPower");
            if (!portrait || portrait.initials !== "TU" || body.y !== 48 || portrait.y !== 0 ||
                    (!power && !find(launcher.contentItem, "session:shutdown")))
                throw new Error("Avatar or session actions missing");
            const field = find(launcher.contentItem, "launcherSearch");
            const entries = find(launcher.contentItem, "launcherEntries");
            if (!field.activeFocus) throw new Error("Search missing initial focus");
            events.keyClick(Qt.Key_Tab, Qt.NoModifier, 5);
            if (!entries.activeFocus) throw new Error("Tab skipped apps: " + launcher.activeFocusItem);
            events.keyClick(Qt.Key_Backtab, Qt.ShiftModifier, 5);
            if (!field.activeFocus) throw new Error("Shift+Tab skipped search");
            let seenPower = false;
            for (let i = 0; i < 20; ++i) {
                events.keyClick(Qt.Key_Tab, Qt.NoModifier, 5);
                if ((power || find(launcher.contentItem, "session:shutdown")).activeFocus) seenPower = true;
                if (field.activeFocus) break;
            }
            if (!seenPower || !field.activeFocus) throw new Error("Incomplete launcher tab cycle");
            if (power) {
                field.text = "test";
                events.mouseClick(power, 10, 10, Qt.LeftButton, 0, 5);
                if (!launcher.powerOpen || !find(launcher.contentItem, "session:shutdown") || !field.visible)
                    throw new Error("Missing power overlay");
                const first = find(launcher.contentItem, "session:lock");
                const last = find(launcher.contentItem, "session:shutdown");
                if (first.activeFocus || first.visualFocus) throw new Error("Power action preselected");
                events.keyClick(Qt.Key_Down, Qt.NoModifier, 5);
                if (!first.visualFocus) throw new Error("Down missed first power action");
                events.keyClick(Qt.Key_Up, Qt.NoModifier, 5);
                if (!last.visualFocus) throw new Error("Up missed last power action");
                events.keyClick(Qt.Key_Escape, Qt.NoModifier, 5);
                if (!launcher.visible || launcher.powerOpen || !power.activeFocus || field.text !== "test")
                    throw new Error("Power dismissal lost launcher state");
                field.clear();
                events.mouseClick(power, 10, 10, Qt.LeftButton, 0, 5);
                launcher.contentItem.grabToImage(img => {
                    img.saveToFile("power-overlay.png");
                    events.mouseClick(body, 5, 5, Qt.LeftButton, 0, 5);
                    if (launcher.powerOpen || !launcher.visible) throw new Error("Power click-away failed");
                    launcher.contentItem.grabToImage(result => {
                        result.saveToFile("launcher.png");
                        step = 104;
                        restart();
                    });
                });
                return;
            }
            launcher.contentItem.grabToImage(img => {
                img.saveToFile("launcher.png");
                step = 104;
                restart();
            });
            return;
        } else if (step === 104) {
            const menu = find(testedPanel.openFlyout.contentItem, "widgetPopoverButton");
            events.mouseClick(menu, 10, 10, Qt.LeftButton, 0, 5);
            step = 105;
            restart();
            return;
        } else if (step === 105) {
            const stack = find(testedPanel.openFlyout.contentItem, "nestedMenus");
            const nested = find(stack, "widgetPopoverButton");
            events.mouseClick(nested, 10, 10, Qt.LeftButton, 0, 5);
            if (stack.pages.length !== 2 || !find(stack, "submenuApplications"))
                throw new Error("Nested applications page missing");
            events.keyClick(Qt.Key_Backtab, Qt.ShiftModifier, 5);
            if (!find(stack, "menuBack").activeFocus) throw new Error("Backtab missed submenu Back");
            events.keyClick(Qt.Key_Backtab, Qt.ShiftModifier, 5);
            if (!find(stack, "submenuApplications").activeFocus) throw new Error("Backtab escaped submenu");
            events.mouseClick(find(stack, "menuBack"), 12, 12, Qt.LeftButton, 0, 5);
            if (stack.pages.length !== 1)
                throw new Error("Cannot navigate back");
            step = 2;
            const closingMenu = testedPanel.openFlyout;
            dismiss("akpt-launcher");
            if (closingMenu.retreating !== !!testedPanel.panelModel.style.slidePopups)
                throw new Error("Launcher exit did not follow slide preference");
            interval = 260;
            const button = find(testedPanel.contentItem, "trayCollapser");
            if (!button) throw new Error("No collapse button");
            events.mouseClick(button, button.width / 2, button.height / 2, Qt.LeftButton, 0, 5);
            step = 130;
            restart();
            return;
        } else if (step === 130) {
            if (testedPanel.departingFlyout?.visible)
                throw new Error("Launcher exit did not finish");
            const arrow = find(testedPanel.contentItem, "trayOverflow");
            if (!arrow || !arrow.parent.folded || find(testedPanel.contentItem, "status:sound") ||
                !find(testedPanel.contentItem, "calendarButton") || !find(testedPanel.contentItem, "showDesktop"))
                throw new Error("Folding disturbed adjacent controls");
            events.mouseClick(arrow, arrow.width / 2, arrow.height / 2, Qt.LeftButton, 0, 5);
        } else if (step === 131) {
            if (!find(testedPanel.openFlyout.contentItem, "overflow:sound"))
                throw new Error("Folded icons missing from overflow");
            dismiss("akpt-status");
            const button = find(testedPanel.contentItem, "trayCollapser");
            events.mouseClick(button, button.width / 2, button.height / 2, Qt.LeftButton, 0, 5);
        } else if (step === 132) {
            if (!find(testedPanel.contentItem, "status:sound"))
                throw new Error("Tray did not expand");
            checkTaskEdges(find(testedPanel.contentItem, "taskButton"));
            step = 2;
            desktopStatus.reorder(["sound", "network", "brightness"]);
            const settingsArrow = find(testedPanel.contentItem, "trayOverflow");
            events.mouseClick(settingsArrow, 10, 10, Qt.LeftButton, 0, 5);
            step = 133;
            interval = 280;
            restart();
            return;
        } else if (step === 133) {
            const settings = find(testedPanel.openFlyout.contentItem, "manageTrayApps");
            events.mouseClick(settings, 12, 12, Qt.LeftButton, 0, 5);
            step = 134;
            restart();
            return;
        } else if (step === 134) {
            testedPanel.openFlyout.contentItem.grabToImage(img => img.saveToFile("tray-settings.png"));
            const choose = destination => {
                const button = find(testedPanel.openFlyout.contentItem, "place:sound:" + destination);
                if (!button) throw new Error("Missing tray destination " + destination);
                events.mouseClick(button, 20, 12, Qt.LeftButton, 0, 5);
                if (!button.primary) throw new Error("Tray placement failed " + destination);
            };
            choose("Hide");
            if (find(testedPanel.contentItem, "status:sound")) throw new Error("Hidden control remained visible");
            choose("Panel");
            if (!find(testedPanel.contentItem, "status:sound")) throw new Error("Control did not return");
            choose("Menu");
            dismiss("akpt-tray-visibility");
            interval = 180;
            step = 2;
            const arrow = find(testedPanel.contentItem, "trayOverflow");
            if (!arrow)
                throw new Error("Missing tray");
            if (!arrow.parent.options.iconSize && arrow.icon.width > 20)
                throw new Error("Oversized default tray");
            events.mouseClick(arrow, arrow.width / 2, arrow.height / 2, Qt.LeftButton, 0, 5);
        } else if (step === 3) {
            const grid = testedPanel.openFlyout.contentItem;
            const icon = find(grid, "overflow:sound");
            const arrow = find(testedPanel.contentItem, "trayOverflow");
            if (!icon || icon.icon.width !== arrow.icon.width || icon.icon.height !== arrow.icon.height ||
                    icon.text || !icon.Accessible.name || icon.background.color.a || find(grid, "showOnPanel:sound"))
                throw new Error("Overflow must use named, unboxed tray-sized icons");
            const tiles = find(grid, "trayGrid");
            if (tiles.width !== tiles.cellWidth * tiles.count || tiles.height < tiles.cellHeight)
                throw new Error("Tray grid did not fit hidden icons " + tiles.width + " x " + tiles.height);
            grid.grabToImage(img => img.saveToFile("tray-grid.png"));
            step = 110;
            restart();
            return;
        } else if (step === 110) {
            dismiss("akpt-status");
            step = 113;
            restart();
            return;
        } else if (step === 113) {
            if (desktopStatus.notices.length && !find(testedPanel.contentItem, "taskNotificationBadge"))
                throw new Error("Desktop notification did not reach the pinned task");
            const bell = find(testedPanel.contentItem, "status:notifications");
            if (!bell)
                throw new Error("Bell missing after hiding sound");
            hover(bell);
            testedPanel.contentItem.grabToImage(img => img.saveToFile("task-badge.png"));
            const bellPos = bell.mapToItem(testedPanel.contentItem,bell.width/2,bell.height/2);
            events.mousePress(testedPanel.contentItem, bellPos.x, bellPos.y, Qt.LeftButton, 0, 12);
            events.mouseRelease(testedPanel.contentItem, bellPos.x, bellPos.y, Qt.LeftButton, 0, 55);
            if (!testedPanel.openFlyout) throw new Error("Bell did not open notifications");
            const sheet = find(testedPanel.openFlyout.contentItem, "popupSheet");
            if (!sheet || sheet.y !== 0 || (testedPanel.panelModel.style.slidePopups && sheet.x <= 0))
                throw new Error("Notification drawer should open from the right");
            step = 111;
            restart();
            return;
        } else if (step === 111) {
            const drawer = testedPanel.openFlyout;
            if (drawer?.objectName !== "akpt-notifications" || drawer.height < testedPanel.screen.height * .75)
                throw new Error("Missing right-side notification drawer " + drawer?.height);
            const list = find(drawer.contentItem, "notificationHistory");
            if (drawer.colors.background.toString() !== testedPanel.panelModel.style.background)
                throw new Error("Notification drawer did not inherit panel color");
            if (!list || list.count !== desktopStatus.notices.length ||
                    (desktopStatus.state.notificationsAvailable && list.count !== 3))
                throw new Error("Expired notification history missing");
            if (desktopStatus.state.notificationsAvailable) {
                const toggle = find(list.itemAtIndex(0), "toggleNotice");
                if (toggle?.text !== "Read more" || find(list.itemAtIndex(1), "toggleNotice"))
                    throw new Error("Only long notifications should collapse");
                toggle.click();
                if (toggle.text !== "Show less" || !list.itemAtIndex(0).expanded || list.itemAtIndex(1).expanded)
                    throw new Error("Notification did not expand independently");
                toggle.click();
                if (list.itemAtIndex(0).expanded)
                    throw new Error("Notification did not collapse");
            }
            drawer.contentItem.grabToImage(img => img.saveToFile("notifications.png"));
            step = 112;
            restart();
            return;
        } else if (step === 112) {
            const drawer = testedPanel.openFlyout;
            if (desktopStatus.notices.length) {
                const dismissOne = find(drawer.contentItem, "dismissNotice");
                events.mouseClick(dismissOne, 12, 12, Qt.LeftButton, 0, 5);
                if (desktopStatus.notices.length !== 2)
                    throw new Error("Dismiss notification failed");
            }
            dismiss("akpt-notifications");
            step = 115;
            restart();
            return;
        } else if (step === 115) {
            const bell = find(testedPanel.contentItem, "status:notifications");
            testedPanel.statusAction(bell.modelData, "activate", Qt.point(0, 0),
                                     bell.mapToItem(testedPanel.contentItem, 0, 0), 0, {notificationView: "popover"});
            step = 114;
            restart();
            return;
        } else if (step === 114) {
            const popup = testedPanel.openFlyout;
            if (popup?.objectName !== "akpt-notification-popup" || popup.height !== 380 ||
                    find(popup.contentItem, "notificationHistory").count !== desktopStatus.notices.length)
                throw new Error("Compact notification popup failed " + popup?.objectName + " height " + popup?.height + " messages " + desktopStatus.notices.length);
            if (desktopStatus.state.notificationsAvailable) {
                const more = find(popup.contentItem, "toggleNotice");
                if (more?.text !== "Read more")
                    throw new Error("Long popup notification did not collapse");
                more.click();
                if (more.text !== "Show less")
                    throw new Error("Popup notification did not expand");
                more.click();
                // Show the remaining Files card in full in the compact guide capture.
                const first = find(popup.contentItem, "notificationHistory").itemAtIndex(0);
                events.mouseClick(find(first, "dismissNotice"), 12, 12, Qt.LeftButton, 0, 5);
                if (desktopStatus.notices.length !== 1)
                    throw new Error("Compact notification dismissal failed");
            }
            step = 117;
            restart();
            return;
        } else if (step === 117) {
            testedPanel.openFlyout.contentItem.grabToImage(img => img.saveToFile("notification-popup.png"));
            step = 116;
            restart();
            return;
        } else if (step === 116) {
            const popup = testedPanel.openFlyout;
            if (desktopStatus.notices.length) {
                const clear = find(popup.contentItem, "clearNotifications");
                events.mouseClick(clear, 12, 12, Qt.LeftButton, 0, 5);
                if (desktopStatus.notices.length || find(testedPanel.contentItem, "taskNotificationBadge"))
                    throw new Error("Clear notifications left history or a task badge");
            }
            dismiss("akpt-notification-popup");
            step = 107;
            restart();
            return;
        } else if (step === 107) {
            const arrow = find(testedPanel.contentItem, "trayOverflow");
            events.mouseClick(arrow, arrow.width / 2, arrow.height / 2, Qt.LeftButton, 0, 5);
            step = 103;
            restart();
            return;
        } else if (step === 103) {
            const icon = find(testedPanel.openFlyout.contentItem, "overflow:sound");
            hover(icon);
            if (!icon.hovered || !icon.background.color.a)
                throw new Error("Missing tray overflow hover highlight");
            events.mouseClick(icon, icon.width / 2, icon.height / 2, Qt.RightButton, Qt.ShiftModifier, 5);
            if (testedPanel.openFlyout || !find(testedPanel.contentItem, "status:sound"))
                throw new Error("Tray promotion did not restore sound");
            step = 3;
            const clock = find(testedPanel.contentItem, "calendarButton");
            if (!clock)
                throw new Error("Missing clock");
            const desktop = find(testedPanel.contentItem, "showDesktop");
            const highlight = find(testedPanel.contentItem, "clockHighlight");
            hover(desktop);
            const feedback = String(desktop.background.color);
            const surfaces = [desktop.background, highlight, find(testedPanel.contentItem, "trayOverflow").background,
                              find(testedPanel.contentItem, "status:sound").background, find(testedPanel.contentItem, "taskHighlight")];
            for (const surface of surfaces) {
                const origin = surface.mapToItem(testedPanel.contentItem, 0, 0);
                if (Math.abs(origin.y - 2) > .51 || surface.height !== testedPanel.panelThickness - 4 ||
                        origin.x < 3.5 || origin.x + surface.width > testedPanel.width - 3.5)
                    throw new Error("Inconsistent highlight bounds " + [surface, origin, surface.width, surface.height]);
            }
            if (!desktop.hovered || !desktop.background.color.a)
                throw new Error("Missing desktop hover");
            hover(clock);
            if (clock.cursorShape !== Qt.ArrowCursor || !clock.containsMouse || String(highlight.color) !== feedback || desktop.background.color.a)
                throw new Error("Clock and desktop hover mismatch " + [clock.containsMouse, highlight.color, feedback, desktop.background.color]);
            interval = 260;
            events.mouseClick(clock, clock.width / 2, clock.height / 2, Qt.LeftButton, 0, 5);
        } else if (step === 4) {
            const calendar = testedPanel.openFlyout;
            if (calendar?.objectName !== "akpt-calendar")
                throw new Error("Clock did not open calendar");
            calendar.contentItem.grabToImage(img => img.saveToFile("calendar.png"));
            const view = find(calendar.contentItem, "calendarView");
            function navigate(name, year, month) {
                events.mouseClick(find(calendar.contentItem, name), 10, 10, Qt.LeftButton, 0, 5);
                if (view.month.getFullYear() !== year || view.month.getMonth() !== month)
                    throw new Error("Calendar navigation failed: " + name + " " + view.period);
            }
            view.month = new Date(2023, 11, 1, 12);
            navigate("nextMonth", 2024, 0);
            navigate("nextMonth", 2024, 1);
            if (view.days !== 29) throw new Error("Missing leap day");
            navigate("nextYear", 2025, 1);
            if (view.days !== 28) throw new Error("Unexpected leap day");
            navigate("previousYear", 2024, 1);
            navigate("previousMonth", 2024, 0);
            navigate("calendarToday", view.today.getFullYear(), view.today.getMonth());
            events.keyClick(Qt.Key_Escape, Qt.NoModifier, 5);
            if (testedPanel.openFlyout)
                throw new Error("Calendar ignored Escape");
            const launcher = find(testedPanel.contentItem, "launcherButton");
            events.mouseClick(launcher, 10, 10, Qt.RightButton, 0, 5);
            if (testedPanel.openFlyout?.objectName !== "akpt-menu-options")
                throw new Error("Launcher context menu missing");
            dismiss("akpt-menu-options");
            testedPanel.showApplicationMenu(testedPanel.contentItem);
        } else if (step === 5) {
            if (testedPanel.openFlyout?.objectName !== "akpt-launcher")
                throw new Error("Launcher not visible");
            events.keyClick(Qt.Key_Escape, Qt.NoModifier, 5);
            if (testedPanel.openFlyout || testedPanel.dismissSurface.visible)
                throw new Error("Launcher ignored Escape");
            step = 136;
            restart();
            return;
        } else if (step === 136) {
            testedPanel.showApplicationMenu(testedPanel.contentItem);
            step = 135;
            interval = 300;
            restart();
            return;
        } else if (step === 135) {
            const avatar = find(testedPanel.openFlyout.contentItem, "avatarLink");
            events.mouseClick(avatar, avatar.width / 2, 10, Qt.LeftButton, 0, 5);
            if (testedPanel.openFlyout) throw new Error("Avatar did not open Users");
            interval = 180;
            step = 5;
            const task = find(testedPanel.contentItem, "taskButton");
            events.mouseMove(task, task.width / 2, task.height / 2, 5, Qt.NoButton, Qt.NoModifier);
        } else if (step === 6) {
            const task = find(testedPanel.contentItem, "taskButton");
            if (task.running || task.effect !== "glow" || !task.pointerOver)
                throw new Error("Closed pin did not glow");
            const neighbor = task.parent.children[1];
            if (!(neighbor.displacement > 0))
                throw new Error("Neighbor did not move " + neighbor.displacement);
            if (task.zoom <= 1 || task.width !== task.extent || testedPanel.height !== 44)
                throw new Error("Magnification or fixed bounds " + [task.zoom, task.width, task.extent, testedPanel.height, task.cursor, task.pointerOver, task.options.magnification]);
            events.mouseMove(testedPanel.contentItem, 2, 2, 5, Qt.NoButton, Qt.NoModifier);
            const background = find(testedPanel.contentItem, "status:background:org.akpt.Backdrop");
            if (background && testPackage.toString()) {
                events.mouseClick(background, 10, 10, Qt.RightButton, 0, 5);
                step = 137;
                interval = 300;
                restart();
                return;
            }
            objectName = "dismissed";
        } else if (step === 137) {
            const quit = find(testedPanel.openFlyout.contentItem, "quitBackgroundApp");
            if (!quit) throw new Error("Missing fallback menu");
            events.mouseClick(quit, 20, 15, Qt.LeftButton, 0, 5);
            if (testedPanel.openFlyout) throw new Error("Quit should dismiss the menu immediately");
            step = 138;
            restart();
            return;
        } else if (step === 138) {
            if (testedPanel.openFlyout) throw new Error("Graceful quit did not dismiss the menu");
            if (find(testedPanel.contentItem, "status:background:org.akpt.Backdrop"))
                throw new Error("Quit left the background icon visible while the portal still listed it");
            interval = 180;
            step = 6;
            objectName = "dismissed";
        } else if (step === 7) {
            if (testPackage.toString() && stage < 13) {
                packageFlow();
                restart();
                return;
            }
            const first = find(testedPanel.contentItem, "taskButton")
            if (first?.modelData.appId === "org.akpt.Paged0.desktop") {
                const next = find(testedPanel.contentItem, "nextTaskRow")
                const previous = find(testedPanel.contentItem, "previousTaskRow")
                if (!next?.enabled || previous?.enabled)
                    throw new Error("Missing task row controls")
                checkTaskEdges(first)
                const strip = first.parent
                const items = Array.from(strip.children).filter(item => item.objectName === "taskButton")
                if (strip.width <= (testedPanel.width - testedPanel.desktopExtent) * .505)
                    throw new Error("Tasks did not borrow space " + [strip.width, testedPanel.width])
                const expected = "org.akpt.Paged" + items.length + ".desktop"
                events.mouseClick(next, next.width / 2, next.height / 2, Qt.LeftButton, 0, 5)
                if (first.modelData.appId !== expected || !previous.enabled)
                    throw new Error("Incorrect next row " + [first.modelData.appId, expected])
                events.mouseClick(previous, previous.width / 2, previous.height / 2, Qt.LeftButton, 0, 5)
                if (first.modelData.appId !== "org.akpt.Paged0.desktop")
                    throw new Error("Could not return to first task row")
                expandedRow = taskPositions()
                find(testedPanel.contentItem, "trayCollapser").click()
                step = 701
                restart()
                return
            }
            const child = fixtures().find(t => t.modelData.appId === "org.akpt.PreviewFixture-4");
            if (child && !child.modelData.desktopId && child.modelData.iconSource?.includes("akpt-window-")) {
                events.mouseClick(child, child.width / 2, child.height / 2, Qt.RightButton, 0, 5);
                step = 710;
                restart();
                return;
            }
            const task = group(testedPanel.contentItem);
            if (!task) {
                restart();
                return;
            }
            // Let KWin publish the second window’s title and focus before entering.
            step = 101;
            interval = 400;
            restart();
            return;
        } else if (step === 701 || step === 702) {
            const toggle = find(testedPanel.contentItem, "trayCollapser");
            if (toggle.parent.folded !== (step === 701) || taskPositions() !== expandedRow)
                throw new Error("Folding changed the task row " + [expandedRow, taskPositions()]);
            if (step === 701) {
                toggle.click();
                step = 702;
            } else {
                objectName = "task-rows";
                step = 7;
            }
            restart();
            return;
        } else if (step === 710) {
            const pin = find(testedPanel.openFlyout.contentItem, "taskPin");
            if (pin.text !== "Pin application…")
                throw new Error("Missing direct pin action");
            events.mouseClick(pin, 15, 14, Qt.LeftButton, 0, 5);
            step = 711;
            restart();
            return;
        } else if (step === 711) {
            const review = testedPanel.openFlyout;
            if (!review?.shortcut.file.endsWith("/akpt-preview-client"))
                throw new Error("Incorrect child executable");
            events.mouseClick(find(review.contentItem, "confirmWindowPin"), 12, 12, Qt.LeftButton, 0, 5);
            step = 7;
            restart();
            return;
        } else if (step === 101) {
            step = 7;
            const task = group(testedPanel.contentItem);
            if (task.options.showPreviews === false) {
                hover(task);
                interval = 700;
                step = 102;
                restart();
                return;
            }
            events.mouseMove(task, task.width / 2, task.height / 2, 5, Qt.NoButton, Qt.NoModifier);
            interval = testDisconnected ? 4500 : 1250;
        } else if (step === 102) {
            const task = group(testedPanel.contentItem);
            if (!task?.running || !find(task, "taskHoverTab")?.visible)
                throw new Error("Open application did not show the tab");
            if (testedPanel.hoverSurface.visible)
                throw new Error("Preview opened when disabled");
            events.mouseClick(task, task.width / 2, task.height / 2, Qt.LeftButton, 0, 5);
            if (testedPanel.openFlyout?.objectName !== "akpt-window-picker" || testedPanel.openFlyout.windows.length !== 2)
                throw new Error("Left click did not open just the grouped windows");
            dismiss("akpt-window-picker");
            events.mouseMove(testedPanel.contentItem, 2, 2, 5, Qt.NoButton, Qt.NoModifier);
            // The first Studio owns the bus name. Put the second one in front.
            panelController.activateTask(task.modelData.windows[1].row);
            step = 720;
            interval = 250;
            restart();
            return;
        } else if (step === 720) {
            const windows = group(testedPanel.contentItem).modelData.windows;
            if (!windows[1].active || windows[0].active)
                throw new Error("Could not put another window above Studio");
            panelController.addShortcut("Pin fixture", 0);
        } else if (step === 721) {
            const windows = group(testedPanel.contentItem).modelData.windows;
            if (!windows[0].active)
                throw new Error("Pin did not focus the Studio owning the dialog");
            panelController.toggleTaskMinimized(windows[0].row);
        } else if (step === 722) {
            if (!group(testedPanel.contentItem).modelData.windows[0].minimized)
                throw new Error("Could not minimize Studio");
            panelController.addShortcut("Pin fixture", 0);
        } else if (step === 723) {
            const owner = group(testedPanel.contentItem).modelData.windows[0];
            if (!owner.active || owner.minimized)
                throw new Error("Repeat pin did not restore and focus Studio");
            objectName = "studio-focused";
            objectName = "disabled";
            step = 7;
            interval = 250;
            restart();
            return;
        } else if (step === 8) {
            if (testDisconnected) {
                const loader = find(testedPanel.hoverSurface.contentItem, "windowVideo");
                if (!loader?.failed || loader.active || loader.item)
                    throw new Error("Renderer did not fall back");
            }
            const appName = find(testedPanel.hoverSurface.contentItem, "previewAppName");
            if (!appName?.text || appName.text !== group(testedPanel.contentItem).modelData.name)
                throw new Error("Missing application heading");
            const button = group(testedPanel.contentItem);
            events.mouseClick(button, button.width / 2, button.height / 2, Qt.LeftButton, 0, 5);
            if (!testedPanel.hoverSurface.visible || testedPanel.openFlyout)
                throw new Error("Left click replaced previews with a context menu");
            if (testLive)
                video();
            testedPanel.hoverSurface.contentItem.grabToImage(img => {
                img.saveToFile("windows.png");
                const list = find(testedPanel.hoverSurface.contentItem, "previewList");
                const card = list.itemAtIndex(list.itemAtIndex(0).active ? 1 : 0);
                selectedWindow = card.row;
                const image = find(card, "windowVideo");
                events.mouseClick(image, image.width / 2, image.height / 2, Qt.LeftButton, 0, 5);
                interval = 450;
                step = 903;
                restart();
            });
            return;
        } else if (step === 903) {
            const task = group(testedPanel.contentItem);
            if (testedPanel.hoverSurface.visible || !task.modelData.windows.some(w => w.row === selectedWindow && w.active))
                throw new Error("Clicking thumbnail did not focus the selected KWin window " + selectedWindow);
            events.mouseClick(task, task.width / 2, task.height / 2, Qt.RightButton, 0, 5);
            interval = 180;
            step = 8;
        } else if (step === 9) {
            const fly = testedPanel.openFlyout;
            const more = find(fly.contentItem, "moreActions");
            if (!more)
                throw new Error("Missing More");
            if (fly.height !== fly.primaryHeight)
                throw new Error("Closed submenu added empty rows");
            moreBottom = fly.height - more.mapToItem(fly.contentItem, 0, 0).y;
            events.mouseClick(more, 15, more.height - 2, Qt.LeftButton, 0, 5);
            if (!fly.more)
                throw new Error("More did not expand");
        } else if (step === 10) {
            const fly = testedPanel.openFlyout;
            const more = find(fly.contentItem, "moreActions");
            if (!fly.more || fly.height - more.mapToItem(fly.contentItem, 0, 0).y !== moreBottom)
                throw new Error("More shifted relative to the bottom edge");
            if (fly.width < 500 || !find(fly.contentItem, "taskPin"))
                throw new Error("Missing primary pane");
            if (!singleWindowMenu)
                fly.contentItem.grabToImage(img => img.saveToFile("task-menu.png"));
            interval = 150;
        } else if (step === 11) {
            const fly = testedPanel.openFlyout;
            const more = find(fly.contentItem, "moreActions");
            events.mouseClick(more, 15, more.height - 2, Qt.LeftButton, 0, 5);
            if (fly.more)
                throw new Error("More did not collapse");
            if (!singleWindowMenu) {
                // A group can be taller than More. Exercise the shorter primary
                // pane from a single window with no desktop actions as well.
                singleWindowMenu = true;
                fly.showTask(group(testedPanel.contentItem), Object.assign({}, fly.task, {
                    windows: fly.task.windows.slice(0, 1), actions: [], newInstance: false
                }));
                step = 9;
                restart();
                return;
            }
            dismiss("akpt-task-actions");
            interval = 260;
            step = 100;
            restart();
            return;
        } else if (step === 100) {
            dragTask(group(testedPanel.contentItem), find(testedPanel.contentItem, "taskButton"), .8);
            step = 106;
            restart();
            return;
        } else if (step === 106) {
            if (panelController.tasks[1]?.windows.length !== 2)
                throw new Error("Right half of first icon must insert after it " + panelController.tasks.map(t=>t.taskKey));
            // Release two icon widths beyond the last task, then before the first.
            const row = find(testedPanel.contentItem, "taskButton").parent;
            dragTask(group(testedPanel.contentItem), row.children[panelController.tasks.length - 1], 3);
            step = 108;
            restart();
            return;
        } else if (step === 108) {
            if (panelController.tasks[panelController.tasks.length - 1]?.windows.length !== 2)
                throw new Error("Drop beyond the last task must append");
            step = 11;
            const running = group(testedPanel.contentItem);
            const first = find(testedPanel.contentItem, "taskButton");
            dragTask(running, first, -2);
            if (panelController.tasks[0].windows.length !== 2 || panelController.tasks[0].pinned)
                throw new Error("Running group drag failed " + panelController.tasks.map(t => t.taskKey));
            // Park off the reordered group before clients are remapped under the pointer.
            events.mouseMove(testedPanel.contentItem, 3, 3, 5, Qt.NoButton, Qt.NoModifier);
            objectName = "grouped";
            if (!testLive)
                return;
        } else if (step === 12) {
            if (fixtures().length !== 10) {
                restart();
                return;
            }
            interval = 400;
        } else if (step === 13) {
            for (let button of fixtures())
                hover(button);
            events.mouseMove(testedPanel.contentItem, 3, 3, 5, Qt.NoButton, Qt.NoModifier);
            interval = 550;
        } else if (step === 14) {
            if (testedPanel.hoverSurface.visible)
                throw new Error("Stale hover opened");
            objectName = "swept";
            hover(fixtures()[3]);
            interval = 1000;
        } else if (step >= 15 && step <= 20) {
            const n = step;
            video().grabToImage(img => img.saveToFile("frame" + n + ".png"));
            interval = 130;
        } else if (step === 21) {
            hover(fixtures()[6]);
            interval = 950;
        } else if (step === 22) {
            video();
            panelController.toggleTaskMinimized(fixtures()[6].modelData.row);
            interval = 600;
        } else if (step === 23) {
            const minimized = fixtures().find(t => t.modelData.minimized);
            if (!minimized)
                throw new Error("Minimize failed");
            hover(minimized);
            interval = 600;
        } else if (step === 24) {
            if (find(testedPanel.hoverSurface.contentItem, "windowVideo")?.active)
                throw new Error("Minimized window still streaming");
            hover(fixtures().find(t => !t.modelData.minimized));
            interval = 950;
        } else if (step === 25) {
            video();
            const t = fixtures().find(t => t.modelData.appId === testedPanel.hoverSurface.appId);
            panelController.closeTask(t.modelData.row);
            interval = 550;
        } else if (step === 26) {
            if (testedPanel.hoverSurface.visible || fixtures().length !== 9)
                throw new Error("Window preview not released");
            objectName = "released";
            interval = 300;
        } else if (step === 27) {
            const grouped = fixtures().find(t => t.modelData.windows.length === 6);
            if (!grouped) {
                restart();
                return;
            }
            hover(grouped);
            interval = 1500;
        } else if (step === 28) {
            checkPage(0).positionViewAtEnd();
            interval = 1100;
        } else if (step === 29) {
            checkPage(3);
            events.mouseMove(testedPanel.contentItem, 3, 3, 5, Qt.NoButton, Qt.NoModifier);
            interval = 650;
        } else if (step === 30) {
            if (testedPanel.hoverSurface.visible)
                throw new Error("Scrolled group still visible");
            objectName = "cycle-" + (++cycle);
            if (cycle < testCycles) {
                step = 27;
                interval = 150;
                restart();
                return;
            }
            objectName = "scrolled";
            return;
        } else {
            const task = find(testedPanel.contentItem, "taskButton");
            if (!task)
                throw new Error("No task to right click");
            events.mouseClick(task, task.width / 2, task.height / 2, Qt.RightButton, 0, 5);
        }
        ++step;
        restart();
    }
}
