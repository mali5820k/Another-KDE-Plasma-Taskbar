#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Exercise automatic installation choices without touching the user's files."""
from contextlib import ExitStack, redirect_stdout
from io import StringIO
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch
import os
import subprocess
import sys
import tempfile
import unittest

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "packaging"))
import user_install as installer

with tempfile.TemporaryDirectory() as folder:
    root = installer.root = Path(folder)
    release = root / "os-release"
    for name, package in (("fedora", "layer-shell-qt-devel"), ("nobara", "dnf install"),
                          ("ubuntu", "liblayershellqtinterface-dev"), ("debian", "apt install"),
                          ("arch", "pacman"), ("cachyos", "qt6-declarative"),
                          ("nixos", "kdePackages.layer-shell-qt")):
        release.write_text(f'ID="{name}"\n')
        assert package in installer.build_requirements([release])
    release.write_text('ID=custom\nID_LIKE="other arch"\n')
    assert "pacman" in installer.build_requirements([root / "missing", release])
    assert "Suggested packages" not in installer.build_requirements([])

    build = root / "build"
    build.mkdir()
    (root / "CMakeLists.txt").touch()
    (root / "packaging").mkdir()
    (root / "packaging/org.akpt.Manager.png").touch()
    (build / "cmake_install.cmake").touch()
    cache = build / "CMakeCache.txt"
    settings = f"""CMAKE_PROJECT_NAME:STATIC=AKPT
CMAKE_HOME_DIRECTORY:INTERNAL={root}
CMAKE_CACHEFILE_DIR:INTERNAL={build}
CMAKE_INSTALL_BINDIR:PATH=bin
CMAKE_INSTALL_DATADIR:PATH=
CMAKE_INSTALL_DATAROOTDIR:PATH=share
AKPT_BUILD_PANEL:BOOL=ON
AKPT_BUILD_GUI:BOOL=ON
WAYLAND_SCANNER:FILEPATH=/usr/bin/wayland-scanner
ACTIVATION_XML:FILEPATH=/usr/share/xdg-activation-v1.xml
"""
    cache.write_text(settings)
    for name in ("manager", "panel", "cli", "service"):
        program = build / ("akpt-" + name)
        program.write_bytes(b"test")
        program.chmod(0o755)
    assert installer.completed_build() is None
    (build / "akpt-launcher.kwinscript").write_bytes(b"test")
    assert installer.completed_build() == build
    for invalid in (settings.replace(str(root), "/elsewhere"),
                    settings.replace("bin", "/usr/bin"), settings.replace("ON", "OFF"),
                    settings + "CMAKE_CXX_FLAGS:STRING=-fsanitize=address\n"):
        cache.write_text(invalid)
        assert installer.completed_build() is None
    cache.write_text(settings)
    os.utime(program, (1, 1))
    assert installer.completed_build() is None
    stamp = build / "akpt-install-ready.stamp"
    stamp.touch()
    assert installer.completed_build() == build
    (root / "qml").mkdir()
    edit = root / "qml/Panel.qml"
    edit.touch()
    future = stamp.stat().st_mtime + 10
    os.utime(edit, (future, future))
    assert installer.completed_build() is None
    print("Installer build selection and distribution hints passed")


# Simulate all package managers. Even an unexpected install attempt must
# stay inside the mock rather than invoking a real privilege prompt.
class ShortcutSetup(unittest.TestCase):
    def test_install_upgrade_restore_and_opt_in(self):
        with tempfile.TemporaryDirectory() as folder, patch.object(installer, "config", Path(folder)), \
                patch.dict(os.environ, WAYLAND_DISPLAY="test", QT_QPA_PLATFORM="wayland"), \
                patch.object(subprocess, "run") as run, redirect_stdout(StringIO()):
            record = Path(folder) / "akpt/installer-meta"
            setup = installer.configure_start_menu
            setup(False)
            setup(None)
            run.assert_not_called()
            setup(True)
            self.assertEqual(run.call_args.args[0][-1], "--install-meta")
            record.write_text("plasma")
            setup(None)
            run.assert_called_once()
            setup(False)
            self.assertEqual(run.call_args.args[0][-1], "--restore-meta")
            record.unlink()
            setup(None)
            self.assertEqual(run.call_count, 2)
            setup(True)
            record.write_text("free")
            setup(None, removing=True)
            self.assertEqual(run.call_args.args[0][-1], "--restore-meta")


