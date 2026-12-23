# Protactinium (codename "protein") - project handoff

State as of 2026-12-20. This file consolidates the project overview, bootstrap history, Americium,
Thorium recipe types, TLS/curl build procedure, live-system results, and current remaining work.
The full detailed Americium/TLS/curl session record is included near the end so this handoff works
on its own when copied into another chat.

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

## OpenRC experiment
On 2026-12-20, OpenRC was built in the sysroot and booted as PID 1 from a third GRUB entry. The
versioned host-side service file is `etc/init.d/serial-login`; it runs `/usr/sbin/agetty` on `ttyS0`
with root autologin through `/usr/local/sbin/pa-login`, fixed `vt100` terminal type, and the existing
serial baud list. Its OpenRC dependencies are `need localmount` and `after bootmisc`. The user
confirmed the OpenRC boot and serial login worked. Systemd remains the default GRUB entry; OpenRC is
an alternate development boot path, not a replacement.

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
build types autotools/meson/make/wheel plus verified raw files (per detailed record below).

Install database fixes now scope records to `$TH_ROOT/var/lib/thorium/db/<pkg>.files`. Reinstalls
remove obsolete recorded files, and a failed copy leaves the old manifest in place while cleaning
new-only partial files where possible. Old `db/*.files` records need manual migration to the matching
install root; do not combine records from different roots.
Record format: line 1 version=..., line 2 deps=..., then one relative path per line.
Recipe format: key=value, # comments; name, version, source, sha256 (64 lowercase hex), deps,
configure, plus optional type, meson_options, make_args, and `install_path` for `type=file`.

Safety rules used throughout: names and paths from files or argv are untrusted (th_plain_name,
th_safe_relpath); check snprintf return values; check every exit status; never leave an unverified
file in the cache; publish the install record only after copy and stale-file cleanup; verify before
swap. Recipes are code: protect the Americium repo
(2FA, later branch protection and a signed index that th verifies).

## Releases and privacy
Git history was rewritten to the GitHub noreply address and the GitHub repo was recreated. Keep the
privacy setting for command-line pushes on. Codeberg's `main` mirror now includes Protactinium
commit `68da1b4`.
GPL: releases must point to the exact upstream sources (SOURCES.sha256 and recipes).

## Open items
- `iproute2`, `kbd`, and `procps-ng` are installed in the sysroot. The user rebuilt and booted the
  image; `sysctl`, keyboard setup, loopback, DHCP, and `ip addr` worked. Their recipes and `bison`
  and `flex` build dependencies are committed and pushed to Americium as `b367b21`.
- `/etc/fstab` is now in the project `etc/` overlay to address OpenRC's missing-fstab warnings;
  rebuilding and booting an image with it is still pending.
- Test a minimal Hyprland GUI in a disposable test image. Keep GUI packages and startup out of the
  normal image; v0.2 beta remains a terminal-only system with OpenRC as default.
- Verify the tracked `/etc/fstab` fix and GUI test, then prepare v0.2 beta. The `0.x` series is
  pre-1.0 beta work; 1.x and 2.x are intended as polished releases. The kernel may change before
  those major releases.
- Add any further hand-built package recipes to Americium after the v0.2 image is complete.

### Disposable Hyprland experiment

The GUI experiment lives only under ignored `build/gui-test-sysroot/` and
`build/gui-test-sources/`; it has not touched `build/sysroot/` or Americium. In that copy, CMake
3.31.9, hyprwayland-scanner 0.4.0, Wayland 1.24.0, Wayland protocols 1.45, xkbcommon 1.13.3,
xkeyboard-config 2.49, GLib 2.82.5, Pixman 0.46.0, Cairo 1.18.2, Pango 1.56.1, FreeType 2.13.3,
fontconfig 2.16.0, HarfBuzz 10.2.0, FriBidi 1.0.16, libdrm 2.4.132, libinput 1.33.0, libevdev
1.14.0, seatd/libseat 0.9.3, and libdisplay-info 0.2.0 have built and installed. The hyprutils
0.11.0 and hyprlang 0.6.7 libraries are installed too.

Hyprland itself is not yet configured or built. Aquamarine still needs GBM/EGL, and Hyprland's
remaining dependencies include hyprcursor (including librsvg) and hyprgraphics. The disposable
image has not been assembled or booted. The Codex container has `no_new_privs`, so `sudo` cannot
mount/create the image; the final image build and QEMU check must run in the user's normal host
session. The separate GUI launcher uses QEMU `-snapshot` so guest disk writes are discarded.

