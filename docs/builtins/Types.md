# Types

`Types` exposes static integer constants describing C ABI argument types for `Unsafe.syscall_C`.

The constants are defined in `src/Cabbagelang/Types.cc` and represent ABI type identifiers, not Cabbagelang values. Use the exact descriptor required by the foreign function's signature. In particular, distinguish the language's fixed-width integer types from C ABI-dependent `long`, `unsigned long`, `size_t`, and `char`.

For the complete constant list and their numeric IDs, consult the `Types` definition in the uploaded source version. Numeric IDs are runtime/FFI implementation details and should not be hard-coded in application code.

Typical use:

```cbg
long result = Unsafe.syscall_C("abs", Types.int, -5);
```
