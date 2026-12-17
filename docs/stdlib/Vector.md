# `cbg/Math/LinearAlgebra/Vector.cbg`

Import with `import "Math/LinearAlgebra/Vector";`. Package: `cbg_linalg`.

A dense vector of doubles. Storage is a flat `Array`, so a `Vector` is a value type: assigning it to another variable copies the elements, and every factory returns an independent object.

## Factories

| Signature | Description |
|---|---|
| `Vector(int size = 0)` | `size` zeros |
| `zeros(int size)` | Zeros |
| `ones(int size)` | Ones |
| `filled(int size, double value)` | Every element set to `value` |
| `of(Array values)` | From an `Array` of numbers; a non numeric element becomes NaN |
| `sequence(int size)` | `0, 1, ..., size - 1` |
| `linspace(double start, double stop, int size)` | `size` equally spaced samples, both ends included |
| `basis(int size, int index)` | The `index`-th unit vector |
| `random(int size)` | Entries from `Math/Random` |

A negative size raises `RangeException`.

## Size and access

| Signature | Description |
|---|---|
| `size()` | Element count |
| `isEmpty()` | True when the size is zero |
| `get(int index)` | Read an element |
| `set(int index, double value)` | Write an element |
| `operator[](int index)` | Shorthand for `get`; read only |
| `addElement(double value)` | Append one element |
| `reserve(int capacity)` | Reserve storage without changing the size |
| `clear()` | Drop every element |
| `swapElements(int first, int second)` | Exchange two elements in place |
| `copy()` | Independent copy |
| `toArray()` | The elements as an `Array` |

Out-of-range reads and writes raise `RangeException`. The container protocol is implemented (`size`, `operator[]`, `__iterator_at`), so `foreach (double value : vector)` walks the elements in order.

## Algebra

| Signature | Description |
|---|---|
| `dot(Vector other)` | Inner product |
| `cross(Vector other)` | Three dimensional cross product |
| `add` / `subtract` | Element-wise sum and difference |
| `scale(double factor)` / `divide(double divisor)` | Multiply or divide every element |
| `negate()` | Flip every sign |
| `hadamard(Vector other)` | Element-wise product |

Every binary operation requires equal sizes and raises `ArgumentException` otherwise. `cross` requires three components on both sides.

## Measurement

| Signature | Description |
|---|---|
| `norm()` | Euclidean norm |
| `norm1()` | Sum of absolute values |
| `normInf()` | Largest absolute value |
| `sum` / `product` / `mean` | Aggregate over all elements |
| `minimum` / `maximum` | Smallest and largest element |
| `argmin` / `argmax` | Index of the smallest and largest element |
| `maxAbs()` | Largest absolute value |
| `distance(Vector other)` | Euclidean distance |
| `angle(Vector other)` | Angle in radians, in `[0, pi]` |
| `normalized()` | Unit vector in the same direction |
| `isZero(double tolerance)` | Every element within `tolerance` of zero |
| `isFinite()` | No NaN and no infinity |
| `equals(Vector other, double tolerance)` | Element-wise absolute comparison |

`angle` on a zero vector raises `ArithmeticException`, and so does `normalized`; the cosine inside `angle` is clamped to `[-1, 1]` so rounding cannot produce NaN. `argmin` and `argmax` return the first extremum when several elements tie. `sum` and `product` are defined on an empty vector and return `0` and `1`; `mean`, `minimum`, `maximum`, `argmin` and `argmax` raise `ArithmeticException` when there is no element to reduce.

## Element-wise math

| Signature | Description |
|---|---|
| `apply(Function function)` | Apply a `double -> double` function to every element |
| `mapAbs`, `mapSqrt`, `mapExp`, `mapLog` | Named unary maps |
| `mapSin`, `mapCos`, `mapTan` | Trigonometric maps, radians |
| `mapPow(double exponent)` | `element ^ exponent` |
| `clamp(double low, double high)` | Clamp every element into the interval |

The maps return new vectors; the receiver is never modified. `mapSqrt` and `mapLog` follow the underlying `Math` functions, so negative input yields NaN.

## Reshaping and order

| Signature | Description |
|---|---|
| `slice(int from, int to)` | Elements `[from, to)` |
| `concat(Vector other)` | This vector followed by `other` |
| `reversed()` | Elements in reverse order |
| `sortAscending()` | Sort in place, ascending |

`slice` accepts negative indices, which count from the end, and raises `RangeException` when the range is invalid. `sortAscending` mutates the receiver: it is an insertion sort for short runs and quicksort for the rest, so equal elements keep no particular order.

## Operators

| Operator | Meaning |
|---|---|
| `a + b`, `a - b` | Element-wise sum and difference |
| `-a` | Negation |
| `a * s`, `a / s` | Scale by a scalar |
| `a += b`, `a -= b`, `a *= s`, `a /= s` | Compound forms |
| `a == b`, `a != b` | Exact element-wise equality |
| `a[i]` | `get(i)` |

`==` is exact; use `equals(other, tolerance)` for computed values.

## Example

```cbg
Vector a = Vector.of(Array.Array(1.0, 2.0, 3.0));
Vector b = Vector.of(Array.Array(4.0, 5.0, 6.0));

IO.printf("dot=%f angle=%f\n", a.dot(b), a.angle(b));
Vector sum = a + b;
Vector unit = sum.normalized();
IO.printLine(unit.toString());
```

`toString` prints the elements with four decimals, surrounded by brackets: `[1.0000, 2.0000, 3.0000]`.
