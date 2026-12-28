#!/usr/bin/env python3
"""Opt-in Wayland integration test. All clients run inside a private session."""
import hashlib
import json
import os
import re
from pathlib import Path
import subprocess
import sys
import tempfile
import time

root = Path(__file__).resolve().parents[1]


def eventually(predicate, timeout=6):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if predicate():
            return
        time.sleep(0.08)
    raise RuntimeError(f"Timed out waiting for {predicate}")


def session(binary):
    directory = Path(os.environ["XDG_RUNTIME_DIR"])
    layout = directory / "layout.json"
    config = json.loads((root / "tests/runtime-layout.json").read_text())
    panel = config["panels"][0]
    service = "org.akpt.PanelRuntime.p" + hashlib.sha256(panel["id"].encode()).hexdigest()[:20]

    def save():
        temp = layout.with_suffix(".new")
        temp.write_text(json.dumps(config))
        temp.replace(layout)

    def call(method, *args):
        return subprocess.run(["gdbus", "call", "--session", "--dest", service, "--object-path",
                               "/PanelRuntime", "--method", method, *args],
                              capture_output=True, text=True, timeout=3, check=True).stdout

    def prop(name):
        return call("org.freedesktop.DBus.Properties.Get", "org.akpt.PanelRuntime", name)

    trace = directory / "wayland.log"

    def start():
        with trace.open("ab") as log:
            return subprocess.Popen([binary, "--layout", layout, "--panel-id", panel["id"]],
                                    env=dict(os.environ, WAYLAND_DEBUG="client"), stderr=log)

    def messages():
        return trace.read_text(errors="replace")

    save()
    processes = []
    try:
        kwin = subprocess.Popen(["kwin_wayland", "--virtual", "--width", "1280", "--height", "800",
                                "--output-count", "2", "--no-lockscreen", "--no-global-shortcuts",
                                "--no-kactivities", "--socket", "akpt-test"])
        processes.append(kwin)
        eventually(lambda: (directory / "akpt-test").is_socket())
        os.environ["WAYLAND_DISPLAY"] = "akpt-test"
        runtime = start()
        processes.append(runtime)
        subprocess.run(["gdbus", "wait", "--session", "--timeout", "6", service], check=True)
        eventually(lambda: runtime.poll() is None and "integration-panel" in prop("panelId"))
        print("KWin task protocol available:", prop("nativeTasksAvailable").strip(), flush=True)
        outputs = re.findall(r'(wl_output#\d+)\.name\("([^"]+)"\)', messages())
        assert len(outputs) == 2, outputs
        managers = []
        for _ in range(2):
            manager = subprocess.Popen([str(Path(binary).with_name("akpt-manager"))])
            processes.append(manager)
            managers.append(manager)
        eventually(lambda: prop("tasks").count("Another KDE Plasma Taskbar Manager") == 3)
        tasks = prop("tasks")
        assert tasks.count("'appId': <'org.akpt.Manager'>") == 1
        rows = re.findall(r"'row': <([0-9]+)>", tasks)
        assert len(set(rows)) == 2
        call("org.akpt.PanelRuntime.toggleTaskMinimized", rows[0])
        eventually(lambda: "'minimized': <true>" in prop("tasks"))
        call("org.akpt.PanelRuntime.activateTask", rows[0])
        eventually(lambda: "'minimized': <true>" not in prop("tasks"))
        for row in set(rows):
            call("org.akpt.PanelRuntime.closeTask", row)
        eventually(lambda: all(manager.poll() is not None for manager in managers))
        eventually(lambda: "org.akpt.Manager" not in prop("tasks"))
        print("Discovery, grouping, minimize, restore and close passed", flush=True)
        for output, name in reversed(outputs):
            offset = len(messages())
            panel["display"] = name
            save()
            eventually(lambda: f'{output}, 2, "akpt-panel"' in messages()[offset:])
            print("Mapped to", name, flush=True)
        for edge, anchor in [("left", 4), ("top", 1), ("right", 8), ("bottom", 2)]:
            offset = len(messages())
            panel["edge"] = edge
            panel["height"] += 1
            save()
            eventually(lambda: f"'{edge}'" in prop("panel"))
            size = (panel["height"], 640) if edge in ("left", "right") else (1024, panel["height"])
            zone = panel["height"] + panel["floatingMargin"]
            for expected in [f".set_anchor({anchor})", f".set_size{size}", f".set_exclusive_zone({zone})"]:
                eventually(lambda: expected in messages()[offset:])
            print("Verified layer requests", edge, size, zone, flush=True)
        offset = len(messages())
        panel["visibility"] = "autohide"
        save()
        eventually(lambda: ".set_exclusive_zone(0)" in messages()[offset:])
        eventually(lambda: "<true>" in prop("concealed"))
        eventually(lambda: ".set_size(1024, 3)" in messages()[offset:])
        subprocess.run([Path(binary).with_name("akpt-manager"), "--open-menu", panel["id"]], check=True)
        eventually(lambda: "<false>" in prop("concealed"))
        eventually(lambda: '"akpt-launcher"' in messages()[offset:])
        eventually(lambda: ".set_size(520, 560)" in messages()[offset:])
        eventually(lambda: ".set_keyboard_interactivity(2)" in messages()[offset:])
        subprocess.run([Path(binary).with_name("akpt-manager"), "--open-menu", panel["id"]], check=True)
        eventually(lambda: "<true>" in prop("concealed"))
        print("Conceal, shortcut and popup passed", flush=True)
        call("org.akpt.PanelRuntime.pinApplication", "org.akpt.test.desktop")
        eventually(lambda: "org.akpt.test.desktop" in json.loads(layout.read_text())["panels"][0]["launchers"])
        call("org.akpt.PanelRuntime.quit")
        assert runtime.wait(timeout=5) == 0
        runtime = start()
        processes.append(runtime)
        subprocess.run(["gdbus", "wait", "--session", "--timeout", "6", service], check=True)
        assert "org.akpt.test.desktop" in call("org.akpt.PanelRuntime.launcherIds")
        runtime.kill()
        runtime.wait(timeout=3)
        runtime = start()
        processes.append(runtime)
        subprocess.run(["gdbus", "wait", "--session", "--timeout", "6", service], check=True)
        assert "org.akpt.test.desktop" in call("org.akpt.PanelRuntime.launcherIds")
        config["panels"].clear()
        save()
        assert runtime.wait(timeout=5) == 0
        print("Pin, stop, manual restart after forced exit and definition removal passed", flush=True)
    finally:
        for process in reversed(processes):
            if process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--isolated":
        session(sys.argv[2])
    else:
        binary = Path(sys.argv[1] if len(sys.argv) > 1 else root / "build/akpt-panel").resolve()
        with tempfile.TemporaryDirectory(prefix="akpt-kwin-") as home:
            env = dict(PATH=os.environ["PATH"], HOME=home, XDG_RUNTIME_DIR=home,
                       XDG_CONFIG_HOME=home + "/config", XDG_DATA_HOME=home + "/data",
                       XDG_CACHE_HOME=home + "/cache", LIBGL_ALWAYS_SOFTWARE="1",
                       QT_QUICK_BACKEND="software", LANG="C.UTF-8")
            subprocess.run(["dbus-run-session", "--", sys.executable, __file__, "--isolated", binary],
                           env=env, check=True, timeout=45)
