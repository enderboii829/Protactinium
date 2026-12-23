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
- [x] Phase 6: Thorium (fetch, verify, extract, install, deps)
  - [x] Phase 6a: Thorium M1 own SHA-256 (sha256.c, thsum)
  - [x] Phase 6b: Thorium M2 libcurl fetch to .part then rename, verify (fetch.c, thfetch)
  - [x] Phase 6c: Thorium M3 recipe parser with validation (recipe.c, threcipe)
  - [x] Phase 6d: Thorium M4 th -e: load recipe, cache, verify, unpack via fork/exec
  - [x] Phase 6e: Thorium M5 configure/make/make install into stage/, record files in each install root's var/lib/thorium/db/
  - [x] Phase 6f: Thorium M6 install into a root, conflict check, th -r
  - [x] Phase 6i: recipes moved to their own repo (Americium); `th -u` downloads the GitHub branch tarball over HTTPS, checks every recipe, then swaps it into `repo/`
    - Layout: `repo/recipes/*.recipe`; override with `TH_RECIPE_DIR`; configure the repo URL with `TH_REPO_URL`
    - Trust: package source tarballs are hash-checked, but the recipe set is trusted. Protect the repo with 2FA; later add branch protection and a signed index verified by `th`.
    - Never replace a working set with an unchecked one: unpack into `repo.new`, validate, then rename.
  - [x] Recipe build types: Autotools (default), Meson, plain Make, Python wheels, and verified single-file installs
  - [x] Add `ca-certificates` to Americium from curl's dated Mozilla PEM bundle; verify its published SHA-256 and install it through `type=file` into an isolated root
  - [x] Built OpenSSL and curl in the sysroot, built Thorium with the sysroot compiler, and ran `th -u` successfully there
  - [x] Scope Thorium records to each `TH_ROOT`, remove obsolete files on reinstall, and preserve the prior record when copying fails
  - [x] Rebuild and boot the image; verify live `th -u` and the gperf dry-run, then refresh the v0.1.0 image and checksum assets
- [x] OpenRC boots as PID 1 with serial autologin; OpenRC is now the default GRUB entry and v0.1.0 remains the older systemd release.
- [x] Add `iproute2`, `kbd`, `procps-ng`, `bison`, and `flex` recipes to Americium; host-side Thorium builds pass into an isolated root.
- [x] Install `iproute2`, `kbd`, and `procps-ng` in the sysroot; boot OpenRC with `sysctl`, keymaps, loopback, DHCP, and `ip addr` working.
- [x] Rebuild and boot-test the image with the tracked `/etc/fstab` and local-hook cleanup.
- [ ] Test a minimal Hyprland GUI in a disposable test image; do not install it in the normal image or enable it at boot.
- [ ] Prepare and publish v0.2 beta after the fstab and GUI checks pass; the normal image remains terminal-only and OpenRC is the default.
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

cd ~/protein/thorium && make                 # build th, thsum, thfetch, threcipe
./th -e gperf                                # fetch, verify, unpack, build, stage, record
make clean && make CFLAGS="-std=c17 -D_POSIX_C_SOURCE=200809L -g -fsanitize=address,undefined"  # sanitizers
strace -f ./th -e gperf 2>&1 | less          # every system call
git check-ignore -v <path>                   # which .gitignore rule matches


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
- [ ] Rebuild with musl at baseline x86-64 (init currently built with the CachyOS libc).
- [x] Build Thorium inside the Protactinium root with our own gcc; verified `TH_ROOT=/` dry-run planning.
- [ ] Real logins (shadow), hardware (PipeWire, BlueZ, iwd), GUI, in that order.
- [x] Rebuild and boot-test the image with the tracked `/etc/fstab` and local-hook cleanup.
- [ ] Fix minor boot issues: install e2fsprogs (for fsck.ext4), create /var/cache/rc directory.
- [ ] Build GUI packages in gui-test-sysroot (step 1):
      - [x] hyprwayland-scanner 0.4.0 (cmake) - built and installed
      - [x] hyprland-protocols 0.6.4 (meson) - built and installed
      - [ ] mesa-24.2.0 - BLOCKED: c11/threads.h conflicts with glibc 2.44's <threads.h>
            Options: patch Mesa's src/c11/threads.h, use newer Mesa, or build LLVM first
      - [ ] librsvg-2.59.2 - BLOCKED: requires Rust/cargo
            Options: install Rust toolchain, or use older C-based librsvg (<2.50)
      - [ ] aquamarine-0.9.3 - BLOCKED: needs Mesa
      - [ ] hyprcursor-0.1.7 - BLOCKED: needs librsvg
      - [ ] hyprgraphics-0.1.6 - BLOCKED: needs Mesa
      - [ ] hyprland-0.53.3 - BLOCKED: needs Mesa, librsvg, aquamarine, hyprcursor, hyprgraphics
      Build script: ./build_gui_packages.sh (run via ./run_gui_build.sh inside gui-test-sysroot)
