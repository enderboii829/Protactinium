# Protactinium (codename: protein)



Protactinium, Protractor for short, a fully customizable user compliant OS that is a daily driver no trolling :p with its own package manager and stuff (yet to add)

## Status

Protactinium boots to an OpenRC-managed serial login in QEMU. The package manager
(Thorium, `th`) can fetch, verify, build, install, and remove packages, and handles
dependencies. v0.2 beta is in development. GUI support is being tested separately; the
normal image remains a terminal system with no GUI installed or started by default.

Ill host on github pages for now and prob move if i can get some money or investment from family and stuff. Next thing is prob working on GUI and driver support.

## How it fits together

    kernel -> glibc -> own gcc -> userland -> OpenRC -> Thorium (th)

| Piece | What it does |
|---|---|
| `pa_chroot.sh` | enter the sysroot (`build/sysroot`) to build packages with the system's own compiler |
| `build_protein.sh` | turn the sysroot into a bootable UEFI disk image |
| `launch_protein.sh` | boot that image in QEMU |
| `thorium/` | the package manager, in C |
| `config/kernel.config` | the kernel configuration |
| `NOTES.md` | the build log: every step, and what went wrong and why |

## Building Thorium

    cd thorium
    make
    ./th -u             # download the recipe set from Americium
    ./th -e gperf -n     # show what would be installed
    ./th -e gperf        # fetch, verify, build, install into ./root
    ./th -r gperf        # remove

Needs gcc, make, pkg-config and libcurl development files.
`th` installs into `$TH_ROOT` (default `./root`), never into `/` unless you ask.
Package records are kept inside that root at `var/lib/thorium/db/`, so separate install roots
have separate installed-package databases. When upgrading from the old Thorium layout, move the
old `db/*.files` records into the matching root's `var/lib/thorium/db/`; only do this when those
records all describe that same install root.

## Americium recipe repository

Americium is Protactinium's package recipe repository, named in keeping with the project's element-based naming style and used by Thorium (`th`).

One file per package, `recipes/<name>.recipe`, with `key=value` per line and `#` for comments.

| key | meaning |
|---|---|
| `name` | package name, must match the file name |
| `version` | upstream version |
| `source` | upstream tarball URL, or one raw file for `type=file` (HTTPS preferred) |
| `sha256` | SHA-256 of the exact downloaded source, 64 lowercase hex characters |
| `deps` | space-separated package names that must be installed first |
| `type` | build type: `autotools` (default), `meson`, `make`, `wheel`, or `file` |
| `configure` | arguments passed to `./configure` for Autotools recipes |
| `meson_options` | extra arguments passed to `meson setup` |
| `make_args` | extra arguments passed to `make` and `make install` |
| `install_path` | for `type=file`, relative path inside `$TH_ROOT` where the verified source file is installed |

Autotools, Meson, Make, and wheel builds install into Thorium's staging directory. A `file` recipe
downloads one raw source file, verifies its SHA-256, and stages it with mode 0644 at `install_path`;
it does not unpack or execute a build system. A `wheel` recipe uses `python3 -m pip install` to build
and stage a Python package from its extracted source tree; Python, pip, and the package's build
backend must be available in the build environment. Meson recipes need Meson and Ninja.

Get the hash from the upstream's published checksum or signature, not from your own download.

## Why a new distro?

I just felt bored one day lol ;)

## Licence

GPL-3.0-or-later. See `LICENSE`. The kernel and other upstream software keep their own licences.
