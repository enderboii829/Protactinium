# Finished Work

This file summarizes your completed project milestones from `NOTES.md`, your direction in this session, and the implementation and checks completed with Codex.

For detailed commands, failure notes, verification, and handoff state covering Americium, recipe build types, OpenSSL, curl, and the sysroot bootstrap, see [TLS_CURL_BUILD_STEPS.md](TLS_CURL_BUILD_STEPS.md).

## Your project work recorded in NOTES.md

- Built and booted Protactinium's own Linux kernel in QEMU.
- Wrote an `init.c` to run as PID 1, mounted the virtual filesystems, and reached a BusyBox shell from an initramfs.
- Created a UEFI disk image with GRUB and an ext4 root filesystem, then booted it in QEMU.
- Bootstrapped binutils, GCC, glibc, and libstdc++; built userland and systemd; reached a systemd shell.
- Built Thorium (`th`) in C with SHA-256 verification, HTTPS fetching, recipe parsing, dependency planning, package builds, staging, installation records, conflict checks, and package removal.

## Your direction in this session

- Chose Americium as the separate recipe repository, specified its relationship to Protactinium and Thorium, and supplied its recipe format and trust requirements.
- Set the update design: HTTPS GitHub branch tarballs, recipe validation before replacing the current set, and `TH_RECIPE_DIR` / `TH_REPO_URL` overrides.
- Provided the update test scenarios and asked for recipe build types, their tests, and this finished-work summary.

## Codex work completed in this session

### Americium recipe repository and `th -u`

- Created and published the public [Americium recipe repository](https://github.com/enderboii829/Americium), seeded with gperf and m4 recipes and a format guide.
- Added Thorium's recipe directory override through `TH_RECIPE_DIR`, defaulting to `repo/recipes`, and the update URL override through `TH_REPO_URL`.
- Implemented `th -u`: require an HTTPS URL, fetch and unpack the GitHub branch archive into `repo.new`, validate every recipe, then swap the checked set into `repo/` with rollback on rename failure.
- Removed the in-tree recipe set and ignored Thorium's downloaded `repo/` directory.
- Updated the Protactinium and Americium READMEs and recorded the workflow in `NOTES.md`.

### Recipe build types

- Added optional `type=` values: `autotools` (the default for existing recipes), `meson`, `make`, and `wheel`.
- Added `meson_options=` and `make_args=` recipe fields and displayed them in `threcipe`.
- Implemented Meson setup/compile/install, plain Make build/install, and Python pip wheel build/install, all targeting Thorium's staging directory.
- Documented the recipe fields and required build tools in both READMEs.

### OpenSSL, curl, and Thorium in the sysroot

- Downloaded OpenSSL 3.5.10 and curl 8.24.0 source archives and verified their official signatures/checksum.
- Built OpenSSL and curl with Protactinium's GCC using baseline x86-64 flags; installed OpenSSL, curl, libcurl, headers, and pkg-config metadata in `build/sysroot`.
- Added the host CA bundle at `/etc/ssl/certs/ca-certificates.crt` for bootstrap HTTPS.
- Built Thorium against the sysroot libraries, ran `th -u` successfully inside a bubblewrap root view of the sysroot, and confirmed `TH_ROOT=/ ./th -e gperf -n` plans gperf.
- Verified curl's HTTPS request to GitHub and its redirected download from codeload. The build used the sysroot as its root filesystem because `sudo chroot` required an interactive password.

### Checks performed

- Built Thorium with `make clean && make`.
- Exercised recipe updates: successful and repeated update, HTTPS-only refusal, failed-download preservation, malformed-recipe rejection with the old set preserved, and the local recipe-directory override.
- Ran temporary package fixtures through default Autotools, plain Make, Meson staging, wheel staging, and invalid build-type rejection. Meson/Ninja and pip were unavailable on the host, so mock executables checked those command paths and staging behavior; those two paths were not exercised with the real tools.
- Confirmed the existing gperf recipe still plans successfully and defaults to Autotools.

### Published commits

- Protactinium: `56030b9` (`th -u`), `83e006c` (Phase 6i notes), `f5b9552` (recipe build types), `e1f5720` (build-type checks), `3754ddf` (OpenSSL/curl bootstrap notes).
- Americium: `381421a` (initial recipes and guide), `cba162c` and `a6aeb5c` (build-type documentation).

## Remaining roadmap

- Rebuild `init` with musl for baseline x86-64 and test with QEMU's `qemu64` CPU model.
- Add real logins and hardware support, including PipeWire, BlueZ, and iwd.
- Build a live ISO, then an installer, and later a GUI stack.
- Add stronger Americium repository protections: branch protection and a signed index verified by Thorium. Check or enable GitHub two-factor authentication for the account.
