# `cbg/Algorithms/String/ZFunction.cbg`

Import with `import "Algorithms/String/ZFunction";`. Package: `cbg_algorithms_string`.

Z function of a text: `z[i]` is the length of the longest common prefix of the text and the suffix starting at `i`. By convention `z[0]` is zero. The table is built in linear time, and a pattern search joins pattern and text with a separator and reuses the same routine.

## API

| Signature | Description |
|---|---|
| `__init__(String text)` | Compute the Z table of the text |
| `size()` | Length of the text |
| `at(int index)` | One Z entry |
| `values()` | Copy of the whole table |
| `longestBorder()` | Length of the longest proper prefix that is also a suffix |
| `period()` | Smallest shift that leaves the text unchanged |
| `isPeriodic()` | Whether `period()` divides `size()`, that is the text is a whole number of repeats of its smallest period |
| `find(String pattern)` | Start index of the leftmost occurrence, or `-1` |
| `countOf(String pattern)` | Number of occurrences, equal to `matches(pattern).size()` |
| `matches(String pattern)` | Every start index in ascending order, overlapping matches included |
| `ZFunction.search(String pattern, String text)` | Static: one shot search returning the start indices |
| `ZFunction.table(String text)` | Static: Z table of a text |
| `ZFunction.compute(Array codes)` | Static: Z table of an `Array` of character codes |

```cbg
import "Algorithms/String/ZFunction";
import "IO";

ZFunction scan = new ZFunction("abcabcab");
IO.printf("%d %d %d\n", scan.period(), scan.find("cab"), scan.countOf("cab"));
// 3 2 2
```

Any byte values are accepted, the text is not restricted to lowercase letters.

## Errors

A null text raises `NullPointerException`, and `at` raises `RangeException` for an index outside the text. `find`, `countOf`, and `matches` raise `NullPointerException` for a null pattern and `ArgumentException` for an empty one.
