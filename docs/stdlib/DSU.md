# `cbg/Algorithms/DSU.cbg`

Import with `import "Algorithms/DSU";`.

## API

| Signature | Description |
|---|---|
| `__init__(int size = 0)` | Initialize `size` singleton elements |
| `size()` | Number of elements |
| `sets()` | Number of current components |
| `add()` | Add one element and return its index |
| `find(int index)` | Find representative |
| `same(int left, int right)` | Test connectivity |
| `sizeOf(int index)` | Size of the component |
| `unite(int left, int right)` | Merge components; returns whether merged |
| `elementsOf(int index)` | Return component members as `Array` |
| `reset()` | Restore singleton components |

Indices must refer to existing elements. The implementation uses path compression and union by size.
