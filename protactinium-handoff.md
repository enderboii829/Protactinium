# Protactinium (codename "protein") - project handoff

State as of 2026-12-18. Written so a new chat in this Project can pick up without scrolling.
Items marked (per TLS_CURL_BUILD_STEPS.md) come from the other handoff document in this Project
and were not run in the chat this summary was made from.

## What it is
A from-scratch Linux distribution built from the kernel up, to learn C and C++.
Systemd-based ("sysd"), vanilla Linux kernel, own toolchain and glibc, own package manager
Thorium (`th`). Names follow the periodic table (actinides): Protactinium (`pa`) is the distro,
Thorium (`th`) the package manager, Americium the recipe repository. Other reserved names:
Neptunium `np` installer, Curium `cm` service helper, Berkelium `bk` build tool,
Lawrencium `lr` ISO builder. Open source, GPL-3.0-or-later, easy-to-read code.

Public repos (GitHub account enderboii829): `Protactinium` (this project), `Americium` (recipes).
Release v0.1.0 has the disk image (.xz), SHA256SUMS and SOURCES.sha256.

## Hosts and layout
Built on CachyOS, moved to Fedora (host "tuffedora") on 2026-12-16. Project dir: ~/protein.

| Path | What |
|---|---|
| `build/sysroot` | the Protactinium root filesystem (self-contained: own glibc, gcc, userland, systemd) |
| `build/tools` | host-side cross binutils/gcc (not needed any more, never copy between hosts) |
| `src/linux` | kernel tree (shallow clone), `config/kernel.config` is the saved config |
| `src/tarballs` | verified upstream tarballs |
| `thorium/` | the package manager (C17), `th`, `thsum`, `thfetch`, `threcipe` |
| `pa_chroot.sh` | enter the sysroot (mounts /dev /proc /sys /run, unmounts on exit) |
| `build_protein.sh` | sysroot -> staging copy -> GPT disk image (ESP + ext4 + GRUB) |
| `launch_protein.sh` | boot the image in QEMU with UEFI (OVMF) |
| `env.fish` | cross-build variables (PA, PA_TOOLS, PA_TGT, pa_build function); sets PKG_CONFIG_LIBDIR, so do NOT source it when building Thorium on the host |
| `NOTES.md` | the user's build log |

## Boot chain
UEFI -> GRUB (EFI/BOOT/BOOTX64.EFI built with grub-mkimage, embedded config finds the root partition
by UUID) -> vmlinuz (root=/dev/vda2 rw init=/usr/lib/systemd/systemd console=ttyS0) -> systemd 262.2
-> serial autologin shell. A second GRUB entry boots bash as init (rescue). Network: systemd-networkd +
resolved (DHCP on ens3). The image is a development image: root autologin, QEMU only.
The disk image is rebuilt from the sysroot each time, so changes made inside a running VM are lost:
edit the sysroot (chroot), then run build_protein.sh.

## Bootstrap order (what was done, with the flags that mattered)
Target triple x86_64-pa-linux-gnu (custom vendor field forces a cross build), baseline x86-64 code.
1. Kernel headers into the sysroot (make headers_install).
2. binutils 2.47 pass 1: --with-sysroot, --target=triple.
3. gcc 16.2.0 pass 1: --with-newlib --without-headers --with-arch=x86-64 --with-tune=generic, libs off.
   Lib dir "lib" (sed on t-linux64), merged /usr layout, /lib64/ld-linux-x86-64.so.2 symlink.
4. glibc 2.44: --host=triple, --enable-kernel=5.4, libc_cv_slibdir=/usr/lib, DESTDIR=sysroot.
5. libstdc++ from the gcc tree (headers need a link into $PA_TOOLS/$PA_TGT/include/c++).
6. Userland cross-built with pa_build (configure --host=triple, DESTDIR): m4, diffutils, gzip, sed,
   grep, patch, tar, findutils, gawk, make, bash, coreutils, xz, ncurses (needs host tic), file
   (needs host file of same version). Check `readelf -d` NEEDED for host leaks.
7. binutils + gcc pass 2 native inside the sysroot, then chroot.
8. Inside the chroot (nb helper): Python 3.15.2, meson, ninja, perl, zlib, gperf, pkgconf, libcap,
   libxcrypt, util-linux, kmod, expat, dbus 1.16.4, iputils, systemd 262.2 (meson, optional features off).

Gotchas that cost time (keep these):
- gcc's include-fixed/limits.h dummy (MB_LEN_MAX 1) hides glibc's limits.h: rename it to .dummy.
- mkheaders needs mkheaders.conf; do not pass the sysroot as its argument.
- ldd script RTLDLIST must be /lib64/ld-linux-x86-64.so.2.
- configure "cannot run test program while cross compiling": pass cache variables (name=y).
- libxcrypt needs perl and -Werror off with gcc 16 / glibc 2.44.
- dbus: logind fails with "Failed to connect to system bus" until dbus + messagebus user + sysusers.
- GRUB cannot read new ext4 features: mke2fs -O ^orphan_file,^metadata_csum_seed.
- fish vs bash: check the prompt; $? vs $status, $(...) vs (...). Quote patterns with $ in fish.
- Do not carry compiled binaries between hosts (make thought a CachyOS th was up to date).
- .gitignore patterns must be anchored with a leading / (src/ swallowed thorium/src).