class DependencyChecks(unittest.TestCase):
    def setUp(self):
        stack = ExitStack()
        self.addCleanup(stack.close)
        self.root = Path(stack.enter_context(tempfile.TemporaryDirectory()))
        (self.root / "CMakeLists.txt").touch()
        self.args = SimpleNamespace(build_dir=None, from_source=True, skip_dependency_check=False)
        self.missing = {"cmake"}
        self.installs = []
        self.calls = []
        stack.enter_context(patch.object(installer, "root", self.root))
        stack.enter_context(patch.object(installer, "distribution", return_value=("nobara", "fedora")))
        stack.enter_context(patch.object(subprocess, "run", side_effect=self.run_command))
        stack.enter_context(patch.object(installer.shutil, "which", return_value="/mock"))
        stack.enter_context(patch.object(sys, "stdin", StringIO()))
        stack.enter_context(patch.object(sys.stdin, "isatty", return_value=True))
        stack.enter_context(patch("builtins.input", return_value="yes"))
        stack.enter_context(patch.object(installer, "installation_files", return_value={}))
        stack.enter_context(redirect_stdout(StringIO()))

    def run_command(self, command, **kwargs):
        self.calls.append(command[0])
        if command[0] == "sudo":
            self.installs.append(command)
            self.missing.clear()
        if command[0] == "dpkg-query":
            status = "config-files" if command[-1] in self.missing else "installed"
            return subprocess.CompletedProcess(command, 0, status)
        return subprocess.CompletedProcess(command, int(command[-1] in self.missing), "")

    def test_approved_only_missing_then_recheck_before_cmake(self):
        for family in installer.PACKAGES:
            with self.subTest(family=family):
                self.missing = {"cmake"}
                self.calls.clear()
                installer.distribution.return_value = (family, family)
                installer.stage_files(self.args)
                self.assertEqual(self.installs.pop(), ["sudo", *installer.INSTALL[family], "cmake"])
                self.assertEqual(self.calls[self.calls.index("cmake") - 1], installer.QUERY[family][0])

    def test_decline_and_noninteractive(self):
        for tty, reply in ((True, ""), (True, "no"), (False, "yes")):
            sys.stdin.isatty.return_value = tty
            with patch("builtins.input", return_value=reply) as prompt, self.assertRaises(SystemExit):
                installer.stage_files(self.args)
            self.assertEqual(prompt.called, tty)
        self.assertNotIn("cmake", self.calls)
        self.assertFalse(self.installs)

    def test_package_manager_failure(self):
        def fail(command, **kwargs):
            if command[0] == "sudo":
                raise subprocess.CalledProcessError(1, command)
            return self.run_command(command, **kwargs)

        with patch.object(subprocess, "run", side_effect=fail), self.assertRaises(subprocess.CalledProcessError):
            installer.stage_files(self.args)
        self.assertNotIn("cmake", self.calls)

    def test_still_missing(self):
        with patch.object(installer, "missing_packages", return_value=["cmake"]), self.assertRaises(SystemExit):
            installer.stage_files(self.args)
        self.assertNotIn("cmake", self.calls)

    def test_installed_and_skipped(self):
        self.missing.clear()
        installer.stage_files(self.args)
        self.assertNotIn("sudo", self.calls)
        self.assertIn("cmake", self.calls)
        with patch.object(installer, "check_build_dependencies") as check:
            self.args.skip_dependency_check = True
            installer.stage_files(self.args)
            self.args.skip_dependency_check = False
            self.args.from_source = False
            with patch.object(installer, "completed_build", return_value=self.root):
                installer.stage_files(self.args)
            (self.root / "CMakeLists.txt").unlink()
            installer.stage_files(self.args)
            check.assert_not_called()


if __name__ == "__main__":
    unittest.main()
