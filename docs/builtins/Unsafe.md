# Unsafe

`Unsafe` exposes native addresses and calls into C symbols through the runtime's FFI bridge.

## Static API

| Member | Return | Description |
|---|---:|---|
| `syscall_C(String fName, ...)` | `long` | Call a named C function |
| `addressOf(Refer value)` | `long` | Obtain the address of a referenced storage slot |
| `objectAddress(Object value)` | `long` | Obtain an object's address |
| `stringData(String value)` | `long` | Obtain the string's native data address |

## `syscall_C` argument encoding

The first argument is the C symbol name. Remaining arguments are passed as alternating ABI type descriptor and value pairs:

```cbg
long result = Unsafe.syscall_C("abs", Types.int, -5);
```

Use descriptors from `Types`. For pointer arguments, pass the pointer descriptor and a valid native address. Structure arguments must use the structure representation expected by the FFI runtime; do not assume an arbitrary `Array` is automatically a valid C struct layout.

## Safety

Incorrect ABI descriptors, argument order, structure layout, pointer lifetime, or calling convention can corrupt memory or terminate the process. These methods are intentionally unsafe.
