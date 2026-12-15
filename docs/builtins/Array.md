# Array

`Array` is a built-in growable sequence whose elements are stored as `Generic`.

## Construction

```cbg
Array values = Array.Array(10, 20, "thirty");
Array empty = new Array();
```

`Array.Array(...)` is a static factory. The constructor is also available.

## Public API

| Member | Return | Description |
|---|---:|---|
| `__init__()` | `void` | Initialize an empty array |
| `reserve(int capacity)` | `int` | Ensure capacity |
| `push_back(Generic value)` | `int` | Append one value |
| `pop_back()` | `void` | Remove the last value |
| `at(int index)` | `Generic` | Checked read access |
| `operator[](int)` | `Generic` | Indexed access |
| `operator=(Array)` | `Array` | Array assignment |
| `size()` | `int` | Element count |
| `capacity()` | `int` | Allocated capacity |
| `clear()` | `void` | Remove all elements |
| `shrinkToFit()` | `int` | Reduce capacity to fit contents |

## Iteration

`begin()` and `end()` are supplied by the built-in iterator integration. `Array` also implements the internal `__iterator_at(int)` and `__iterator_set(int, Generic)` protocol used by `Iterator`.

## Example

```cbg
Array values = Array.Array(10, 20);
values.push_back("thirty");
int first = (int)values[0];
String third = (String)values.at(2);
```

## Errors and semantics

Indexed access is checked and can raise `RangeException`. Values are boxed; unboxing must match the stored type. Array assignment is implemented by the built-in class assignment operator.
