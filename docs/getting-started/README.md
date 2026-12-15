# Getting Started

## Requirements

- CMake 3.10 or newer
- C++17 compiler: MSVC 2022, Clang, or GCC
- LLVM and LLD development packages (the development environment uses LLVM 20.1.2)
- libffi development files (`ffi.h` and `libffi`)
- Windows: MinGW-w64 and Visual Studio 2022

## Build on Linux

```sh
make
make configure
```

`make` configures and builds `cabbage` and `libcabbagelang_gc.a` in the repository root. `make configure` deletes `build/` and reconfigures.

## Build on Windows

```bat
make -f Makefile.win
```

Defaults in `Makefile.win`: `LLVM=D:/clang`, `MINGW=D:/MinGW64`, and the `Visual Studio 17 2022` generator. Override paths:

```bat
make -f Makefile.win LLVM=D:/llvm MINGW=D:/MinGW64
set LLVM_DIR=D:/llvm
set CABBAGELANG_MINGW=D:/MinGW64
```

## Runtime layout

Keep these resources beside the compiler:

- `cabbage` (`cabbage.exe` on Windows)
- `cbg/` standard library
- `config.ini`
- `lang/en_US.lang`
- `libcabbagelang_gc.a`

The runtime archive directory can be overridden with `CABBAGELANG_LIB_DIR`. `config.ini` and import lookup also check the current working directory.

## First program

```cbg
package main;

import "IO";

class Main() {
    static void main() {
        IO.printLine("Hello, cabbage!");
    }
}
```

Compile and run:

```sh
./cabbage hello.cbg
./hello
```

On Windows, run `cabbage.exe hello.cbg` and then `hello.exe`.

## Command line

| Option | Description |
|---|---|
| `input` | Input `.cbg` file |
| `-o`, `--output PATH` | Output name |
| `-O`, `--optimize` | Run LLVM O3 optimization |
| `-p`, `--parse-only` | Lex/parse and print AST |
| `--ir` | Emit LLVM IR to stdout |
| `-c`, `--compile-only` | Emit object file only |
| `--asm` | Emit assembly only |
| `-h`, `--help` | Help |
| `-v`, `--version` | Version |

No O3 optimization is run by default. With `-c` or `--asm`, the default output names are `<name>.o` and `<name>.s`.

## Tests

The repository's test harness runs the `.cbg` programs under `test/`:

```sh
make test
make test-if_statement_0
```

For front-end inspection:

```sh
./cabbage -p test/if_statement_0.cbg
./cabbage --ir test/if_statement_0.cbg
```
