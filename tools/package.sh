#!/usr/bin/env bash
# Packs the program for players (make tcc) on the system it runs on, as
# ReSettlered II does; the CI will run it too.
#
#   tools/package.sh VERSION [OUTDIR]
#
#   Windows  OUTDIR/ReSettlered4/ and OUTDIR/ReSettlered4-VERSION-windows-x86_64.zip
#            (MSYS2 UCRT64); Inno Setup makes the installer from the folder
#            (packaging/windows/installer.iss)
#   Linux    OUTDIR/ReSettlered4-VERSION-linux-ARCH.AppImage and .tar.gz (x86_64
#            or arm64; appimagetool from $APPIMAGETOOL or the PATH)
#   macOS    OUTDIR/ReSettlered4-VERSION-macos-ARCH.dmg (arm64 or x86_64), with
#            ReSettlered4.app in it; clang and ld64.lld (Homebrew's llvm and lld)
#            build the hot module there
#
# Only the program for players goes in: it holds no code of the game and
# translates the player's copy on their machine. Never pack the program of
# a plain make, which has the translated game linked in.
set -euo pipefail

version=${1:?usage: tools/package.sh VERSION [OUTDIR]}
out=${2:-dist}
root=$(cd "$(dirname "$0")/.." && pwd)
build=${BUILD:-$root/build}
mkdir -p "$out"
out=$(cd "$out" && pwd)

case "$(uname -s)" in
    Linux*) system=linux ;;
    Darwin*) system=macos ;;
    MINGW*|MSYS*|CYGWIN*) system=windows ;;
    *) echo "package.sh: no package for $(uname -s) yet" >&2; exit 1 ;;
esac
exe=$build/resettlered4-tcc
[ "$system" = windows ] && exe=$exe.exe
for f in "$exe" "$build/tcc/.stamp"; do
    [ -e "$f" ] || { echo "package.sh: $f missing; run make tcc first" >&2; exit 1; }
done

# what the program reads next to itself (SDL_GetBasePath, module_tcc.c)
resources() {
    cp -R "$build/tcc" "$1/"
    rm -f "$1/tcc/.stamp"
    # the launcher looks for updates only as a package, on the channel this version came from
    echo "$version" > "$1/version.txt"
}

# ours and those of everything built in or shipped beside the program
licenses() {
    local d=$1/licenses
    mkdir -p "$d"
    cp "$root/LICENSE" "$d/ReSettlered4-GPL-3.txt"
    cp "$root/third_party/SDL3/LICENSE.txt" "$d/SDL3-zlib.txt"
    cp "$root/third_party/tinycc/COPYING" "$d/TinyCC-LGPL-2.1.txt"
    cp "$root/third_party/tinycc/RELICENSING" "$d/TinyCC-RELICENSING.txt"
    cp "$root/third_party/capstone/LICENSE.TXT" "$d/Capstone-BSD.txt"
    cp "$root/third_party/capstone/LICENSE_LLVM.TXT" "$d/Capstone-LLVM.txt"
    cp "$root/third_party/liberation-fonts/LICENSE" "$d/LiberationFonts-OFL.txt"
    cp "$root/third_party/cinzel/OFL.txt" "$d/Cinzel-OFL.txt"
    sed -n '/^This software is available under 2 licenses/,$p' "$root/third_party/stb/stb_truetype.h" \
        > "$d/stb_truetype.txt"
    cp "$root/third_party/tinf/LICENSE" "$d/tinf-zlib.txt"
    cp "$root/third_party/lzma/README" "$d/LZMA-SDK-public-domain.txt"
    cp "$root/packaging/licenses.txt" "$d/README.txt"
}

readme() {
    sed "s/@VERSION@/$version/" "$root/packaging/README.txt" > "$1"
}

bundle_gcc() (
    local dir=$1 bin=$1/gcc/bin smoke suffix=so gcc=$1/gcc/bin/gcc
    local -a compile_flags=(-fPIC) link_flags=()
    "$root/tools/gcc-bundle.sh" "$dir/gcc" "$dir/licenses/gcc"
    smoke=$(mktemp -d)
    trap 'rm -rf "$smoke"' EXIT
    cd "$smoke"
    unset LD_LIBRARY_PATH
    local prefix=$bin
    printf 'int hot_smoke(void) { return 42; }\n' > hot.c
    if [ "$system" = windows ]; then
        gcc=$gcc.exe
        prefix=$(cygpath -m "$bin")
        suffix=dll
        compile_flags=()
        printf 'int DllMainCRTStartup(void) { return 1; }\n' >> hot.c
        printf 'EXPORTS\nGetLastError\n' > kernel32.def
        PATH="$bin" "$bin/dlltool.exe" -D KERNEL32.dll -d kernel32.def -l kernel32.a
        printf 'extern unsigned long GetLastError(void);\nunsigned long smoke_import(void) { return GetLastError(); }\n' >> hot.c
        link_flags=("-Wl,-e,DllMainCRTStartup" kernel32.a)
    fi
    PATH="$bin" "$gcc" "-B$prefix/" -nostdinc -O1 "${compile_flags[@]}" -c hot.c -o hot.o
    PATH="$bin" "$gcc" "-B$prefix/" -nostdlib -shared -fno-use-linker-plugin \
        -o "hot.$suffix" hot.o "${link_flags[@]}"
)

