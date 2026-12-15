# Compiler and Runtime Reference

## Compilation pipeline

The compiler is implemented in C++17. It uses a hand-written lexer and recursive-descent parser to build an AST, lowers the AST to LLVM IR, and delegates native code generation to LLVM. Linux linking uses LLD; Windows linking uses the MinGW-w64 GCC driver.

## Runtime archive

`libcabbagelang_gc.a` contains the C11 runtime, garbage collector, and C interop support. It is statically linked into generated programs.

## Garbage collector

The collector is generational, non-moving, mark-sweep:

- Young and old generations are managed separately.
- Objects surviving two minor collections are promoted by default.
- Default young-generation threshold: 4 MiB.
- Default minimum old-generation trigger: 16 MiB.
- Write barriers record mutator stores into old objects.
- SATB is used for major-collection consistency.
- The collector emits/uses class trace descriptors.
- Stack and register roots are scanned conservatively; explicit shadow-stack roots and registered globals are also tracked.
- A dedicated runtime thread coordinates collection; mutators register and park at safepoints.
- Cycles are reclaimed because collection is tracing-based.

Environment controls:

- `CABBAGELANG_GC_BARRIER=conservative`: scan the whole old generation conservatively.
- `CABBAGELANG_GC_TRACE=1`: print collection timings and heap sizes.

## Runtime exceptions

The generated code performs checks for invalid indices, null references, integer division/modulo by zero, signed division overflow, invalid shift counts, and mismatched unboxing. These failures are raised as catchable language exceptions.

## C foreign-function interface

`Unsafe.syscall_C` calls C functions through the runtime's libffi bridge. `Types` supplies ABI descriptors. Correct C ABI types, struct layouts, pointer validity, and symbol availability remain the caller's responsibility.

## Caches and output modes

The compiler supports parse-only, IR-only, object-only, assembly-only, and normal executable output. The compiler also uses a build cache by default; `--no-cache` disables cache use.


## Further reading

- [Source map and verification notes](source-map.md)
