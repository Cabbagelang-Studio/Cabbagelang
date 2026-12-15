# `cbg/Random.cbg`

Import with `import "Random";`.

The generator is MT19937-based and stores 624 32-bit words plus a draw index. It is deterministic after explicit seeding.

## State

- `seed(long value)`: initialize from a deterministic seed.
- `seedRandom()`: seed using time/process entropy sources.
- `getState()`: return an `Array` containing 625 values (draw index followed by state words).
- `setState(Array state)`: restore a saved state; requires exactly 625 values.

## Sampling

| Signature | Description |
|---|---|
| `random()` | Uniform floating-point value in `[0, 1)` |
| `getrandbits(int bits)` | Random nonnegative bits; width must be 0–63 |
| `randbelow(long bound)` | Integer in `[0, bound)` |
| `randrange(int stop)` | Integer in `[0, stop)` |
| `randrangeBetween(int start, int stop)` | Integer in `[start, stop)` |
| `randrangeStep(int start, int stop, int step)` | Integer from stepped half-open range |
| `randint(int a, int b)` | Integer in inclusive `[a, b]` |
| `choice(Array sequence)` | One randomly selected element |
| `sample(Array population, int k)` | Sample without replacement |
| `shuffled(Array sequence)` | Shuffled copy |
| `randHex(int digits)` | Random hexadecimal text |
| `uniform(double a, double b)` | Uniform real sample |
| `triangular(double low, double high, double mode = sentinel)` | Triangular distribution |
| `normalvariate(double mu, double sigma)` | Normal distribution |
| `gauss(double mu, double sigma)` | Gaussian distribution |
| `lognormvariate(double mu, double sigma)` | Log-normal distribution |
| `expovariate(double lambd)` | Exponential distribution |
| `paretovariate(double alpha)` | Pareto distribution |
| `weibullvariate(double alpha, double beta)` | Weibull distribution |
| `gammavariate(double alpha, double beta)` | Gamma distribution |
| `betavariate(double alpha, double beta)` | Beta distribution |

## Errors

Invalid bounds, range steps, bit widths, and malformed saved state raise `ArgumentException` or `RangeException`. `choice` on an empty array raises `RangeException`.

This generator is not a cryptographic random-number generator.