# the hot module's compiler on macOS (tools/clang-bundle.sh), tried on a module that calls
# into the program as the real one does
bundle_clang() (
    local dir=$1 bin=$1/clang/bin smoke
    "$root/tools/clang-bundle.sh" "$dir/clang" "$dir/licenses/clang"
    smoke=$(mktemp -d)
    trap 'rm -rf "$smoke"' EXIT
    cd "$smoke"
    printf 'extern int rt_smoke(void);\nint hot_smoke(void) { return rt_smoke() + 42; }\n' > hot.c
    "$bin/clang" -isysroot "$dir/tcc" -nostdinc -O1 -fPIC -c hot.c -o hot.o
    # the libSystem stub module_tcc.c writes
    printf -- "--- !tapi-tbd\ntbd-version: 4\ntargets: [ x86_64-macos, arm64-macos ]\n%s\n%s\n...\n" \
        "install-name: '/usr/lib/libSystem.B.dylib'" "current-version: 1351" > libSystem.tbd
    "$bin/clang" -isysroot "$dir/tcc" -nostdlib -shared -fuse-ld=lld -Wl,-undefined,dynamic_lookup \
        -L. -lSystem -o hot.so hot.o
)

case $system in
windows)
    dir=$out/ReSettlered4
    rm -rf "$dir"
    mkdir -p "$dir"
    cp "$exe" "$dir/ReSettlered4.exe"
    # SDL3 and what it needs of MSYS2 (libiconv), from the import tables; the
    # DLLs Windows has itself are not in MSYS2's bin
    bin=${MINGW_PREFIX:-/ucrt64}/bin
    todo=("$exe")
    while [ ${#todo[@]} -gt 0 ]; do
        file=${todo[0]}
        todo=("${todo[@]:1}")
        for name in $(objdump -p "$file" | awk '/DLL Name:/ {print $3}' | tr -d '\r'); do
            if [ -e "$bin/$name" ] && [ ! -e "$dir/$name" ]; then
                cp "$bin/$name" "$dir/"
                todo+=("$bin/$name")
            fi
        done
    done
    [ -e "$dir/SDL3.dll" ] || { echo "package.sh: SDL3.dll not found in $bin" >&2; exit 1; }
    echo "package.sh: DLLs: $(cd "$dir" && ls *.dll | tr '\n' ' ')"
    resources "$dir"
    licenses "$dir"
    if [ -e "$dir/libiconv-2.dll" ]; then
        cp "${MINGW_PREFIX:-/ucrt64}/share/licenses/libiconv/COPYING.LIB" "$dir/licenses/libiconv-LGPL-2.1.txt"
    fi
    bundle_gcc "$dir"
    readme "$dir/README.txt"
    zipfile=ReSettlered4-$version-windows-x86_64.zip
    rm -f "$out/$zipfile"
    # MSYS2 has no zip unless installed; Windows' own tar (bsdtar) writes one
    if command -v zip >/dev/null; then
        (cd "$out" && zip -qr "$zipfile" ReSettlered4)
    else
        (cd "$out" && "$SYSTEMROOT/System32/tar.exe" -a -c -f "$zipfile" ReSettlered4)
    fi
    ;;
linux)
    # the release names arm64 as macOS does; appimagetool wants the kernel's name
    case "$(uname -m)" in
        x86_64) arch=x86_64 appimage_arch=x86_64 ;;
        aarch64|arm64) arch=arm64 appimage_arch=aarch64 ;;
        *) echo "package.sh: no Linux package for $(uname -m)" >&2; exit 1 ;;
    esac
    stage=$(mktemp -d)
    trap 'rm -rf "$stage"' EXIT
    app=$stage/ReSettlered4.AppDir
    mkdir -p "$app/usr/bin" "$app/usr/lib" "$app/usr/share/applications" \
        "$app/usr/share/icons/hicolor/256x256/apps" "$app/usr/share/doc/resettlered4"
    cp "$exe" "$app/usr/bin/resettlered4"
    resources "$app/usr/bin"
    bundle_gcc "$app/usr/bin"
    # the licences go with the others into the documentation
    mkdir -p "$app/usr/share/doc/resettlered4/licenses"
    mv "$app/usr/bin/licenses/gcc" "$app/usr/share/doc/resettlered4/licenses/gcc"
    rmdir "$app/usr/bin/licenses"
    licenses "$app/usr/share/doc/resettlered4"
    readme "$app/usr/share/doc/resettlered4/README.txt"
    # SDL3 comes along, found through the program's run path
    sdl=$(ldd "$exe" | awk '/libSDL3/ {print $3; exit}')
    [ -n "$sdl" ] || { echo "package.sh: the program does not link libSDL3" >&2; exit 1; }
    cp -L "$sdl" "$app/usr/lib/$(basename "$sdl")"
    patchelf --set-rpath '$ORIGIN/../lib' "$app/usr/bin/resettlered4"
    cp "$root/packaging/linux/resettlered4.desktop" "$app/usr/share/applications/"
    cp "$root/packaging/linux/resettlered4.desktop" "$app/"
    cp "$root/assets/icon-256.png" "$app/usr/share/icons/hicolor/256x256/apps/resettlered4.png"
    cp "$root/assets/icon-256.png" "$app/resettlered4.png"
    ln -s usr/bin/resettlered4 "$app/AppRun"
    # appimagetool is an AppImage itself; extracting it needs no FUSE
    ARCH=$appimage_arch APPIMAGE_EXTRACT_AND_RUN=1 "${APPIMAGETOOL:-appimagetool}" --no-appstream \
        "$app" "$out/ReSettlered4-$version-linux-$arch.AppImage"

    # The same program as a folder to unpack anywhere, for systems without
    # FUSE or players who want no AppImage; SDL3 sits in lib/ beside it.
    dir=$stage/tgz/ReSettlered4
    mkdir -p "$dir/lib"
    cp "$exe" "$dir/resettlered4"
    resources "$dir"
    licenses "$dir"
    bundle_gcc "$dir"
    readme "$dir/README.txt"
    cp -L "$sdl" "$dir/lib/$(basename "$sdl")"
    patchelf --set-rpath '$ORIGIN/lib' "$dir/resettlered4"
    cp "$root/packaging/linux/resettlered4.desktop" "$dir/"
    cp "$root/assets/icon-256.png" "$dir/resettlered4.png"
    tar -C "$stage/tgz" -czf "$out/ReSettlered4-$version-linux-$arch.tar.gz" ReSettlered4
    ;;
