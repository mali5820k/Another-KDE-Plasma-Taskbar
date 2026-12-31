#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Opt-in Wayland integration test. All clients run inside a private session."""
import hashlib
import json
import os
import re
import shutil
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import zipfile

root = Path(__file__).resolve().parents[1]


def eventually(predicate, timeout=6):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if predicate():
            return
        time.sleep(0.08)
    raise RuntimeError(f"Timed out waiting for {predicate}")


def check_streams(trace, expected, maximum):
    opened = outstanding = 0
    for line in trace.splitlines():
        if ".stream_window(" in line:
            opened += 1
            outstanding += 1
        if re.search(r"zkde_screencast_stream_unstable_v1#\d+\.close\(", line):
            outstanding -= 1
        assert 0 <= outstanding <= maximum, (outstanding, line)
    assert opened == expected and outstanding == 0, (opened, outstanding)


def sample(process, label, seconds):
    if not seconds:
        return
    proc = Path("/proc") / str(process.pid)

    def ticks():
        fields = (proc / "stat").read_text().rsplit(")", 1)[1].split()
        return sum(map(int, fields[11:13]))

    start, cpu = time.monotonic(), ticks()
    time.sleep(seconds)
    elapsed = time.monotonic() - start
    usage = 100 * (ticks() - cpu) / os.sysconf("SC_CLK_TCK") / elapsed
    mem = {k: int(v.split()[0]) for k, v in (line.split(":", 1) for line in
           (proc / "smaps_rollup").read_text().splitlines()[1:])}
    fds = list((proc / "fd").iterdir())
    watchers = watches = 0
    for fd in fds:
        try:
            if os.readlink(fd) == "anon_inode:inotify":
                watchers += 1
                watches += (proc / "fdinfo" / fd.name).read_text().count("inotify wd:")
        except FileNotFoundError:
            pass  # The client closed this descriptor between samples.
    print(label, f"{elapsed:.2f}s CPU {usage:.2f}% RSS {mem['Rss']} KiB PSS {mem['Pss']} KiB",
          "private KiB", mem["Private_Clean"] + mem["Private_Dirty"], "fds", len(fds),
          "threads", len(list((proc / "task").iterdir())), "inotify", watchers, "watches", watches, flush=True)


def profile(process, label):
    if not os.getenv("AKPT_PROFILE"):
        return
    import collections
    proc = Path("/proc") / str(process.pid)
    sample(process, label, 0.1)
    handles = collections.Counter()
    for fd in (proc / "fd").iterdir():
        try:
            handles[os.readlink(fd).split(":[")[0].split(" (deleted)")[0]] += 1
        except FileNotFoundError:
            pass
    print("FD types", handles, flush=True)
    print("Threads", collections.Counter(p.read_text().strip() for p in (proc / "task").glob("*/comm")), flush=True)
    totals = collections.Counter()
    for line in (proc / "smaps").read_text().splitlines():
        if re.match("[0-9a-f]+-",line):
            fields = line.split(maxsplit=5)
            path = fields[5] if len(fields)>5 else "anonymous"
            if path.startswith("/usr/"):
                path = "system files"
        elif line.startswith(("Private_Clean:", "Private_Dirty:")):
            totals[path] += int(line.split()[1])
    print("Private KiB", totals.most_common(8), flush=True)
    if os.getenv("AKPT_TEST_LIVE"):
        graph = json.loads(subprocess.check_output(["pw-dump"],timeout=5))
        clients = [o["id"] for o in graph if o["type"].endswith(":Client") and
                   str(o["info"]["props"].get("application.process.id")) == str(process.pid)]
        resources = [(o["type"],o["id"]) for o in graph if (o.get("info") or {}).get("props",{}).get("client.id") in clients]
        print("Panel PipeWire clients",clients,"objects", resources, flush=True)
        if label == "Settled":
            assert not clients and not resources, "Preview capture survived cooldown"


