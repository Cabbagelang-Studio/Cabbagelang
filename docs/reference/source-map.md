# Source Map and Verification Notes

This reference describes the source layout of the supplied repository archive.

## Compiler

- `src/Main.cc`: executable entry point and platform command-line handling.
- `src/lexer/` and `src/include/lexer/`: lexical analysis.
- `src/parser/` and `src/include/parser/`: parsing and AST definitions.
- `src/codegen/`: LLVM IR generation and class/function lowering.
- `src/linker/`: native linker invocation and platform-specific behavior.
- `src/Cabbagelang/`: built-in class implementations and runtime integration.
- `src/Cabbagelang/gc.c`: garbage collector implementation.
- `src/Cabbagelang/UnsafeRuntime.c`: native FFI bridge.
- `src/Cabbagelang/SystemRuntime.c`: process/system runtime helpers.

## Standard library

The source library is located under `cbg/`. Each `.cbg` file has a matching page in [Standard Library](../stdlib/README.md).

## Tests

The `test/` directory contains executable `.cbg` cases covering:

- literals, declarations, operators, and casts;
- classes, inheritance, methods, constructors, and overloads;
- imports, packages, forward declarations, and control flow;
- built-in classes (`Array`, `Exception`, `Function`, `Generic`, `Iterator`, `Refer`, `String`, `System`, `Unsafe`);
- standard library algorithms, containers, math, random, I/O, and time.

Tests are useful evidence for accepted syntax and behavior. A test proves the behavior exercised by that test, not every possible edge case.

## Documentation confidence

- **Declared API**: directly listed in the implementation or `.cbg` source.
- **Tested behavior**: exercised by a repository test.
- **Implementation note**: inferred from implementation details and should not be treated as a stable public contract unless the project documents it separately.
