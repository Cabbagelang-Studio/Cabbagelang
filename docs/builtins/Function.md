# Function

`Function` is a built-in callable value.

## Public API

| Member | Return | Description |
|---|---:|---|
| `invoke(Array arguments)` | `long` | Invoke the represented function |
| `invokeInto(Array arguments, Refer output)` | `long` | Invoke and place the result into a writable reference |
| `arity()` | `int` | Number of declared arguments |

The implementation's invocation bridge uses `Array` for arguments and a `long` carrier for the result. `invokeInto` is the appropriate interface when the result needs to be written into a typed destination.

## Example

```cbg
Function fn = Main.calculate;
Array arguments = Array.Array(2, 3);
long result = fn.invoke(arguments);
```

See the implementation's callable conversion rules before passing functions with non-integer return types through `invoke`.