Completed during the Dec 20 session: Thorium records are scoped to their install roots, obsolete
files are removed on reinstall, and failed copies retain the previous manifest. The user rebuilt and
booted the image, ran `th -u` (two recipes), then successfully installed gperf twice with `TH_ROOT=/`.
The v0.1.0 release image and checksum assets were refreshed before the later OpenRC experiment; the
compressed image SHA-256 at that time was
`a55c0c7d392c62e2f2cc553ee20c4ab7de2f8ec6fde46c1803b65ac27cb30d84`. `gh release upload` returned
success; a follow-up release listing could not reach GitHub's API because DNS failed.

The OpenRC image was built and booted successfully afterward. Keep v0.1.0 as the release made before
OpenRC. The current source selects OpenRC as the default boot entry; the missing utility commands
seen during boot are being packaged before the v0.2 image is prepared.

### OpenRC utility recipes

Americium now contains `iproute2` 7.3.0, `kbd` 2.10.0, and `procps-ng` 4.0.8, plus `bison` 3.8.2
and `flex` 2.6.4 as parser-generator dependencies. Thorium built and installed the chain into
`/tmp/pa-tool-package-check`; verified paths included `/usr/sbin/ip`, `/usr/sbin/sysctl`,
`/usr/bin/loadkeys`, `/usr/bin/dumpkeys`, and `/usr/bin/kbd_mode`. The user later installed the
runtime packages in the real sysroot and confirmed the related OpenRC services and `ip addr` work.
The recipe commit is `b367b21` on Americium `main`.

Pinned source SHA-256 values:

- iproute2 7.3.0: `5c1789d290bba048a6135ed1ab81b0402dd0fb528d1f1421765c42b1fc3d6289`
- kbd 2.10.0: `6e5ca4f8d76ee9e3a8db700b667f13e12aac9933828a64e1aaad93d26be9b479`
- procps-ng 4.0.8: `a809a371a568a35d7d827ab585061e0cea344b2967c3af864cfd3d3ba3c2d0b3`
- bison 3.8.2: `9bba0214ccf7f1079c5d59210045227bcf619519840ebfa80cd3849cff5a5bf2`
- flex 2.6.4: `e87aae032bf07c26f85ac0ed3250998c37621d95f8bd748b31f15b33c45ee995`

The iproute2 and kbd hashes match the [kernel.org checksum lists](https://www.kernel.org/pub/linux/utils/).
The procps-ng archive signature was verified against the upstream release signer. The bison and
flex recipe hashes were cross-checked against upstream/release-source references during preparation.

## CA certificates package
Thorium now supports `type=file` recipes. The recipe parser requires `install_path` for this type,
rejects unsafe relative paths, and the builder stages the verified raw source with mode 0644 without
unpacking it or running a shell. Americium commit `f46cb4d` adds `ca-certificates`, pinned to curl's
dated Mozilla-derived PEM bundle `cacert-2026-12-03.pem`, with upstream-published SHA-256
`e356a5219f234da64b8589947e3a6f1ed9fc0906358c8d354d804bf3c0ff2f12`. The curl-published checksum
was downloaded and matched locally. The target Thorium binary was rebuilt and installed into the
sysroot; the package successfully installed into a temporary root and its installed file matched
that hash. Curl notes that this Mozilla-derived PEM omits Firefox's CA name constraints. The
unprivileged bubblewrap sysroot could not install it into `TH_ROOT=/` because its `/var/lib` directory
is owned by `nobody`; a rootful chroot or the booted system is needed for that final system install.
Protactinium commit `68da1b4` adds file-recipe support and is mirrored to Codeberg; Americium commit
`f46cb4d` publishes the CA recipe.

## Roadmap order chosen by the user
1) Thorium  2) hardware: PipeWire (sound), BlueZ (bluetooth), iwd (wifi)  3) GUI: Mesa, Wayland,
compositor  4) real logins: shadow, iproute2, procps-ng. Curl + TLS, a Thorium build, live boot
validation, a CA bundle recipe, and the Codeberg mirror are complete; remaining hand-built packages
can be added as recipes.

