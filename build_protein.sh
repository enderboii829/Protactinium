#!/usr/bin/env bash
# build_protein.sh (v3) - build the Protactinium disk image from the sysroot
#   sysroot (build/sysroot) -> staging copy (build/image-root) -> GPT disk: ESP + ext4 root + GRUB
# Works on Arch/CachyOS and Fedora: it does not use grub-install/grub2-install,
# it builds the EFI boot image itself with grub-mkimage / grub2-mkimage.
# Usage: ./build_protein.sh      (leave pa_chroot.sh first, so nothing is mounted inside the sysroot)
set -euo pipefail

cd "$(dirname "$0")"
ROOT="$(pwd)"
PA="${PA_SYSROOT:-$ROOT/build/sysroot}"
STAGE="${PA_STAGE:-$ROOT/build/image-root}"
IMG="${PA_IMAGE_OUT:-$ROOT/build/disk-uefi.img}"
KERNEL="$ROOT/src/linux/arch/x86/boot/bzImage"
MNT=/mnt/pa
LOOP=""

cleanup() {
    sudo umount -R "$MNT" 2>/dev/null || true
    if [ -n "$LOOP" ]; then sudo losetup -d "$LOOP" 2>/dev/null || true; fi
}
trap cleanup EXIT

# --- sanity checks -----------------------------------------------------------
[ -f "$KERNEL" ] || { echo "Kernel not found: $KERNEL (build it first)"; exit 1; }
[ -x "$PA/usr/sbin/openrc-init" ] || { echo "openrc-init not found in the sysroot"; exit 1; }
command -v rsync >/dev/null || { echo "rsync is missing (install it with your package manager)"; exit 1; }

MKIMAGE=$(command -v grub-mkimage || command -v grub2-mkimage) || {
    echo "grub-mkimage / grub2-mkimage not found."
    echo "Fedora: run  dnf provides '*/grub2-mkimage'  and install the package it names."
    exit 1
}
GRUB_MODDIR=/usr/lib/grub/x86_64-efi
[ -d "$GRUB_MODDIR" ] || {
    echo "GRUB EFI modules not found in $GRUB_MODDIR"
    echo "Fedora: sudo dnf install grub2-efi-x64-modules"
    exit 1
}

for d in dev/pts dev proc sys run; do
    if mountpoint -q "$PA/$d"; then
        echo "$PA/$d is still mounted. Exit pa_chroot.sh first."
        exit 1
    fi
done

# --- kernel modules into the sysroot ----------------------------------------
echo "==> Installing kernel modules"
sudo make -C src/linux modules_install INSTALL_MOD_PATH="$PA" INSTALL_MOD_STRIP=1 >/dev/null

# --- staging copy: root-owned, without sources and build trees ---------------
echo "==> Staging the root filesystem"
sudo rm -rf "$STAGE"
mkdir -p "$STAGE"
sudo rsync -aHAX -x --numeric-ids --chown=root:root \
    --exclude='/sources/*' --exclude='/build/*' --exclude='/tmp/*' \
    "$PA/" "$STAGE/"

# --- project configuration overlay -----------------------------------------
# Keep authored configuration under ./etc in the source tree and include it in
# every image.  The source files are not necessarily executable in Git, so set
# OpenRC service modes explicitly after copying.
if [ -d "$ROOT/etc" ]; then
    sudo rsync -aHAX --numeric-ids --chown=root:root "$ROOT/etc/" "$STAGE/etc/"
    for service in dbus dhcpcd serial-login; do
        if [ -f "$STAGE/etc/init.d/$service" ]; then
            sudo chmod 0755 "$STAGE/etc/init.d/$service"
        fi
    done
fi

# dhcpcd owns interface configuration; OpenRC's legacy network service calls
# net-tools' `route`, which is unnecessary when dhcpcd provides the `net` service.
# No local.d startup scripts are used, so disable the generic local hook that prints
# "Starting local" during boot.
sudo rm -f "$STAGE/etc/runlevels/boot/network"
sudo rm -f "$STAGE/etc/runlevels/default/local" \
    "$STAGE/etc/runlevels/nonetwork/local"

# --- remove build-only residue from the release image -----------------------
sudo rm -f "$STAGE/root/.bash_history"
if [ -d "$STAGE/lib/modules" ]; then
    sudo find "$STAGE/lib/modules" -type l \( -name build -o -name source \) -delete
fi

# Drop DWARF/debug sections from executables and shared libraries while preserving
# symbols needed at runtime. Avoid starting readelf once for every data file.
sudo find "$STAGE" -type f \( -perm /111 -o -name '*.so' -o -name '*.so.*' \) \
    -exec sh -c '
        for file do
            if readelf -S "$file" 2>/dev/null | grep "\.debug_" >/dev/null; then
                strip --strip-debug "$file"
            fi
        done
    ' sh {} +

SIZE_MB=$(( $(sudo du -sm "$STAGE" | cut -f1) + 1536 ))
echo "==> Root filesystem is $((SIZE_MB - 1536)) MB, image will be ${SIZE_MB} MB"

# --- disk image --------------------------------------------------------------
rm -f "$IMG"
truncate -s "${SIZE_MB}M" "$IMG"
parted -s "$IMG" mklabel gpt \
    mkpart ESP fat32 1MiB 129MiB set 1 esp on \
    mkpart root ext4 129MiB 100%

LOOP=$(sudo losetup -fP --show "$IMG")
echo "==> Using $LOOP"
sudo mkfs.fat -F32 "${LOOP}p1" >/dev/null

# GRUB can't read some newer ext4 features, so switch them off. Older e2fsprogs
# don't know those names, so fall back to plain options if the first try fails.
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

# The EFI program finds the root partition by UUID, then reads /boot/grub/grub.cfg from it.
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

sudo tee "$MNT/boot/grub/grub.cfg" >/dev/null <<'EOF'
serial --speed=115200
terminal_input serial console
terminal_output serial console
set timeout=5
set default=0

menuentry "Protactinium" {
    linux /boot/vmlinuz root=/dev/vda2 rw init=/usr/sbin/openrc-init console=ttyS0 loglevel=4
}

menuentry "Protactinium (rescue: bash as init)" {
    linux /boot/vmlinuz root=/dev/vda2 rw init=/usr/bin/bash console=ttyS0
}



EOF

sudo umount -R "$MNT"
sudo losetup -d "$LOOP"
LOOP=""

echo "==> Done. Boot it with ./launch_protein.sh   (try -m 2G for more memory)"
