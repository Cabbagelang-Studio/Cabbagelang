# `cbg/Math.cbg`

Import with `import "Math";`.

All public methods are static.

## Functions

| Signature | Description |
|---|---|
| `abs(double x)` | Absolute value |
| `min(double a, double b)` | Minimum |
| `max(double a, double b)` | Maximum |
| `clamp(double x, double minV, double maxV)` | Clamp to interval |
| `sgn(double x)` | Sign |
| `gcd(long x, long y)` | Greatest common divisor |
| `trunc(double x)` | Truncate toward zero |
| `floor(double x)` | Floor |
| `ceil(double x)` | Ceiling |
| `round(double x)` | Round |
| `sqrt(double x)` | Square root |
| `cbrt(double x)` | Cube root |
| `pow(double x, double y)` | Power |
| `exp(double x)`, `expm1(double x)` | Exponential functions |
| `log(double x)`, `log10(double x)`, `log2(double x)`, `log1p(double x)` | Logarithms |
| `sin`, `cos`, `tan` | Trigonometric functions |
| `asin`, `acos`, `atan`, `atan2` | Inverse trigonometric functions |
| `sinh`, `cosh`, `tanh` | Hyperbolic functions |
| `toDegrees(double x)` | Radians to degrees |
| `toRadians(double x)` | Degrees to radians |

The trigonometric functions take/return radians. Floating-point edge cases follow the algorithms implemented in this source file.

## Example

```cbg
double area = Math.Pi * Math.pow(3.0, 2.0);
double root = Math.sqrt(area);
```
