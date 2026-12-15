# `cbg/Algorithms.cbg`

Import with `import "Algorithms";`. Package: `cbg`.

## Algorithms class

- `swap(Refer first, Refer second)`: exchange two same-typed slots. Type/size mismatch raises `TypeException`; temporary native storage allocation failure raises `SystemException`.
- `sort(Iterator first, Iterator last, Function cmp = null)`: heapsort a half-open iterator range. Optional comparator receives two `double` arguments and returns non-zero when the first should precede the second. The sorted values are written back through iterators.
- `order(Generic left, Generic right)`: numeric comparison returning `-1`, `0`, or `1`.
- `popcount(long)`: count set bits.
- `clz(long)`: count leading zero bits in a 64-bit value; zero returns 64.
- `ctz(long)`: count trailing zero bits; zero returns 64.
- `bitWidth(long)`: bit width derived from `clz`.
- `rotl(long, int)` / `rotr(long, int)`: rotate bits.

The file also defines conversions from numeric primitive types to `String`.

## Container classes

### Deque

Double-ended sequence. API: `size`, `empty`, `capacity`, `clear`, `at`, `front`, `back`, `pushBack`, `pushFront`, `popBack`, `popFront`. Empty reads/removals and invalid `at` indices raise `RangeException`.

### Stack

LIFO container. API: `size`, `empty`, `push`, `pop`, `top`, `clear`. Empty `pop` and `top` raise `RangeException`. Iteration is from top to bottom.

### Queue

FIFO container. API: `size`, `empty`, `push`, `pop`, `front`, `back`, `clear`. Empty reads/removals raise `RangeException`.

### PriorityQueue

Min-priority queue ordered by `Algorithms.order`. API: `size`, `empty`, `clear`, `push`, `pop`, `top`. Empty `pop` and `top` raise `RangeException`.

### BitSet

Dynamic bit vector. API: `size`, `empty`, `clear`, `resize`, `set`, `reset`, `flip`, `test`, `count`, `any`. `set`/`flip` grow the bitset when needed; negative indices raise `RangeException`; `test` outside the current range returns false.

### Set and MultiSet

Ordered associative containers. `Set` stores unique keys; `MultiSet` permits duplicates. They expose insertion, removal, lookup, size/empty, and iteration operations implemented by the source file.

### Map and MultiMap

Ordered key/value containers. `Map` stores unique keys; `MultiMap` permits multiple values per key. `foreach` iterates keys.

### Unordered variants

`UnorderedSet`, `UnorderedMultiSet`, `UnorderedMap`, and `UnorderedMultiMap` provide hash-based counterparts. Ordering is not guaranteed.

## Sorting comparator example

```cbg
static int descending(double left, double right) {
    return left > right;
}
Function cmp = Main.descending;
Algorithms.sort(values.begin(), values.end(), cmp);
```
