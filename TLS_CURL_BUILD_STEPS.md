# Protactinium Session Handoff: Americium, Recipe Types, TLS, and curl

This document records the Americium recipe repository, Thorium updater and build types, and the OpenSSL/curl bootstrap performed in the Protactinium project so another session can resume or reproduce the work. It is written for this checkout, currently at `/home/p079/protein`, with the sysroot at `build/sysroot`.

## Goal and result

The goal was to put a TLS library and curl/libcurl into Protactinium's sysroot, then build Thorium with that sysroot's compiler and use `th -u` from the sysroot to fetch Americium over HTTPS.

Completed results:

- OpenSSL 3.5.10 built and installed into `build/sysroot`.
- curl 8.24.0 and shared libcurl built and installed into `build/sysroot`.
- Thorium built with the sysroot's GCC and linked to the sysroot's `libcurl.so.4`, `libssl.so.3`, `libcrypto.so.3`, and `libz.so.1`.
- Curl performed a GitHub HTTPS request, followed the GitHub-to-codeload redirect, and downloaded the Americium archive.
- Thorium ran `th -u` from a bubblewrap root view of the sysroot and fetched two recipes. Its gperf dry-run plan succeeded.

The build used a bubblewrap root view because `sudo chroot` required an interactive password. Bubblewrap exposed `build/sysroot` as `/`, so programs ran against the sysroot's binaries, libraries, `/etc`, and `/usr`; writes to `/usr` went directly into the sysroot. This was not a privileged `chroot(2)` session.

## Ordered step list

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

## Americium repository creation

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

## Thorium recipe updater (`th -u`)

### Recipe source configuration

- `TH_RECIPE_DIR` selects the recipe directory. If unset or empty, Thorium reads `repo/recipes` relative to its current working directory.
- `TH_REPO_URL` selects the repository archive URL. If unset or empty, the default points to the Americium `main` branch archive.
- The updater accepts only URLs beginning with `https://`.
- curl follows redirects only to HTTPS. GitHub's archive URL redirects to `codeload.github.com`, also over HTTPS.

Recipe lookup was changed in both dependency planning (`deps.c`) and package entry (`enter.c`). The old fixed `TH_RECIPE_DIR` macro was removed. `th_recipe_dir()` in `util.c` centralizes the environment override and default. `main.c`, `update.c`, `update.h`, and the Thorium Makefile gained the update command.

### Update algorithm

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

### Updater checks performed

These checks were run from `~/protein/thorium`:

1. `./th -u` returned status 0, installed two recipes, left `repo/` with `LICENSE`, `README.md`, and `recipes/`, and left no `repo.new` or `repo.old`. A second `./th -u` worked with an existing `repo/`. `./th -e gperf -n` printed `plan: gperf`.
2. An `http://` `TH_REPO_URL` was refused with status 1 and no fetch attempt.
3. A nonexistent GitHub branch returned status 1 and left the current gperf/m4 recipe set intact.
4. A temporary `bad` branch with `recipes/junk.recipe` containing `junk` was rejected at `repo.new/recipes/junk.recipe:1: expected key=value`; status was 1, the old recipes remained, and `repo.new` was removed. The temporary local and remote branch was deleted.
5. `TH_RECIPE_DIR=~/Americium/recipes ./th -e m4 -n` planned `m4` from the clone.

The public tarball was also inspected; it contained `Americium-main/`, `LICENSE`, `README.md`, and the two recipe files. Protactinium commit `56030b9` implemented the updater and was pushed to `main`.

## Thorium recipe build types

The recipe parser now accepts optional `type=`. Empty/unset `type=` remains backward-compatible and means `autotools`. Supported values are `autotools`, `meson`, `make`, and `wheel`; unsupported values fail recipe parsing. `threcipe` prints the selected type (including the Autotools default) and the extra fields.

Recipe fields and command behavior:

| Field | Used by | Meaning |
|---|---|---|
| `type` | all | `autotools` (default), `meson`, `make`, or `wheel` |
| `configure` | Autotools | Space/tab-separated arguments passed to `./configure` |
| `meson_options` | Meson | Space/tab-separated extra arguments to `meson setup` |
| `make_args` | plain Make | Space/tab-separated arguments passed to build and install `make` invocations |

Arguments are split into `argv` words and executed without a shell. Quoting/escaping within these fields is not implemented. All builds install into the same absolute Thorium staging directory, after which the existing file-record and install steps run.

Build flow by type:

