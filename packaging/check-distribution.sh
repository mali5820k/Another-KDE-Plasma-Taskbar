#!/bin/sh
# SPDX-License-Identifier: MIT
# Run in a disposable distribution environment with system Qt and LayerShellQt.
set -eu
src=$(cd "$(dirname "$0")/.." && pwd)
# Preserve the absolute-path staging command used inside the sandbox.
case ${1:-} in
    /*) [ "$#" -eq 1 ] || exit 2 ;;
    *) exec bash "$src/packaging/test-distribution.sh" "$@" ;;
esac
out=${1:?Specify a new absolute directory for the builds and staged installation}
mkdir "$out"
cd "$out"
for mode in tests production; do
    tests=ON
    if [ "$mode" = production ]; then tests=OFF; fi
    # Ahead-of-time QML code binds the archive to Qt's private minor-version
    # ABI. Ship the embedded QML source for compilation by the receiving Qt.
    cmake -DQT_QML_NO_CACHEGEN=ON -G Ninja -S "$src" -B "$mode" -DCMAKE_BUILD_TYPE=Release \
        -DAKPT_REQUIRE_GUI=ON -DAKPT_REQUIRE_PANEL=ON -DAKPT_BUILD_TESTS="$tests" \
        -DCMAKE_INSTALL_PREFIX=/usr
    cmake --build "$mode" --parallel "${JOBS:-4}"
    if [ "$mode" = tests ]; then
        ctest --test-dir tests --no-tests=error --output-on-failure
    fi
done
DESTDIR="$out/stage" cmake --install production
mkdir "$out/stage/packaging"
cp "$src/install.sh" "$src/uninstall.sh" "$out/stage/"
cp "$src/packaging/akpt.service" "$src/packaging/user_install.py" "$out/stage/packaging/"
prefix="$out/stage/usr"
desktop-file-validate "$prefix"/share/applications/*.desktop
test -s "$prefix/share/licenses/akpt/LICENSE"
test -s "$prefix/share/licenses/akpt/ExternalLicenses.md"
version=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' production/CMakeCache.txt)
test -n "$version"
for tool in akpt-panel akpt-cli akpt-manager akpt-service; do
    test "$("$prefix/bin/$tool" --version)" = "AKPT $version"
    ldd "$prefix/bin/$tool" > "$tool.dependencies"
    if grep -F 'not found' "$tool.dependencies"; then exit 1; fi
done
grep 'libQt6Core' akpt-manager.dependencies
grep 'libLayerShellQtInterface' akpt-panel.dependencies
export QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software DBUS_SESSION_BUS_ADDRESS=disabled:
export XDG_CONFIG_HOME="$out/config" XDG_DATA_HOME="$out/data" XDG_CACHE_HOME="$out/cache"
"$prefix/bin/akpt-cli" --demo
"$prefix/bin/akpt-manager" --smoke-test --wide
"$prefix/bin/akpt-panel" --preview-window --check-render --layout "$src/tests/runtime-layout.json" \
    --panel-id integration-panel --exit-after-ms 300
for layout in "$src"/examples/layouts/*.json; do
    "$prefix/bin/akpt-panel" --preview-window --check-render --layout "$layout" \
        --panel-id "$(basename "$layout" .json)" --exit-after-ms 300
done
echo "Staged installation checks passed in $prefix"
