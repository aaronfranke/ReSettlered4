#!/usr/bin/env bash
# Copies what the hot module needs of this system's gcc into OUT, in gcc's own layout:
# the driver, cc1, collect2, as and ld (and dlltool on Windows) with the libraries they
# load. runtime/module_tcc.c runs it from the folder gcc/ beside the program.
#
#   tools/gcc-bundle.sh OUT
set -euo pipefail

out=${1:?usage: tools/gcc-bundle.sh OUT}
rm -rf "$out"
mkdir -p "$out/bin" "$out/lib"

case "$(uname -s)" in
    Linux*) system=linux ;;
    MINGW*|MSYS*|CYGWIN*) system=windows ;;
    *) echo "gcc-bundle.sh: not for $(uname -s)" >&2; exit 1 ;;
esac

driver=$(command -v gcc)
driver=$(readlink -f "$driver")
prefix=$(dirname "$(dirname "$driver")")
# the driver finds cc1 and collect2 relative to itself, so they keep their path under the prefix
cc1=$(gcc -print-prog-name=cc1)
collect2=$(gcc -print-prog-name=collect2)
if [ $system = windows ]; then
    cc1=$(cygpath -u "$cc1")
    collect2=$(cygpath -u "$collect2")
fi
cc1=$(readlink -f "$cc1")
collect2=$(readlink -f "$collect2")
progdir=${cc1#"$prefix"/}
progdir=$(dirname "$progdir")
mkdir -p "$out/$progdir"

ext=
[ $system = windows ] && ext=.exe
cp "$driver" "$out/bin/gcc$ext"
cp "$cc1" "$collect2" "$out/$progdir/"
tools=(as ld)
[ $system = windows ] && tools+=(dlltool)
for t in "${tools[@]}"; do
    cp "$(readlink -f "$(command -v $t)")" "$out/bin/$t$ext"
done

if [ $system = windows ]; then
    # their DLLs from MSYS2's bin, found by the import tables; the module builder puts
    # gcc/bin on the PATH of what it starts, so cc1 finds them there too
    bin=${MINGW_PREFIX:-/ucrt64}/bin
    todo=("$out"/bin/*.exe "$out/$progdir"/*.exe)
    while [ ${#todo[@]} -gt 0 ]; do
        file=${todo[0]}
        todo=("${todo[@]:1}")
        for name in $(objdump -p "$file" | awk '/DLL Name:/ {print $3}' | tr -d '\r'); do
            if [ -e "$bin/$name" ] && [ ! -e "$out/bin/$name" ]; then
                cp "$bin/$name" "$out/bin/"
                todo+=("$bin/$name")
            fi
        done
    done
else
    # the shared libraries beyond the C library, in lib/, found through run paths
    for file in "$out"/bin/* "$out/$progdir"/*; do
        ldd "$file" | awk '$3 ~ /^\// {print $3}' | while read -r lib; do
            case $(basename "$lib") in
                libc.so*|libm.so*|libdl.so*|libpthread.so*|librt.so*|ld-linux*) ;;
                *) [ -e "$out/lib/$(basename "$lib")" ] || cp -L "$lib" "$out/lib/" ;;
            esac
        done
        rel=$(realpath --relative-to="$(dirname "$file")" "$out/lib")
        patchelf --force-rpath --set-rpath "\$ORIGIN/$rel" "$file"
    done
fi
echo "gcc-bundle.sh: $(du -sh "$out" | cut -f1) in $out"
