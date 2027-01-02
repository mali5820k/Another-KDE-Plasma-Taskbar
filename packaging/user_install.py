# SPDX-License-Identifier: MIT
"""Manage only the current user's AKPT installation and optional login entry."""
import argparse
import fcntl
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time

root = Path(__file__).resolve().parents[1]
home = Path.home()
prefix = home / ".local"


def xdg(key, default):
    path = Path(os.getenv(key, ""))
    return path if path.is_absolute() else home / default


config = xdg("XDG_CONFIG_HOME", ".config")
data = xdg("XDG_DATA_HOME", ".local/share")
manifest = prefix / "lib/akpt/user-install.json"
login = config / "autostart/org.akpt.StartPanels.desktop"
files = {f"bin/{app}": prefix / "bin" / app for app in ("akpt-cli", "akpt-panel", "akpt-manager", "akpt-service")}
for role in ("Manager", "Panel"):
    entry = f"applications/org.akpt.{role}.desktop"
    files["share/" + entry] = data / entry
icon = "icons/hicolor/256x256/apps/org.akpt.Manager.png"
files["share/" + icon] = data / icon
files["share/licenses/akpt/LICENSE"] = prefix / "share/licenses/akpt/LICENSE"
files["share/licenses/akpt/ExternalLicenses.md"] = prefix / "share/licenses/akpt/ExternalLicenses.md"
files["share/akpt/akpt-launcher.kwinscript"] = manifest.parent / "akpt-launcher.kwinscript"
files["unit"] = config / "systemd/user/akpt.service"
files["login"] = login
files["login-template"] = manifest.parent / "start-panels.desktop.in"


def user_files():
    yield "config/akpt", config / "akpt"
    yield "config/AKPT/Tray.conf", config / "AKPT/Tray.conf"
    yield "data/akpt", data / "akpt"
    for path in (data / "applications").glob("org.akpt.Shortcut.*.desktop"):
        if not path.is_symlink() and path.is_file() and b"X-AKPT-Shortcut=true" in path.read_bytes().splitlines():
            yield "data/applications/" + path.name, path


def backup(destination):
    destination = destination.expanduser().resolve()
    sources = list(user_files())
    if any(destination.is_relative_to(path.resolve()) for _, path in sources):
        sys.exit("Choose a new backup directory outside AKPT data.")
    destination.mkdir(mode=0o700, parents=True, exist_ok=False)
    for relative, path in sources:
        if not path.exists() and not path.is_symlink():
            continue
        target = destination / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        if path.is_dir() and not path.is_symlink():
            shutil.copytree(path, target, symlinks=True)
        else:
            shutil.copy2(path, target, follow_symlinks=False)
    print("Saved settings to", destination, flush=True)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def replace(path, content, mode):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=path.parent) as temp:
        staged = Path(temp) / "new"
        staged.write_bytes(content)
        staged.chmod(mode)
        staged.replace(path)


def desktop_command(executable):
    value = str(executable)
    if any(c in value for c in "\n\r"):
        sys.exit("Unsupported installation path.")
    for char in ('\\', '"', '$', '`'):
        value = value.replace(char, '\\' + char)
    return '"' + value.replace('\\', '\\\\').replace('%', '%%') + '"'


def systemd_available():
    runtime = os.environ.get("XDG_RUNTIME_DIR")
    return (runtime and (Path(runtime) / "systemd/private").is_socket()
            and os.environ.get("DBUS_SESSION_BUS_ADDRESS") != "disabled:" and shutil.which("systemctl"))


def systemctl(*args):
    return subprocess.run(["systemctl", "--user", *args], check=True, timeout=10,
                          text=True, stdout=subprocess.PIPE).stdout.strip()


def installation_files(prefix):
    return {key: (prefix / key).read_bytes() for key in files if key not in ("login", "login-template", "unit")}