def session(binary):
    duration = int(os.environ.get("AKPT_SAMPLE_SECONDS", 0))
    directory = Path(os.environ["XDG_RUNTIME_DIR"])
    layout = directory / "layout.json"
    config = json.loads((root / "tests/runtime-layout.json").read_text())
    panel = config["panels"][0]
    # Leave room for both tray controls and the background, sound and notification fixtures.
    panel["regions"][1]["end"] = panel["regions"][2]["start"] = 7050
    next(e for e in panel["elements"] if e["id"] == "tray")["options"] = {"collapser": True}
    # Exercise pointer feedback underneath the actual task and tray gestures.
    panel["style"] = {"background": "#ed1a1d24", "accent": "", "radius": -1,
                      "slidePopups": bool(os.getenv("AKPT_TEST_LIVE")),
                      "artwork": {"follow": True}}
    next(e for e in panel["elements"] if e["id"] == "tasks")["options"] = {
        "magnification": 135, "iconSpacing": 9, "influence": 2}
    service = "org.akpt.PanelRuntime.p" + hashlib.sha256(panel["id"].encode()).hexdigest()[:20]

    def save():
        temp = layout.with_suffix(".new")
        temp.write_text(json.dumps(config))
        temp.replace(layout)

    def call(method, *args, target=service):
        return subprocess.run(["gdbus", "call", "--session", "--dest", target, "--object-path",
                               "/PanelRuntime", "--method", method, *args],
                              capture_output=True, text=True, timeout=3, check=True).stdout

    def kwin_call(path, method, *args):
        return subprocess.check_output(["gdbus", "call", "--session", "--dest", "org.kde.KWin",
            "--object-path", path, "--method", method, *args], text=True, timeout=4)

    def prop(name, target=service):
        return call("org.freedesktop.DBus.Properties.Get", "org.akpt.PanelRuntime", name, target=target)

    trace = directory / "wayland.log"

    provider = Path(binary).with_name("akpt-test-provider")
    cycles = int(os.environ.get("AKPT_TEST_CYCLES", 1))

    settings = directory / "systemsettings"
    settings.write_text('#!/bin/sh\nprintf "%s" "$*" > "$XDG_RUNTIME_DIR/settings-page"\n')
    settings.chmod(0o700)

    def start():
        env = dict(os.environ, PATH=str(directory) + os.pathsep + os.environ["PATH"], QT_FORCE_STDERR_LOGGING="1", WAYLAND_DEBUG="client", AKPT_TEST_TASK_CLICK="1")
        if provider.exists() and not trace.exists():
            env["AKPT_TEST_PACKAGE"] = str(directory / "sample.akptwidget")
        if disconnected:
            env["PIPEWIRE_REMOTE"] = "akpt-missing"
        with trace.open("ab") as log:
            return subprocess.Popen([binary, "--check-render", "--layout", layout, "--panel-id", panel["id"]],
                                    cwd=directory, env=env, stdout=log, stderr=log)

    def messages():
        return trace.read_text(errors="replace")

    disconnected = os.environ.get("AKPT_TEST_LIVE") == "disconnected"
    live = bool(os.environ.get("AKPT_TEST_LIVE"))
    next(e for e in panel["elements"] if e["id"] == "tasks")["options"].update(livePreviews=live, hoverDelay=350)
    next(e for e in panel["elements"] if e["id"] == "menu")["options"] = {
        "header": {"user": "Test User", "initials": True, "pictureSide": "free", "pictureSize": 96},
        "powerMenu": live, "sessionActions": ["lock", "logout", "switchUser", "sleep", "hibernate", "restart", "shutdown"],
        "content": {"type": "column", "children": [{"type": "popup", "text": "Tools", "children": [
            {"type": "popup", "text": "Programs", "menuType": "applications"}]}]}}
    # Give the synthetic manager windows a catalog identity in this private session.
    apps = Path(os.environ["XDG_DATA_HOME"]) / "applications"
    apps.mkdir(parents=True, exist_ok=True)
    (apps / "org.akpt.Manager.desktop").write_text(
        "[Desktop Entry]\nType=Application\nName=Panel Studio\nExec=akpt-manager\nIcon=preferences-desktop-display\n")
    probe = directory / "launch-probe.py"
    probe.write_text("import os, pathlib, sys\n"
                     "print('PROBE_STDOUT')\nprint('PROBE_STDERR', file=sys.stderr)\n"
                     "pathlib.Path(os.environ['XDG_RUNTIME_DIR'], sys.argv[1]).write_text("
                     "'token' if os.getenv('XDG_ACTIVATION_TOKEN') else 'fallback')\n")
    (apps / "org.akpt.Probe.desktop").write_text(
        "[Desktop Entry]\nType=Application\nName=Launch probe\nStartupNotify=true\nIcon=system-run\n"
        f"Exec={sys.executable} {probe} primary\nActions=Extra;\n"
        f"[Desktop Action Extra]\nName=Extra\nExec={sys.executable} {probe} extra\n")
    portal = os.environ.get("AKPT_TEST_PORTAL")
    if portal and portal != "real":
        (apps / "org.akpt.Backdrop.desktop").write_text(
            "[Desktop Entry]\nType=Application\nName=Backdrop\nIcon=clock\nExec=/bin/true\n")
    if portal == "unregistered":
        (apps / "org.akpt.Manager.desktop").unlink()
    elif portal:
        for role in ("Manager", "Panel"):
            entry = f"org.akpt.{role}.desktop"
            (apps / entry).write_bytes((Path(binary).parent / "applications" / entry).read_bytes())
    if portal == "real":
        # Exercise the actual registry without launching desktop-specific backends.
        config_dir = Path(os.environ["XDG_CONFIG_HOME"]) / "xdg-desktop-portal"
        config_dir.mkdir(parents=True, exist_ok=True)
        (config_dir / "portals.conf").write_text("[preferred]\ndefault=none\n")
    save()
    processes = []
    try:
        if live:
            # New runtime dir and private session bus. Policy only, no hardware monitors.
            processes.append(subprocess.Popen(["pipewire"],stderr=subprocess.DEVNULL))
            eventually(lambda: (directory / "pipewire-0").is_socket())
            processes.append(subprocess.Popen(["wireplumber","-p","policy"],stderr=subprocess.DEVNULL))
        kwin_log = directory / "kwin.log"
        kwin = subprocess.Popen(["kwin_wayland", "--virtual", "--width", "1280", "--height", "800",
                                "--output-count", "2", "--no-lockscreen", "--no-global-shortcuts",
                                "--no-kactivities", "--socket", "akpt-test"], stderr=kwin_log.open("wb"),
                                env=dict(os.environ, QT_FORCE_STDERR_LOGGING="1", QT_LOGGING_RULES="js.debug=true"))
        processes.append(kwin)
        eventually(lambda: (directory / "akpt-test").is_socket())
        os.environ["WAYLAND_DISPLAY"] = "akpt-test"
        if portal == "real":
            processes.append(subprocess.Popen(["/usr/libexec/xdg-desktop-portal"]))
            subprocess.run(["gdbus", "wait", "--session", "--timeout", "8",
                            "org.freedesktop.portal.Desktop"], check=True)
            for role in ("Manager", "Panel"):
                subprocess.run(["gdbus", "call", "--session", "--dest", "org.freedesktop.portal.Desktop",
                                "--object-path", "/org/freedesktop/portal/desktop",
                                "--method", "org.freedesktop.host.portal.Registry.Register",
                                "org.akpt." + role, "{}"], check=True, timeout=5)
            print("Real host portal accepted both build desktop entries", flush=True)
        elif portal:
            processes.append(subprocess.Popen([sys.executable, root / "tests/portal_fixture.py"]))
            eventually(lambda: (directory / "portal-ready").exists())
        if os.getenv("AKPT_TEST_PREVIEWS"):
            subprocess.run([Path(binary).with_name("akpt-manager"), "--smoke-test", "--compact"],
                           env=dict(os.environ, AKPT_CAPTURE=str(Path(os.environ["AKPT_TEST_PREVIEWS"]) / "displays.png")),
                           check=True, timeout=8)
            preset = directory / "guide/akpt/presets/Guide.json"
            preset.parent.mkdir(parents=True)
            shutil.copyfile(root / "examples/layouts/shared.json", preset)
            subprocess.run([Path(binary).with_name("akpt-manager"), "--smoke-test", "--wide",
                            "--guide-scene", "shared-sync"],
                           env=dict(os.environ, XDG_CONFIG_HOME=str(directory / "guide"),
                                    AKPT_CAPTURE=str(Path(os.environ["AKPT_TEST_PREVIEWS"]) / "sync.png")),
                           check=True, timeout=8)
        subprocess.run([Path(binary).with_name("akpt-manager"), "--smoke-test", "--exercise",
                        "--runtime-cycle", "--compact"], check=True, timeout=15)
        studio_layout = Path(os.environ["XDG_CONFIG_HOME"]) / "akpt/layout.json"
        stored_clock = json.loads(studio_layout.read_text())["panels"][0]["elements"][-1]
        assert stored_clock["presentation"]["children"][0]["fontSize"] == 22
        print("Studio start, stop, restart with draft, apply all, reapply and remove running panel passed", flush=True)
        peer = dict(panel, id="order-peer", name="Order peer", edge="top", visibility="overlay",
                    elements=[e for e in panel["elements"] if e["id"] in ("tasks", "tray")])
        config["panels"].append(peer)
        save()
        peer_service = "org.akpt.PanelRuntime.p" + hashlib.sha256(b"order-peer").hexdigest()[:20]
        peer_log = directory / "peer.log"
        with peer_log.open("wb") as log:
            peer_runtime = subprocess.Popen([binary, "--layout", layout, "--panel-id", peer["id"]],
                                            cwd=directory, env=dict(os.environ, WAYLAND_DEBUG="client"), stderr=log)
        processes.append(peer_runtime)
        subprocess.run(["gdbus", "wait", "--session", "--timeout", "6", peer_service], check=True)
        def peer_sizes():
            return [line for line in peer_log.read_text(errors="replace").splitlines()
                    if "zwlr_layer_surface_v1" in line and ".set_size(" in line]
        eventually(peer_sizes)
        initial_sizes = peer_sizes()
        runtime = start()
        processes.append(runtime)
        subprocess.run(["gdbus", "wait", "--session", "--timeout", "6", service], check=True)
        eventually(lambda: runtime.poll() is None and "integration-panel" in prop("panelId"))
        print("KWin task protocol available:", prop("nativeTasksAvailable").strip(), flush=True)
        outputs = re.findall(r'(wl_output#\d+)\.name\("([^"]+)"\)', messages())
        assert len(outputs) == 2, outputs
        print("Standard ext-workspace available:", "ext_workspace_manager_v1" in messages(), flush=True)
        eventually(lambda: '"akpt-task-actions"' in messages())
        eventually(lambda: "AKPT click-away checks passed" in messages(), 11)
        if portal and portal != "real" and provider.exists():
            assert (directory / "graceful-quit").exists(), "Missing background app Quit action"
        eventually(lambda: (directory / "settings-page").exists())
        assert (directory / "settings-page").read_text() == "kcm_users"
        drawer = re.findall(r'new id (zwlr_layer_surface_v1#\d+), .*"akpt-notifications"\)', messages())[-1]
        assert drawer + ".set_anchor(11)" in messages()
        assert drawer + ".set_exclusive_zone(0)" in messages()
        print("Right-edge drawer, compact popup, dismissal and Clear all passed", flush=True)
        if os.getenv("AKPT_TEST_PREVIEWS"):
            if live:
                (Path(os.environ["AKPT_TEST_PREVIEWS"]) / "power-overlay.png").write_bytes((directory / "power-overlay.png").read_bytes())
            for image in ("task-badge.png", "calendar.png", "tray-settings.png", "launcher.png", "tray-grid.png", "notifications.png", "notification-popup.png"):
                (Path(os.environ["AKPT_TEST_PREVIEWS"]) / image).write_bytes((directory / image).read_bytes())
        assert '"akpt-panel-actions"' not in messages()
        assert "Cannot attach popup of unknown type" not in messages()
        fds = Path("/proc") / str(runtime.pid) / "fd"
        watchers = sum("inotify" in os.readlink(f) for f in fds.iterdir() if f.is_symlink())
        assert watchers <= 1, watchers
        print("Click-away dismissal for tasks, launcher and tray passed. Inotify descriptors", watchers, flush=True)
        print("Calendar, launcher Escape and fixed-size task magnification passed", flush=True)
        assert "libKPipeWire" not in (fds.parent / "maps").read_text()
        status = (fds.parent / "status").read_text()
        print("Virtual panel after popup cycle", re.search(r"VmRSS:.*",status).group(), flush=True)
        if provider.exists():
            panel["launchers"].reverse()
            assert json.loads(layout.read_text())["panels"][1]["launchers"] == panel["launchers"]
            eventually(lambda: call("org.akpt.PanelRuntime.launcherIds", target=peer_service)
                       == call("org.akpt.PanelRuntime.launcherIds"))
            assert json.loads(layout.read_text())["panels"][0]["launchers"] == panel["launchers"]
            assert initial_sizes == peer_sizes(), "A pin reorder resized the peer surface"
            preferences = (Path(os.environ["XDG_CONFIG_HOME"]) / "AKPT/Tray.conf").read_text()
            for panel_id in (panel["id"], peer["id"]):
                key = panel_id.encode().hex()
                assert key + "\\order=sound, network, brightness" in preferences, preferences
                assert key + "\\preferred=sound" in preferences, preferences
            print("Stable peer surface, shared tray order and visibility, icon-only grid and hover passed", flush=True)
            eventually(lambda: "AKPT package-installed" in messages())
            widget = next(e for e in panel["elements"] if e["id"] == "widget")
            previous = widget["plugin"]
            widget["plugin"] = "sample.counter"
            save()
            eventually(lambda: "AKPT package-offline" in messages())
            registration = Path(os.environ["XDG_CONFIG_HOME"]) / "akpt/providers/example.json"
            registration.parent.mkdir(parents=True, exist_ok=True)
            registration.write_bytes((root / "sdk/provider-example/example.json").read_bytes())
            for stage in ("updated", "removed"):
                client = subprocess.Popen([provider])
                processes.append(client)
                eventually(lambda: "AKPT package-" + stage in messages())
                client.terminate()
                client.wait(timeout=3)
                if stage == "updated":
                    eventually(lambda: "AKPT package-lost" in messages())
            registration.unlink()
            widget["plugin"] = previous
            save()
            print("Live package install, sequence review, provider click and wait, update, owner loss, reconnect and uninstall passed", flush=True)
            prior_pins = panel["launchers"]
            prior_elements = panel["elements"]
            panel["elements"] = [e for e in prior_elements if e["type"] != "widget"]
            panel["launchers"] = [f"org.akpt.Paged{i}.desktop" for i in range(40)]
            save()
            eventually(lambda: "AKPT task-rows" in messages())
            panel["launchers"] = prior_pins
            panel["elements"] = prior_elements
            save()
            eventually(lambda: "org.akpt.Paged" not in prop("tasks"))
            print("Task strip used spare room and switched rows in both directions", flush=True)
        for method, args, marker in (("launchApplication", [], "primary"), ("launchApplicationAction", ["Extra"], "extra")):
            assert "true" in call("org.akpt.PanelRuntime." + method, "org.akpt.Probe.desktop", *args)
            result = directory / marker
            eventually(lambda: result.exists() and result.stat().st_size)
            if "xdg_activation_v1#" in messages():
                assert '.set_app_id("org.akpt.Probe")' in messages()
                assert result.read_text() == "token", "No activation token passed to " + marker
            print("Launch feedback", marker, result.read_text(), flush=True)
        assert "PROBE_STDOUT" not in messages() and "PROBE_STDERR" not in messages()
        eventually(lambda: "'launching': <true>" in prop("tasks"))
        probe_window = subprocess.Popen([Path(binary).with_name("akpt-preview-client"), "-1"])
        processes.append(probe_window)
        eventually(lambda: "Preview fixture -1" in prop("tasks") and "'launching': <true>" not in prop("tasks"))
        probe_window.terminate()
        probe_window.wait(timeout=4)
        eventually(lambda: "Preview fixture -1" not in prop("tasks"))
        print("Launch indicator cleared on matching Wayland window", flush=True)
        bundle = directory / "mounted"
        bundle.mkdir()
        shutil.copy2(Path(binary).with_name("akpt-preview-client"), bundle / "AppRun")
        (bundle / "portable.desktop").write_text("[Desktop Entry]\nName=Portable fixture\nIcon=portable\n")
        image = directory / "Portable fixture.appimage"
        image.write_bytes(b"\x7fELF" + bytes(4) + b"AI\x02")
        image.chmod(0o700)
        portable = subprocess.Popen([bundle / "AppRun", "-3"],
                                    env=dict(os.environ, APPDIR=str(bundle), APPIMAGE=str(image)))
        processes.append(portable)
        eventually(lambda: "Portable fixture" in prop("tasks") and "bundlePid" in prop("tasks"))
        portable.terminate()
        portable.wait(timeout=4)
        eventually(lambda: "Portable fixture" not in prop("tasks"))
        print("KWin window PID resolved to the mounted AppImage", flush=True)
        child_binary = Path(binary).with_name("akpt-preview-client")
        child = subprocess.Popen([child_binary, "-4"])
        processes.append(child)
        eventually(lambda: "Preview fixture -4" in prop("tasks"))
        eventually(lambda: "akpt-window-" in prop("tasks"))
        pins = "org.akpt.PanelRuntime.launcherIds"
        eventually(lambda: "org.akpt.Shortcut." in call(pins))
        shortcut_id = re.search(r"org[.]akpt[.]Shortcut[.][a-f0-9-]+[.]desktop", call(pins))[0]
        shortcut = Path(os.environ["XDG_DATA_HOME"]) / "akpt/shortcuts" / shortcut_id
        assert f'Exec="{child_binary}"\n' in shortcut.read_text()
        assert prop("tasks").count(f"'desktopId': <'{shortcut_id}'>") == 1
        eventually(lambda: shortcut_id in call(pins, target=peer_service))
        assert "'editable': <true>" in prop("tasks")
        original_icon = Path(re.search(r"^Icon=(.*)$", shortcut.read_text(), re.M)[1])
        replacement_icon = directory / "custom.png"
        shutil.copyfile(original_icon, replacement_icon)
        edited = shortcut.with_suffix(".new")
        edited.write_text(shortcut.read_text().replace(str(original_icon), str(replacement_icon)))
        edited.replace(shortcut)
        for target in (service, peer_service):
            eventually(lambda: replacement_icon.name in prop("tasks", target))
            assert shortcut_id in call(pins, target=target)
        print("Custom icon reached both panels while the pinned window was open", flush=True)
        child.terminate()
        child.wait(timeout=4)
        eventually(lambda: "Preview fixture -4" not in prop("tasks"))
        icon = Path(re.search(r"^Icon=(.*)$", shortcut.read_text(), re.M)[1])
        assert icon.is_file() and icon.name in prop("tasks")
        call("org.akpt.PanelRuntime.activateTask", "--", "-3")
        eventually(lambda: "Preview fixture -4" in prop("tasks"))
        relaunched = prop("tasks")
        assert relaunched.count(f"'desktopId': <'{shortcut_id}'>") == 1 and "PreviewFixture-4" not in relaunched
        row = re.search(r"'row': <([0-9]+)>", relaunched)[1]
        call("org.akpt.PanelRuntime.closeTask", row)
        eventually(lambda: "Preview fixture -4" not in prop("tasks"))
        eventually(lambda: not list(directory.glob("akpt-window-*.png")))
        call("org.akpt.PanelRuntime.toggleTaskPinned", "--", "-3")
        eventually(lambda: shortcut_id not in call(pins))
        print("KWin child icon, pin, sync, relaunch, grouping and icon cleanup passed", flush=True)
        call("org.akpt.PanelRuntime.refreshIcons")
        elements = {entry["id"]: entry for entry in panel["elements"]}
        elements["menu"]["presentation"] = {"type": "text", "text": "StudioMenu", "fill": "#345544"}
        elements["menu"]["options"] = {"columns": 3, "rowHeight": 82, "width": 584, "height": 460,
                                       "entry": {"type": "text", "provider": "item", "field": "name"}}
        # Restore the original sweep width for the twelve task slots.
        panel["regions"][1]["end"] = panel["regions"][2]["start"] = 8000
        panel.update(display="Virtual-0", mirrorDisplays=True, allDisplayTasks=True)
        shared_display = service + ".m" + hashlib.sha256(b"Virtual-1").hexdigest()[:20]
        elements["tasks"]["options"]["showPreviews"] = False
        elements["tasks"]["presentation"] = {
            "type": "row", "children": [{"type": "icon", "provider": "item", "size": 20},
                                        {"type": "text", "provider": "item", "field": "count"}],
            "states": {"active": {"fill": "#337755"}}}
        elements["clock"]["presentation"] = {"type": "text", "provider": "clock", "format": "HH:mm:ss"}
        save()
        eventually(lambda: "StudioMenu" in prop("panel") and "HH:mm:ss" in prop("panel"))
        print("Live menu, task item and clock templates loaded", flush=True)
        idle = int(os.environ.get("AKPT_IDLE_SECONDS", 0))
        elapsed = 0
        while elapsed < idle:
            interval = min(30, idle - elapsed)
            elapsed += interval
            sample(runtime, f"Idle panel at {elapsed}s", interval)
        profile(runtime, "Baseline")
        sample(runtime, "Panel before clients", duration)
        subprocess.run(["gdbus", "wait", "--session", "--timeout", "6", shared_display], check=True)
        # Studio must know the originating panel when it receives the pin request.
        studio_layout.write_bytes(layout.read_bytes())
        managers = []
        for _ in range(2):
            manager = subprocess.Popen([str(Path(binary).with_name("akpt-manager"))])
            processes.append(manager)
            managers.append(manager)
            if len(managers) == 1:
                eventually(lambda: "Another KDE Plasma Taskbar Manager" in prop("tasks"))
        eventually(lambda: prop("tasks").count("Another KDE Plasma Taskbar Manager") == 3)
        counts = call("org.akpt.PanelRuntime.windowCounts")
        assert "org.akpt.Manager" in counts and "<2>" in counts, counts
        eventually(lambda: "org.akpt.Manager" in call("org.akpt.PanelRuntime.windowCounts", target=shared_display))
        for dest in (service, shared_display):
            tasks = prop("tasks", dest).lower()
            assert 0 <= tasks.find("app:org.mozilla.firefox") < tasks.find("app:org.akpt.manager"), tasks
        eventually(lambda: "AKPT preview disabled" in messages())
        assert ".stream_window(" not in messages() and '"akpt-windows"' not in messages()
        assert "AKPT Studio focus verified" in messages()
        assert all(manager.poll() is None for manager in managers)
        assert prop("tasks").count("Another KDE Plasma Taskbar Manager") == 3
        print("Pin request focused the existing Studio behind another window and restored it from minimized", flush=True)
        print("Disabled hover produced no card or stream", flush=True)
        elements["tasks"]["options"]["showPreviews"] = True
        save()
        eventually(lambda: '"akpt-windows"' in messages())
        if live and not disconnected and os.getenv("AKPT_PROFILE"):
            eventually(lambda: messages().count(".stream_window(") >= 2)
            profile(runtime, "Visible")
        eventually(lambda: "AKPT grouped menu checks passed" in messages(), timeout=10 if disconnected else 6)
        def group_first(dest=peer_service):
            tasks = prop("tasks", dest).lower()
            return 0 <= tasks.find("app:org.akpt.manager") < tasks.find("app:org.mozilla.firefox")
        eventually(group_first)
        eventually(lambda: group_first(shared_display))
        print("New group appended after pins and live drag reached mirrored display", flush=True)
        assert "manager" not in call("org.akpt.PanelRuntime.launcherIds", target=peer_service).lower()
        pin = "org.akpt.sync-test.desktop"
        call("org.akpt.PanelRuntime.pinApplication", pin)
        eventually(lambda: pin in call("org.akpt.PanelRuntime.launcherIds", target=peer_service))
        call("org.akpt.PanelRuntime.toggleTaskPinned", "--", "-3", target=peer_service)
        eventually(lambda: pin not in call("org.akpt.PanelRuntime.launcherIds"))
        assert all(p["launchers"] == panel["launchers"] for p in json.loads(layout.read_text())["panels"])
        print("Pin and reverse unpin propagated across live panels", flush=True)
        call("org.akpt.PanelRuntime.quit", target=peer_service)
        peer_runtime.wait(timeout=4)
        config["panels"].remove(peer)
        panel.update(mirrorDisplays=False, allDisplayTasks=False)
        save()
        print("Two running panels synchronized pinned and unpinned group drags", flush=True)
        libraries = (fds.parent / "maps").read_text()
        assert ("libKPipeWire.so" in libraries) == live
        assert "libKPipeWireRecord" not in libraries and "libtaskmanager" not in libraries
        if live:
            check_streams(messages(), expected=2, maximum=2)
            if os.environ.get("AKPT_TEST_PREVIEWS") and (directory/"windows.png").exists():
                (Path(os.environ["AKPT_TEST_PREVIEWS"])/"windows.png").write_bytes((directory/"windows.png").read_bytes())
        capture=directory / "task-menu.png"
        assert capture.is_file() and capture.stat().st_size>1000
        if os.environ.get("AKPT_TEST_PREVIEWS"):
            (Path(os.environ["AKPT_TEST_PREVIEWS"]) / "task-menu.png").write_bytes(capture.read_bytes())
        print("Grouped drag, thumbnail focus on inactive KWin window and two-pane More toggle passed",flush=True)
        profile(runtime, "After first group")
        sample(managers[0], "Studio with two clients", duration)
        tasks = prop("tasks")
        assert tasks.count("'appId': <'org.akpt.Manager'>") == 1
        rows = re.findall(r"'row': <([0-9]+)>", tasks)
        assert len(set(rows)) == 2
        shortcuts = Path(os.environ["XDG_DATA_HOME"]) / "akpt/shortcuts"
        shortcuts.mkdir(parents=True, exist_ok=True)
        portable_id = "org.akpt.Shortcut.portable.desktop"
        (shortcuts / portable_id).write_text('[Desktop Entry]\nType=Application\nName=Moved AppImage\n'
                                             'Exec="/missing/Portable Tool.AppImage"\nX-AKPT-Shortcut=true\n')
        panel["launchers"].append(portable_id)
        save()
        eventually(lambda: "'appImage': <true>" in prop("tasks") and portable_id in prop("tasks"))
        panel["launchers"].remove(portable_id)
        save()
        eventually(lambda: portable_id not in prop("tasks"))
        print("Moved AppImage stays available for repair on the taskbar", flush=True)
        ident = "org.akpt.fixture-local.desktop"
        (shortcuts / ident).write_text("[Desktop Entry]\nType=Application\nName=Local fixture\n"
                                      "Exec=/bin/true\nStartupWMClass=org.akpt.Manager\n")
        panel["launchers"].append(ident)
        save()
        eventually(lambda: "'desktopId': <'org.akpt.fixture-local.desktop'>" in prop("tasks"))
        grouped = prop("tasks")
        assert grouped.count("'desktopId': <'org.akpt.fixture-local.desktop'>") == 1 and "Local fixture" in grouped
        print("Local shortcut and two matching KWin windows grouped", flush=True)
        panel["launchers"].remove(ident)
        save()
        # The global flag can change even when the effect hides our panel.
        # Restore through the same runtime only if KWin sees a mapped dock.
        call("org.akpt.PanelRuntime.toggleDesktop")
        eventually(lambda: "true" in prop("showingDesktop"))
        time.sleep(0.6)  # Let the desktop effect settle before checking the dock.
        script = directory / "check-dock.js"
        script.write_text(f"""
            const panels = workspace.windowList().filter(w => w.pid === {runtime.pid});
            if (panels.some(w => w.dock && !w.minimized && !w.hidden && w.height > 3))
                callDBus("{service}", "/PanelRuntime", "org.akpt.PanelRuntime", "toggleDesktop");
        """)
        result = kwin_call("/Scripting", "org.kde.kwin.Scripting.loadScript", str(script), "akpt-check-dock")
        number = int(re.search(r"-?\d+", result).group())
        assert number >= 0, result
        kwin_call(f"/Scripting/Script{number}", "org.kde.kwin.Script.run")
        eventually(lambda: "false" in prop("showingDesktop"))
        kwin_call("/Scripting", "org.kde.kwin.Scripting.unloadScript", "akpt-check-dock")
        print("KWin Show Desktop preserved the dock and restored windows", flush=True)
        call("org.akpt.PanelRuntime.toggleTaskMinimized", rows[0])
        eventually(lambda: "'minimized': <true>" in prop("tasks"))
        call("org.akpt.PanelRuntime.activateTask", rows[0])
        eventually(lambda: "'minimized': <true>" not in prop("tasks"))
        for row in set(rows):
            call("org.akpt.PanelRuntime.closeTask", row)
        eventually(lambda: all(manager.poll() is not None for manager in managers))
        eventually(lambda: "org.akpt.Manager" not in prop("tasks"))
        print("Discovery, grouping, minimize, restore and close passed", flush=True)
        if disconnected:
            print("Unavailable PipeWire fallback and stream cleanup passed", flush=True)
        elif live:
            # The pointer sweep needs all ten clients and both pins on one
            # row alongside the tray clearance. Overflow is exercised above.
            panel["lengthMode"] = "fill"
            save()
            eventually(lambda: ".set_size(1264, 44)" in messages())
            offset = len(messages())
            clients = []
            for i in range(10):
                client = subprocess.Popen([Path(binary).with_name("akpt-preview-client"), str(i)])
                processes.append(client)
                clients.append(client)
            eventually(lambda: "AKPT preview swept" in messages()[offset:], 10)
            eventually(lambda: "AKPT preview released" in messages()[offset:], 12)
            segment = messages()[offset:]
            assert ".stream_window(" not in segment.split("AKPT preview swept")[0]
            check_streams(segment, expected=3, maximum=1)
            # Hover cards set their own zero zones. Only the panel must stay fixed.
            panel_layer = re.findall(r'new id (zwlr_layer_surface_v1#\d+), .*"dock"\)',messages()[:offset])[-1]
            assert panel_layer + ".set_exclusive_zone(" not in segment
            assert panel_layer + ".set_size(" not in segment
            assert len({(directory / f"frame{i}.png").read_bytes() for i in range(15, 21)}) >= 2
            for client in clients:
                if client.poll() is None:
                    client.terminate()
                client.wait(timeout=4)
            print("Ten-client sweep: zero transient requests, three deliberate streams closed, changing frames verified", flush=True)
            offset = len(messages())
            for i in range(10, 16):
                processes.append(subprocess.Popen([Path(binary).with_name("akpt-preview-client"), str(i)]))
            for cycle in range(1, cycles + 1):
                eventually(lambda: f"AKPT cycle-{cycle}\n" in messages()[offset:], 10)
                if cycles > 1:
                    sample(runtime, f"Group cycle {cycle}", 0.05)
            eventually(lambda: "AKPT preview scrolled" in messages()[offset:], 10)
            segment = messages()[offset:]
            check_streams(segment, expected=6 * cycles, maximum=3)
            for client in processes[-6:]:
                client.terminate()
                client.wait(timeout=4)
            print("Six-window group scrolled through two live pages and released", flush=True)
            panel["lengthMode"] = "percent"
            save()
            eventually(lambda: "'lengthMode': <'percent'>" in prop("panel"))
        else:
            assert ".stream_window(" not in messages()
        profile(runtime, "After last group")
        sample(runtime, "Panel after clients", duration)
        if os.getenv("AKPT_PROFILE"):
            sample(runtime, "Cooldown", 40)
        profile(runtime, "Settled")
        for output, name in reversed(outputs):
            offset = len(messages())
            panel["display"] = name
            save()
            eventually(lambda: f'{output}, 2, "dock"' in messages()[offset:])
            print("Mapped to", name, flush=True)
        secondary = next(name for _, name in outputs if name != panel["display"])
        mirror_service = service + ".m" + hashlib.sha256(secondary.encode()).hexdigest()[:20]
        def mirror_running():
            return "true" in subprocess.check_output(["gdbus", "call", "--session", "--dest", "org.freedesktop.DBus",
                "--object-path", "/org/freedesktop/DBus", "--method", "org.freedesktop.DBus.NameHasOwner", mirror_service], text=True)
        panel["mirrorDisplays"] = True
        save()
        eventually(mirror_running)
        eventually(lambda: secondary in prop("panel", mirror_service))
        # The private compositor has physical shortcuts disabled. Invoke the
        # packaged callback in its JS engine and inspect the mapped surfaces.
        with zipfile.ZipFile(Path(binary).with_name("akpt-launcher.kwinscript")) as package:
            source = package.read("contents/code/main.js").decode()
        for index, name in enumerate([name for _, name in outputs] + [None, None]):
            if name:
                alias = "org.akpt.Launcher.o" + name.encode().hex()
                eventually(lambda: name in prop("panel", alias))
            script = directory / "launcher-test.js"
            invoke = ("toggleLauncher(workspace.screens.find(s => s.name === " + json.dumps(name) + "));"
                      if name else "toggleAtPointer();")
            script.write_text(source + "\n" + invoke + "\n")
            plugin = "akpt-test-" + str(index)
            result = kwin_call("/Scripting", "org.kde.kwin.Scripting.loadScript", str(script), plugin)
            number = int(re.search(r"-?\d+", result).group())
            assert number >= 0, result
            offset = len(messages())
            kwin_call(f"/Scripting/Script{number}", "org.kde.kwin.Script.run")
            if index < 3:
                eventually(lambda: '"akpt-launcher"' in messages()[offset:])
                assert messages()[offset:].count('"akpt-launcher"') == 1
                if name:
                    call("org.akpt.PanelRuntime.openMenu", target=alias)
                    # Wait for the actual launcher surface to retire. Reopening it
                    # mid-slide intentionally reuses the same Wayland object.
                    handle = re.search(r'new id (zwlr_layer_surface_v1#\d+), .*"akpt-launcher"', messages()[offset:])[1]
                    eventually(lambda: handle + ".destroy()" in messages()[offset:])
            else:
                eventually(lambda: ".destroy()" in messages()[offset:])
                assert '"akpt-launcher"' not in messages()[offset:]
            kwin_call("/Scripting", "org.kde.kwin.Scripting.unloadScript", plugin)
        print("KWin shortcut routed to each display individually", flush=True)
        # Check the actual work area on a real client, independently of the layer trace.
        sizes = directory / "maximized.log"
        with sizes.open("wb") as log:
            maximized = subprocess.Popen([Path(binary).with_name("akpt-preview-client"), "-2"], stdout=log)
        processes.append(maximized)

        def work_area(expected):
            eventually(lambda: sizes.read_text().splitlines()[-1:] == [f"1280 {expected}"])
            print("Maximized client", sizes.read_text().splitlines()[-1], panel["visibility"], flush=True)

        work_area(800 - panel["height"] - panel["floatingMargin"])
        panel.update(lengthMode="fill", floatingMargin=0)
        save()
        work_area(800 - panel["height"])
        panel["visibility"] = "overlay"
        save()
        work_area(800)
        panel["visibility"] = "always"
        save()
        work_area(800 - panel["height"])
        panel.update(lengthMode="percent", floatingMargin=8)
        save()
        work_area(800 - panel["height"] - panel["floatingMargin"])
        panel["style"].update(adaptiveFloat=True, glass=True)
        panel["lengthMode"] = "fill"
        save()
        work_area(800 - panel["height"])
        eventually(lambda: "true" in prop("docked"))
        assert "false" in prop("docked", mirror_service)
        maximized.terminate()
        maximized.wait(timeout=4)
        eventually(lambda: "false" in prop("docked"))
        # Check compositor coordinates: the right size alone can still leave
        # a floating layer flush against the left edge with twice the gap on the right.
        script = directory / "floating-gaps.js"
        script.write_text(f"""
            const dock = workspace.windowList().find(w => w.pid === {runtime.pid} && w.dock);
            function reportGaps() {{
                const screen = dock.output.geometry;
                const frame = dock.frameGeometry;
                console.warn("AKPT gaps " + (frame.x - screen.x) + "/" +
                      (screen.x + screen.width - frame.x - frame.width));
            }}
            dock.frameGeometryChanged.connect(reportGaps);
            reportGaps();
        """)
        result = kwin_call("/Scripting", "org.kde.kwin.Scripting.loadScript", str(script), "akpt-gaps")
        number = int(re.search(r"-?\d+", result).group())
        kwin_call(f"/Scripting/Script{number}", "org.kde.kwin.Script.run")
        try:
            eventually(lambda: "AKPT gaps 8/8" in kwin_log.read_text())
            offset = len(messages())
            call("org.akpt.PanelRuntime.openMenu")
            eventually(lambda: '"akpt-launcher"' in messages()[offset:])
            time.sleep(0.45)
            call("org.akpt.PanelRuntime.openMenu")
            time.sleep(0.45)
            changes = [line for line in kwin_log.read_text().splitlines() if "AKPT gaps " in line]
            assert len(changes) == 1, changes
        except RuntimeError:
            print(kwin_log.read_text()[-1200:], flush=True)
            raise
        finally:
            kwin_call("/Scripting", "org.kde.kwin.Scripting.unloadScript", "akpt-gaps")
        print("KWin measured matching 8 px floating margins", flush=True)
        print("Adaptive panel docked on the maximized display and floated again", flush=True)
        tile_offset = len(messages())
        tile = subprocess.Popen([Path(binary).with_name("akpt-preview-client"), "31"])
        processes.append(tile)
        eventually(lambda: "Preview fixture 31" in prop("tasks"))
        script = directory / "tile-window.js"
        script.write_text(f"""
            const client = workspace.windowList().find(w => w.pid === {tile.pid});
            workspace.activeWindow = client;
            workspace.slotWindowQuickTileLeft();
        """)
        result = kwin_call("/Scripting", "org.kde.kwin.Scripting.loadScript", str(script), "akpt-tile")
        number = int(re.search(r"-?\d+", result).group())
        kwin_call(f"/Scripting/Script{number}", "org.kde.kwin.Script.run")
        try:
            eventually(lambda: "true" in prop("docked"))
        except RuntimeError:
            print([line for line in messages()[tile_offset:].splitlines() if ".geometry(" in line][-12:], flush=True)
            raise
        kwin_call("/Scripting", "org.kde.kwin.Scripting.unloadScript", "akpt-tile")
        tile.terminate()
        tile.wait(timeout=4)
        eventually(lambda: "false" in prop("docked"))
        print("Half-screen client docked the panel and released it on exit", flush=True)
        panel["style"].update(adaptiveFloat=False, glass=False)
        panel["lengthMode"] = "percent"
        panel["excludedDisplays"] = [secondary]
        save()
        eventually(lambda: not mirror_running())
        panel["excludedDisplays"] = []
        save()
        eventually(mirror_running)
        panel["mirrorDisplays"] = False
        save()
        eventually(lambda: not mirror_running())
        print("Automatic mirror, exclusion, restoration and cleanup passed", flush=True)
        distributed_offset = len(messages())
        panel.setdefault("style", {"background": "#ed1a1d24", "accent": "", "radius": -1})["distributed"] = True
        for edge, anchor in [("left", 4), ("top", 1), ("right", 8), ("bottom", 2)]:
            offset = len(messages())
            panel["edge"] = edge
            panel["height"] += 1
            save()
            eventually(lambda: f"'{edge}'" in prop("panel"))
            size = (panel["height"], 640) if edge in ("left", "right") else (1024, panel["height"])
            zone = panel["height"]
            for expected in [f".set_anchor({anchor})", f".set_size{size}", f".set_exclusive_zone({zone})"]:
                eventually(lambda: expected in messages()[offset:])
            print("Verified layer requests", edge, size, zone, flush=True)
        offset = len(messages())
        panel["visibility"] = "overlay"
        save()
        eventually(lambda: ".set_exclusive_zone(0)" in messages()[offset:])
        eventually(lambda: "'overlay'" in prop("panel"))
        assert "<false>" in prop("concealed")
        # A real wl_region must cover multiple strips with a gap between
        # them. The compositor continues to receive one panel layer.
        def split_mask():
            regions = {}
            for line in messages()[distributed_offset:].splitlines():
                match = re.search(r"(wl_region#\d+)\.add\((-?\d+), (-?\d+), (\d+), (\d+)\)", line)
                if match:
                    name, x, y, width, height = match.groups()
                    if int(height) == zone:
                        regions.setdefault(name, []).append((int(x), int(x) + int(width)))
                applied = re.search(r"set_input_region\((wl_region#\d+)\)", line)
                if applied:
                    spans = sorted(regions.pop(applied[1], []))
                    if any(a[1] < b[0] for a, b in zip(spans, spans[1:])):
                        return True
            return False
        eventually(split_mask)
        print("Distributed input region leaves horizontal gaps", flush=True)
        print("Floating overlay released the exclusive zone", flush=True)
        panel["visibility"] = "autohide"
        save()
        eventually(lambda: ".set_exclusive_zone(0)" in messages()[offset:])
        eventually(lambda: "<true>" in prop("concealed"))
        eventually(lambda: ".set_size(1024, 3)" in messages()[offset:])
        subprocess.run([Path(binary).with_name("akpt-manager"), "--open-menu", panel["id"]], check=True)
        eventually(lambda: "<false>" in prop("concealed"))
        eventually(lambda: '"akpt-launcher"' in messages()[offset:])
        eventually(lambda: ".set_size(584, 460)" in messages()[offset:])
        eventually(lambda: ".set_keyboard_interactivity(1)" in messages()[offset:])
        subprocess.run([Path(binary).with_name("akpt-manager"), "--open-menu", panel["id"]], check=True)
        eventually(lambda: "<true>" in prop("concealed"))
        print("Conceal, shortcut and popup passed", flush=True)
        call("org.akpt.PanelRuntime.pinApplication", "org.akpt.test.desktop")
        eventually(lambda: "org.akpt.test.desktop" in json.loads(layout.read_text())["panels"][0]["launchers"])
        panel.update(json.loads(layout.read_text())["panels"][0])
        panel["mirrorDisplays"] = True
        save()
        eventually(mirror_running)
        call("org.akpt.PanelRuntime.quit")
        eventually(lambda: not mirror_running())
        panel["mirrorDisplays"] = False
        save()
        assert runtime.wait(timeout=5) == 0, [line for line in messages().splitlines() if "qml:" in line]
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
        assert runtime.wait(timeout=5) == 0, [line for line in messages().splitlines() if "qml:" in line]
        assert "Cannot attach popup of unknown type" not in messages()
        # The autostart entry must not open Studio, create defaults or publish a new draft.
        saved = json.loads((root / "tests/runtime-layout.json").read_text())
        saved["panels"][0].update(display="Virtual-0", id="login-one")
        saved["panels"].append(dict(saved["panels"][0], display="Virtual-1", id="login-two"))
        studio_layout.write_text(json.dumps(saved))
        before_login = studio_layout.read_bytes()
        targets = ["org.akpt.PanelRuntime.p" + hashlib.sha256(p["id"].encode()).hexdigest()[:20]
                   for p in saved["panels"]]
        def login():
            subprocess.run([Path(binary).with_name("akpt-manager"), "--start-saved"], check=True, timeout=5)
        try:
            login()
            for target in targets:
                subprocess.run(["gdbus", "wait", "--session", "--timeout", "5", target], check=True)
            login()
            for item, target in zip(saved["panels"], targets):
                assert item["id"] in prop("panelId", target)
            assert studio_layout.read_bytes() == before_login
            print("Saved panels restored on login twice without rewriting layout", flush=True)

            def owner_pid(name):
                result = subprocess.run(["gdbus", "call", "--session", "--dest", "org.freedesktop.DBus",
                                         "--object-path", "/org/freedesktop/DBus", "--method",
                                         "org.freedesktop.DBus.GetConnectionUnixProcessID", name],
                                        capture_output=True, text=True, timeout=3)
                return int(result.stdout.split()[1].rstrip(",)")) if result.returncode == 0 else None

            first, second = map(owner_pid, targets)
            supervisor = owner_pid("org.akpt.Supervisor")
            assert supervisor and first and second
            assert Path(f"/proc/{first}/exe").resolve() == Path(binary).resolve()
            assert int(Path(f"/proc/{first}/stat").read_text().split(") ")[1].split()[1]) == supervisor
            os.kill(first, 9)
            eventually(lambda: owner_pid(targets[0]) not in (None, first))
            assert owner_pid(targets[1]) == second
            call("org.akpt.PanelRuntime.quit", target=targets[0])
            eventually(lambda: owner_pid(targets[0]) is None)
            time.sleep(2.4)
            assert owner_pid(targets[0]) is None and owner_pid(targets[1]) == second
            assert studio_layout.read_bytes() == before_login
            print("Supervisor replaced only the crashed panel and respected Stop Panel", flush=True)
        finally:
            for target in targets:
                try:
                    call("org.akpt.PanelRuntime.quit", target=target)
                except subprocess.CalledProcessError:
                    pass
        if portal == "real":
            assert "Failed to register with host portal" not in messages()
        elif portal:
            records = directory / "registrations"
            calls = [line.split() for line in (records.read_text() if records.exists() else "").splitlines()
                     if "org.akpt.Panel" in line or "org.akpt.Manager" in line]
            print("Portal registrations", calls, flush=True)
            if portal == "unregistered":
                assert not calls, "An uninstalled build attempted registration"
            else:
                assert {item[1] for item in calls} == {"org.akpt.Panel", "org.akpt.Manager"}
            assert len({item[0] for item in calls}) == len(calls)
        assert "Binding loop detected" not in messages(), [line for line in messages().splitlines() if "Binding loop detected" in line][:3]
        build = Path(binary).parent
        if (build / "cmake_install.cmake").exists() and shutil.which("busctl"):
            eventually(lambda: owner_pid("org.akpt.Supervisor") is None)
            env = dict(os.environ, XDG_DATA_HOME=str(directory / "installed-data"))
            def install(*options):
                subprocess.run([root / "install.sh", "--build-dir", build, *options], check=True,
                               env=env, stdout=subprocess.DEVNULL, timeout=30)
            install("--autostart")
            try:
                manager = Path(env["HOME"]) / ".local/bin/akpt-manager"
                scope = (env["XDG_CONFIG_HOME"] + "\0" + env["WAYLAND_DISPLAY"]).encode()
                studio = "org.akpt.PanelStudio.s" + hashlib.sha256(scope).hexdigest()[:24]
                eventually(lambda: owner_pid(studio) is not None)
                editor = owner_pid(studio)
                assert Path(f"/proc/{editor}/exe").resolve() == manager
                assert not any(map(owner_pid, targets))
                subprocess.run([manager, "--show-studio"], check=True, timeout=6, env=env)
                assert owner_pid(studio) == editor
                os.kill(editor, 15)
                eventually(lambda: owner_pid(studio) is None)
                subprocess.run([manager, "--start-saved"], check=True, timeout=6, env=env)
                eventually(lambda: all(map(owner_pid, targets)))
                assert owner_pid(studio) is None
                print("Autostart opened Studio after install and only saved panels at login", flush=True)
                old = owner_pid(targets[1])
                call("org.akpt.PanelRuntime.quit", target=targets[0])
                eventually(lambda: owner_pid(targets[0]) is None)
                install()
                assert owner_pid(studio) is None
                assert owner_pid(targets[1]) not in (None, old)
                assert owner_pid(targets[0]) is None
                assert studio_layout.read_bytes() == before_login
                print("Live upgrade restored only the running panel on Virtual-1", flush=True)
            finally:
                subprocess.run([root / "uninstall.sh"], check=True, env=env, timeout=15)
        print("Pin, stop, manual restart after forced exit and definition removal passed", flush=True)
    finally:
        if sys.exc_info()[0] and trace.exists():
            print([s[:240] for s in messages().splitlines() if "screencast_stream" in s or "ipeWire" in s or "qml" in s.lower() or "error" in s.lower() or "AKPT " in s][-16:],flush=True)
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
                       QT_QUICK_BACKEND="software", GIO_USE_VFS="local", LANG="C.UTF-8")
            if os.environ.get("AKPT_TEST_PORTAL"):
                env["AKPT_TEST_PORTAL"] = os.environ["AKPT_TEST_PORTAL"]
                env.update(XDG_CURRENT_DESKTOP="KDE", KDE_SESSION_VERSION="6", QT_QPA_PLATFORMTHEME="kde")
            idle = max(0, int(os.environ.get("AKPT_IDLE_SECONDS", 0)))
            if os.getenv("AKPT_PROFILE"):
                env["AKPT_PROFILE"] = "1"
            env["AKPT_IDLE_SECONDS"] = str(idle)
            env["AKPT_TEST_CYCLES"] = str(max(1, min(100, int(os.environ.get("AKPT_TEST_CYCLES", 1)))))
            if os.environ.get("AKPT_SAMPLE_SECONDS"):
                env["AKPT_SAMPLE_SECONDS"] = os.environ["AKPT_SAMPLE_SECONDS"]
            if os.environ.get("AKPT_TEST_LIVE"):
                env["AKPT_TEST_LIVE"] = os.environ["AKPT_TEST_LIVE"]
            if os.environ.get("AKPT_TEST_PREVIEWS"):
                env["AKPT_TEST_PREVIEWS"]=str(Path(os.environ["AKPT_TEST_PREVIEWS"]).resolve())
            started = time.monotonic()
            subprocess.run(["dbus-run-session", "--", sys.executable, __file__, "--isolated", binary],
                           env=env, check=True, timeout=110 + idle + 5 * int(env["AKPT_TEST_CYCLES"]) + 3 * int(env.get("AKPT_SAMPLE_SECONDS", 0)))
            print(f"Virtual session completed in {time.monotonic() - started:.1f} seconds", flush=True)
