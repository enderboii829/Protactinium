#!/usr/bin/env bash
# pa_chroot.sh - enter the Protactinium sysroot (mounts /dev /proc /sys, unmounts on exit)
# Usage: ./pa_chroot.sh
set -euo pipefail

cd "$(dirname "$0")"
PA="$(pwd)/build/sysroot"

[ -x "$PA/usr/bin/bash" ] || { echo "No bash in $PA. Finish the userland first."; exit 1; }

# 1. directories the system expects
sudo mkdir -p "$PA"/{dev/pts,proc,sys,run,tmp,root,home,etc,var}
sudo chmod 1777 "$PA/tmp"

# 2. minimal account files (only written if missing)
[ -f "$PA/etc/passwd" ] || printf 'root:x:0:0:root:/root:/bin/bash\n' | sudo tee "$PA/etc/passwd" >/dev/null
[ -f "$PA/etc/group" ]  || printf 'root:x:0:\ntty:x:5:\n' | sudo tee "$PA/etc/group" >/dev/null
[ -e "$PA/etc/mtab" ]   || sudo ln -s /proc/self/mounts "$PA/etc/mtab"

# 3. virtual filesystems
mnt() { mountpoint -q "$PA/$2" || sudo mount "${@:3}" "$1" "$PA/$2"; }
mnt /dev      dev      --bind
mnt devpts    dev/pts  -t devpts -o gid=5,mode=0620
mnt proc      proc     -t proc
mnt sysfs     sys      -t sysfs
mnt tmpfs     run      -t tmpfs

cleanup() {
    for d in run sys proc dev/pts dev; do
        mountpoint -q "$PA/$d" && sudo umount "$PA/$d" || true
    done
}
trap cleanup EXIT

# 4. enter with a clean environment; +h turns off bash's command hashing so new tools are found
sudo chroot "$PA" /usr/bin/env -i \
    HOME=/root TERM="${TERM:-xterm}" \
    HISTFILE=/dev/null \
    PS1='(pa chroot) \u:\w\$ ' \
    PATH=/usr/bin:/usr/sbin \
    MAKEFLAGS="-j$(nproc)" \
    /usr/bin/bash --login +h
