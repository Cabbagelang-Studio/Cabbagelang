# `cbg/Algorithms/BigInt.cbg`

Import with `import "Algorithms/BigInt";`. The source package is `cbg_algorithms_bigint`.

`BigInt` represents arbitrary-precision signed integers.

## API

- `of(...)`: construct from an integer value.
- `parse(String)`: parse a decimal integer.
- `add(BigInt)`: addition.
- `subtract(BigInt)`: subtraction.
- `multiply(BigInt)`: multiplication.
- `negate()`: additive inverse.
- `compareTo(BigInt)`: compare, returning a negative, zero, or positive result.
- `toString()`: decimal representation.

## Example

```cbg
BigInt a = BigInt.parse("12345678901234567890");
BigInt b = BigInt.of(10);
BigInt product = a.multiply(b);
IO.printLine(product.toString());
```

The exact supported textual syntax is defined by `parse`; this reference documents decimal input as used by the library.
