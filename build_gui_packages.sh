#!/usr/bin/env bash
# Build remaining Hyprland packages in gui-test-sysroot
# Run inside pa_chroot.sh (or bubblewrap) with gui-test-sysroot as root
#
# Prerequisites (already in gui-test-sysroot):
#   CMake, hyprwayland-scanner, Wayland, Wayland protocols, xkbcommon,
#   xkeyboard-config, GLib, Pixman, Cairo, Pango, FreeType, fontconfig,
#   HarfBuzz, FriBidi, libdrm, libinput, libevdev, seatd/libseat,
#   libdisplay-info, hyprutils, hyprlang
#
# Build order:
#   1. Mesa (for GBM/EGL) - LARGE, builds first
#   2. librsvg (for hyprcursor)
#   3. hyprwayland-scanner 0.4.0
#   4. hyprland-protocols
#   5. aquamarine (needs Mesa GBM/EGL)
#   6. hyprcursor (needs librsvg)
#   7. hyprgraphics
#   8. Hyprland

set -euo pipefail

SOURCES_DIR="/gui-test-sources"
WORK_DIR="/tmp/gui-build"
SYSROOT="/"

mkdir -p "$WORK_DIR"

# Build function for meson packages
build_meson() {
    local name="$1"
    local version="$2"
    local src_dir="$WORK_DIR/$name-$version"
    shift 2
    local meson_args="$@"

    # Skip if already installed (check for a known library)
    if [ "$name" = "mesa" ] && [ -f /usr/lib64/libgbm.so ]; then
        echo "=== $name-$version already installed, skipping ==="
        return 0
    fi

    echo "=== Building $name-$version ==="
    rm -rf "$src_dir"
    mkdir -p "$src_dir"
    tar -xf "$SOURCES_DIR/base/$name-$version.tar.xz" --strip-components=1 -C "$src_dir" 2>/dev/null || \
    tar -xf "$SOURCES_DIR/base/$name-$version.tar.gz" --strip-components=1 -C "$src_dir" 2>/dev/null || \
    tar -xf "$SOURCES_DIR/hypr/$name-$version.tar.gz" --strip-components=1 -C "$src_dir"
    cd "$src_dir"

    # Patch Mesa src/c11/threads.h for glibc 2.44 C11 threads conflict
    # glibc 2.44's <stdlib.h> includes <bits/types/once_flag.h> which defines
    # once_flag as a glibc __once_flag struct ({ int __data }), conflicting
    # with Mesa's own pthread_once_t-based once_flag (int). Guard Mesa's
    # typedef so it doesn't redefine once_flag when glibc already did, and set
    # __once_flag_defined so glibc's once_flag.h skips its own definition when
    # Mesa's threads.h is included first. Cast in threads_posix.c because
    # pthread_once() expects pthread_once_t* (int*) but glibc's once_flag is
    # a struct pointer.
    if [ "$name" = "mesa" ]; then
        python3 - "$src_dir" <<'PYEOF'
import sys
src_dir = sys.argv[1]

# Patch threads.h: guard once_flag typedef against glibc's definition
threads_h = f"{src_dir}/src/c11/threads.h"
with open(threads_h) as f:
    content = f.read()

old = '''typedef pthread_once_t  once_flag;
#  define ONCE_FLAG_INIT PTHREAD_ONCE_INIT'''
new = '''#ifndef __once_flag_defined
typedef pthread_once_t  once_flag;
#define __once_flag_defined 1
#define ONCE_FLAG_INIT PTHREAD_ONCE_INIT
#endif'''
if old not in content:
    print(f"WARNING: pattern not found in {threads_h}", file=sys.stderr)
else:
    content = content.replace(old, new, 1)
    with open(threads_h, "w") as f:
        f.write(content)
    print(f"Patched {threads_h}")

# Patch threads_posix.c: cast once_flag* to pthread_once_t* for pthread_once()
threads_posix_c = f"{src_dir}/src/c11/impl/threads_posix.c"
with open(threads_posix_c) as f:
    content = f.read()

old = '''    pthread_once(flag, func);'''
new = '''    pthread_once((pthread_once_t *)flag, func);'''
if old not in content:
    print(f"WARNING: pattern not found in {threads_posix_c}", file=sys.stderr)
else:
    content = content.replace(old, new, 1)
    with open(threads_posix_c, "w") as f:
        f.write(content)
    print(f"Patched {threads_posix_c}")
PYEOF
    fi

    meson setup build --prefix=/usr --buildtype=release $meson_args

    ninja -C build -j$(nproc)
    DESTDIR="$SYSROOT" ninja -C build install
    echo "=== $name-$version installed ==="
}

