#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Exercise both user scripts against a completed build and disposable XDG roots."""
import os
from pathlib import Path
import shutil
import socket
import subprocess
import sys
import tempfile

repo = Path(__file__).resolve().parents[1]
build = Path(sys.argv[1] if len(sys.argv) > 1 else repo / "build").resolve()
# Pass an extracted distribution instead of a build tree to exercise its
# own scripts, without supplying a source directory or a CMake build.
package = build if (build / "usr/bin/akpt-service").is_file() else repo
with tempfile.TemporaryDirectory(prefix="akpt user ") as folder:
    home = Path(folder)
    cfg, data = home / "settings", home / "files"
    env = dict(os.environ, HOME=folder, XDG_CONFIG_HOME=str(cfg), XDG_DATA_HOME=str(data),
               QT_QPA_PLATFORM="offscreen", QT_QUICK_BACKEND="software", DBUS_SESSION_BUS_ADDRESS="disabled:")

    def run(script, *args, success=True):
        cmd = [package / script]
        if script == "install.sh" and package == repo:
            cmd += ["--build-dir", build]
        result = subprocess.run([*cmd, *args], env=env, cwd=home, capture_output=True, text=True)
        assert (result.returncode == 0) == success, (args, result.stdout, result.stderr)

    def put(path, content="test"):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(content)

    def interrupt(mode):
        # Inject failures only into a disposable Python process. Leave the
        # production installer free of test flags and crash hooks.
        fixture = r"""
import errno, os, sys
from pathlib import Path
sys.path.insert(0, sys.argv[1])
import user_install as installer
mode = sys.argv[2]
sys.argv = ["installer", "install", "--autostart", *sys.argv[3:]]
original = installer.replace
def interrupted(path, content, permissions):
    if path == installer.manifest:
        if mode == "kill":
            os._exit(42)
        raise OSError(getattr(errno, mode), mode)
    original(path, content, permissions)
installer.replace = interrupted
installer.main()
"""
        command = [sys.executable, "-c", fixture, str(package / "packaging"), mode]
        if package == repo:
            command += ["--build-dir", build]
        result = subprocess.run(command, cwd=home, env=dict(env, PYTHONDONTWRITEBYTECODE="1"),
                                capture_output=True, text=True)
        if mode == "kill":
            assert result.returncode == 42, result.stderr
        else:
            assert result.returncode != 0 and mode in result.stderr, result.stderr

    manager = home / ".local/bin/akpt-manager"
    supervisor = manager.with_name("akpt-service")
    unit = cfg / "systemd/user/akpt.service"
    entry = data / "applications/org.akpt.Manager.desktop"
    login = cfg / "autostart/org.akpt.StartPanels.desktop"
    unrelated = data / "applications/org.akpt.Shortcut.unrelated.desktop"
    custom = data / "applications/org.akpt.Shortcut.sample.desktop"
    backup = home / "saved"
    put(cfg / "akpt/widgets/sample.json")
    put(cfg / "akpt/layout.json")
    put(cfg / "AKPT/Tray.conf")
    put(data / "akpt/shortcuts/app.desktop")
    put(custom, "X-AKPT-Shortcut=true\n")
    put(unrelated)
    put(cfg / "AKPT/Other.conf")
    (cfg / "akpt/widgets/link").symlink_to(unrelated)
    run("install.sh", "--backup", cfg / "akpt/recursive", success=False)
    journal = home / ".local/lib/akpt/pending-update"
    for error in ["ENOSPC", "EACCES"]:
        interrupt(error)
        assert not manager.exists() and not journal.exists() and not login.exists()
    interrupt("kill")
    assert journal.exists() and manager.exists()
    run("install.sh", "--backup", backup)
    assert not journal.exists()
    notices = home / ".local/share/licenses/akpt/ExternalLicenses.md"
    assert notices.read_bytes() == (repo / "ExternalLicenses.md").read_bytes()
    shortcut = home / ".local/lib/akpt/akpt-launcher.kwinscript"
    icon = data / "icons/hicolor/256x256/apps/org.akpt.Manager.png"
    assert icon.read_bytes() == (repo / "packaging/org.akpt.Manager.png").read_bytes()
    assert shortcut.is_file() and not (data / "kwin/scripts").exists()
    assert not login.exists() and manager.is_file()
    assert shutil.which("akpt-manager", path=str(manager.parent)) == str(manager)
    assert f'Exec="{manager}"' in entry.read_text() and "Panel Studio" in entry.read_text()
    assert os.access(supervisor, os.X_OK) and unit.read_bytes() == (repo / "packaging/akpt.service").read_bytes()
    assert not list(cfg.rglob("*.wants/akpt.service"))
    original = unit.read_bytes()
    put(unit, "user override")
    run("install.sh", success=False)
    assert unit.read_text() == "user override"
    unit.write_bytes(original)
    assert (backup / "data/applications" / custom.name).is_file()
    assert not (backup / "data/applications" / unrelated.name).exists()
    assert (backup / "config/akpt/widgets/link").is_symlink()
    # An unknown operation must never fall through to the uninstall path.
    invalid = subprocess.run([sys.executable, package / "packaging/user_install.py", "typo"],
                             env=env, cwd=home, capture_output=True, text=True)
    assert invalid.returncode != 0 and manager.exists() and "uninstall.sh" in invalid.stderr
    run("install.sh", "--backup", backup, success=False)
    # Opt-in changes only the entry, so emulate an older release with
    # a genuinely different binary and ownership record as well.
    import hashlib
    import json
    record = journal.parent / "user-install.json"
    previous = json.loads(record.read_text())
    shutil.copy2(shutil.which("sleep"), manager)
    previous["bin/akpt-manager"] = hashlib.sha256(manager.read_bytes()).hexdigest()
    record.write_text(json.dumps(previous))
    with subprocess.Popen([manager, "30"], env=env) as active:
        try:
            run("install.sh")
            assert active.poll() is None and manager.read_bytes().startswith(b"\x7fELF")
        finally:
            active.terminate()
    put(manager, "previous binary")
    previous["bin/akpt-manager"] = hashlib.sha256(manager.read_bytes()).hexdigest()
    record.write_text(json.dumps(previous))
    interrupt("ENOSPC")
    assert manager.read_text() == "previous binary" and not login.exists()
    assert json.loads(record.read_text()) == previous
    interrupt("kill")
    assert journal.exists() and login.exists()
    run("install.sh", "--autostart")
    assert not journal.exists() and manager.read_bytes().startswith(b"\x7fELF")
    assert f'Exec="{manager}" --start-saved' in login.read_text()
    if shutil.which("desktop-file-validate"):
        subprocess.run(["desktop-file-validate", login, data / "applications/org.akpt.Manager.desktop", data / "applications/org.akpt.Panel.desktop"],
                       check=True, env=env)
    run("install.sh")
    assert login.exists()
    run("install.sh", "--no-autostart")
    assert not login.exists()
    # Exercise unit reload and stop without contacting the caller's manager.
    control = home / "tools/systemctl"
    put(control, """#!/bin/sh
if [ -e "$HOME/fail-reload" ]; then
    unlink "$HOME/fail-reload"
    exit 1
fi
echo "$*" >> "$HOME/systemctl.calls"
if [ "$2" = show ]; then echo "$XDG_CONFIG_HOME/systemd/user/akpt.service"; fi
""")
    control.chmod(0o700)
    runtime = home / "run"
    (runtime / "systemd").mkdir(parents=True)
    with socket.socket(socket.AF_UNIX) as sock:
        sock.bind(str(runtime / "systemd/private"))
        env.update(PATH=str(control.parent) + ":" + env["PATH"], XDG_RUNTIME_DIR=str(runtime),
                   DBUS_SESSION_BUS_ADDRESS="unix:path=" + str(runtime / "unavailable"))
        put(home / "fail-reload")
        run("install.sh", "--autostart", success=False)
        assert not login.exists() and not journal.exists()
        run("install.sh", "--autostart")
        run("uninstall.sh")
    assert (home / "systemctl.calls").read_text().splitlines() == [
        "--user daemon-reload", "--user daemon-reload", "--user show --property=FragmentPath --value akpt.service",
        "--user stop akpt.service", "--user daemon-reload"]
    assert not notices.exists() and not unit.exists() and not supervisor.exists()
    assert not shortcut.exists() and not icon.exists()
    assert not login.exists() and not manager.exists() and custom.exists()
    assert (cfg / "akpt/layout.json").exists() and (data / "akpt/shortcuts/app.desktop").exists()
    put(login, "external login policy")
    run("install.sh")
    run("install.sh", "--autostart", success=False)
    run("uninstall.sh")
    assert login.read_text() == "external login policy"
    put(manager, "unmanaged")
    run("install.sh", success=False)
    assert manager.read_text() == "unmanaged"
    run("uninstall.sh", "--backup", home / "before removal", "--purge")
    assert not (cfg / "akpt").exists() and not (data / "akpt").exists() and not custom.exists()
    assert not (cfg / "AKPT/Tray.conf").exists() and (cfg / "AKPT/Other.conf").exists()
    assert unrelated.read_text() == "test" and manager.read_text() == "unmanaged"
    assert (backup / "config/AKPT/Tray.conf").read_text() == "test"
    assert (backup / "config/akpt/widgets/sample.json").read_text() == "test"
    assert (backup / "data/akpt/shortcuts/app.desktop").read_text() == "test"
    print("Install, login opt-in/out, upgrade, backup, preservation, purge and unrelated files passed")
