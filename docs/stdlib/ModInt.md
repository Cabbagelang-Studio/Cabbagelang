# `cbg/Algorithms/ModInt.cbg`

Import with `import "Algorithms/ModInt";`.

## Construction

- `__init__(long value = 0l, long modulus = 1000000007l)`
- `static ModInt of(long value, long modulus = 1000000007l)`

## API

| Signature | Description |
|---|---|
| `value()` | Normalized residue |
| `modulus()` | Modulus |
| `add(ModInt other)` | Addition |
| `subtract(ModInt other)` | Subtraction |
| `multiply(ModInt other)` | Multiplication |
| `negate()` | Additive inverse |
| `pow(long exponent)` | Modular exponentiation |
| `inverse()` | Multiplicative inverse |
| `compareTo(ModInt other)` | Compare residues |
| `toString()` | Decimal representation |

The implementation also overloads arithmetic and comparison operators. Modulus mismatch, invalid modulus, negative exponent, and non-invertible values are rejected with `ArgumentException`. The source constrains modulus to keep multiplication within signed 64-bit range.
