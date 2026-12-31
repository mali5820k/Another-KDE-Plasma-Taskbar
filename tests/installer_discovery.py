#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Exercise automatic installation choices without touching the user's files."""
from pathlib import Path
import os
import sys
import tempfile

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
