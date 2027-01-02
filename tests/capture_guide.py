#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Capture Studio's built-in sample layouts in an isolated home."""
import os
import shutil
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
studio = (Path(sys.argv[1]) if len(sys.argv) > 1 else root / "build/akpt-manager").resolve()
output = Path(os.getenv("AKPT_GUIDE_OUTPUT", root / "docs/images")).resolve()
output.mkdir(exist_ok=True, parents=True)
scenes = {
    "studio": ["--clock-preview"],
    "first-run": [],
    "relocate": ["--relocate-appimage", "org.akpt.Shortcut.portable.desktop"],
    "shortcut": ["--add-shortcut"],
    "tasks": ["--tasks-preview"],
    "task-hover": ["--tasks-preview", "--hover-preview"],
    "header": ["--menu-preview", "--header-preview"],
    "menu": ["--menu-preview", "--grid-preview"],
    "classic-duo": ["--menu-preview", "--starter=4"],
    "tile-board": ["--menu-preview", "--starter=5"],
    "centered-pins": ["--menu-preview", "--starter=6"],
}
with tempfile.TemporaryDirectory(prefix="akpt-guide-") as home:
    env = dict(PATH=os.environ["PATH"], HOME=home, XDG_CONFIG_HOME=home + "/config",
               XDG_DATA_HOME=home + "/data", XDG_CACHE_HOME=home + "/cache",
               XDG_RUNTIME_DIR=home, QT_QPA_PLATFORM="offscreen", QT_QUICK_BACKEND="software",
               DBUS_SESSION_BUS_ADDRESS="disabled:", LANG="C.UTF-8")
    # Keep local applications and account data out of published captures.
    env["XDG_DATA_DIRS"] = home + "/data"
    data = Path(env["XDG_DATA_HOME"])
    apps = data / "applications"
    apps.mkdir(parents=True)
    (data / "icons").symlink_to("/usr/share/icons", target_is_directory=True)
    keys = dict(Files="org.kde.dolphin", Web="org.mozilla.firefox", Editor="org.kde.kate",
                Calculator="org.kde.kcalc", Terminal="org.kde.konsole", Images="org.kde.gwenview", Music="org.kde.elisa")
    for name, icon in [("Calculator", "accessories-calculator"), ("Calendar", "x-office-calendar"),
                       ("Editor", "accessories-text-editor"), ("Files", "system-file-manager"),
                       ("Images", "image-x-generic"), ("Music", "audio-x-generic"),
                       ("Settings", "preferences-system"), ("Terminal", "utilities-terminal"),
                       ("Web", "internet-web-browser")]:
        key = keys.get(name, f"sample-{name}")
        (apps / f"{key}.desktop").write_text(
            f"[Desktop Entry]\nType=Application\nName={name}\nIcon={icon}\nExec=false\n")
    shutil.copyfile(root / "examples/counter.akptwidget", Path(home) / "counter.akptwidget")
    shortcuts = data / "akpt/shortcuts"
    shortcuts.mkdir(parents=True, exist_ok=True)
    (shortcuts / "org.akpt.Shortcut.portable.desktop").write_text(
        '[Desktop Entry]\nType=Application\nName=Portable editor\nIcon=accessories-text-editor\n'
        'Exec="/missing/Portable Editor.AppImage"\nX-AKPT-Shortcut=true\n')
    themes = root / "examples/themes"
    themes.mkdir(exist_ok=True)
    layouts = root / "examples/layouts"
    for key in ("start-icon", "record-key", "save-key", "extensions", "reuse", "style", "behavior", "presets", "tray", "banners", "new-panel", "clone", "package",
                "library", "widget", "actions"):
        scenes[key] = []
    for key in sorted(layouts.glob("*.json")):
        scenes[key.stem] = []
    scenes.update({"alternate": [], "companion": []})
    if not sys.argv[2:] or "status" in sys.argv[2:]:
        subprocess.run(["qml-qt6", root / "tests/GuideStatus.qml"], cwd=home,
                       env=dict(env, QT_QUICK_CONTROLS_STYLE="Basic"), check=True, timeout=10)
        for key in ("network", "power", "sound"):
            shutil.copyfile(Path(home) / f"{key}.png", output / f"{key}.png")
    if not sys.argv[2:] or "dock" in sys.argv[2:]:
        for key in ("dock-rest", "dock-hover"):
            flags = {"AKPT_GUIDE_HOVER":"1"} if key == "dock-hover" else {"AKPT_CAPTURE":str(output / "dock-rest.png")}
            subprocess.run([studio.with_name("akpt-panel"), "--preview-window", "--check-render",
                            "--layout", layouts / "dock.json", "--panel-id", "dock", "--exit-after-ms", "900"],
                           env=dict(env, **flags),
                           cwd=home, check=True, timeout=10)
        shutil.copyfile(Path(home) / "dock-hover.png", output / "dock-hover.png")
    for name, flags in scenes.items():
        if sys.argv[2:] and name not in sys.argv[2:]:
            continue
        print(name, flush=True)
        config = Path(home) / name / "akpt"
        source = "shared" if name == "companion" else name
        if name == "alternate":
            source = "everyday"
            (config / "themes").mkdir(parents=True)
            shutil.copyfile(themes / "labels.json", config / "themes/alternate.json")
        layout = layouts / (source + ".json")
        if layout.exists():
            (config / "presets").mkdir(parents=True)
            shutil.copyfile(layout, config / "presets/Guide.json")
        if "--menu-preview" in flags or name == "studio":
            config.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(layouts / "labels.json" if name == "classic-duo" else layouts / "everyday.json",
                            config / "layout.json")
        if name == "banners":
            config.parent.mkdir(exist_ok=True)
            (config.parent / "plasmanotifyrc").write_text("[Notifications]\nPopupPosition=TopLeft\n")
        if name == "extensions":
            (config / "providers").mkdir(parents=True)
            shutil.copyfile(root / "sdk/provider-example/example.json", config / "providers/example.json")
        capture = Path(home) / (name + ".png")
        subprocess.run([studio, "--smoke-test", "--wide", "--guide-scene", name, *flags], cwd=home,
                       env=dict(env, XDG_CONFIG_HOME=str(config.parent), AKPT_CAPTURE=str(capture)),
                       check=True, timeout=15)
        if layout.exists() and name == source:
            for theme in (config / "themes").glob("*.json"):
                shutil.copyfile(theme, themes / theme.name)
            if not (config / "themes" / (name + ".json")).exists():
                raise RuntimeError("Use a test-enabled build to export " + name)
        # Capture the relevant portion of the 1480 x 930 Studio workspace.
        # No overlays or compositing. Keep full frames where selection spans panes.
        crops = {
            "everyday": "798x175+302+535", "islands": "798x118+302+592",
            "labels": "798x108+302+602", "minimal": "798x105+302+605",
            "monitor": "798x110+302+260", "vertical": "200x449+302+260",
            "companion": "798x118+302+260", "alternate": "798x108+302+602",
            "classic-duo": "570x594+416+210", "tile-board": "716x584+343+215",
            "centered-pins": "650x532+376+241",
            "clone": "448x355+516+288", "new-panel": "394x186+543+372",
            "shortcut": "592x710+444+110", "actions": "365x570+1115+114",
            "banners": "365x706+1115+114", "task-hover": "365x750+1115+114",
            "tray": "365x614+1115+114", "style": "365x760+1115+114",
            "behavior": "365x200+1115+114", "presets": "365x308+1115+114",
            "start-icon": "365x418+1115+114",
            "record-key": "365x336+1115+114", "save-key": "365x336+1115+114", "reuse": "365x585+1115+114",
            "package": "610x302+435+314", "library": "644x594+418+168",
            "extensions": "644x594+418+168"
        }
        if name in crops:
            subprocess.run(["magick", capture, "-crop", crops[name], "+repage", "-strip",
                            output / capture.name], check=True)
        elif name not in ("dock", "shared"):
            shutil.copyfile(capture, output / capture.name)
