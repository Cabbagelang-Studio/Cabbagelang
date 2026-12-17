# `cbg/Math/LinearAlgebra/Decomposition.cbg`

Import with `import "Math/LinearAlgebra/Decomposition";`. Package: `cbg_linalg`.

Seven factorisations, all operating on dense `Matrix` values. Every class is obtained from a `static of(Matrix)` factory that runs the factorisation once and keeps the factors; the accessors return copies, so the stored factors cannot be corrupted from outside.

| Class | Factorisation | Method |
|---|---|---|
| `LU` | `P A = L U` | Gaussian elimination with partial pivoting |
| `QR` | `A = Q R` | Householder reflections |
| `Cholesky` | `A = L L^T` | Cholesky, for symmetric positive definite input |
| `SVD` | `A = U S V^T` | One-sided Jacobi |
| `SymmetricEigen` | `A = Z D Z^T` | Cyclic Jacobi |
| `Schur` | `A = Z T Z^T` | Hessenberg reduction plus Francis double shift QR |
| `Eigen` | `A = X L X^-1` | Schur form plus inverse iteration |

## LU

`LU.of(Matrix source)` requires a square matrix and raises `ArgumentException` otherwise. The factors share one matrix, the unit lower triangle holds `L` and the upper triangle holds `U`, as LAPACK's `getrf` does. A pivot is treated as zero when it falls below `1e-14` times the largest entry of the input, which is what turns near singular input into a reported singularity instead of a division by noise.

| Signature | Description |
|---|---|
| `size()` | Dimension |
| `isSingular()` | A zero pivot was found |
| `rank()` | Number of nonzero pivots |
| `parity()` | `+1` or `-1`, the sign of the permutation |
| `permutation()` | Row permutation as an `Array` of indices |
| `lower()` / `upper()` | `L` (unit diagonal) and `U` |
| `determinant()` | `0.0` when singular |
| `logAbsDeterminant()` | `log|det A|` from the pivot logarithms; NaN when singular |
| `solve(Vector)` / `solveMany(Matrix)` | Solve with the existing factors |
| `inverse()` | Inverse through the factors |

`solve`, `solveMany` and `inverse` raise `ArithmeticException` on a singular matrix; check `isSingular()` first when the input may be rank deficient. `logAbsDeterminant` exists so determinants that overflow or underflow a `double` still have a usable magnitude.

## QR

`QR.of(Matrix source)` accepts any shape. `Q` is `rows x rows` and `R` is `rows x columns` with zeros below the diagonal, so `Q R` reproduces the input exactly. The reflectors are accumulated on an identity matrix, which costs more than storing them but keeps `orthogonalMatrix()` cheap.

| Signature | Description |
|---|---|
| `rows()` / `columns()` | Shape of the factored matrix |
| `orthogonalMatrix()` | `Q` |
| `triangularMatrix()` | `R` |
| `solve(Vector)` | Least squares solution: solves `R x = Q^T b` |
| `solveMany(Matrix)` | One column at a time |

`solve` raises `ArgumentException` when the system is underdetermined (`columns > rows`); use the pseudo inverse or `Solver.minimumNorm` there. When `R` is rank deficient the least squares solution is not unique, and `Solver.leastSquares` detects that case and falls back to the SVD.

## Cholesky

`Cholesky.attempt(Matrix source)` returns `null` instead of raising when the input is not usable; `Cholesky.of(Matrix source)` raises `ArgumentException` in that case. A matrix is usable when it is symmetric to a relative `1e-10` and every pivot stays positive.

| Signature | Description |
|---|---|
| `size()` | Dimension |
| `lower()` / `upper()` | `L` and `L^T` |
| `determinant()` | Product of the squared diagonal entries |
| `logDeterminant()` | Sum of `2 log L(i, i)` |
| `solve` / `solveMany` / `inverse` | Triangular solves with the stored factor |

`attempt` is the cheap probe behind `Solver.isPositiveDefinite` and the fast path of `Solver.solve`.

## SVD

`SVD.of(Matrix source)` computes the thin decomposition with the one-sided Jacobi method, at most 60 sweeps. A matrix with fewer rows than columns is decomposed through its transpose, so both shapes take the same path.