- **Autotools:** `./configure <configure args>`, `make -jN`, then `make DESTDIR=<stage> install`. This remains the default for old recipes.
- **Meson:** remove stale `.thorium-meson-build`, run `meson setup .thorium-meson-build <meson_options> --prefix=/usr`, `meson compile -C .thorium-meson-build -j N`, then `meson install -C .thorium-meson-build --destdir <stage>`. Meson and Ninja must be installed in the build environment.
- **Plain Make:** run `make -jN <make_args> prefix=/usr`, then `make DESTDIR=<stage> <make_args> prefix=/usr install`. Recipes can supply make variables such as `PREFIX=/usr` in `make_args` for projects that use an uppercase variable.
- **Python wheel:** run `python3 -m pip install --no-deps --no-build-isolation --no-compile --root <stage> --prefix=/usr .` from the extracted source tree. Python, pip, and the package's build backend must already be present; build isolation and dependency fetching are disabled.

`recipe.h` gained the fields, `recipe.c` parses and validates them, and `build.c` dispatches the build/install steps. `Makefile` already recompiles `threcipe` from `recipe.c`; `threcipe.c` was updated to display the fields. Root README, Americium README, and `NOTES.md` were updated.

### Build-type checks performed

Thorium rebuilt cleanly with:

```sh
cd ~/protein/thorium
make clean && make
```

A temporary integration harness, `/tmp/test_thoriam_build_types.py`, generated local source archives and recipe files and served them over localhost HTTP. It ran real configure scripts and Makefiles for default Autotools and plain Make. Small mock `meson` and `python3 -m pip` executables checked Meson/wheel argument construction and staging because the host had no Meson/Ninja and its Python had no pip. All four package fixture installs returned status 0; an unknown `type=` returned status 1 with the supported-type message. The real existing gperf recipe still planned successfully and `threcipe` reported `type: autotools`.

This check did not verify an actual Meson build or a real pip wheel build. The sysroot itself later proved to contain pip, but Meson/Ninja were not built as part of this task.

Protactinium commit `f5b9552` implemented the build types. Americium documentation commits `cba162c` and `a6aeb5c` describe the new fields and required tools.

## Upstream versions and source verification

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

## Initial sysroot state

Before the build, the sysroot already contained:

- Protactinium's own GCC (`/usr/bin/gcc`, target triple `x86_64-pa-linux-gnu`).
- Perl, Make, binutils, Python 3.15 with pip, zlib headers and library, and `pkg-config` (`pkgconf`).
- No installed curl, libcurl, OpenSSL headers, libssl, or libcrypto.

`build/sysroot/etc/resolv.conf` was a symlink to `/run/systemd/resolve/stub-resolv.conf`, which was absent when the sysroot was not booted. The host's real upstream resolver list was available at `/run/systemd/resolve/resolv.conf`.

The sysroot was about 3.6 GB before this work. The existing `build_protein.sh` excludes `/tmp/*` when staging the image, so temporary source builds under the sysroot's `/tmp` do not get copied into the boot image.

## Bubblewrap root-view wrapper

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

## Temporary build area and CA bundle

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

The host CA bundle was installed in the sysroot at `/etc/ssl/certs/ca-certificates.crt`. OpenSSL's `/etc/ssl/cert.pem` points to that bundle. This provides trust anchors for the bootstrap HTTPS request; a future `ca-certificates` package should own and update the trust store.

## OpenSSL build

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

## curl/libcurl build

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

## HTTPS and archive verification inside the sysroot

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

## Build and run Thorium inside the sysroot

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

## Artifacts and current state

- Verified upstream archives/signatures remain in `src/tarballs/` (ignored build inputs, not source-controlled).
- Build sources, logs, the CA staging copy, archive download, and temporary Thorium checkout remain under `build/sysroot/tmp/pa-curl-tls-20261218/`. `build_protein.sh` excludes `/tmp/*` when staging an image.
- Installed OpenSSL and curl files remain in `build/sysroot/usr`; the CA bundle remains in `build/sysroot/etc/ssl/certs/ca-certificates.crt`.
- The sysroot's `/etc/resolv.conf` symlink was not changed. Bubblewrap supplied a temporary resolver file for each run.
- `NOTES.md` and `FINISHED.md` record this work. The notes were pushed in commit `3754ddf`; the final finished-file commit list was corrected in `322fc26`.
- The root `git` working tree still has unrelated pre-existing local changes to `build_protein.sh` and an untracked `SHA256SUMS`; they were not changed by this build.

## Next steps

- Build/seed a proper CA certificates package rather than relying on the copied host bundle.
- Optionally fix ownership/permissions for `/usr/lib/cmake` and `/usr/share/aclocal`, then rerun complete upstream install targets if the CMake exports, Automake macro, or full docs are desired.
- Later build additional packages as Americium recipes and keep the chroot's curl/OpenSSL/CA store updateable through Thorium.