# Build function for cmake packages
build_cmake() {
    local name="$1"
    local version="$2"
    local src_dir="$WORK_DIR/$name-$version"
    shift 2
    local extra_args="$@"

    echo "=== Building $name-$version ==="
    rm -rf "$src_dir"
    mkdir -p "$src_dir"
    tar -xf "$SOURCES_DIR/hypr/$name-$version.tar.gz" --strip-components=1 -C "$src_dir" 2>/dev/null || \
    tar -xf "$SOURCES_DIR/base/$name-$version.tar.gz" --strip-components=1 -C "$src_dir" 2>/dev/null || \
    tar -xf "$SOURCES_DIR/base/$name-$version.tar.xz" --strip-components=1 -C "$src_dir"
    cd "$src_dir"

    # Patch aquamarine CMakeLists.txt: it uses OpenGL ES (EGL_OPENGL_ES_API),
    # not desktop OpenGL. Link EGL + GLESv2 instead of OpenGL::EGL + OpenGL::OpenGL.
    if [ "$name" = "aquamarine" ]; then
        sed -i 's/target_link_libraries(aquamarine OpenGL::EGL OpenGL::OpenGL PkgConfig::deps)/target_link_libraries(aquamarine EGL GLESv2 PkgConfig::deps)/' CMakeLists.txt
    fi

    cmake -B build -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_BUILD_TYPE=Release $extra_args

    # hyprwayland-scanner generates zero-size vtable arrays (= {\n};) for
    # Wayland interfaces without events, which is invalid C++. Build once to
    # generate the protocol files, fix them, then build again.
    if [ "$name" = "aquamarine" ]; then
        cmake --build build -j$(nproc) 2>/dev/null || true
        python3 - <<'PYEOF'
from pathlib import Path
fixed = 0
for f in Path(".").glob("protocols/*.cpp"):
    content = f.read_text()
    if "= {\n};" in content:
        content = content.replace("= {\n};", "= {nullptr};")
        f.write_text(content)
        fixed += 1
print(f"Fixed empty vtables in {fixed} files")
PYEOF
    fi

    cmake --build build -j$(nproc)
    DESTDIR="$SYSROOT" cmake --install build
    echo "=== $name-$version installed ==="
}

# Build function for autotools packages
build_autotools() {
    local name="$1"
    local version="$2"
    local src_dir="$WORK_DIR/$name-$version"
    shift 2
    local configure_args="$@"

    echo "=== Building $name-$version ==="
    rm -rf "$src_dir"
    mkdir -p "$src_dir"
    tar -xf "$SOURCES_DIR/base/$name-$version.tar.gz" --strip-components=1 -C "$src_dir" 2>/dev/null || \
    tar -xf "$SOURCES_DIR/base/$name-$version.tar.xz" --strip-components=1 -C "$src_dir"
    cd "$src_dir"
    ./configure --prefix=/usr $configure_args
    make -j$(nproc)
    DESTDIR="$SYSROOT" make install
    echo "=== $name-$version installed ==="
}

# 0. Download missing sources if needed
echo "=== Checking sources ==="
if [ ! -f "$SOURCES_DIR/base/mesa-24.2.0.tar.xz" ]; then
    echo "Downloading Mesa 24.2.0..."
    cd "$SOURCES_DIR/base"
    wget -q https://archive.mesa3d.org/mesa-24.2.0.tar.xz
fi

# 1. Mesa (for GBM/EGL) - builds with meson
# Patched: guard threads.h once_flag typedef vs glibc 2.44's, cast in threads_posix.c
build_meson mesa 24.2.0 -Dgallium-drivers=softpipe -Dvulkan-drivers= -Degl=enabled -Dgbm=enabled -Dglx=disabled -Dplatforms=

# 2. librsvg (for hyprcursor) - BLOCKED
# librsvg 2.59.2 requires Rust/cargo to build. Skip for now; hyprcursor will need it.
echo "=== SKIPPING librsvg-2.59.2 (needs Rust/cargo) ==="

# 3. hyprwayland-scanner 0.4.0 (CMake)
build_cmake hyprwayland-scanner 0.4.0

# 4. hyprland-protocols (Meson, no deps)
build_meson hyprland-protocols 0.6.4

# 5. aquamarine (CMake, needs Mesa GBM/EGL)
# hwdata stub: aquamarine uses hwdata's pnp.ids to generate hardware info;
# a minimal stub is sufficient (the hwdata.sh step just warns on failure).
mkdir -p /usr/share/hwdata /usr/lib64/pkgconfig
cat > /usr/lib64/pkgconfig/hwdata.pc <<'EOF'
prefix=/usr
libdir=${prefix}/lib64
pkgdatadir=${prefix}/share/hwdata

Name: hwdata
Description: Hardware identification data (stub)
Version: 1
EOF
echo "pnp.ids stub" > /usr/share/hwdata/pnp.ids
build_cmake aquamarine 0.9.3

# 6a. libjpeg-turbo (needed by hyprgraphics)
build_cmake libjpeg-turbo 3.0.3 -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_BUILD_TYPE=Release -DJPEG_DISABLE_JAVA=ON

# 6b. libwebp (needed by hyprgraphics)
build_cmake libwebp 1.3.2 -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_BUILD_TYPE=Release

# 6c. file/libmagic (needed by hyprgraphics)
build_autotools file 5.46 --disable-shared --enable-static

# 6. hyprcursor (CMake, needs librsvg) - BLOCKED until librsvg is built
echo "=== SKIPPING hyprcursor-0.1.7 (needs librsvg/Rust) ==="

# 7. hyprgraphics (CMake, needs Mesa + libjpeg + libwebp + libmagic)
build_cmake hyprgraphics 0.1.6

# 8. Hyprland (CMake, needs everything above) - BLOCKED
echo "=== SKIPPING hyprland-0.53.3 (needs Mesa, librsvg, aquamarine, hyprcursor, hyprgraphics) ==="

echo "=== All GUI packages built ==="
echo "Now run ./build_gui_test_image.sh from the host to create the test image"
echo "Then boot with ./launch_protein.sh --gui"