## How to work with this user
Teach and explain, do not just paste. Give complete files with TODO blocks left for the user to fill
in. Repeat full code when asked instead of pointing to earlier messages. Chain multi-line commands
with && or ;. Assume the working directory is ~/protein unless stated. Check which shell the pasted
prompt shows. Do not say the project is too hard. The user types code by hand from the chat, so typos
are the usual cause of build errors: ask for the first error line and compare with the intended code.


## Detailed Americium, recipe-type, TLS, and curl record


This document records the Americium recipe repository, Thorium updater and build types, and the OpenSSL/curl bootstrap performed in the Protactinium project so another session can resume or reproduce the work. It is written for this checkout, currently at `/home/p079/protein`, with the sysroot at `build/sysroot`.

### Goal and result

The goal was to put a TLS library and curl/libcurl into Protactinium's sysroot, then build Thorium with that sysroot's compiler and use `th -u` from the sysroot to fetch Americium over HTTPS.

Completed results:

- OpenSSL 3.5.10 built and installed into `build/sysroot`.
- curl 8.24.0 and shared libcurl built and installed into `build/sysroot`.
- Thorium built with the sysroot's GCC and linked to the sysroot's `libcurl.so.4`, `libssl.so.3`, `libcrypto.so.3`, and `libz.so.1`.
- Curl performed a GitHub HTTPS request, followed the GitHub-to-codeload redirect, and downloaded the Americium archive.
- Thorium ran `th -u` from a bubblewrap root view of the sysroot and fetched two recipes. Its gperf dry-run plan succeeded.

The build used a bubblewrap root view because `sudo chroot` required an interactive password. Bubblewrap exposed `build/sysroot` as `/`, so programs ran against the sysroot's binaries, libraries, `/etc`, and `/usr`; writes to `/usr` went directly into the sysroot. This was not a privileged `chroot(2)` session.

### Ordered step list

This is the short execution order. The sections below contain the exact commands, outputs, and failure recovery details.

1. Inspect the sysroot: confirm its GCC, Perl, Make, zlib, pip, resolver link, and whether curl/OpenSSL are already present.
2. Select supported upstream versions and download the OpenSSL/curl source archives, signatures, keys, and published checksum into `src/tarballs/`.
3. Verify the archive signatures and OpenSSL checksum; compare signing fingerprints with the upstream release pages.
4. Since interactive `sudo chroot` is unavailable, prepare a bubblewrap root view of `build/sysroot`, with `/proc`, `/dev`, a temporary `/run` resolver file, target `PATH`, and pkg-config settings.
5. Copy the verified archives and a CA bundle into a unique temporary work directory under the sysroot.
6. Configure, compile, and install OpenSSL with the sysroot GCC; install the SSL directories and CA bundle.
7. Configure curl against OpenSSL and zlib, disable optional libpsl, compile, and install its executable, shared library, headers, and pkg-config file.
8. Verify curl's linked TLS backend and use it to fetch the Americium archive over HTTPS, including GitHub's redirect to codeload.
9. Copy Thorium's C/header sources and Makefile into a clean sysroot temporary directory; build there and inspect its dynamic dependencies.
10. Run `th -u` from that build, then run `TH_ROOT=/ ./th -e gperf -n` and confirm the two recipes were fetched and the plan is `gperf`.
11. Record the versions, install paths, test outcomes, permission workarounds, and remaining CA-certificate packaging work in the project handoff files.

### Americium repository creation

The package recipes were moved out of Protactinium into a separate public repository because recipes change more frequently than Thorium's code. Americium follows the project's element/actinide naming style. Thorium does not need Git on the target system: it downloads a GitHub branch archive over HTTPS.

The GitHub account's privacy-safe author identity was configured globally before creating the clone (name `enderboii829`, and the GitHub noreply address as the email).

The repository was created and cloned with:

```sh
cd ~
gh repo create Americium --public --license gpl-3.0 \
  --description "Package recipes for Protactinium (Thorium)" --clone
mkdir -p ~/Americium/recipes
cp ~/protein/thorium/recipes/gperf.recipe ~/Americium/recipes/
cp ~/protein/thorium/recipes/m4.recipe ~/Americium/recipes/
```

`recipes/gperf.recipe` had `deps=` with no dependencies. The Americium README documents one `key=value` recipe per file, the package fields, and the requirement to use an upstream-published checksum/signature for each source tarball. Both recipes omit `type=`, so they use Thorium's default Autotools build type.