| Signature | Description |
|---|---|
| `rows()` / `columns()` | Shape of the factored matrix |
| `count()` | Number of singular values, `min(rows, columns)` |
| `singularValues()` | Decreasing singular values |
| `leftMatrix()` / `rightMatrix()` | `U` and `V` |
| `factorMatrix()` | `S`, `count x count` diagonal |
| `rebuild()` | `U S V^T`, the reconstructed input |
| `largest()` / `smallest()` | Extreme singular values; `0.0` for an empty factor |
| `condition()` | `sigma_max / sigma_min`, or `Math.infinity` when the smallest is numerically zero |
| `rank()` / `rankWith(double tolerance)` | Number of singular values above `max(rows, columns) * EPSILON * sigma_max`, or above a given tolerance |
| `pseudoInverse()` / `pseudoInverseWith(double tolerance)` | Moore-Penrose pseudo inverse with the same default |
| `solve(Vector)` | Minimum norm least squares solution |

`U` is `rows x count` and `V` is `columns x count`. Columns of `U` that belong to a zero singular value are free, and they are filled with an orthonormal complement so that `U` stays orthogonal when the input is rank deficient or zero. When the matrix is wide, `U` is completed to a full `rows x rows` basis.

## SymmetricEigen

`SymmetricEigen.of(Matrix source)` requires a square matrix and symmetrizes it by averaging `A(i, j)` with `A(j, i)` before the cyclic Jacobi sweeps, so a mildly asymmetric input is accepted.

| Signature | Description |
|---|---|
| `size()` | Dimension |
| `eigenvalues()` | Real eigenvalues, decreasing |
| `eigenvectors()` | Orthonormal eigenvectors as columns, ordered like the eigenvalues |
| `diagonalMatrix()` | `D` |
| `rebuild()` | `Z D Z^T` |

Eigenvalues are ordered decreasingly, not by magnitude, so the first one is the largest algebraic value.

## Schur

`Schur.of(Matrix source)` requires a square matrix. `T` is quasi upper triangular: real eigenvalues sit alone on the diagonal, and a complex conjugate pair shares a 2x2 block that keeps its subdiagonal entry.

| Signature | Description |
|---|---|
| `size()` | Dimension |
| `orthogonalMatrix()` | `Z`, so that `A = Z T Z^T` |
| `quasiTriangularMatrix()` | `T` |
| `realEigenvalues()` / `imaginaryEigenvalues()` | Spectrum, in the order the blocks appear on the diagonal of `T` |
| `isTriangular()` | True when the spectrum is real, that is `T` is strictly upper triangular |

The eigenvalues follow the diagonal of `T`, which is not sorted. `Eigen` is the class that orders them.

## Eigen

`Eigen.of(Matrix source)` requires a square matrix, computes the real Schur form and then the eigenvectors of each block.

| Signature | Description |
|---|---|
| `size()` | Dimension |
| `realValues()` / `imaginaryValues()` | Eigenvalues, ordered by decreasing magnitude |
| `eigenvalue(int index)` | The pair as a `Complex` |
| `eigenvalueMagnitude(int index)` | `|lambda|` |
| `realEigenvectors()` / `imaginaryEigenvectors()` | Eigenvectors as columns, split into real and imaginary parts |
| `eigenvectorEntry(int row, int column)` | One component as a `Complex` |

Eigenvalues are ordered by decreasing magnitude. A conjugate pair appears twice, and the second vector is the conjugate of the first, which is why both the real and the imaginary matrices are needed. For real eigenvalues the imaginary columns are zero.

A defective matrix has fewer independent eigenvectors than its dimension. Repeated eigenvalues are given independent directions through back substitution on the triangular factor, but a Jordan block cannot own a full basis: for such a matrix only the available directions are returned and the remaining columns do not satisfy `A v = lambda v`. Check the residual per column when the input may be defective.

## Example

```cbg
Matrix a = Matrix.fromRows(Array.Array(
    Array.Array(4.0, 1.0),
    Array.Array(1.0, 3.0)));

SVD svd = SVD.of(a);
Vector sigma = svd.singularValues();
IO.printf("sigma=%f %f cond=%f rank=%d\n",
          sigma.get(0), sigma.get(1), svd.condition(), svd.rank());
Matrix rebuilt = svd.rebuild();
Matrix difference = rebuilt.subtract(a);
IO.printf("rebuild error=%f\n", difference.maxAbs());

SymmetricEigen symmetric = SymmetricEigen.of(a);
Vector values = symmetric.eigenvalues();
IO.printLine(values.toString());

LU lu = LU.of(a);
IO.printf("det=%f logdet=%f\n", lu.determinant(), lu.logAbsDeterminant());
Vector x = lu.solve(Vector.of(Array.Array(1.0, 2.0)));
IO.printLine(x.toString());
```

The `Vector` overloads of `solve` check their argument size and raise `ArgumentException` on a mismatch; `solveMany` does the same for the row count of the right hand side.
