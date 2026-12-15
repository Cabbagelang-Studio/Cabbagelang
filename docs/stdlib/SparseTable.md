# `cbg/Algorithms/SparseTable.cbg`

Import with `import "Algorithms/SparseTable";`.

## Construction

```cbg
SparseTable table = new SparseTable(values, comparator);
```

The constructor signature is `__init__(Array values, Function opt = null)`.

## API

| Signature | Description |
|---|---|
| `size()` | Number of input values |
| `at(int index)` | Read a stored value as `double` |
| `query(int left, int right)` | Query half-open interval `[left, right)` |

The optional `Function opt` controls the combine operation. The table stores values in `double` form and combines overlapping sparse intervals; use an idempotent operation for conventional O(1) sparse-table range queries. Check the comparator/callback contract in the source before passing a custom function.