The initial Americium seed commit was pushed to `main` as `381421a`. Later README updates documenting build types were pushed as `cba162c` and `a6aeb5c`. The public repo is [github.com/enderboii829/Americium](https://github.com/enderboii829/Americium).

### Thorium recipe updater (`th -u`)

#### Recipe source configuration

- `TH_RECIPE_DIR` selects the recipe directory. If unset or empty, Thorium reads `repo/recipes` relative to its current working directory.
- `TH_REPO_URL` selects the repository archive URL. If unset or empty, the default points to the Americium `main` branch archive.
- The updater accepts only URLs beginning with `https://`.
- curl follows redirects only to HTTPS. GitHub's archive URL redirects to `codeload.github.com`, also over HTTPS.

Recipe lookup was changed in both dependency planning (`deps.c`) and package entry (`enter.c`). The old fixed `TH_RECIPE_DIR` macro was removed. `th_recipe_dir()` in `util.c` centralizes the environment override and default. `main.c`, `update.c`, `update.h`, and the Thorium Makefile gained the update command.

#### Update algorithm

`th -u` performs the following steps:

1. Read `TH_REPO_URL` or use the default Americium GitHub archive URL.
2. Reject non-HTTPS URLs before attempting a download.
3. Fetch the archive to `cache/repo.tar.gz` using Thorium's existing libcurl fetch code.
4. Remove stale `repo.new` / `repo.old` paths and unpack with `tar --strip-components=1` into `repo.new`.
5. Open `repo.new/recipes` and validate each `*.recipe`: safe filename stem, recipe syntax, required fields, SHA-256 format, supported `type=` value, and recipe `name` matching its filename.
6. Reject an empty recipe directory.
7. Rename current `repo/` to `repo.old` when it exists, rename validated `repo.new` into `repo/`, restore the old path if the second rename fails, then remove `repo.old`.

The transport is authenticated, but the recipe set has no signature/index hash yet. Recipes are executable build instructions; a repository controller can change a source and its hash or select malicious build options. Protect the GitHub account/repository with 2FA and later add branch protection plus a signed index verified by Thorium.

Recipes were removed from `thorium/recipes/`; `/thorium/repo/` is ignored. The recipe archive's top-level directory is removed during unpacking. Thorium's `th_run()` child path was corrected to `chdir()` only when a working directory is supplied and then always `execvp()`; this is needed for its `tar` and `rm` operations.

#### Updater checks performed

These checks were run from `~/protein/thorium`:

1. `./th -u` returned status 0, installed two recipes, left `repo/` with `LICENSE`, `README.md`, and `recipes/`, and left no `repo.new` or `repo.old`. A second `./th -u` worked with an existing `repo/`. `./th -e gperf -n` printed `plan: gperf`.
2. An `http://` `TH_REPO_URL` was refused with status 1 and no fetch attempt.
3. A nonexistent GitHub branch returned status 1 and left the current gperf/m4 recipe set intact.
4. A temporary `bad` branch with `recipes/junk.recipe` containing `junk` was rejected at `repo.new/recipes/junk.recipe:1: expected key=value`; status was 1, the old recipes remained, and `repo.new` was removed. The temporary local and remote branch was deleted.
5. `TH_RECIPE_DIR=~/Americium/recipes ./th -e m4 -n` planned `m4` from the clone.

The public tarball was also inspected; it contained `Americium-main/`, `LICENSE`, `README.md`, and the two recipe files. Protactinium commit `56030b9` implemented the updater and was pushed to `main`.

### Thorium recipe build types

The recipe parser now accepts optional `type=`. Empty/unset `type=` remains backward-compatible and means `autotools`. Supported values are `autotools`, `meson`, `make`, `wheel`, and `file`; unsupported values fail recipe parsing. `threcipe` prints the selected type and extra fields.

Recipe fields and command behavior:

| Field | Used by | Meaning |
|---|---|---|
| `type` | all | `autotools` (default), `meson`, `make`, `wheel`, or `file` |
| `configure` | Autotools | Space/tab-separated arguments passed to `./configure` |
| `meson_options` | Meson | Space/tab-separated extra arguments to `meson setup` |
| `make_args` | plain Make | Space/tab-separated arguments passed to build and install `make` invocations |
| `install_path` | file | Safe relative destination path under `$TH_ROOT`; the verified raw source is installed with mode 0644 |

Arguments are split into `argv` words and executed without a shell. Quoting/escaping within these fields is not implemented. All builds install into the same absolute Thorium staging directory, after which the existing file-record and install steps run.

Build flow by type:

- **Autotools:** `./configure <configure args>`, `make -jN`, then `make DESTDIR=<stage> install`. This remains the default for old recipes.
- **Meson:** remove stale `.thorium-meson-build`, run `meson setup .thorium-meson-build <meson_options> --prefix=/usr`, `meson compile -C .thorium-meson-build -j N`, then `meson install -C .thorium-meson-build --destdir <stage>`. Meson and Ninja must be installed in the build environment.
- **Plain Make:** run `make -jN <make_args> prefix=/usr`, then `make DESTDIR=<stage> <make_args> prefix=/usr install`. Recipes can supply make variables such as `PREFIX=/usr` in `make_args` for projects that use an uppercase variable.
- **Python wheel:** run `python3 -m pip install --no-deps --no-build-isolation --no-compile --root <stage> --prefix=/usr .` from the extracted source tree. Python, pip, and the package's build backend must already be present; build isolation and dependency fetching are disabled.
- **File:** do not unpack the verified source. Copy it into the per-package build directory, then run `install -D -m 0644 <source-file> <stage>/<install_path>`. The recipe must give `install_path`; no build script or shell is run.

`recipe.h` gained the fields, `recipe.c` parses and validates them, and `build.c` dispatches the build/install steps. `Makefile` already recompiles `threcipe` from `recipe.c`; `threcipe.c` displays the fields. Root README, Americium README, and `NOTES.md` document the types.

#### Build-type checks performed

Thorium rebuilt cleanly with:

```sh
cd ~/protein/thorium
make clean && make
```

A temporary integration harness, `/tmp/test_thoriam_build_types.py`, generated local source archives and recipe files and served them over localhost HTTP. It ran real configure scripts and Makefiles for default Autotools and plain Make. Small mock `meson` and `python3 -m pip` executables checked Meson/wheel argument construction and staging because the host had no Meson/Ninja and its Python had no pip. All four package fixture installs returned status 0; an unknown `type=` returned status 1 with the supported-type message. The real existing gperf recipe still planned successfully and `threcipe` reported `type: autotools`.

This check did not verify an actual Meson build or a real pip wheel build. The sysroot itself later proved to contain pip, but Meson/Ninja were not built as part of this task.

Protactinium commit `f5b9552` implemented the build types. Americium documentation commits `cba162c` and `a6aeb5c` describe the new fields and required tools.

### Upstream versions and source verification

Versions selected on 2026-12-18:

- OpenSSL 3.5.10, the current 3.5 LTS release on the [official OpenSSL downloads page](https://openssl-library.org/source/index.html).
- curl 8.24.0, the current release shown on the [official curl downloads page](https://curl.se/download.html).

Archives and verification files were downloaded into `src/tarballs/`:

- `openssl-3.5.10.tar.gz`
- `openssl-3.5.10.tar.gz.asc`
- `openssl-3.5.10.tar.gz.sha256`
- `pubkeys.asc` (OpenSSL's published release keys)
- `curl-8.24.0.tar.xz`
- `curl-8.24.0.tar.xz.asc`
- `curl-release-key.asc` (Daniel Stenberg's public key, fetched by fingerprint)

OpenSSL's published checksum was:

```text
809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03  openssl-3.5.10.tar.gz
```

The OpenSSL signature verified against signing subkey `C46ED3F2CBEFDA1FDAADA44264ED7B1DCCE71CB2`, whose primary fingerprint is `B146647E45A7B33947AB226B2A2C87D161692D40`, published as the canonical trust anchor on the [OpenSSL source page](https://openssl-library.org/source/index.html). Curl's archive signature verified with Daniel Stenberg's key fingerprint `27EDEAF22F3ABCEB50DB9A125CC908FDB71E12C2`; curl documents its signed releases and key on its [verification page](https://curl.se/docs/verify.html).

GPG commands used from `src/tarballs/`:

```sh
mkdir -p /tmp/protein-gpg-check
chmod 700 /tmp/protein-gpg-check
gpg --homedir /tmp/protein-gpg-check --batch --no-autostart \
    --import pubkeys.asc curl-release-key.asc
gpg --homedir /tmp/protein-gpg-check --batch --no-autostart --with-colons --fingerprint
sha256sum -c openssl-3.5.10.tar.gz.sha256
gpg --homedir /tmp/protein-gpg-check --batch --no-autostart \
    --verify openssl-3.5.10.tar.gz.asc openssl-3.5.10.tar.gz
gpg --homedir /tmp/protein-gpg-check --batch --no-autostart \
    --verify curl-8.24.0.tar.xz.asc curl-8.24.0.tar.xz
```

The first GPG attempt failed because the temporary homedir did not exist and GPG could not start `gpg-agent` in the restricted execution environment. Creating the directory allowed the import to complete; using `--no-autostart` avoided the agent issue during fingerprint display and verification. Both signatures were reported as good. GPG displayed the expected "not certified with a trusted signature" warning because the imported keys were not in a personal trust database. The fingerprints were checked against the upstream pages above.

### Initial sysroot state

Before the build, the sysroot already contained:

- Protactinium's own GCC (`/usr/bin/gcc`, target triple `x86_64-pa-linux-gnu`).
- Perl, Make, binutils, Python 3.15 with pip, zlib headers and library, and `pkg-config` (`pkgconf`).
- No installed curl, libcurl, OpenSSL headers, libssl, or libcrypto.

`build/sysroot/etc/resolv.conf` was a symlink to `/run/systemd/resolve/stub-resolv.conf`, which was absent when the sysroot was not booted. The host's real upstream resolver list was available at `/run/systemd/resolve/resolv.conf`.

The sysroot was about 3.6 GB before this work. The existing `build_protein.sh` excludes `/tmp/*` when staging the image, so temporary source builds under the sysroot's `/tmp` do not get copied into the boot image.

### Bubblewrap root-view wrapper

`sudo chroot build/sysroot ...` could not run non-interactively: sudo requested a terminal and password. No password was collected. A temporary wrapper at `/tmp/pa_chroot_run.sh` used bubblewrap to expose the sysroot as the process root, mount `/proc` and `/dev`, and provide a temporary `/run` resolver file populated from the host resolver configuration.

The wrapper used was:

```bash
#!/usr/bin/env bash
set -euo pipefail

sysroot=/home/p079/protein/build/sysroot
exec 3</run/systemd/resolve/resolv.conf

exec bwrap \
  --bind "$sysroot" / \
  --proc /proc \
  --dev /dev \
  --tmpfs /run \
  --dir /run/systemd \
  --dir /run/systemd/resolve \
  --file 3 /run/systemd/resolve/stub-resolv.conf \
  --clearenv \
  --setenv PATH /usr/bin:/usr/sbin:/bin:/sbin \
  --setenv HOME /tmp \
  --setenv LANG C \
  --setenv LC_ALL C \
  --setenv MAKEFLAGS -j4 \
  --setenv PKG_CONFIG_LIBDIR /usr/lib/pkgconfig:/usr/share/pkgconfig \
  "$@"
```

The temporary `/run` exists only for each bubblewrap process. It is not the resolver configuration installed in the sysroot. The actual `/etc/resolv.conf` symlink remains unchanged.

### Temporary build area and CA bundle

The following unique build directory was created inside the sysroot:

```text
/tmp/pa-curl-tls-20261218/
```

The verified source archives and the host CA bundle were copied there:

```sh
mkdir -p build/sysroot/tmp/pa-curl-tls-20261218
cp src/tarballs/openssl-3.5.10.tar.gz build/sysroot/tmp/pa-curl-tls-20261218/
cp src/tarballs/curl-8.24.0.tar.xz build/sysroot/tmp/pa-curl-tls-20261218/
cp /etc/pki/ca-trust/extracted/pem/tls-ca-bundle.pem \
   build/sysroot/tmp/pa-curl-tls-20261218/ca-bundle.pem
```

The host CA bundle was initially installed in the sysroot at `/etc/ssl/certs/ca-certificates.crt`; OpenSSL's `/etc/ssl/cert.pem` points to that path. The later Americium `ca-certificates` recipe provides a hash-pinned Mozilla-derived update for this file.

### OpenSSL build

OpenSSL was built from the verified source archive inside the bubblewrap root view, with the sysroot GCC and baseline x86-64 code generation:

```sh
/tmp/pa_chroot_run.sh /usr/bin/bash --noprofile --norc -c '
  set -e
  work=/tmp/pa-curl-tls-20261218
  mkdir -p "$work/openssl"
  tar -xzf "$work/openssl-3.5.10.tar.gz" --strip-components=1 -C "$work/openssl"
  cd "$work/openssl"
  CFLAGS="-O2 -march=x86-64 -mtune=generic" \
    ./Configure linux-x86_64 --prefix=/usr --openssldir=/etc/ssl \
      --libdir=lib shared no-tests no-docs
  make -j4
  make install_sw
  make install_ssldirs
  mkdir -p /etc/ssl/certs
  cp "$work/ca-bundle.pem" /etc/ssl/certs/ca-certificates.crt
  ln -sf certs/ca-certificates.crt /etc/ssl/cert.pem
  openssl version -a
'
```

The first `make install_sw` reached the CMake export step and failed because the pre-existing `/usr/lib/cmake` directory was owned by `nobody` and not writable by the build user. The OpenSSL libraries, headers, executable, and pkg-config files had already installed. The install was rerun with its optional CMake export moved to a writable path:

```sh
/tmp/pa_chroot_run.sh /usr/bin/bash --noprofile --norc -c '
  set -euo pipefail
  cd /tmp/pa-curl-tls-20261218/openssl
  make install_sw CMAKECONFIGDIR=/usr/share/cmake/OpenSSL
  make install_ssldirs
  mkdir -p /etc/ssl/certs
  cp /tmp/pa-curl-tls-20261218/ca-bundle.pem /etc/ssl/certs/ca-certificates.crt
  ln -sf certs/ca-certificates.crt /etc/ssl/cert.pem
  openssl version
'
```

OpenSSL completed as version `3.5.10`, with `OPENSSLDIR=/etc/ssl`, shared libraries in `/usr/lib`, headers in `/usr/include/openssl`, and pkg-config files in `/usr/lib/pkgconfig`.

### curl/libcurl build

The first curl configure attempt stopped because configure enabled optional libpsl detection and libpsl is not installed in the sysroot. The retry explicitly disabled that optional feature. curl was configured for OpenSSL, zlib, the installed CA bundle, shared libcurl, and no static library:

```sh
/tmp/pa_chroot_run.sh /usr/bin/bash --noprofile --norc -c '
  set -euo pipefail
  work=/tmp/pa-curl-tls-20261218
  mkdir -p "$work/curl"
  tar -xf "$work/curl-8.24.0.tar.xz" --strip-components=1 -C "$work/curl"
  cd "$work/curl"
  CFLAGS="-O2 -march=x86-64 -mtune=generic" \
    ./configure --prefix=/usr --with-openssl=/usr --with-zlib=/usr \
      --with-ca-bundle=/etc/ssl/certs/ca-certificates.crt \
      --with-ca-path=/etc/ssl/certs --enable-shared --disable-static \
      --without-libpsl
  make -j4
'
```

Configure reported OpenSSL support, zlib support, shared libcurl, and the CA bundle path. It warned that the CA directory had no hashed certificate entries; the configured CA bundle file is the trust source and was verified by the successful HTTPS request.

`make install` installed libcurl first, then stopped while installing documentation's `libcurl.m4` into `/usr/share/aclocal`; that existing directory was also not writable by the build user. For Thorium, the required binary, library, pkg-config file, and public headers were installed directly with the generated Make targets:

```sh
/tmp/pa_chroot_run.sh /usr/bin/bash --noprofile --norc -c '
  set -euo pipefail
  cd /tmp/pa-curl-tls-20261218/curl
  make install-exec
  make install-pkgconfigDATA
  make -C include/curl install-pkgincludeHEADERS
  curl --version
  pkg-config --modversion libcurl openssl
'
```

Confirmed files include `/usr/bin/curl`, `/usr/lib/libcurl.so.4`, `/usr/lib/pkgconfig/libcurl.pc`, and `/usr/include/curl/curl.h`. `curl --version` reported:

```text
curl 8.24.0 ... libcurl/8.24.0 OpenSSL/3.5.10
Protocols: ... http https ...
Features: ... libz SSL ...
```

The optional Automake macro and parts of the documentation were not installed. They are not required for Thorium's libcurl build or for the curl executable to run.

### HTTPS and archive verification inside the sysroot

A real request to the Americium archive returned GitHub's HTTPS redirect to `codeload.github.com`, with valid TLS. A second request followed the redirect and downloaded the archive inside the sysroot:

```sh
/tmp/pa_chroot_run.sh /usr/bin/bash --noprofile --norc -c '
  set -euo pipefail
  url=https://github.com/enderboii829/Americium/archive/refs/heads/main.tar.gz
  out=/tmp/pa-curl-tls-20261218/americium.tar.gz
  curl --fail --location --silent --show-error --output "$out" "$url"
  tar -tzf "$out" | head -10
'
```

The archive listing began with `Americium-main/`, `LICENSE`, `README.md`, and `recipes/gperf.recipe` / `recipes/m4.recipe`.

### Build and run Thorium inside the sysroot

Only Thorium's `Makefile` and `.c` / `.h` files were copied into a clean temporary source tree, avoiding host-built `.o` files and host binaries:

```sh
mkdir -p build/sysroot/tmp/pa-curl-tls-20261218/thorium/src
cp thorium/Makefile build/sysroot/tmp/pa-curl-tls-20261218/thorium/
cp thorium/src/*.c thorium/src/*.h \
   build/sysroot/tmp/pa-curl-tls-20261218/thorium/src/
```

Then Thorium was compiled and its dynamic dependencies checked within the sysroot root view:

```sh
/tmp/pa_chroot_run.sh /usr/bin/bash --noprofile --norc -c '
  set -e
  cd /tmp/pa-curl-tls-20261218/thorium
  make clean
  make
  ldd ./th
  ./th --help
'
```

`ldd ./th` resolved the sysroot's `/usr/lib/libcurl.so.4`, `libssl.so.3`, `libcrypto.so.3`, and `libz.so.1`. Thorium's help showed `-u`, `-e`, and `-r`.

Thorium then downloaded the actual repository and planned gperf:

```sh
/tmp/pa_chroot_run.sh /usr/bin/bash --noprofile --norc -c '
  set -e
  cd /tmp/pa-curl-tls-20261218/thorium
  ./th -u
  TH_ROOT=/ ./th -e gperf -n
  find repo -maxdepth 2 -type f -print | sort
  ldd ./th
'
```

Observed result:

```text
updated: 2 recipes in repo/recipes
plan: gperf
dry run: nothing installed
repo/LICENSE
repo/README.md
repo/recipes/gperf.recipe
repo/recipes/m4.recipe
```

### Later Thorium install fixes and release work

After the TLS/bootstrap work, Thorium's installed-package database was moved from the process working
directory into each install root at `var/lib/thorium/db/`. Reinstall now removes files recorded by the
old version but absent from the new manifest. The new manifest is published only after copying and
obsolete-file cleanup; copy failure retains the old manifest and attempts to remove newly introduced
partial files. Records from the old global `db/` location require manual migration only if such files
exist, and records must be moved only into the root they describe.

Thorium was rebuilt for the host and sysroot. The target binary was installed into the sysroot,
included in the rebuilt image, and exercised in the live Protactinium system: `th -u` fetched two
recipes and two successful `TH_ROOT=/ th -e gperf` installs used the root-scoped database.
The rebuilt image replaced the v0.1.0 image asset; its checksum is listed above.

### Artifacts and current state

- Verified upstream archives/signatures remain in `src/tarballs/` (ignored build inputs, not source-controlled).
- Build sources, logs, the CA staging copy, archive download, and temporary Thorium checkout remain under `build/sysroot/tmp/pa-curl-tls-20261218/`. `build_protein.sh` excludes `/tmp/*` when staging an image.
- Installed OpenSSL and curl files remain in `build/sysroot/usr`; the CA bundle remains in `build/sysroot/etc/ssl/certs/ca-certificates.crt`.
- The sysroot's `/etc/resolv.conf` symlink was not changed. Bubblewrap supplied a temporary resolver file for each run.
- `NOTES.md` and `FINISHED.md` record this work. The notes were pushed in commit `3754ddf`; the final finished-file commit list was corrected in `322fc26`.
- At the time of the TLS work, unrelated local changes were left untouched. Later work added release-image scrubbing and updated Thorium install records; see the current project status above.

#### Remaining follow-up

- Rebuild and boot-test the normal image with the tracked `/etc/fstab` and local-hook cleanup.
- Finish the isolated Hyprland dependency build, then build and boot-test the disposable GUI image.
- Publish v0.2 beta after those checks; keep the normal image terminal-only with OpenRC as default.
- Add further package recipes to Americium only after the v0.2 image work is complete.
- Optionally fix ownership/permissions for `/usr/lib/cmake` and `/usr/share/aclocal`, then rerun complete upstream install targets if the CMake exports, Automake macro, or full docs are desired.
- Add recipes for more hand-built packages and keep the chroot's curl/OpenSSL/CA store updateable through Thorium.
