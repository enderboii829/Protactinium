# Protactinium (codename: protein) - Notes

Own Linux distro built from the Linus Torvalds kernel up. Goal: learn C and C++.
Package manager: Thorium (`th`). Install: `sudo th -e <package>` ("enter into the system").

## Names

| Role | Element | Command |
|---|---|---|
| Distro | Protactinium | `pa` |
| Package manager | Thorium | `th` |
| Installer | Neptunium | `np` |
| Service/init helper | Curium | `cm` |
| Build tool | Berkelium | `bk` |
| ISO builder | Lawrencium | `lr` |

## Project layout

- `src/`      source trees (kernel etc), not committed
- `build/`    build outputs, not committed
- `rootfs/`   the root filesystem being built
- `thorium/`  the `th` package manager source

## Roadmap
- [x] Phase 1: build and boot own kernel in QEMU
- [x] Phase 2: own `init.c` as PID 1
- [x] Phase 3: busybox shell in the initramfs
- [x] Phase 4: boot from a disk image (ext4 + bootloader)
- [X] Phase 5: systemd as PID 1 (needs glibc)
      - [x] Own toolchain: binutils/gcc/glibc/libstdc++ bootstrapped, chroot into build/sysroot
- [ ] Phase 6: Thorium (fetch, verify, extract, install, deps)
- [ ] Phase 7: live ISO (sound, network, bluetooth)
- [ ] Phase 8: installer and slow release cycle
- [ ] Phase 9: GUI (DRM/KMS drivers, Mesa, Wayland compositor, libinput, seatd/logind)

## Commands I use often

```sh
# build kernel
cd ~/protein/src/linux && make -j$(nproc)

# pack initramfs
cd ~/protein/rootfs && find . ! -name '*.c' | cpio -o -H newc | gzip > ../initramfs.gz

./pa_chroot.sh          # enter the sysroot (mounts /dev /proc /sys, unmounts on exit)
./build_protein.sh      # stage sysroot -> disk image (ESP + ext4 + GRUB); exit the chroot first
./launch_protein.sh -m 2G


```
```
# relink every busybox tool (fish)
cd ~/protein/rootfs/bin
for t in (./busybox --list)
    test $t != busybox; and ln -sf busybox $t
end

```


## TODO / reminders

- [ ] init is built with CachyOS libc, so it only boots on newer CPUs.
      Rebuild with musl at baseline x86-64, then test with `-cpu qemu64`.
- [x] Fix "can't access tty; job control turned off": change execl in init.c to
      execl("/bin/setsid", "setsid", "/bin/cttyhack", "/bin/sh", (char *)NULL);
## Concepts learned

- `.o`: one compiled C file. `.a`: archive of `.o` files. Linker joins them.
- `[M]` in kernel build output: built as a loadable module, not built in.
- PID 1 must never exit, or the kernel panics.
- `-static` copies libc into the program (no shared libs needed).
- `exitcode=0x4` / invalid opcode: CPU lacks an instruction the code uses.
- `/proc`, `/sys`, `/dev` are virtual filesystems made by the kernel. Something has to
  mount them. systemd does it on a normal system, so my init must do it now.
- `execl()` replaces the current process with a new program. PID stays 1, so init
  becomes the shell and never exits.
- `busybox --install -s` makes symlinks to an absolute host path (/usr/bin/busybox).
  Inside the initramfs that path doesn't exist, so /bin/sh was a dead link
  ("exec sh failed"). Fix: relative links, `ln -sf busybox <name>`.
- "job control turned off" is a warning: the shell has no controlling terminal.
  Harmless, fixable with setsid + cttyhack.
- Real boot chain: UEFI firmware -> GRUB (on the FAT32 ESP) -> kernel -> root fs -> init.
- Disk image = file. losetup makes it act like a disk, parted makes partitions,
  mke2fs -d fills a filesystem from a folder.
- GRUB can't read newer ext4 features (orphan_file), so mke2fs needs -O ^orphan_file.
- Reformatting changes the UUID, so GRUB must be reinstalled afterwards.
- grub-install --removable puts GRUB at EFI/BOOT/BOOTX64.EFI, found by any UEFI.
- root=/dev/vda2: the kernel boots from partition 2 (the ext4 root), not the whole disk.
- "quiet loglevel=3" on the kernel line hides boot messages.
- execl("prog", "name", args...): the first string after the path is argv[0],
  so extra strings become arguments (an extra "sh" made sh try to open a file called sh).
- Cross build: --host=target triple; configure can't run tests, so override cache vars (name=y).
- Bootstrap order: binutils p1 -> gcc p1 -> glibc -> libstdc++ -> userland -> binutils/gcc p2 -> chroot.
- Check NEEDED libs of every binary (readelf -d) to catch host leaks and missing deps.
- gcc's include-fixed/limits.h dummy (MB_LEN_MAX 1) hid glibc's real limits.h.
- libxcrypt needs perl; util-linux/kmod/dbus need meson+ninja; Python needs zlib.
- logind needs the D-Bus socket ("Failed to connect to system bus").
- Image workflow: edit the chroot, never the running VM (the image is rebuilt from the sysroot).

## Log

    ### 2026-12-05(evening)
     - Set up toolchain on CachyOS, built kernel, booted own `init` in QEMU.
     - Hit invalid opcode panic (libc built for newer CPU). Worked with `-cpu host`.
     - Static busybox from CachyOS into rootfs/bin. Init now mounts proc/sys/dev and
         execs /bin/sh.
     - Fixed dead symlinks (absolute -> relative). Got a working shell in QEMU.
     - Note: fish uses `for ...; end`, not bash's `do ... done`.
     - Booted from a partitioned UEFI disk with GRUB, in QEMU with OVMF.
     - Debugged GRUB "unknown filesystem" (ext4 features) and "job control turned off" (stale init).
     - Added build_protein.sh and launch_protein.sh.

### 2026-12-07
- Built toolchain, userland, Python, meson/ninja, libs, systemd 262.2, D-Bus 1.16.4.
- First boot into sysd: all units OK.


## Questions / bugs
- Networking: what does the kernel need, and what does busybox provide (udhcpc)?
- systemd: why does it need glibc, and what has to be built first?
-
