# Windows and Linux Differences

This page records platform distinctions established by the supplied repository's README, makefiles, `src/Main.cc`, linker implementation, and runtime/library source. It distinguishes documented support from portability assumptions.

## Build configuration

| Area | Windows | Linux |
|---|---|---|
| Makefile | `Makefile.win` | `Makefile` |
| Build command | `make -f Makefile.win` | `make` |
| C++ toolchain | MSVC 2022 | GCC or Clang |
| Native runtime/link driver | MinGW-w64 `gcc.exe` | system GCC/Clang toolchain |
| Linker path | MinGW-w64 GCC driver | LLD |
| LLVM/LLD | LLVM/LLD development installation | LLVM/LLD development packages |
| FFI | libffi development files | libffi development files |

The Windows makefile defaults to `LLVM=D:/clang`, `MINGW=D:/MinGW64`, and Visual Studio 17 2022. These are configurable defaults, not mandatory installation paths.

## Executable names and commands

The compiler executable is `cabbage` on Linux and `cabbage.exe` on Windows. Generated executables use the platform's native suffix (`hello` versus `hello.exe`).

## Command-line encoding

The Windows entry point obtains the Unicode command line with `CommandLineToArgvW` and converts arguments to UTF-8 before passing them into the shared compiler code. Non-Windows builds use the conventional `argc`/`argv` entry point.

## Resource and path lookup

The compiler is distributed with `cbg/`, `lang/en_US.lang`, `config.ini`, and `libcabbagelang_gc.a`. The runtime archive can be located through `CABBAGELANG_LIB_DIR`. The README states that standard library and language resources are looked up next to the executable; configuration and import paths also check the current working directory.

Use slash-separated logical import paths in source, for example `import "Algorithms/DSU";`.

## Native ABI and FFI

`Unsafe.syscall_C` uses libffi and C ABI descriptors from `Types`. C ABI widths and calling conventions vary by target. Prefer `Types.cLong`, `Types.cULong`, `Types.size`, and other explicit ABI descriptors rather than assuming that C `long` or `size_t` has a universal width.

## Standard library portability warning

`IO`, `Random`, and `Time` use native interop. The supplied `Time.cbg` directly calls POSIX interfaces such as `clock_gettime`, `nanosleep`, `localtime_r`, and `__errno_location`. The source therefore establishes a POSIX dependency for this implementation; do not assume the `Time` module is fully Windows-portable merely because the compiler supports Windows builds.

The `Random` implementation also calls native entropy/process functions including `getpid` and `getentropy`. Their availability depends on the target C runtime and linked environment.

## Garbage collector configuration

The runtime recognizes:

- `CABBAGELANG_GC_BARRIER=conservative`: scan the old generation conservatively instead of relying on the remembered set.
- `CABBAGELANG_GC_TRACE=1`: print collection timing and heap-size information.
- `CABBAGELANG_LIB_DIR`: override the runtime archive directory.

Environment-variable name matching follows host operating-system conventions.

## Practical checklist

1. Use the platform's makefile and compiler toolchain.
2. Ensure LLVM, LLD, libffi, and the platform C compiler are available.
3. Keep `cbg/`, `lang/`, and `config.ini` in the expected runtime layout.
4. Ensure `libcabbagelang_gc.a` is found or set `CABBAGELANG_LIB_DIR`.
5. Match C interop descriptors to the target ABI.
6. Treat POSIX-dependent standard-library functions as portability constraints on Windows.
