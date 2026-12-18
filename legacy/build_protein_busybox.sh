#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# build_protein.sh - rebuild the Protactinium disk image (UEFI + GRUB + ext4 root)
# Usage: ./build_protein.sh
set -euo pipefail

cd "$(dirname "$0")"

IMG=build/disk-uefi.img
KERNEL=src/linux/arch/x86/boot/bzImage
MNT=/mnt/pa
LOOP=""

cleanup() {
    sudo umount -R "$MNT" 2>/dev/null || true
    [ -n "$LOOP" ] && sudo losetup -d "$LOOP" 2>/dev/null || true
}
trap cleanup EXIT

# sanity checks
[ -f "$KERNEL" ] || { echo "Kernel not found: $KERNEL (build it first)"; exit 1; }
mkdir -p build

# 1. compile init
echo "==> Compiling init"
gcc -static -o rootfs/init rootfs/init.c

# 2. create and partition the image if it does not exist yet
if [ ! -f "$IMG" ]; then
    echo "==> Creating $IMG"
    truncate -s 1G "$IMG"
    parted -s "$IMG" mklabel gpt \
        mkpart ESP fat32 1MiB 129MiB set 1 esp on \
        mkpart root ext4 129MiB 100%
fi

# 3. attach image as a loop device
LOOP=$(sudo losetup -fP --show "$IMG")
echo "==> Using $LOOP"

# 4. format partitions (ESP only if it has no filesystem yet)
if ! sudo blkid "${LOOP}p1" >/dev/null 2>&1; then
    sudo mkfs.fat -F32 "${LOOP}p1"
fi
echo "==> Writing root filesystem"
sudo mke2fs -q -t ext4 -F -O ^orphan_file,^metadata_csum_seed -d rootfs "${LOOP}p2"

# 5. mount and install kernel + GRUB
sudo mkdir -p "$MNT"
sudo mount "${LOOP}p2" "$MNT"
sudo mkdir -p "$MNT/boot/efi"
sudo mount "${LOOP}p1" "$MNT/boot/efi"

echo "==> Installing kernel and GRUB"
sudo cp "$KERNEL" "$MNT/boot/vmlinuz"
sudo grub-install --target=x86_64-efi \
    --efi-directory="$MNT/boot/efi" \
    --boot-directory="$MNT/boot" \
    --removable >/dev/null

# 6. GRUB config
sudo tee "$MNT/boot/grub/grub.cfg" >/dev/null <<'EOF'
serial --speed=115200
terminal_input serial console
terminal_output serial console
set timeout=3
menuentry "Protactinium" {
    linux /boot/vmlinuz root=/dev/vda2 rw init=/init console=ttyS0 quiet loglevel=3
}
EOF

# 7. unmount (the trap also does this on failure)
sudo umount -R "$MNT"
sudo losetup -d "$LOOP"
LOOP=""

echo "==> Done. Boot it with ./launch_protein.sh"
