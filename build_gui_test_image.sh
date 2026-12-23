#!/usr/bin/env bash
# build_gui_test_image.sh - build a disposable GUI test image from gui-test-sysroot
# Usage: ./build_gui_test_image.sh
# The resulting image can be booted with ./launch_protein.sh --gui

set -euo pipefail

cd "$(dirname "$0")"
ROOT="$(pwd)"
GUI_SYSROOT="$ROOT/build/gui-test-sysroot"
STAGE="$ROOT/build/gui-image-root"
IMG="$ROOT/build/disk-gui-test.img"
KERNEL="$ROOT/src/linux/arch/x86/boot/bzImage"
MNT=/mnt/pa-gui
LOOP=""

cleanup() {
    sudo umount -R "$MNT" 2>/dev/null || true
    if [ -n "$LOOP" ]; then sudo losetup -d "$LOOP" 2>/dev/null || true; fi
}
trap cleanup EXIT

# --- sanity checks -----------------------------------------------------------
[ -f "$KERNEL" ] || { echo "Kernel not found: $KERNEL (build it first)"; exit 1; }
[ -x "$GUI_SYSROOT/usr/bin/bash" ] || { echo "gui-test-sysroot not ready"; exit 1; }
command -v rsync >/dev/null || { echo "rsync is missing"; exit 1; }

MKIMAGE=$(command -v grub-mkimage || command -v grub2-mkimage) || {
    echo "grub-mkimage / grub2-mkimage not found."
    exit 1
}
GRUB_MODDIR=/usr/lib/grub/x86_64-efi
[ -d "$GRUB_MODDIR" ] || { echo "GRUB EFI modules not found in $GRUB_MODDIR"; exit 1; }

for d in dev/pts dev proc sys run; do
    if mountpoint -q "$GUI_SYSROOT/$d"; then
        echo "$GUI_SYSROOT/$d is still mounted. Exit chroot first."
        exit 1
    fi
done

# --- kernel modules into the gui sysroot -------------------------------------
echo "==> Installing kernel modules"
sudo make -C src/linux modules_install INSTALL_MOD_PATH="$GUI_SYSROOT" INSTALL_MOD_STRIP=1 >/dev/null

# --- staging copy ------------------------------------------------------------
echo "==> Staging the GUI root filesystem"
sudo rm -rf "$STAGE"
mkdir -p "$STAGE"
sudo rsync -aHAX -x --numeric-ids --chown=root:root \
    --exclude='/sources/*' --exclude='/build/*' --exclude='/tmp/*' \
    "$GUI_SYSROOT/" "$STAGE/"

# --- project configuration overlay (same as main image) ----------------------
if [ -d "$ROOT/etc" ]; then
    sudo rsync -aHAX --numeric-ids --chown=root:root "$ROOT/etc/" "$STAGE/etc/"
    for service in dbus dhcpcd serial-login; do
        if [ -f "$STAGE/etc/init.d/$service" ]; then
            sudo chmod 0755 "$STAGE/etc/init.d/$service"
        fi
    done
fi

# Disable network/local hooks same as main image
sudo rm -f "$STAGE/etc/runlevels/boot/network"
sudo rm -f "$STAGE/etc/runlevels/default/local" \
    "$STAGE/etc/runlevels/nonetwork/local"

# --- remove build-only residue -----------------------------------------------
sudo rm -f "$STAGE/root/.bash_history"
if [ -d "$STAGE/lib/modules" ]; then
    sudo find "$STAGE/lib/modules" -type l \( -name build -o -name source \) -delete
fi

# Strip debug symbols
sudo find "$STAGE" -type f \( -perm /111 -o -name '*.so' -o -name '*.so.*' \) \
    -exec sh -c '
        for file do
            if readelf -S "$file" 2>/dev/null | grep "\.debug_" >/dev/null; then
                strip --strip-debug "$file"
            fi
        done
    ' sh {} +

SIZE_MB=$(( $(sudo du -sm "$STAGE" | cut -f1) + 1536 ))
echo "==> GUI root filesystem is $((SIZE_MB - 1536)) MB, image will be ${SIZE_MB} MB"

# --- disk image --------------------------------------------------------------
rm -f "$IMG"
truncate -s "${SIZE_MB}M" "$IMG"
parted -s "$IMG" mklabel gpt \
    mkpart ESP fat32 1MiB 129MiB set 1 esp on \
    mkpart root ext4 129MiB 100%

LOOP=$(sudo losetup -fP --show "$IMG")
echo "==> Using $LOOP"
sudo mkfs.fat -F32 "${LOOP}p1" >/dev/null

if ! sudo mke2fs -q -t ext4 -F -O ^orphan_file,^metadata_csum_seed -d "$STAGE" "${LOOP}p2" 2>/dev/null; then
    sudo mke2fs -q -t ext4 -F -d "$STAGE" "${LOOP}p2"
fi

# --- kernel + GRUB -----------------------------------------------------------
sudo mkdir -p "$MNT"
sudo mount "${LOOP}p2" "$MNT"
sudo mkdir -p "$MNT/boot/efi" "$MNT/boot/grub"
sudo mount "${LOOP}p1" "$MNT/boot/efi"
sudo mkdir -p "$MNT/boot/efi/EFI/BOOT"

echo "==> Installing kernel and GRUB"
sudo cp "$KERNEL" "$MNT/boot/vmlinuz"

UUID=$(sudo blkid -s UUID -o value "${LOOP}p2")
EMBED=$(mktemp)
cat > "$EMBED" <<EOF
search --no-floppy --fs-uuid --set=root $UUID
set prefix=(\$root)/boot/grub
configfile \$prefix/grub.cfg
EOF

sudo "$MKIMAGE" -O x86_64-efi -d "$GRUB_MODDIR" \
    -o "$MNT/boot/efi/EFI/BOOT/BOOTX64.EFI" \
    -c "$EMBED" -p /boot/grub \
    part_gpt fat ext2 normal linux configfile search search_fs_uuid \
    serial terminal echo test all_video boot
rm -f "$EMBED"

# GRUB config with GUI entry (using virtio GPU)
sudo tee "$MNT/boot/grub/grub.cfg" >/dev/null <<'EOF'
serial --speed=115200
terminal_input serial console
terminal_output serial console
set timeout=5
set default=0

menuentry "Protactinium GUI Test" {
    linux /boot/vmlinuz root=/dev/vda2 rw init=/usr/sbin/openrc-init console=ttyS0 loglevel=4
}

menuentry "Protactinium GUI Test (rescue: bash as init)" {
    linux /boot/vmlinuz root=/dev/vda2 rw init=/usr/bin/bash console=ttyS0
}
EOF

sudo umount -R "$MNT"
sudo losetup -d "$LOOP"
LOOP=""

echo "==> Done. Boot it with ./launch_protein.sh --gui"
echo "    (QEMU will open a GTK window with virtio GPU; guest writes are discarded on exit)"