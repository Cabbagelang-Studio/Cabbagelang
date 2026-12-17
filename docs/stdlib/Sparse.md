# `cbg/Math/LinearAlgebra/Sparse.cbg`

Import with `import "Math/LinearAlgebra/Sparse";`. Package: `cbg_linalg`.

A compressed sparse row matrix of doubles. The storage is three arrays: `rowStarts` of length `rows + 1`, and the parallel `columnIndices` and `entries` of the stored values. Column indices inside a row are kept sorted, which makes row lookups logarithmic and the matrix-vector product cache friendly.

Stored entries are the entries that were put there: `ofDense` drops exact zeros, but `fromTriplets` keeps an entry even when its accumulated value is zero, so `nonZeros()` counts stored slots rather than mathematical nonzeros.

## Construction

| Signature | Description |
|---|---|
| `empty(int rows, int columns)` | All zero, no stored entries |
| `identity(int size)` | Identity matrix |
| `diagonal(Vector values)` | Diagonal matrix |
| `ofDense(Matrix source)` | Copy of a dense matrix, skipping exact zeros |
| `fromTriplets(int rows, int columns, Array rowIndices, Array columnIndices, Array values)` | Coordinate form |

`fromTriplets` accepts triplets in any order. It sorts every row by column and sums duplicate coordinates, which is what assembling a stiffness matrix from element contributions needs. An out-of-range index raises `RangeException`; arrays of different lengths raise `ArgumentException`.

## Inspection

| Signature | Description |
|---|---|
| `rows()` / `columns()` | Dimensions |
| `isSquare()` | Square test |
| `nonZeros()` | Stored entry count |
| `density()` | `nonZeros() / (rows * columns)`, `0.0` for an empty matrix |
| `get(int row, int column)` | Element, by binary search inside the row; `0.0` when absent |
| `toDense()` | Dense `Matrix` copy |
| `frobenius()` | Frobenius norm |
| `toString()` | Summary such as `SparseMatrix(5x5, 13 entries)` |

`get` raises `RangeException` for an out-of-range row or column, exactly like `Matrix.get`.

## Arithmetic

| Signature | Description |
|---|---|
| `multiply(Vector vector)` | `A x` |
| `transposeMultiply(Vector vector)` | `A^T x` |
| `transpose()` | Transposed matrix, also in compressed row form |
| `scale(double factor)` | Scaled copy |
| `conjugateGradient(Vector right, int maxIterations, double tolerance)` | Iterative solve for symmetric positive definite input |

`multiply` accumulates only over the stored entries, so the cost is proportional to `nonZeros()`. `transposeMultiply` walks each row and scatters its contribution, which avoids building the transpose.

`conjugateGradient` stops as soon as `||r|| <= tolerance * ||b||`, and otherwise returns the iterate reached when the budget runs out. A `maxIterations` of zero or less means `4 * rows` iterations. The starting point is always the zero vector; the method assumes a symmetric positive definite matrix and does not check that assumption, so on an indefinite matrix it may fail to converge without reporting an error. Compare the residual with `A.conjugateGradient`'s result yourself when the input is not known to be positive definite.

## Limits

There is no sparse factorisation, no sparse least squares and no element-wise interface. A direct solve, an inverse, or an eigenproblem goes through `toDense()` first, which defeats the point of the sparse storage for large inputs. The matrix-vector products and the conjugate gradient are the operations that stay sparse end to end.

## Example

```cbg
Array rows = Array.Array(0, 0, 1, 1, 1, 2, 2);
Array columns = Array.Array(0, 1, 0, 1, 2, 1, 2);
Array values = Array.Array(2.0, -1.0, -1.0, 2.0, -1.0, -1.0, 2.0);

SparseMatrix a = SparseMatrix.fromTriplets(3, 3, rows, columns, values);
IO.printLine(a.toString());

Vector right = Vector.of(Array.Array(1.0, 0.0, 1.0));
Vector solution = a.conjugateGradient(right, 100, 1.0e-12);
Vector applied = a.multiply(solution);
Vector difference = applied.subtract(right);
IO.printf("residual=%f\n", difference.norm());
```
