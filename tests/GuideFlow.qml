// SPDX-License-Identifier: MIT
// Only linked into test builds. Drive real Studio commands in a disposable home.
import QtQuick

Timer {
    required property var studio
    required property var backend
    required property string scene
    required property url packageUrl
    running: true
    property int bannerStep: 0
    property bool capturedSelection: false
    interval: 35
    function find(item, name) {
        if (item.objectName === name) return item;
        for (const child of item.children) {
            const found = find(child, name);
            if (found) return found;
        }
        return null;
    }
    function verify(ok) {
        if (!ok) throw new Error(scene + " failed: " + backend.status);
    }
    onTriggered: {
        const inspector = find(studio.contentItem, "studioInspector");
        const canvas = find(studio.contentItem, "studioCanvas");
        if (backend.presets.length) {
            verify(backend.restorePreset("Guide"));
            studio.choosePanel(studio.panels[0].id);
            studio.guides = false;
            canvas.resolution = 1024;
            for (const panel of studio.panels) {
                verify(backend.saveTheme(panel.id, panel.id));
                verify(backend.loadTheme(panel.id, panel.id));
            }
            if (scene === "alternate") verify(backend.loadTheme(studio.panel.id, "alternate"));
            if (scene === "shared-sync") {
                studio.select("right", "clock");
                studio.openSync();
            }
            if (scene === "companion") studio.choosePanel("companion");
        } else if (scene === "style" || scene === "behavior") {
            inspector.tab = scene === "style" ? "Style" : "Behavior";
        } else if (scene === "banners") {
            if (bannerStep === 0) {
                studio.select("right", "tray");
                bannerStep++;
                restart();
            } else if (bannerStep === 1) {
                find(inspector, "incomingBanners").click();
                bannerStep++;
                restart();
            } else if (backend.plasmaBanners.busy) {
                restart();
            } else {
                find(inspector, "matchTrayPosition").click();
                verify(find(inspector, "bannerBottomRight").checked);
                verify(find(inspector, "applyPlasmaBanners").enabled);
                capturedSelection = true;
            }
        } else if (scene === "tray") {
            studio.select("right", "tray");
        } else if (scene === "presets") {
            studio.desktop = true;
            verify(backend.savePreset("My desktop"));
            inspector.tab = "Presets";
        } else if (scene === "new-panel" || scene === "clone") {
            studio.prompt(scene === "clone" ? "Clone panel" : "New panel");
        } else if (scene === "package" || scene === "library" || scene === "widget") {
            const dialog = studio.libraryDialog;
            dialog.open();
            dialog.inspect(packageUrl);
            if (scene !== "package") {
                dialog.confirmationDialog.accept();
                if (scene === "widget") {
                    dialog.close();
                    studio.insert({type: "widget", name: "Counter", plugin: "example.portable-counter"}, "left");
                }
            }
        } else if (scene === "extensions") {
            studio.libraryDialog.providers = true;
            studio.libraryDialog.open();
        } else if (scene === "reuse") {
            studio.select("right", "clock");
            inspector.tab = "Reuse";
        } else if (scene === "start-icon" || scene === "record-key" || scene === "save-key") {
            studio.select("left", "menu");
            const button = find(studio.contentItem, "setLauncherShortcut");
            if (!button || !button.enabled || !button.visible) {
                restart();
                return;
            }
            button.clicked();
            if (scene === "start-icon") button.parent.cancel();
            if (scene === "save-key") button.parent.selectKey(Qt.Key_Meta);
        } else if (scene === "actions") {
            studio.select("right", "clock");
            studio.append("button");
            studio.patch({text: "Open Files", action: "sequence", sequence: {version: 1,
                steps: [{kind: "delay", ms: 350}, {kind: "launch", target: "org.kde.dolphin.desktop"}]}});
            inspector.tab = "Actions";
        }
    }
}
