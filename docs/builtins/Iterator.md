# Iterator

`Iterator` is the built-in iterator type used by container traversal and `foreach`.

## Public API

| Member | Return | Description |
|---|---:|---|
| `next()` | `Iterator` | Return the next iterator position |
| `prev()` | `Iterator` | Return the previous iterator position |
| `get()` | `Generic` | Read the current element |
| `set(Generic value)` | `int` | Write the current element; status result |
| `operator==(Iterator)` | `bool` | Compare positions |
| `operator!=(Iterator)` | `bool` | Compare positions |

Iterable containers expose `begin()` and `end()`. The iterator integration calls the container's `__iterator_at(int)` and, when writable, `__iterator_set(int, Generic)` methods.

## Example

```cbg
Iterator it = values.begin();
Iterator last = values.end();
while (it != last) {
    IO.printLine((String)it.get());
    it = it.next();
}
```

Whether `set` succeeds depends on the underlying container's iterator support.
