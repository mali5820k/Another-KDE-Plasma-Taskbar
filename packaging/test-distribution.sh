#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
usage() {
    cat <<'HELP'
Usage: packaging/check-distribution.sh DISTRO VERSION [--refresh] [--archive PATH | --package DIR | --source | --prepare] [--cleanup]
       packaging/check-distribution.sh /absolute/staging-directory

  fedora  NUMBER    e.g. 45
  ubuntu  YY.MM     e.g. 26.04
  debian  NUMBER    e.g. 13

Default: build and test the checkout. --archive tests a prebuilt tarball.
--package DIR writes a tested build to an empty directory.
--prepare caches dependencies only. --refresh refreshes package metadata.
--cleanup alone removes the selected cache without running a check.
Use --source --cleanup or --archive PATH --cleanup to remove it after testing.
HELP
}
case ${1:-} in
    --help|-h|--list) usage; exit 0 ;;
esac
(( $# >= 2 )) || { usage >&2; exit 2; }
origin=$PWD
cd -P "$(dirname "$0")/.."
distro=$1
version=$2
shift 2
case "$distro" in
    fedora)
        [[ $version =~ ^[1-9][0-9]+$ ]] || { usage >&2; exit 2; }
        image=registry.fedoraproject.org/fedora
        cache=$PWD/.cache/fedora/f$version ;;
    ubuntu|debian)
        if [[ $distro == ubuntu ]]; then
            [[ $version =~ ^[0-9]{2}\.(04|10)$ ]] || { usage >&2; exit 2; }
        else
            [[ $version =~ ^[1-9][0-9]+$ ]] || { usage >&2; exit 2; }
        fi
        image=docker.io/library/$distro
        cache=$PWD/.cache/$distro/$version ;;
    *) usage >&2; exit 2 ;;
