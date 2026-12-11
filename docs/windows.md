# Windows builds

The program players get is the x86_64 one, built by GCC as
[development.md](development.md#setup) says.
`make` also takes Clang, for x86_64 and arm64.

## Compilers

| Target | Compiler | What to install | Build with |
|---|---|---|---|
| x86_64 | MSYS2's GCC | nothing besides MSYS2's packages | `make` |
| x86_64 | [WinLibs](https://github.com/brechtsanders/winlibs_mingw/releases) GCC | the `winlibs-x86_64-posix-seh` archive with MSVCRT | `make MINGW=gcc-x86_64` |
| x86_64 | [LLVM-MinGW](https://github.com/mstorsjo/llvm-mingw/releases) | an `x86_64` archive, UCRT or MSVCRT | `make MINGW=llvm-x86_64` |
| x86_64 | Visual Studio's Clang | the component "C++ Clang tools for Windows", the x64 C++ build tools and a Windows SDK | [`make CC=clang`](#visual-studios-clang) |
| arm64 | LLVM-MinGW | on x86_64 Windows an `x86_64` archive, on arm64 Windows the `ucrt-aarch64` one | `make MINGW=llvm-arm64` |
| arm64 | Visual Studio's Clang, on arm64 Windows | as for x86_64, but with the ARM64 C++ build tools | [`make CC=clang`](#visual-studios-clang) |

### Environment variables

`make MINGW=...` finds its toolchain through an environment variable named
after the *target architecture*:

| `MINGW=` | Variable name | Example value (path to toolchain) |
|---|---|---|
| `gcc-x86_64` | `MINGW_GCC_X86_64_PREFIX` | `C:\Toolchains\mingw64` |
| `llvm-x86_64` | `MINGW_LLVM_X86_64_PREFIX` | `C:\Toolchains\llvm-mingw-20261202-msvcrt-x86_64` |
| `llvm-arm64` | `MINGW_LLVM_ARM64_PREFIX` | `C:\Toolchains\llvm-mingw-20261202-ucrt-aarch64`, or on x86_64 Windows `C:\Toolchains\llvm-mingw-20261202-msvcrt-x86_64` |

The architecture in the `MINGW=` and environment variable names describes the *target architecture*. The toolchain path architecture describes the host computer's architecture used to run the compiler.

**IMPORTANT:** These paths **MUST NOT** have spaces in them. Unpack the
toolchains to a path without spaces.

To set environment variables on Windows:

1. Open Start.
2. Type "path".
3. Click on "Edit the system environment variables".
4. Click "Environment Variables..." at the bottom.
5. Under "System variables", click "New...".
6. Set the variable name and value.
7. Repeat steps 5 and 6 for each environment variable.
8. Open a new shell (MSYS2/etc): the ones already open do not see the change.
   Do not start MSYS2 from Git Bash, which may not pass the variables on.

## Building

Each target has its own MSYS2 shell and packages:

| Target | Built on | Shell | Packages |
|---|---|---|---|
| x86_64 | x86_64 or arm64 Windows | UCRT64 | the Windows row of [Setup](development.md#setup) |
| arm64 | x86_64 Windows | UCRT64 | the Windows row of [Setup](development.md#setup), and `mingw-w64-clang-aarch64-sdl3` |
| arm64 | arm64 Windows | CLANGARM64 | `pacman -S --needed make git diffutils mingw-w64-clang-aarch64-pkgconf mingw-w64-clang-aarch64-sdl3 mingw-w64-clang-aarch64-python` |

`make MINGW=...` builds into a folder of its own, such as
`build/llvm-arm64`, and cannot make packages (`make dist`).

### Visual Studio's Clang

Its `bin` folder has to come first in `PATH`, `VC/Tools/Llvm/x64/bin` or
`VC/Tools/Llvm/ARM64/bin` in Visual Studio's folder, and it needs a build
folder of its own:

```
VS="/c/Program Files/Microsoft Visual Studio/18/Community"
PATH="$VS/VC/Tools/Llvm/x64/bin:$PATH" make CC=clang BUILD=build/vs-x86_64
```

The `18` is Visual Studio 2026; for Visual Studio 2022 it is `2022`.

## Limits

| Target | What it lacks |
|---|---|
| arm64 | A package and the hot module, so TinyCC compiles all of the launcher's game code. Windows 11 on arm64 also runs the x86_64 build, emulated. |