# Only these fixed package names and commands may reach sudo. Distribution
# metadata selects a family and never supplies arguments to a privileged tool.
PACKAGES = {
    "fedora": "gcc-c++ cmake make qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qtwayland-devel "
              "layer-shell-qt-devel wayland-devel wayland-protocols-devel",
    "debian": "build-essential cmake qt6-base-dev qt6-declarative-dev qt6-wayland-dev "
              "liblayershellqtinterface-dev libwayland-dev libwayland-bin wayland-protocols "
              "qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-dialogs "
              "qml6-module-qtquick-layouts qml6-module-qtquick-templates qml6-module-qtquick-window "
              "qml6-module-qtqml qml6-module-qtqml-models qml6-module-qtqml-workerscript",
    "arch": "base-devel cmake qt6-base qt6-declarative layer-shell-qt wayland wayland-protocols",
}
INSTALL = {"fedora": ["dnf", "install"], "debian": ["apt", "install"], "arch": ["pacman", "-S", "--needed"]}
QUERY = {"fedora": ["rpm", "-q", "--quiet"], "debian": ["dpkg-query", "-W", "-f=${db:Status-Status}"],
         "arch": ["pacman", "-Q"]}
RELEASES = (Path("/etc/os-release"), Path("/usr/lib/os-release"))


def distribution(releases=RELEASES):
    info = {}
    for path in releases:
        try:
            lines = path.read_text(errors="replace").splitlines()
        except OSError:
            continue
        for line in lines:
            key, _, value = line.partition("=")
            if key in ("ID", "ID_LIKE"):
                info[key] = value.strip().strip("\"'").lower()
        break
    aliases = {"nobara": "fedora", "ubuntu": "debian", "cachyos": "arch"}
    name = info.get("ID", "")
    for distro in [name, *info.get("ID_LIKE", "").split()]:
        family = aliases.get(distro, distro)
        if family in PACKAGES or family == "nixos":
            return name or distro, family
    return name, None


def build_requirements(releases=RELEASES):
    name, family = distribution(releases)
    message = ("Source builds need CMake 3.22+, a C++23 compiler, Make or Ninja, Qt 6.8+ "
               "(Core, Gui, Quick, QML, D-Bus, Network), LayerShellQt 6 development files, "
               "Wayland client headers, wayland-scanner and wayland-protocols.")
    if family == "nixos":
        return message + ("\nNix development shell inputs: gcc cmake gnumake qt6.qtbase qt6.qtdeclarative "
                          "qt6.qtwayland kdePackages.layer-shell-qt wayland wayland-protocols")
    if family in PACKAGES:
        return message + f"\nSuggested packages for {name} (check your release):\n  {' '.join(INSTALL[family])} {PACKAGES[family]}"
    return message


def missing_packages(family):
    missing = []
    for package in PACKAGES[family].split():
        result = subprocess.run([*QUERY[family], package], capture_output=True, text=True)
        if result.returncode not in (0, 1):
            raise SystemExit(f"Could not check {package}: {result.stderr.strip()}")
        # dpkg can retain a record after the package itself is removed.
        if result.returncode or (family == "debian" and result.stdout.strip() != "installed"):
            missing.append(package)
    return missing


def check_build_dependencies():
    name, family = distribution()
    if family not in PACKAGES:
        print(build_requirements(), flush=True)
        return
    print(f"Checking source build packages for {name}…", flush=True)
    missing = missing_packages(family)
    if not missing:
        return

    command = ["sudo", *INSTALL[family], *missing]
    print("Missing packages:", ", ".join(missing))
    print("  " + " ".join(command), flush=True)
    if not sys.stdin.isatty() or not all(shutil.which(tool) for tool in ("sudo", command[1])):
        sys.exit("Install the missing packages manually, then rerun ./install.sh. "
                 "For a custom SDK, use --skip-dependency-check.")
    try:
        answer = input("Install these packages and continue building AKPT? [y/N] ")
    except (EOFError, KeyboardInterrupt):
        answer = ""
    if answer.strip().lower() not in ("y", "yes"):
        sys.exit("Installation cancelled before building. For a custom SDK, use --skip-dependency-check.")
    subprocess.run(command, check=True)
    remaining = missing_packages(family)
    if remaining:
        sys.exit("Build stopped. Still missing: " + ", ".join(remaining))


