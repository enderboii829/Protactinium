set -gx PA $HOME/protein/build/sysroot
set -gx PA_TOOLS $HOME/protein/build/tools
set -gx PA_TGT x86_64-pa-linux-gnu
set -gx PATH $PA_TOOLS/bin $PATH
set -gx MAKEFLAGS -j(nproc)

function pa_build
    set root (pwd)
    set n $argv[1]
    mkdir -p build/$n-build; and cd build/$n-build; and ../../src/$n/configure --prefix=/usr --host=$PA_TGT --build=(gcc -dumpmachine) $argv[2..-1]; and make; and make DESTDIR=$PA install
    set s $status
    cd $root
    return $s
end

function pa_fetch
    set root (pwd)
    set n $argv[1]
    set e tar.xz
    test (count $argv) -ge 2; and set e $argv[2]
    set f (curl -s https://ftp.gnu.org/gnu/$n/ | grep -o "$n-[0-9][0-9.]*\.$e" | sort -uV | tail -1)
    if test -z "$f"
        echo "no tarball found for $n"
        return 1
    end
    cd src/tarballs; and curl -LO https://ftp.gnu.org/gnu/$n/$f; and curl -LO https://ftp.gnu.org/gnu/$n/$f.sig; and tar -xf $f -C ../
    set s $status
    cd $root
    return $s
end

set -gx PKG_CONFIG_LIBDIR $PA/usr/lib/pkgconfig:$PA/usr/share/pkgconfig
set -gx PKG_CONFIG_SYSROOT_DIR $PA
