# `cbg/Math/LinearAlgebra.cbg`

Import with `import "Math/LinearAlgebra";`. Package: `cbg`.

This file is the umbrella of the linear algebra library: it imports every module below and defines the `LinearAlgebra` facade, which keeps the most common entry points one call away. Import the umbrella when you want the whole toolkit; import a single module when you only need one part of it.

| Source file | Package | Contents | Reference |
|---|---|---|---|
| `Math/LinearAlgebra/Vector.cbg` | `cbg_linalg` | Dense vector of doubles | [Vector.md](Vector.md) |
| `Math/LinearAlgebra/Matrix.cbg` | `cbg_linalg` | Dense matrix, row or column major | [Matrix.md](Matrix.md) |
| `Math/LinearAlgebra/Complex.cbg` | `cbg_linalg` | Complex scalars | [Complex.md](Complex.md) |
| `Math/LinearAlgebra/Decomposition.cbg` | `cbg_linalg` | `LU`, `QR`, `Cholesky`, `SVD`, `SymmetricEigen`, `Schur`, `Eigen` | [Decomposition.md](Decomposition.md) |
| `Math/LinearAlgebra/Solver.cbg` | `cbg_linalg` | `solve`, least squares, inverse, pseudo inverse, rank, condition | [Solver.md](Solver.md) |
| `Math/LinearAlgebra/Sparse.cbg` | `cbg_linalg` | `SparseMatrix` in compressed sparse row form | [Sparse.md](Sparse.md) |
| `Math/LinearAlgebra/Geometry.cbg` | `cbg_linalg` | `Quaternion`, `Transform`, `Plane` | [Geometry.md](Geometry.md) |

## Quick start

```cbg
import "Math/LinearAlgebra";

Matrix a = Matrix.fromRows(Array.Array(
    Array.Array(4.0, 1.0),
    Array.Array(1.0, 3.0)));
Vector b = Vector.of(Array.Array(1.0, 2.0));

Vector x = LinearAlgebra.solve(a, b);
IO.printf("det=%f cond=%f rank=%d\n", LinearAlgebra.determinant(a),
          LinearAlgebra.condition(a), LinearAlgebra.rank(a));
IO.printLine(x.toString());
IO.printLine(LinearAlgebra.version());
```

A factorisation is obtained the same way, then reused for as many right hand sides as needed:

```cbg
LU factor = LinearAlgebra.lu(a);
Vector first = factor.solve(b);
Matrix inverse = factor.inverse();
Matrix lower = factor.lower();
IO.printLine(lower.toString());
```

## The `LinearAlgebra` facade

| Signature | Description |
|---|---|
| `version()` | Library version string, currently `1.0.0` |
| `zeros(int rows, int columns)` | Zero matrix |
| `ones(int rows, int columns)` | Matrix of ones |
| `identity(int size)` | Identity matrix |
| `random(int rows, int columns)` | Entries drawn from `Math/Random` |
| `vector(Array values)` | `Vector.of` |
| `matrix(Array rows)` | `Matrix.fromRows` |
| `solve(Matrix, Vector)` | `Solver.solve` |
| `leastSquares(Matrix, Vector)` | `Solver.leastSquares` |
| `inverse(Matrix)` | `Solver.inverse` |
| `pseudoInverse(Matrix)` | `Solver.pseudoInverse` |
| `determinant(Matrix)` | `Solver.determinant` |
| `rank(Matrix)` | `Solver.rank` |
| `condition(Matrix)` | `Solver.condition` |
| `lu / qr / cholesky / svd / symmetricEigen / schur / eigen(Matrix)` | The matching `of` factory |
| `sparse(Matrix)` | `SparseMatrix.ofDense` |
| `length(Vector)` | Euclidean norm |
| `angle(Vector, Vector)` | Angle in radians |
| `cosine(Vector, Vector)` | Cosine of the angle, clamped to `[-1, 1]` |

`cosine` raises `ArithmeticException` when either vector is zero, because the direction is undefined; `angle` propagates the same error from `Vector.angle`.

## Conventions

**Values, not references.** `Vector` and `Matrix` are value types: `Matrix b = a;` copies every element, and every factory returns an independent object. Matrices returned by accessors such as `lower()`, `leftMatrix()` or `diagonal()` are copies, so mutating them never corrupts a factorisation.

**Doubles only.** Elements are `double`. `Complex` exists because real matrices can have complex eigenvalues; it is a scalar type used by `Schur` and `Eigen`, not a matrix element type.

**Layouts.** `Matrix.layout` is `0` for row-major and `1` for column-major. The layout changes where an element sits in memory, never what `get(row, column)` returns. Results of products and factorisations are row-major.

**Equality.** `==` compares elements exactly. For computed values use `equals(other, tolerance)` or `isZero(tolerance)`, which compare absolute differences.

**Errors.** A null argument raises `NullPointerException`, a dimension mismatch or an unsupported shape raises `ArgumentException`, an out-of-range index or negative size raises `RangeException`, and a singular matrix or a zero-length direction raises `ArithmeticException`. Factorisations that can fail for numerical reasons report it either through a predicate (`LU.isSingular`, `Cholesky.attempt`) or by raising on the operation that cannot be carried out (`LU.solve`).

## How the pieces fit

| Stage | Routine | Notes |
|---|---|---|
| Dense product | `Matrix.multiply` | Inner loop walks rows sequentially and skips zeros of the left factor; `BLOCK` is 64, used by the cache blocked path |
| Triangular systems | `LU`, `QR`, `Cholesky` | In-place factors, forward and back substitution |
| Spectral information | `SVD`, `SymmetricEigen`, `Schur`, `Eigen` | Jacobi and Francis methods, no external BLAS or LAPACK |
| User level solving | `Solver` | Picks Cholesky, LU, QR or SVD from the shape and the structure of the matrix |
| Sparse | `SparseMatrix` | Compressed sparse row storage with a conjugate gradient solver |

The spectral norm of a matrix is computed by power iteration on `A^T A` inside `Matrix.spectral`, while `SVD.condition`, `Solver.rank` and `Solver.condition` use the singular values. When both are available prefer the `SVD` based ones: power iteration needs many products on large matrices and converges slowly when the two leading singular values are close.

## Known limits

- Everything is dense or compressed-sparse-row; there is no band, skyline, or block storage, and no fixed-size compile-time matrix type.
- Sparse matrices support matrix-vector products and conjugate gradient, not sparse factorisation. A direct sparse solve has to go through `toDense`.
- The kernels are portable scalar code: no SIMD intrinsics, no threading, and no binding to an optimised BLAS or LAPACK.
- `Eigen` cannot return a full eigenbasis for a defective matrix; see [Decomposition.md](Decomposition.md).
- Sizes are bounded by available memory and by `Array` capacity; every element is a boxed double, so a dense matrix of size n costs `n * n` boxed slots.
