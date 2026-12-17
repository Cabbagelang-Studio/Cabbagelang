# `cbg/Math/LinearAlgebra/Solver.cbg`

Import with `import "Math/LinearAlgebra/Solver";`. Package: `cbg_linalg`.

The user level interface to the factorisations: it inspects the shape and the structure of a matrix, picks an algorithm, and exposes the operations that most programs actually ask for. All routines are static.

| Signature | Description |
|---|---|
| `solve(Matrix coefficient, Vector right)` | Solve `A x = b` |
| `solveMany(Matrix coefficient, Matrix right)` | Solve for every column of `b` |
| `leastSquares(Matrix coefficient, Vector right)` | Minimum norm least squares solution, any shape |
| `leastSquaresMany(Matrix coefficient, Matrix right)` | One column at a time |
| `inverse(Matrix source)` | Inverse of a square matrix |
| `pseudoInverse(Matrix source)` | Moore-Penrose pseudo inverse |
| `rank(Matrix source)` | Numerical rank |
| `condition(Matrix source)` | Condition number in the 2-norm |
| `determinant(Matrix source)` / `logDeterminant(Matrix source)` | Determinant and its logarithm |
| `isPositiveDefinite(Matrix source)` | Symmetric positive definite test |
| `nullSpace(Matrix source)` | Orthonormal basis of the null space, as columns |
| `minimumNorm(Matrix coefficient, Vector right)` | Solution of minimal Euclidean norm |
| `residual(Matrix coefficient, Vector solution, Vector right)` | `||A x - b||` in the 2-norm |

## How the algorithm is chosen

| Input | Path |
|---|---|
| Square and symmetric positive definite | Cholesky |
| Square, not positive definite | LU with partial pivoting |
| `rows >= columns` with a usable `R` diagonal | Householder QR |
| `rows >= columns` with a rank deficient `R` | SVD |
| `rows < columns` | SVD |

The QR path counts as usable when every diagonal entry of `R` exceeds `1e-12` times the largest entry of `R`; otherwise the least squares problem is rank deficient and the SVD gives the minimum norm answer. `leastSquares` therefore never returns an answer that depends on an arbitrary pivot choice.

`determinant` uses the Cholesky factor when the matrix is positive definite and LU otherwise; `logDeterminant` always goes through LU so it stays accurate for matrices whose determinant overflows a `double`. `inverse` uses the Cholesky factor for positive definite input and LU otherwise.

## Tolerances

The rank, the condition number, the pseudo inverse and the null space all come from the singular values. The default cutoff is

```
max(rows, columns) * 2.220446049250313e-16 * sigma_max
```

so a singular value is treated as zero when it is below the double precision resolution of the largest one. This is the same rule `SVD.rank` uses; `SVD.rankWith` and `SVD.pseudoInverseWith` expose the cutoff when a different scaling is wanted.

`nullSpace` builds its basis from the right singular vectors whose singular value falls below `count * EPSILON * sigma_max`, and returns a matrix with zero columns when the input has full column rank. The basis is orthonormal, so the columns can be used directly as a subspace frame.

## Errors

| Situation | Result |
|---|---|
| Null argument | `NullPointerException` |
| Size or shape mismatch | `ArgumentException` |
| Non square matrix where a square one is required (`solveMany`, `inverse`, `determinant`, `logDeterminant`) | `ArgumentException` |
| Singular matrix in `solve`, `solveMany`, `inverse` | `ArithmeticException` from the underlying factorisation |

A square `solve` never silently regularises a singular system. When the input may be rank deficient, use `pseudoInverse` or `minimumNorm`, which are defined for every shape and rank.

## Example

```cbg
Matrix a = Matrix.fromRows(Array.Array(
    Array.Array(4.0, 1.0),
    Array.Array(1.0, 3.0)));
Vector b = Vector.of(Array.Array(1.0, 2.0));

Vector x = Solver.solve(a, b);
IO.printf("residual=%f\n", Solver.residual(a, x, b));
IO.printf("det=%f logdet=%f cond=%f rank=%d\n",
          Solver.determinant(a), Solver.logDeterminant(a),
          Solver.condition(a), Solver.rank(a));

Matrix nullSpace = Solver.nullSpace(a);
IO.printf("nullity=%d\n", nullSpace.columns());

Matrix least = Solver.pseudoInverse(a);
IO.printLine(least.toString());
```

Fitting a line through scattered points uses the overdetermined path:

```cbg
Matrix design = Matrix.fromRows(Array.Array(
    Array.Array(1.0, 1.0),
    Array.Array(1.0, 2.0),
    Array.Array(1.0, 3.0),
    Array.Array(1.0, 4.0)));
Vector observed = Vector.of(Array.Array(1.0, 2.0, 4.0, 5.0));
Vector fitted = Solver.leastSquares(design, observed);
IO.printf("intercept=%f slope=%f\n", fitted.get(0), fitted.get(1));
```
