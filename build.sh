#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Builds UMBRAL with fm1-base (base/, a git submodule). See BUILDING.md.
#   ./build.sh [--release X.Y] [--host | --web]
set -e
case $0 in */*) cd -- "${0%/*}";; esac
# (JIELI_TOOLCHAIN and AC79_SDK say where the toolchain and the SDK are, if not where base/tools/setup_toolchain.sh puts them)
[ -f base/bsp/README.md ] || { echo "build.sh: base/ is empty (git submodule update --init --recursive)"; exit 1; }
exec "${PYTHON:-python3}" base/tools/build.py app "$@"
