#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Build on the older Qt release and exercise the same bytes on both.
set -euo pipefail
cd -P "$(dirname "$0")/.."
if (($#)); then
    echo "Usage: packaging/release.sh (set JOBS to control build parallelism)"
    [[ $1 == --help || $1 == -h ]] && exit 0
    exit 2
fi
[[ $(uname -m) == x86_64 && ! -L build ]] || { echo "Requires x86-64 and a local build directory." >&2; exit 1; }
mkdir -p build
exec 8<build
flock -n 8 || { echo "Another release build is running." >&2; exit 1; }
stage=$(mktemp -d build/.release-XXXXXXXX)
trap 'rm -rf -- "$stage"' EXIT
check=./packaging/check-distribution.sh
"$check" fedora 44 --package "$stage"
set -- "$stage"/akpt-*.tar.gz
[[ $# == 1 && -f $1 ]]
name=$(basename "$1")
[[ $name =~ ^akpt-[0-9]+\.[0-9]+\.[0-9]+\.tar\.gz$ ]]
(cd "$stage" && sha256sum "$name" > "$name.sha256")
for distro in 44 45; do
    "$check" fedora "$distro" --archive "$stage/$name"
done
(cd "$stage" && sha256sum -c "$name.sha256")

# Keep the last successful release intact until every test has passed.
mv -fT -- "$stage/$name" "build/$name"
mv -fT -- "$stage/$name.sha256" "build/$name.sha256"
(cd build && sha256sum -c "$name.sha256")
for old in build/akpt-*.tar.gz{,.sha256}; do
    [[ $old =~ ^build/akpt-[0-9]+\.[0-9]+\.[0-9]+\.tar\.gz(\.sha256)?$ ]] || continue
    [[ $old == "build/$name" || $old == "build/$name.sha256" || ! -f $old || -L $old ]] && continue
    rm -v -- "$old"
done
echo "Ready to upload: build/$name and build/$name.sha256"
cat "build/$name.sha256"
