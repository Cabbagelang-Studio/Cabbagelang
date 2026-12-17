# `cbg/Math/LinearAlgebra/Complex.cbg`

Import with `import "Math/LinearAlgebra/Complex";`. Package: `cbg_linalg`.

A double precision complex number. `Complex` is the scalar type the spectral routines report eigenvalues and eigenvectors with; matrices themselves hold `double`, so it is not a matrix element type.

## Constructors

| Signature | Description |
|---|---|
| `of(double real, double imaginary)` | Both parts given |
| `fromReal(double value)` | Real value, zero imaginary part |
| `zero()` / `one()` | `0` and `1` |
| `imaginaryUnit()` | `i` |

## Parts

| Signature | Description |
|---|---|
| `real()` / `imaginary()` | The two parts |
| `isReal()` | Imaginary part is `0.0` |
| `magnitude()` | Modulus `sqrt(re² + im²)` |
| `squaredMagnitude()` | `re² + im²`, cheaper when the modulus itself is not needed |
| `argument()` | Phase in radians, `atan2(im, re)` |
| `conjugate()` | `re - im i` |

## Arithmetic

| Signature | Description |
|---|---|
| `add` / `subtract` | Sum and difference |
| `multiply` / `divide` | Product and quotient, by the standard formulas |
| `scale(double factor)` / `negate()` | Scalar multiply, sign flip |
| `reciprocal()` | `1 / z`, implemented as `one().divide(z)` |
| `squareRoot()` | Principal square root: non-negative real part, imaginary part carrying the sign of the input |
| `power(int exponent)` | Integer power by repeated multiplication; a negative exponent goes through the reciprocal |
| `equals(Complex other, double tolerance)` | Modulus of the difference within `tolerance` |

`divide` and `reciprocal` do not special-case zero: dividing by zero follows IEEE arithmetic and yields infinities or NaN rather than raising.

`power` is the only complex power: there is no general `z^w`, since the library has no complex logarithm. `squareRoot` uses the half-angle form, which keeps the result on the principal branch.

## Operators

| Operator | Meaning |
|---|---|
| `a + b`, `a - b` | Sum and difference |
| `a * b`, `a / b` | Product and quotient |
| `a == b`, `a != b` | Exact comparison of both parts |

There is no unary minus; use `negate()`. `==` compares bit patterns, so use `equals(other, tolerance)` on computed values.

## Example

```cbg
Complex z = Complex.of(1.0, 2.0);
Complex w = z.multiply(z.conjugate());
IO.printf("|z|=%f arg=%f\n", z.magnitude(), z.argument());
IO.printLine(w.toString());
IO.printLine(z.power(2).toString());
```

`toString` prints both parts with four decimals, in the form `1.0000 + 2.0000i`; a negative imaginary part keeps its sign, as in `1.0000 - 2.0000i`. A purely real value prints without the imaginary term: `Complex.fromReal(1.0).toString()` is `1.0000`.