def completed_build():
    # Limit automatic discovery to standard locations in this checkout.
    # Custom paths and diagnostic builds require an explicit --build-dir.
    inputs = [root / "CMakeLists.txt", root / "packaging/org.akpt.Manager.png"]
    for folder in ("src", "qml", "packaging/kwin-launcher"):
        inputs.extend(p for p in (root / folder).rglob("*") if p.is_file())
    latest = max(p.stat().st_mtime_ns for p in inputs)
    for folder in ("build/user-install", "build", "build/release", "build/dev"):
        build = root / folder
        cache = build / "CMakeCache.txt"
        if not cache.is_file() or not (build / "cmake_install.cmake").is_file():
            continue
        config = {}
        for line in cache.read_text(errors="replace").splitlines():
            key, _, value = line.partition("=")
            config[key.partition(":")[0]] = value
        if (config.get("CMAKE_PROJECT_NAME") != "AKPT"
                or config.get("CMAKE_HOME_DIRECTORY") != str(root)
                or config.get("CMAKE_CACHEFILE_DIR") != str(build)
                or config.get("CMAKE_INSTALL_BINDIR") != "bin"
                or (config.get("CMAKE_INSTALL_DATADIR") or config.get("CMAKE_INSTALL_DATAROOTDIR")) != "share"
                or config.get("AKPT_BUILD_PANEL") != "ON" or config.get("AKPT_BUILD_GUI") != "ON"
                or any(not config.get(k) or config[k].endswith("-NOTFOUND")
                       for k in ("WAYLAND_SCANNER", "ACTIVATION_XML"))
                or any("-fsanitize" in v for k, v in config.items() if k.startswith("CMAKE_CXX_FLAGS"))):
            continue
        programs = [build / Path(key).name for key in files if key.startswith("bin/")]
        if any(not p.is_file() or not p.stat().st_size or not os.access(p, os.X_OK) for p in programs):
            continue
        shortcut = build / "akpt-launcher.kwinscript"
        if not shortcut.is_file() or not shortcut.stat().st_size:
            continue
        stamp = build / "akpt-install-ready.stamp"
        # Older builds lack a stamp. Only trust them if every binary is current.
        completed = stamp.stat().st_mtime_ns if stamp.is_file() else min(p.stat().st_mtime_ns for p in programs)
        if config.get("AKPT_BUILD_TESTS") == "ON":
            test_files = [root / "tests/StudioFlow.qml", root / "tests/PanelFlow.qml"]
            completed_inputs = max([latest] + [p.stat().st_mtime_ns for p in test_files if p.is_file()])
        else:
            completed_inputs = latest
        if completed >= completed_inputs:
            return build
        print(f"Skipping outdated build: {build}", flush=True)
    return None


def stage_files(args):
    if not args.build_dir and not (root / "CMakeLists.txt").exists():
        return installation_files(root / "usr")
    build = args.build_dir or (None if args.from_source else completed_build())
    if build:
        print(f"Using existing AKPT build: {build}", flush=True)
    else:
        build = root / "build/user-install"
        if not args.skip_dependency_check:
            check_build_dependencies()
        print("Building AKPT from source.", flush=True)
        subprocess.run(["cmake", "-S", root, "-B", build, "-DCMAKE_BUILD_TYPE=Release",
                        "-DAKPT_REQUIRE_GUI=ON", "-DAKPT_REQUIRE_PANEL=ON", "-DAKPT_BUILD_TESTS=OFF",
                        "-DCMAKE_INSTALL_BINDIR=bin", "-DCMAKE_INSTALL_DATADIR=share"], check=True)
        subprocess.run(["cmake", "--build", build, "--parallel", os.getenv("JOBS", "4")], check=True)
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run(["cmake", "--install", build, "--prefix", tmp], check=True,
                       env={k: v for k, v in os.environ.items() if k != "DESTDIR"})
        return installation_files(Path(tmp))