## Kernel
Built from the saved config (config/kernel.config, olddefconfig). Options added for systemd:
CRYPTO_USER_API_HASH, CRYPTO_HMAC, CRYPTO_SHA256. Build string leaks user@host: use
KBUILD_BUILD_USER=protein KBUILD_BUILD_HOST=protactinium when relinking.

## Image scripts
- build_protein.sh v3 (works on Arch/CachyOS and Fedora): rsync staging with root ownership, excludes
  /sources /build /tmp, installs kernel modules, GPT disk, mke2fs with fallback flags, grub-mkimage.
  Needs grub-mkimage/grub2-mkimage and the grub EFI modules (Fedora: grub2-efi-x64-modules).
- launch_protein.sh v2: finds OVMF CODE/VARS pairs for Arch, Fedora and Debian paths.
- pa_chroot.sh passes `HISTFILE=/dev/null` into the clean chroot environment.
- build_protein.sh removes root shell history and kernel build/source links from the image staging
  tree, and strips DWARF sections from ELF files before calculating image size.
  The published v0.1.0 image first leaked a .bash_history; it was rebuilt after scrubbing.
The copies of these scripts in this Project are the versions generated in chat; the user's local
copies may have later edits.

## Thorium
Commands: `th -u` update recipes, `th -e <pkg> [-n]` install with dependencies (-n = dry run),
`th -r <pkg> [-f]` remove (refuses if another installed package needs it unless -f).
Environment: TH_ROOT (install root, default ./root so the host is never touched; use / inside
Protactinium), TH_RECIPE_DIR (default repo/recipes), TH_REPO_URL (https only).
Source files (thorium/src): main, update, deps, enter, build, install, util, exec, fetch, recipe, sha256
(+ thsum, thfetch, threcipe test programs). Makefile uses -std=c17 -D_POSIX_C_SOURCE=200809L
-Wall -Wextra -Wpedantic and `pkg-config --libs libcurl`.

Milestones: M1 own SHA-256 (matches sha256sum for sizes 0..200 and large files);
M2 libcurl fetch to .part then rename, verify; M3 recipe parser; M4 th -e fetch/verify/unpack via
fork/exec; M5 configure/make/make install into stage/, record under each root's var/lib/thorium/db/;
M6 install into
$TH_ROOT with file-conflict detection and th -r with directory pruning; M7 dependencies (plan first by
DFS postorder with cycle detection, then install; skip installed deps; the named package is always
reinstalled); M7b records start with version= and deps= lines, th -r refuses to remove needed packages;
M8 th -u (https-only, unpack to repo.new, validate every recipe, swap with rollback) and M9 recipe
build types autotools/meson/make/wheel (per TLS_CURL_BUILD_STEPS.md, implemented in a separate session).

Install database fixes now scope records to `$TH_ROOT/var/lib/thorium/db/<pkg>.files`. Reinstalls
remove obsolete recorded files, and a failed copy leaves the old manifest in place while cleaning
new-only partial files where possible. Old `db/*.files` records need manual migration to the matching
install root; do not combine records from different roots.
Record format: line 1 version=..., line 2 deps=..., then one relative path per line.
Recipe format: key=value, # comments; name, version, source, sha256 (64 lowercase hex), deps,
configure, plus optional type, meson_options, make_args.

Safety rules used throughout: names and paths from files or argv are untrusted (th_plain_name,
th_safe_relpath); check snprintf return values; check every exit status; never leave an unverified
file in the cache; publish the install record only after copy and stale-file cleanup; verify before
swap. Recipes are code: protect the Americium repo
(2FA, later branch protection and a signed index that th verifies).

## Releases and privacy
Git history was rewritten to the GitHub noreply address and the GitHub repo was recreated. Keep the
privacy setting for command-line pushes on. A Codeberg mirror push was attempted and left unresolved.
GPL: releases must point to the exact upstream sources (SOURCES.sha256 and recipes).

## Open items
- Refresh release checksums and replace the public asset if publishing the rebuilt image. The kernel
  was rebuilt with `KBUILD_BUILD_USER=protein` and `KBUILD_BUILD_HOST=protactinium`; the user rebuilt
  the image locally and confirmed it boots and runs `th -u` plus `TH_ROOT=/ th -e gperf -n`. The image
  script scrubs history, module links, and debug sections; the debug scan filters to executables and
  shared libraries.
- Codeberg mirror (requires a configured token or SSH key).
- Package the Mozilla CA bundle through Americium rather than copying the host bundle into the
  sysroot; add recipes for remaining hand-built packages as their build types allow.
- Completed: the rebuilt booted system ran `th -u` successfully (two recipes) and
  `TH_ROOT=/ th -e gperf -n` returned `plan: gperf` and `dry run: nothing installed`.

## Roadmap order chosen by the user
1) Thorium  2) hardware: PipeWire (sound), BlueZ (bluetooth), iwd (wifi)  3) GUI: Mesa, Wayland,
compositor  4) real logins: shadow, iproute2, procps-ng. Curl + TLS and a Thorium build are now in
the sysroot; next are live-boot validation and packaging the manually installed dependencies.

## How to work with this user
Teach and explain, do not just paste. Give complete files with TODO blocks left for the user to fill
in. Repeat full code when asked instead of pointing to earlier messages. Chain multi-line commands
with && or ;. Assume the working directory is ~/protein unless stated. Check which shell the pasted
prompt shows. Do not say the project is too hard. The user types code by hand from the chat, so typos
are the usual cause of build errors: ask for the first error line and compare with the intended code.
