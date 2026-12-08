#!/usr/bin/env bash
# launch_protein.sh - boot the Protactinium disk image in QEMU (UEFI)
# Usage: ./launch_protein.sh [extra qemu args]
# Exit QEMU: Ctrl+A then X
set -euo pipefail

cd "$(dirname "$0")"

IMG=build/disk-uefi.img
OVMF_CODE=/usr/share/edk2/x64/OVMF_CODE.4m.fd
OVMF_VARS_SRC=/usr/share/edk2/x64/OVMF_VARS.4m.fd
OVMF_VARS=build/OVMF_VARS.fd

[ -f "$IMG" ] || {
  echo "No disk image. Run ./build_protein.sh first."; exit 1
}
[ -f "$OVMF_CODE" ] || {
  echo "UEFI firmware not found: $OVMF_CODE"; exit 1
}
[ -f "$OVMF_VARS" ] || cp "$OVMF_VARS_SRC" "$OVMF_VARS"

exec qemu-system-x86_64 \
  -enable-kvm -cpu host -m 1G \
  -drive if=pflash,format=raw,readonly=on,file="$OVMF_CODE" \
  -drive if=pflash,format=raw,file="$OVMF_VARS" \
  -drive file="$IMG",format=raw,if=virtio \
  -nographic \
  -nic user,model=virtio-net-pci \
  "$@"