- [ ] Test a minimal Hyprland GUI in a disposable test image (build_gui_test_image.sh + launch_protein.sh --gui)
- [ ] Prepare and publish v0.2 beta after the fstab and GUI checks pass; the normal image remains terminal-only and OpenRC is the default.
## Concepts learned
- SHA-256: 64-byte blocks, big-endian words, 64 rounds, padding (0x80, zeros, 64-bit bit-length).
- Test hashes at every size around block boundaries (0..200), not just a few samples.
- libcurl: easy handle (init, setopt, perform, cleanup). Download to .part, rename when complete.
- CURLOPT_FAILONERROR makes HTTP 4xx/5xx a failure. Restrict protocols (http,https only).
- A bug can be a duplicated line: a second curl_easy_perform appended the file twice.
  Count calls with grep, and use CURLOPT_VERBOSE to see requests.
- fgets + strchr('=') parsing; snprintf returns the WANTED length, n >= size means truncated.
- if without braces controls only the next statement. Always use braces.
- Strip loop order: write '\0' first, then shrink len ("cut first, count after").
- fork/execvp/waitpid; _exit in the child; argv arrays end with NULL; chdir before exec for run-in-dir.
- Names and paths from files or the command line are untrusted: reject '/', ".", "..".
- DESTDIR must be an absolute path. Stage first, install later. lstat, not stat, for symlinks.
- Build in separate steps, each with its own argv array; check each step's exit status.
- Verify a package manager fails safely: broken build leaves no record, bad name is rejected.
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

### 2026-12-18
- Completed Phase 6i: created and seeded Americium with gperf and m4; Thorium's `th -u` fetches its HTTPS branch tarball, validates recipe files, and swaps the set with rollback on failure.
- Verified the update, repeated swap, HTTP refusal, failed-download preservation, bad-recipe rejection and preservation, and `TH_RECIPE_DIR` override.
- Added optional `type=` support for Autotools (the default), Meson, plain Make, and Python wheel builds; added `meson_options=` and `make_args=` recipe fields.
- Built Thorium and exercised temporary package fixtures for default Autotools, plain Make, Meson staging, wheel staging, and invalid build-type rejection. Meson/Ninja and pip were unavailable on the host, so their command dispatch and staging were checked with mock tools.
- Downloaded and verified OpenSSL 3.5.10 (official SHA-256 and PGP signature) and curl 8.24.0 (PGP signature); built both with the sysroot GCC using baseline x86-64 flags.
- Installed OpenSSL, libcurl, curl, headers and pkg-config metadata in the sysroot; copied in the host CA bundle for bootstrap HTTPS.
- Built Thorium in a bubblewrap root view of the sysroot, ran `th -u` to fetch two Americium recipes, and confirmed the gperf dry-run plan. A real HTTPS download followed GitHub's redirect successfully.
- The root view used bubblewrap because `sudo chroot` required an interactive password; the sysroot itself was the root filesystem and the installed binaries link to its OpenSSL, zlib and libcurl.

### 2026-12-08 to 2026-12-10
- Wrote SHA-256 from the spec, verified against sha256sum for sizes 0..200 and a 1.8 MB file.
- libcurl fetch, recipe parser, th -e pipeline (fetch, verify, unpack, build, stage, record).
- Debugged: doubled download (duplicate curl_easy_perform), missing make install step,
  .gitignore pattern swallowing thorium/src (anchor patterns with a leading /).

## Questions / bugs
- Networking: what does the kernel need, and what does busybox provide (udhcpc)?
- systemd: why does it need glibc, and what has to be built first?
-