journal = manifest.parent / "pending-update"
destinations = {**files, "manifest": manifest}


def fingerprint(path):
    if path.is_symlink() or (path.exists() and not path.is_file()):
        sys.exit(f"Expected a regular file at {path}")
    return digest(path) if path.exists() else None


def discard_journal():
    # Renaming is the commit point. A crash while removing backups must
    # never leave a partially deleted journal that looks recoverable.
    with tempfile.TemporaryDirectory(dir=manifest.parent) as temp:
        journal.rename(Path(temp) / "finished")


def recover():
    if not journal.exists():
        return
    if journal.is_symlink():
        sys.exit("Refusing a linked recovery directory.")
    entries = json.loads((journal / "changes.json").read_text())
    for index, (key, target, before, after) in enumerate(entries):
        path = destinations.get(key)
        if path is None or str(path) != target:
            sys.exit("Restore the original HOME and XDG paths before retrying the update.")
        current = fingerprint(path)
        if current == before:
            continue
        if current != after:
            sys.exit(f"File changed after interruption. Preserve it before recovery: {path}")
        if before is None:
            path.unlink()
        else:
            copy = journal / str(index)
            if fingerprint(copy) != before:
                sys.exit(f"Invalid rollback copy for {path}")
            if copy.stat().st_dev == path.parent.stat().st_dev:
                copy.replace(path)
            else:
                replace(path, copy.read_bytes(), copy.stat().st_mode & 0o777)
    if systemd_available():
        systemctl("daemon-reload")
    discard_journal()
    print("Rolled back the interrupted AKPT update.")


def commit(changes, reload_unit):
    # Save all original files before changing the first destination. A
    # hard link to a replaced inode costs no additional executable space.
    entries = []
    with tempfile.TemporaryDirectory(dir=manifest.parent) as temp:
        stage = Path(temp) / "originals"
        stage.mkdir()
        for key, content in changes.items():
            path = destinations[key]
            before = fingerprint(path)
            after = hashlib.sha256(content).hexdigest() if content is not None else None
            if before == after:
                continue
            if before is not None:
                copy = stage / str(len(entries))
                try:
                    os.link(path, copy)
                except OSError:
                    shutil.copy2(path, copy)
            entries.append((key, str(path), before, after))
        (stage / "changes.json").write_text(json.dumps(entries))
        stage.rename(journal)
    try:
        for key, target, before, _ in entries:
            path = Path(target)
            if fingerprint(path) != before:
                sys.exit(f"Installation changed during update: {path}")
            if changes[key] is None:
                path.unlink()
            else:
                mode = 0o600 if key == "manifest" else 0o755 if key.startswith("bin/") else 0o644
                replace(path, changes[key], mode)
        if reload_unit:
            systemctl("daemon-reload")
    except BaseException:
        recover()
        raise
    discard_journal()


supervisor = "org.akpt.Supervisor"


def bus_call(destination, path, interface, method, *args):
    result = subprocess.check_output(
        ["busctl", "--user", "--json=short", "--auto-start=no", "--", "call",
         destination, path, interface, method, *args], text=True, timeout=5)
    return json.loads(result)["data"][0]


def bus_query(method, name):
    return bus_call("org.freedesktop.DBus", "/org/freedesktop/DBus",
                    "org.freedesktop.DBus", method, "s", name)


def installed_owner():
    # Pin calls to a unique bus owner. A checkout or another installation
    # may also use the session-wide supervisor name.
    owner = bus_query("GetNameOwner", supervisor)
    pid = bus_query("GetConnectionUnixProcessID", owner)
    if not Path(f"/proc/{pid}/exe").samefile(files["bin/akpt-service"]):
        sys.exit("Another AKPT installation owns the supervisor. No taskbars were changed.")
    return owner, pid


