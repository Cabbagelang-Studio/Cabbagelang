# Generic

`Generic` is the built-in boxed-value type used by heterogeneous containers and generic APIs.

## Static API

| Member | Return | Description |
|---|---:|---|
| `actual(Generic)` | `long` | Return the underlying value representation |
| `toDouble(Generic)` | `double` | Convert/unbox as double |
| `typeOf(Generic)` | `long` | Return the runtime type identifier |
| `toLong(Generic)` | `long` | Convert/unbox as long |

The conversion implementation and runtime type tags define which boxed values are compatible. Do not assume arbitrary coercion between unrelated types.

## Example

```cbg
Generic boxed = 42;
long value = Generic.toLong(boxed);
long type = Generic.typeOf(boxed);
```

An incompatible unboxing operation raises `TypeException`.