macos)
    stage=$(mktemp -d)
    trap 'rm -rf "$stage"' EXIT
    app=$stage/dmg/ReSettlered4.app
    mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources" "$app/Contents/Frameworks"
    cp "$exe" "$app/Contents/MacOS/ReSettlered4"
    # SDL_GetBasePath is Contents/Resources in an app
    resources "$app/Contents/Resources"
    licenses "$app/Contents/Resources"
    cp "$root/assets/icon.icns" "$app/Contents/Resources/ReSettlered4.icns"
    bundle_clang "$app/Contents/Resources"
    short=${version#v}
    [[ $short =~ ^[0-9]+(\.[0-9]+)*$ ]] || short=0.0.0
    sed -e "s/@VERSION@/$version/" -e "s/@SHORT_VERSION@/$short/" \
        "$root/packaging/macos/Info.plist" > "$app/Contents/Info.plist"
    # SDL3 goes into Frameworks, and the program looks for it there
    dep=$(otool -L "$exe" | awk '/libSDL3/ {print $1; exit}')
    [ -n "$dep" ] || { echo "package.sh: the program does not link libSDL3" >&2; exit 1; }
    lib=$(basename "$dep")
    cp -L "$(pkg-config --variable=libdir sdl3)/$lib" "$app/Contents/Frameworks/$lib"
    chmod u+w "$app/Contents/Frameworks/$lib"
    install_name_tool -id "@executable_path/../Frameworks/$lib" "$app/Contents/Frameworks/$lib"
    install_name_tool -change "$dep" "@executable_path/../Frameworks/$lib" "$app/Contents/MacOS/ReSettlered4"
    # changed binaries need a signature again on Apple Silicon; ad hoc, as in ReSettlered II
    codesign --force --sign - "$app/Contents/Frameworks/$lib"
    codesign --force --sign - "$app"
    readme "$stage/dmg/README.txt"
    ln -s /Applications "$stage/dmg/Applications"
    hdiutil create -volname "ReSettlered IV" -srcfolder "$stage/dmg" -ov -format UDZO \
        "$out/ReSettlered4-$version-macos-$(uname -m).dmg"
    ;;
esac
echo "package.sh: $(ls "$out")"
