#!/usr/bin/env bash
# launch_protein.sh (v2) - boot the Protactinium disk image in QEMU (UEFI)
# Finds the OVMF firmware on Arch/CachyOS, Fedora and Debian/Ubuntu.
# Usage: ./launch_protein.sh [--gui] [extra qemu args]   Exit QEMU: Ctrl+A then X
set -euo pipefail

cd "$(dirname "$0")"

IMG="${PA_IMAGE:-build/disk-uefi.img}"
OVMF_VARS=build/OVMF_VARS.fd

# Keep the serial-only mode for normal bring-up, and allow a GTK window for GUI work.
DISPLAY_ARGS=(-nographic)
if [ "${1:-}" = "--gui" ]; then
    # GUI testing is always disposable: QEMU drops every guest disk write on exit.
    DISPLAY_ARGS=(-vga virtio -display gtk -serial mon:stdio -snapshot)
    shift
fi

# CODE:VARS pairs. A code file must be used with the vars file of the same size.
CANDIDATES=(
    "/usr/share/edk2/x64/OVMF_CODE.4m.fd:/usr/share/edk2/x64/OVMF_VARS.4m.fd"
    "/usr/share/edk2/ovmf/OVMF_CODE.fd:/usr/share/edk2/ovmf/OVMF_VARS.fd"
    "/usr/share/OVMF/OVMF_CODE_4M.fd:/usr/share/OVMF/OVMF_VARS_4M.fd"
    "/usr/share/OVMF/OVMF_CODE.fd:/usr/share/OVMF/OVMF_VARS.fd"
)

OVMF_CODE=""
OVMF_VARS_SRC=""
for pair in "${CANDIDATES[@]}"; do
    code="${pair%%:*}"
    vars="${pair##*:}"
    if [ -f "$code" ] && [ -f "$vars" ]; then
        OVMF_CODE="$code"
        OVMF_VARS_SRC="$vars"
        break
    fi
done

if [ -z "$OVMF_CODE" ]; then
    echo "No OVMF firmware found in the usual places."
    echo "Fedora: rpm -ql edk2-ovmf | grep -E 'CODE|VARS'    Arch: pacman -Ql edk2-ovmf | grep -E 'CODE|VARS'"
    echo "Then add the matching CODE:VARS pair to CANDIDATES in this script."
    exit 1
fi

[ -f "$IMG" ] || { echo "No disk image. Run ./build_protein.sh first."; exit 1; }
[ -f "$OVMF_VARS" ] || cp "$OVMF_VARS_SRC" "$OVMF_VARS"

echo "firmware: $OVMF_CODE"

exec qemu-system-x86_64 \
    -enable-kvm -cpu host -m 1G \
    -drive if=pflash,format=raw,readonly=on,file="$OVMF_CODE" \
    -drive if=pflash,format=raw,file="$OVMF_VARS" \
    -drive file="$IMG",format=raw,if=virtio \
    "${DISPLAY_ARGS[@]}" \
    "$@"