def wait_for(condition, message):
    deadline = time.monotonic() + 7
    while not condition():
        if time.monotonic() >= deadline:
            sys.exit(message)
        time.sleep(.05)


def resume_panels(ids, managed):
    if not ids:
        return
    if managed:
        systemctl("start", "akpt.service")
    else:
        subprocess.Popen([files["bin/akpt-service"]], start_new_session=True,
                         stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    wait_for(lambda: bus_query("NameHasOwner", supervisor), "Could not restart the AKPT supervisor.")
    owner, _ = installed_owner()
    layout = str(config / "akpt/layout.json")
    failed = [key for key in ids if not bus_call(owner, "/Supervisor", supervisor, "start", "ss", key, layout)]
    if failed:
        sys.exit("Could not restart taskbars: " + ", ".join(failed))
    def ready(key):
        suffix = hashlib.sha256(key.encode()).hexdigest()[:20]
        return bus_query("NameHasOwner", "org.akpt.PanelRuntime.p" + suffix)
    wait_for(lambda: all(ready(key) for key in ids), "Taskbars did not finish starting. Check Panel Studio.")
    print(f"Restarted {len(ids)} taskbar(s).")


def upgrade(changes, owned):
    reload_unit = systemd_available()
    # Leave Studio drafts and short-lived CLI commands alone. Atomic file
    # replacement lets existing processes finish with their original binary.
    active = {}
    if owned:
        paths = {files[key].resolve() for key in owned if key.startswith("bin/")}
        for process in Path("/proc").glob("[0-9]*/exe"):
            try:
                path = Path(os.readlink(process))
            except OSError:
                continue
            if path in paths:
                active[int(process.parent.name)] = path.name
    if "akpt-manager" in active.values():
        print("Studio will stay open. Reopen it to use the updated editor.")
    if "akpt-service" not in active.values():
        if "akpt-panel" in active.values():
            sys.exit("Close standalone AKPT panels before updating. No supervisor is managing them.")
        return commit(changes, reload_unit)
    if not shutil.which("busctl"):
        sys.exit("Live upgrades need busctl. Install it or stop the taskbars before updating.")
    owner, pid = installed_owner()
    states = bus_call(owner, "/Supervisor", supervisor, "panelStates")
    ids = [key for key, value in states.items() if value["data"] in ("Starting", "Running", "Recovering")]
    managed = reload_unit and systemctl("show", "--property=MainPID", "--value", "akpt.service") == str(pid)
    print(f"Pausing {len(ids)} taskbar(s) for the update…", flush=True)
    if managed:
        systemctl("stop", "akpt.service")
    else:
        subprocess.run([files["bin/akpt-service"], "--stop"], check=True, timeout=8)
    try:
        wait_for(lambda: not any(Path(f"/proc/{p}/exe").exists() for p, name in active.items()
                                 if name in ("akpt-service", "akpt-panel")),
                 "The previous AKPT processes have not stopped.")
        commit(changes, reload_unit)
    finally:
        # commit restores the old binaries on failure. Resume those too.
        resume_panels(ids, managed)


def configure_start_menu(choice, removing=False):
    """Remember an explicit opt-out and undo only installer-managed shortcuts."""
    record = config / "akpt/installer-meta"
    disabled = config / "akpt/no-start-menu-rebind"
    if not removing:
        if choice is False:
            replace(disabled, b"", 0o600)
        elif choice is True:
            disabled.unlink(missing_ok=True)
    restore = removing or disabled.exists()
    if restore != record.exists():
        return
    if not os.getenv("WAYLAND_DISPLAY") or os.getenv("QT_QPA_PLATFORM") in ("offscreen", "minimal"):
        if restore:
            sys.exit("Run this command in your Plasma session to restore the previous Windows key shortcut.")
        print("No Wayland session. Set the Windows key later in Panel Studio.")
        return
    manager = files["bin/akpt-manager"]
    try:
        subprocess.run([manager, "--restore-meta" if restore else "--install-meta"], check=True, timeout=35)
    except (OSError, subprocess.SubprocessError) as error:
        if restore:
            sys.exit(f"Could not restore the Windows key. Retry in Plasma before removing AKPT. {error}")
        print("Automatic Windows key setup skipped. Use Start menu → Layout in Panel Studio.", file=sys.stderr)
        return
    print("Released the installer’s Windows key binding." if restore else
          "Windows key opens the AKPT Start menu. Undo with ./install.sh --no-start-menu-rebind.")


def install(args, owned):
    sources = stage_files(args)
    sources["unit"] = (root / "packaging/akpt.service").read_bytes()
    for key, content in list(sources.items()):
        if key.endswith(".desktop"):
            app = "akpt-manager" if "Manager" in key else "akpt-panel"
            command = desktop_command(files["bin/" + app])
            sources[key] = content.replace(("Exec=" + app).encode(), ("Exec=" + command).encode())
    command = desktop_command(files["bin/akpt-manager"])
    sources["login-template"] = ("[Desktop Entry]\nType=Application\nName=Another KDE Plasma Taskbar panels\n"
                            f"Exec={command} --start-saved\nOnlyShowIn=KDE;\nTerminal=false\n").encode()
    if args.autostart or (args.autostart is None and "login" in owned and login.exists()):
        sources["login"] = sources["login-template"]
    # Verify the entire installation before replacing anything. A modified
    # desktop entry must also prevent an upgrade of the binaries it points to.
    for key in set(sources) | set(owned):
        path = files[key]
        if path.is_symlink() or (path.exists() and digest(path) != owned.get(key)):
            sys.exit(f"Refusing to overwrite an unmanaged or modified file: {path}")
    hashes = {key: hashlib.sha256(value).hexdigest() for key, value in sources.items()}
    if "login" in owned or (not login.exists() and not login.is_symlink()):
        hashes["login"] = hashes["login-template"]
    changes = dict(sources)
    if "login" in owned and "login" not in sources:
        changes["login"] = None
    changes["manifest"] = json.dumps(hashes, indent=2).encode()
    upgrade(changes, owned)
    print("Installed", files["bin/akpt-manager"])
    if shutil.which("akpt-manager") != str(files["bin/akpt-manager"]):
        print("For the akpt-manager command, put ~/.local/bin first on PATH.")
    print("You can also open Another KDE Plasma Taskbar from the application launcher.")
    print("Login startup:", "enabled" if "login" in sources else "disabled")
    configure_start_menu(args.start_menu_rebind)
    # Only an explicit opt-in opens Studio now. The login entry always
    # restores saved panels without opening an editor or applying a draft.
    if args.autostart:
        manager = files["bin/akpt-manager"]
        if not os.getenv("WAYLAND_DISPLAY") or os.getenv("QT_QPA_PLATFORM") in ("offscreen", "minimal"):
            print(f"No graphical Wayland session detected. Open {manager} on your desktop.")
            return
        try:
            subprocess.Popen([manager, "--show-studio"], start_new_session=True,
                             stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        except OSError as error:
            print(f"Installation succeeded. Could not open {manager}: {error}", file=sys.stderr)
            return
        print("Opening Panel Studio. Choose Apply and Start to save your first taskbar.")
        print("Future sign-ins will start only your saved taskbars.")
    else:
        print("Open Panel Studio and choose Apply and Start to save your first taskbar.")


def uninstall(args, owned):
    if (config / "akpt/installer-meta").exists():
        manager = files["bin/akpt-manager"]
        if manager.is_symlink() or not manager.is_file() or digest(manager) != owned.get("bin/akpt-manager"):
            sys.exit("Restore the installed manager before removing the automatic Windows key binding.")
        configure_start_menu(None, removing=True)
    unit = files["unit"]
    managed = ("unit" in owned and unit.is_file() and not unit.is_symlink()
               and digest(unit) == owned["unit"] and systemd_available())
    if managed and systemctl("show", "--property=FragmentPath", "--value", unit.name) == str(unit):
        systemctl("stop", unit.name)
    # The XDG fallback can also be active without a systemd user manager.
    service = files["bin/akpt-service"]
    if ("bin/akpt-service" in owned and service.is_file() and not service.is_symlink()
            and digest(service) == owned["bin/akpt-service"]):
        subprocess.run([service, "--stop"], check=True, timeout=8)
    changes = {}
    for key in list(owned):
        path = files[key]
        if path.is_symlink() or (path.exists() and digest(path) != owned[key]):
            print("Leaving modified file:", path)
            continue
        changes[key] = None
        del owned[key]
    changes["manifest"] = json.dumps(owned).encode() if owned else None
    commit(changes, managed)
    if args.purge:
        for _, path in list(user_files()):
            if path.is_dir() and not path.is_symlink():
                shutil.rmtree(path)
            else:
                path.unlink(missing_ok=True)
        print("Removed AKPT settings, widgets and custom shortcuts.")
    else:
        print("Kept AKPT settings, widgets and custom shortcuts.")
    if owned:
        sys.exit("Some files were modified. Review the paths above.")


def main():
    if len(sys.argv) < 2 or sys.argv[1] not in ("install", "uninstall"):
        sys.exit("Use install.sh or uninstall.sh to manage AKPT.")
    installing = sys.argv[1] == "install"
    parser = argparse.ArgumentParser(prog="./" + sys.argv[1] + ".sh", allow_abbrev=False)
    parser.add_argument("--backup", type=Path, metavar="NEW_DIRECTORY", help="copy saved data before changes")
    if installing:
        parser.add_argument("--autostart", action=argparse.BooleanOptionalAction, default=None,
                            help="open Studio now and start only saved taskbars at KDE login (default: keep current choice)")
        parser.add_argument("--start-menu-rebind", action=argparse.BooleanOptionalAction, default=None,
                            help="assign Meta to AKPT by default, or use --no-start-menu-rebind to undo and opt out")
        selection = parser.add_mutually_exclusive_group()
        selection.add_argument("--build-dir", type=Path, help="choose a completed CMake build explicitly")
        if (root / "CMakeLists.txt").exists():
            selection.add_argument("--from-source", action="store_true",
                                   help="build in build/user-install instead of detecting a completed build")
            parser.add_argument("--skip-dependency-check", action="store_true",
                                help="use a custom toolchain without checking distribution packages")
            parser.add_argument("--build-deps", action="store_true",
                                help="show source build requirements and exit")
    else:
        parser.add_argument("--purge", action="store_true", help="also erase AKPT data and custom shortcuts")
    args = parser.parse_args(sys.argv[2:])
    if getattr(args, "build_deps", False):
        print(build_requirements())
        return
    if os.geteuid() == 0:
        sys.exit("Run this per-user installer without sudo.")
    if manifest.is_symlink():
        sys.exit("Refusing a symbolic link for the installation manifest.")
    manifest.parent.mkdir(parents=True, exist_ok=True)
    lock = os.open(manifest.parent, os.O_RDONLY | os.O_DIRECTORY)
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        sys.exit("Another installation is running.")
    recover()
    owned = json.loads(manifest.read_text()) if manifest.exists() else {}
    if not isinstance(owned, dict) or set(owned) - files.keys():
        sys.exit("Invalid AKPT installation manifest.")
    if args.backup:
        backup(args.backup)
    (install if installing else uninstall)(args, owned)


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as exc:
        sys.exit(f"{exc.cmd[0]} failed (exit {exc.returncode}). See the error above.")
    except (OSError, ValueError, subprocess.SubprocessError, shutil.Error) as exc:
        sys.exit(str(exc))
