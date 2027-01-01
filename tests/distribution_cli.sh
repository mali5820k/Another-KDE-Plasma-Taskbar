#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Offline checks for argument handling and cache lifecycle. Never touch real caches.
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
mkdir "$work/packaging" "$work/bin"
cp packaging/{check-distribution,test-distribution}.sh "$work/packaging"
cd "$work"
check=packaging/check-distribution.sh
reject() {
    if "$check" "$@" >/dev/null 2>&1; then echo "Unexpected success: $*" >&2; exit 1; fi
}
"$check" --list | grep -q ubuntu
reject unknown 12
reject fedora ../../bad --cleanup
reject debian 13 --archive
reject ubuntu 26.04 --prepare --cleanup
"$check" fedora 45 --cleanup
test ! -e .cache
mkdir -p .cache/fedora/f45 .cache/fedora/f44
touch .cache/fedora/f45/.akpt-cache .cache/fedora/f44/keep
reject fedora 44 --cleanup
ln -s f44 .cache/fedora/f46
reject fedora 46 --cleanup
flock .cache/fedora/f45.lock bash -c 'if "$1" fedora 45 --cleanup; then exit 1; fi' _ "$check"
test -d .cache/fedora/f45
"$check" fedora 45 --cleanup
test ! -d .cache/fedora/f45
test -f .cache/fedora/f44/keep
# Simulate a completed setup and a guest with a controlled exit code.
for tool in bsdtar jq skopeo; do ln -s /bin/false "bin/$tool"; done
printf '#!/bin/sh\nexit "$GUEST_RESULT"\n' >bin/bwrap
chmod +x bin/bwrap
export PATH="$PWD/bin:$PATH"
touch release.tar.gz
for status in 0 17; do
    cache=.cache/ubuntu/26.04
    mkdir -p "$cache/root/etc" "$cache/image"
    touch "$cache"/{.akpt-cache,ready,unpacked,image/manifest.json,root/etc/passwd,root/etc/group}
    result=0
    GUEST_RESULT=$status "$check" ubuntu 26.04 --archive release.tar.gz --cleanup || result=$?
    test "$result" = "$status"
    test ! -d "$cache"
    test -f release.tar.gz
done
