# System

`System` provides process and environment utilities and access to a function's variadic arguments.

## Static API

| Member | Return | Description |
|---|---:|---|
| `args()` | `Array` | Retrieve the current function's extra variadic arguments |
| `system(String command)` | `int` | Execute a host command |
| `getenv(String name)` | `String` | Read an environment variable |
| `setenv(String name, String value)` | `int` | Set an environment variable |
| `platform()` | `String` | Return platform identifier |
| `exit(int status)` | `void` | Terminate the process |

## Variadic functions

```cbg
static void inspect(String label, ...) {
    Array extra = System.args();
}
```

## Platform and safety

`system` invokes the host command processor. Its behavior is platform-specific; never concatenate untrusted input into a command. Environment-variable behavior follows the host runtime.