esac
mode=
refresh=no
cleanup=no
while (($#)); do
    case $1 in
        --help|-h) usage; exit 0 ;;
        --refresh) refresh=yes ;;
        --cleanup) cleanup=yes ;;
        --prepare|--source) [[ -z $mode ]] || { usage >&2; exit 2; }; mode=${1#--} ;;
        --package)
            [[ $# -ge 2 && -z $mode ]] || { usage >&2; exit 2; }
            output=$(cd "$origin" && realpath -e -- "$2")
            [[ -d $output && -z $(ls -A -- "$output") && $output != "$cache/"* ]] ||
                { echo "Choose an empty directory outside the distro cache." >&2; exit 2; }
            mode=package
            shift ;;
        --archive)
            [[ $# -ge 2 && -z $mode ]] || { usage >&2; exit 2; }
            archive=$(cd "$origin" && realpath -e -- "$2")
            [[ -f $archive ]] || exit 2
            mode=archive
            shift ;;
        *) usage; exit 2 ;;
    esac
    shift
done
if ((EUID == 0)); then echo "Run without sudo." >&2; exit 1; fi
if [[ $cleanup == yes && $mode == prepare ]]; then usage >&2; exit 2; fi
if [[ -z $mode && $cleanup == yes && $refresh == no ]]; then mode=clean; fi
mode=${mode:-source}

# Only delete a known cache beneath this checkout. A symlink or an archive
# stored inside that cache must never turn cleanup into data loss.
if [[ $(realpath -m -- "$cache") != "$cache" || ${archive:-} == "$cache/"* ]]; then
    echo "Unsafe cache path or input archive inside cache: $cache" >&2
    exit 2
fi
if [[ $mode == clean && ! -e $cache ]]; then echo "Already clean: $cache"; exit 0; fi
mkdir -p "${cache%/*}"
exec 9>>"$cache.lock"
flock -n 9 || { echo "$distro $version test already running." >&2; exit 1; }
if [[ -d $cache && ! -f $cache/.akpt-cache && ! ( -f $cache/lock && -f $cache/image/manifest.json && -d $cache/root ) ]]; then
    echo "Unrecognized cache directory: $cache" >&2; exit 1
fi
clear_cache() {
    local result=$?
    # Fedora's image contains read-only directories. Leave symlinks alone.
    if [[ -d $cache ]]; then
        find "$cache" -type d ! -perm -u+w -exec chmod u+w {} +
        rm -rf -- "$cache"
        echo "Removed $cache"
    fi
    exit "$result"
}
if [[ $mode == clean ]]; then clear_cache; fi
for tool in bwrap skopeo bsdtar jq flock sha256sum; do
    command -v "$tool" >/dev/null || { echo "Missing host tool: $tool" >&2; exit 1; }
done
mkdir -p "$cache"
touch "$cache/.akpt-cache"
if [[ $cleanup == yes ]]; then trap clear_cache EXIT; fi
base=(bwrap --unshare-all --new-session --die-with-parent --clearenv
    --setenv PATH /usr/bin:/usr/sbin --setenv LANG C.UTF-8 --dev /dev --proc /proc)
root=$cache/root
if [[ ! -f $cache/image/manifest.json ]]; then
    skopeo copy "docker://$image:$version" "dir:$cache/image"
fi
if [[ ! -e $cache/unpacked ]]; then
    # These base images contain a root filesystem and sometimes a metadata layer.
    # Reject overlay deletions instead of silently building an incorrect root.
    digests=$(jq -er '.layers[].digest' "$cache/image/manifest.json")
    mkdir -p "$root"
    for digest in $digests; do
        [[ $digest =~ ^sha256:[0-9a-f]{64}$ ]] || exit 1
        layer=$cache/image/${digest#sha256:}
        echo "${digest#sha256:}  $layer" | sha256sum -c -
        "${base[@]}" --ro-bind /usr /usr --symlink usr/lib64 /lib64 --symlink usr/lib /lib \
            --bind "$root" /dest --ro-bind "$layer" /layer --chdir /dest \
            /usr/bin/bsdtar --no-same-owner --no-same-permissions -xf /layer
    done
    if [[ -n $(find "$root" -name '.wh.*' -print -quit) ]]; then
        echo "Unsupported image with overlay whiteouts" >&2; exit 1
    fi
    touch "$cache/unpacked"
fi
# Only the package manager needs network access. Its root UID is confined
# to a user namespace with no source tree or host home mounted.
deps=(cmake cups-filesystem dbus-common dbus-daemon desktop-file-utils gcc-c++ glib2 google-noto-sans-fonts
    layer-shell-qt-devel ninja-build python3 qt6-qtbase-devel qt6-qtdeclarative-devel
    qt6-qtwayland-devel wayland-devel wayland-protocols-devel tar gzip make)
if [[ ! -e $cache/ready || $refresh == yes ]]; then
    echo "Preparing the $distro $version package cache in $cache"
    # Some Fedora directories arrive mode 0555. Namespace root has no
    # override for those permissions on the host-owned cache.
    find "$root/usr" -type d ! -perm -u+w -exec chmod u+w {} +
    setup=(bwrap --unshare-all --share-net --new-session --die-with-parent --clearenv --uid 0 --gid 0
        --bind "$root" / --dev /dev --proc /proc --tmpfs /tmp --tmpfs /run
        --ro-bind "$(realpath /etc/resolv.conf)" /etc/resolv.conf
        --setenv HOME /root --setenv LANG C.UTF-8 --setenv PATH /usr/bin:/usr/sbin:/bin:/sbin)
    if [[ $distro == fedora ]]; then
        # Single UID mapping, no guest services or system accounts.
        printf 'root:x:0:0:root:/root:/bin/bash\n' >"$cache/root.passwd"
        printf 'root:x:0:\n' >"$cache/root.group"
        flags=()
        if [[ $refresh == yes ]]; then flags+=(--refresh); fi
        "${setup[@]}" --ro-bind "$cache/root.passwd" /etc/passwd --ro-bind "$cache/root.group" /etc/group \
            --ro-bind "$root/usr/bin/true" /usr/bin/systemd-sysusers \
            /usr/bin/dnf "${flags[@]}" --setopt=install_weak_deps=False --setopt=max_parallel_downloads=8 -y install "${deps[@]}"
    else
        # Resolve and verify dependencies with APT. Unpack without service
        # scripts or account creation in the single-UID namespace.
        "${setup[@]}" /bin/bash -eu <<'APT'
apt-get -o APT::Sandbox::User=root -o APT::Update::Error-Mode=any update
apt-get -o APT::Sandbox::User=root -y --no-install-recommends --download-only install \
    g++ make cmake ninja-build python3 dbus-daemon dbus-bin libglib2.0-bin desktop-file-utils fonts-dejavu-core \
    qt6-base-dev qt6-declarative-dev qt6-wayland-dev liblayershellqtinterface-dev \
    libwayland-dev libwayland-bin wayland-protocols qml6-module-qtquick qml6-module-qtquick-controls \
    qml6-module-qtquick-dialogs qml6-module-qtquick-layouts qml6-module-qtquick-templates \
    qml6-module-qtquick-window qml6-module-qtqml-workerscript qml6-module-qtqml qml6-module-qtqml-models
set -o pipefail
for package in /var/cache/apt/archives/*.deb; do
    dpkg-deb --fsys-tarfile "$package" | tar --no-same-owner -xf - -C /
done
ldconfig
APT
    fi
    touch "$cache/ready"
fi
[[ $mode == prepare ]] && exit 0
# Give D-Bus and Qt a local account entry without exposing the host user database.
cp "$root/etc/passwd" "$cache/passwd"
cp "$root/etc/group" "$cache/group"
printf 'tester:x:%s:%s:Test:/home/test:/bin/bash\n' "$EUID" "$(id -g)" >>"$cache/passwd"
printf 'tester:x:%s:\n' "$(id -g)" >>"$cache/group"
# The read-only guest tree is mounted before ephemeral filesystems.
sandbox=(bwrap --unshare-all --new-session --die-with-parent --clearenv
    --ro-bind "$root" / --ro-bind "$cache/passwd" /etc/passwd --ro-bind "$cache/group" /etc/group
    --dev /dev --proc /proc --tmpfs /tmp --tmpfs /run --tmpfs /home
    --dir /home/test --dir /run/test --setenv HOME /home/test --setenv XDG_RUNTIME_DIR /run/test
    --setenv PATH /usr/bin:/usr/sbin --setenv LANG C.UTF-8 --setenv JOBS "${JOBS:-4}"
    --setenv QT_QPA_PLATFORM offscreen --setenv QT_QUICK_BACKEND software
    --setenv DBUS_SESSION_BUS_ADDRESS disabled: --setenv DBUS_SYSTEM_BUS_ADDRESS disabled:
    --setenv PYTHONDONTWRITEBYTECODE 1 --dir /tmp/src --chdir /tmp/src)
for item in CMakeLists.txt LICENSE ExternalLicenses.md install.sh uninstall.sh src qml examples sdk tests packaging presets; do
    sandbox+=(--ro-bind "$PWD/$item" "/tmp/src/$item")
done
if [[ $mode == archive ]]; then
    sandbox+=(--ro-bind "$archive" /tmp/release.tar.gz)
elif [[ $mode == package ]]; then
    sandbox+=(--bind "$output" /tmp/artifact)
fi
"${sandbox[@]}" /bin/bash -eu -s "$mode" <<'INNER'
ulimit -c 0
chmod 700 "$XDG_RUNTIME_DIR"
test "$(id -u)" != 0
cat /etc/os-release | grep '^PRETTY_NAME='
if command -v rpm >/dev/null; then
    rpm -q fedora-release-common qt6-qtdeclarative layer-shell-qt
else
    export PATH=/usr/lib/qt6/bin:$PATH
    qmake6 -query QT_VERSION
fi
python3 tests/installer_discovery.py
if [[ $1 != archive ]]; then
    sh packaging/check-distribution.sh /tmp/check
    package=/tmp/check/stage
else
    package=/tmp/package
    mkdir "$package"
    tar -xzf /tmp/release.tar.gz -C "$package"
    for tool in akpt-manager akpt-panel akpt-service akpt-cli; do
        "$package/usr/bin/$tool" --version
        # Catch private Qt dependencies even when the test host happens
        # to have exactly the same Qt version as the build machine.
        if LC_ALL=C grep -aEq 'Qt_[0-9]+\.[0-9]+_PRIVATE_API' "$package/usr/bin/$tool"; then
            echo "$tool still requires a private Qt API" >&2
            exit 1
        fi
    done
    "$package/usr/bin/akpt-manager" --smoke-test --wide
    "$package/usr/bin/akpt-panel" --preview-window --check-render --layout tests/runtime-layout.json \
        --panel-id integration-panel --exit-after-ms 300
    for layout in examples/layouts/*.json; do
        "$package/usr/bin/akpt-panel" --preview-window --check-render --layout "$layout" \
            --panel-id "$(basename "$layout" .json)" --exit-after-ms 300
    done
fi
python3 tests/user_install.py "$package"
if [[ $1 == package ]]; then
    release=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' /tmp/check/production/CMakeCache.txt)
    [[ $release =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
    tar --sort=name --mtime=@0 --owner=0 --group=0 --numeric-owner \
        -czf "/tmp/artifact/akpt-$release.tar.gz" -C "$package" .
fi
INNER
