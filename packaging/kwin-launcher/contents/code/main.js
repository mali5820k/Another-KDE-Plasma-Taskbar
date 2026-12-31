// SPDX-License-Identifier: MIT
// Match the UTF-8 hex suffix used by the panel's per-output D-Bus name.
function toggleLauncher(output) {
    if (!output || !output.name) return;
    const suffix = encodeURIComponent(output.name).replace(/%([0-9A-F]{2})|./g,
        (ch, escaped) => escaped ? escaped.toLowerCase() : ch.charCodeAt(0).toString(16));
    callDBus("org.akpt.Launcher.o" + suffix, "/PanelRuntime", "org.akpt.PanelRuntime", "openMenu");
}

function toggleAtPointer() {
    toggleLauncher(workspace.screenAt(workspace.cursorPos));
}

// Leave the user's existing Plasma shortcut alone until they assign a key.
registerShortcut("AKPT Toggle Launcher", "Another KDE Plasma Taskbar — Open menu at pointer", "", toggleAtPointer);
