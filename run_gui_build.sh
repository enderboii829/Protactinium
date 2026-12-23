#!/usr/bin/env bash
# run_gui_build.sh - run GUI package builds inside gui-test-sysroot via bubblewrap
# Usage: ./run_gui_build.sh

set -euo pipefail

cd "$(dirname "$0")"
ROOT="$(pwd)"
GUI_SYSROOT="$ROOT/build/gui-test-sysroot"
GUI_SOURCES="$ROOT/build/gui-test-sources"

# Host resolver for network access inside bubblewrap
RESOLV_CONF="/run/systemd/resolve/resolv.conf"

exec 3<"$RESOLV_CONF"

exec bwrap \
    --bind "$GUI_SYSROOT" / \
    --ro-bind "$GUI_SOURCES" /gui-test-sources \
    --ro-bind "$ROOT/build_gui_packages.sh" /build_gui_packages.sh \
    --proc /proc \
    --dev /dev \
    --tmpfs /tmp \
    --tmpfs /run \
    --dir /run/systemd \
    --dir /run/systemd/resolve \
    --file 3 /run/systemd/resolve/stub-resolv.conf \
    --clearenv \
    --setenv PATH /usr/bin:/usr/sbin:/bin:/sbin \
    --setenv HOME /root \
    --setenv LANG C \
    --setenv LC_ALL C \
    --setenv MAKEFLAGS -j$(nproc) \
    --setenv PKG_CONFIG_LIBDIR /usr/lib/pkgconfig:/usr/lib64/pkgconfig:/usr/share/pkgconfig \
    /usr/bin/bash /build_gui_packages.sh
