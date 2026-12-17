# `cbg/Math/LinearAlgebra/Matrix.cbg`

Import with `import "Math/LinearAlgebra/Matrix";`. Package: `cbg_linalg`; it also imports `Vector`.

A dense matrix of doubles, stored either row-major or column-major. A `Matrix` is a value type: `Matrix b = a;` copies every element, and accessors that return a matrix (`transpose`, `submatrix`, `lower`, `column` and so on) return independent copies.

Two class constants are public:

- `Matrix.EPSILON` — machine epsilon, used by the comparison helpers.
- `Matrix.BLOCK` — block size of the cache blocked product, currently 64.

## Construction

`Matrix(int rows = 0, int columns = 0, int layout = 0)` builds a zero matrix. `layout` is `0` for row-major and `1` for column-major. Negative dimensions raise `RangeException`, a layout other than `0` or `1` raises `ArgumentException`.

| Factory | Description |
|---|---|
| `zeros(int rows, int columns)` | Zero matrix, row-major |
| `zerosColumnMajor(int rows, int columns)` | Zero matrix, column-major |
| `ones` / `filled(int rows, int columns, double value)` | Constant matrices |
| `identity(int size)` | Identity |
| `ofDiagonal(Vector values)` | Square matrix with `values` on the diagonal |
| `fromRows(Array rows)` | From an `Array` of row `Array`s |
| `fromVectorRows(Array rows)` | From an `Array` of `Vector` rows |
| `fromArray(Array values, int rows, int columns)` | From a flat `Array`, row-major |
| `fromVector(Vector values)` | Column matrix |
| `rowVector(Vector values)` | Row matrix |
| `random(int rows, int columns)` | Entries from `Math/Random` |
| `hilbert(int size)` | Hilbert matrix `1 / (i + j + 1)` |

## Shape and indexing

| Signature | Description |
|---|---|
| `rows()` / `columns()` | Dimensions |
| `count()` / `size()` | Element count |
| `isEmpty()` | No elements |
| `isSquare()` | `rows() == columns()` |
| `isRowVector()` / `isColumnVector()` / `isVector()` | One row, one column, or either |
| `isRowMajor()` / `isColumnMajor()` | Storage order |
| `get(int row, int column)` / `set(int row, int column, double value)` | Element access |
| `at(int index)` | Linear access in row-major order, whatever the storage |
| `fill(double value)` | Set every element |
| `swapRows(int first, int second)` / `swapColumns(...)` | Exchange two lines |
| `operator[](int index)` | The row as a `Vector` |

Out-of-range indices raise `RangeException`. The container protocol is implemented (`size`, `operator[]`, `__iterator_at`), so `foreach (double value : matrix)` walks the elements in row-major order even when the storage is column-major.

## Parts

| Signature | Description |
|---|---|
| `row(int index)` / `column(int index)` | One row or column as a `Vector` |
| `diagonal()` | Main diagonal |
| `setRow` / `setColumn` / `setDiagonal` | Write a row, column or diagonal from a `Vector` |
| `submatrix(int rowStart, int height, int columnStart, int width)` | The block `[rowStart, rowStart+height) x [columnStart, columnStart+width)` |
| `transpose()` | Transpose, keeping the mathematical order |
| `hstack(Matrix other)` / `vstack(Matrix other)` | Concatenate to the right or below |
| `kron(Matrix other)` | Kronecker product `A ⊗ B`: block `(i, j)` is `A(i, j) * B` |
| `reshape(int rows, int columns)` | Same elements, new shape, row-major order |
| `flatten()` | All elements as a `Vector`, row-major order |
| `toVector()` | The matrix as a `Vector`; raises unless it is a row or a column |
| `copy()` | Independent copy |

`hstack` and `vstack` require matching heights or widths respectively and raise `ArgumentException` otherwise. `reshape` requires the element count to be unchanged.

## Arithmetic

| Signature | Description |
|---|---|
| `add` / `subtract` / `hadamard` | Element-wise sum, difference, product |
| `scale(double)` / `divide(double)` / `negate()` | Scalar operations |
| `multiply(Matrix other)` | Matrix product |
| `multiplyVector(Vector other)` | Matrix times vector |
| `power(int exponent)` | Integer power by repeated squaring; a negative exponent inverts first |

Element-wise operations require equal shapes (`ArgumentException`), `multiply` requires `columns() == other.rows()`, and `multiplyVector` requires a vector whose size matches the column count. `power` requires a square matrix; a negative exponent needs an invertible one.

The product walks the rows of the right factor and of the result, so memory access stays sequential, and it skips the zeros of the left factor, which keeps sparse patterns cheap. Large products use a cache blocked path with `BLOCK` sized tiles.

## Measurement

| Signature | Description |
|---|---|
| `trace()` | Sum of the diagonal |
| `sum` / `mean` / `minimum` / `maximum` | Reductions over all elements |
| `argmin()` / `argmax()` | Linear index of the extremum |
| `maxAbs()` / `sumAbs()` | Largest absolute value, sum of absolute values |
| `norm1()` | Matrix 1-norm: maximum absolute column sum |
| `normInf()` | Matrix infinity norm: maximum absolute row sum |
| `frobenius()` | Frobenius norm |
| `spectral()` | Largest singular value, by power iteration on `A^T A` |
| `isSymmetric(double tolerance)` | Symmetric to a relative tolerance |
| `isDiagonal(double tolerance)` | Off-diagonal entries negligible |
| `isZero(double tolerance)` / `isFinite()` | All entries near zero, or all finite |
| `equals(Matrix other, double tolerance)` | Element-wise absolute comparison |
| `determinant()` | Determinant by Gaussian elimination with partial pivoting |
| `inverse()` | Inverse by Gauss-Jordan with partial pivoting |

`isSymmetric` and `isDiagonal` scale `tolerance` by `maxAbs()`, so the test is relative to the magnitude of the matrix. `spectral` converges to the dominant singular value and is exact enough for condition estimates, but it needs up to 200 products and converges slowly when the two leading singular values are close; `SVD` gives the same value directly. `determinant` returns `0.0` as soon as a column has no nonzero pivot, and `inverse` raises `ArithmeticException` on a singular matrix. `Matrix.spectral` on an empty matrix returns `0.0`.

## Element-wise math

`apply(Function function)` applies a `double -> double` function; `mapAbs`, `mapSqrt`, `mapExp`, `mapLog`, `mapSin`, `mapCos`, `mapTan` and `mapPow(double exponent)` are the named maps; `clamp(double low, double high)` limits every entry to an interval. All of them return new matrices.

## Operators

| Operator | Meaning |
|---|---|
| `A + B`, `A - B` | Element-wise sum and difference |
| `-A` | Negation |
| `A * B` | Matrix product |
| `A * v` | Matrix times vector, giving a `Vector` |
| `A * s`, `A / s` | Scalar scaling |
| `A += B`, `A -= B`, `A *= s`, `A /= s` | Compound forms |
| `A == B`, `A != B` | Exact element-wise equality |
| `A[i]` | Row `i` as a `Vector` |

## Example

```cbg
Matrix a = Matrix.fromRows(Array.Array(
    Array.Array(4.0, 3.0),
    Array.Array(6.0, 3.0)));

IO.printf("det=%f trace=%f cond=%f\n", a.determinant(), a.trace(), a.spectral());
Matrix inverse = a.inverse();
Matrix identity = a * inverse;
IO.printLine(identity.toString());
```

`toString` prints one line per row with nine columns and four decimals per entry:

```
[   1.0000    0.0000 ]
[   0.0000    1.0000 ]
```
