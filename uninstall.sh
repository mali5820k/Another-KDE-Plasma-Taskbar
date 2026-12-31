#!/bin/sh
# SPDX-License-Identifier: MIT
set -eu
exec python3 "$(dirname "$0")/packaging/user_install.py" uninstall "$@"
