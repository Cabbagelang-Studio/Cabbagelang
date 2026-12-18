# `cbg/Algorithms/String/KMP.cbg`

Import with `import "Algorithms/String/KMP";`. Package: `cbg_algorithms_string`.

The prefix function of the pattern is built once in the constructor; every later match against a text runs in linear time and reports overlapping occurrences.

## API

| Signature | Description |
|---|---|
| `__init__(String pattern)` | Build the prefix function of `pattern` |
| `size()` | Length of the pattern |
| `text()` | The pattern itself |
| `borders()` | Prefix function: `borders()[i]` is the length of the longest proper border of `pattern[0..i]` |
| `borderAt(int index)` | One entry of the prefix function |
| `find(String text, int from = 0)` | Start index of the first occurrence at or after `from`, or `-1` |
| `findAll(String text)` | Every start index in ascending order, overlapping matches included |
| `countOf(String text)` | Number of occurrences, equal to `findAll(text).size()` |
| `period()` | Smallest shift that maps the pattern onto itself, `size() - borders()[size() - 1]` |
| `isPeriodic()` | Whether `period()` divides `size()`, that is the pattern is a whole number of repeats of its smallest period |
| `KMP.prefixFunction(String text)` | Static: prefix function of an arbitrary text |

```cbg
import "Algorithms/String/KMP";
import "IO";

KMP matcher = new KMP("aba");
IO.printf("%d %d %d\n", matcher.find("xxababa"), matcher.countOf("ababa"), matcher.period());
// 2 2 2
```

## Errors

A null pattern raises `NullPointerException`, an empty pattern raises `ArgumentException`. `borderAt` with an index outside the pattern raises `RangeException`; `find` raises `RangeException` when `from` is outside `[0, text.length()]`, and both `find` and `findAll` raise `NullPointerException` for a null text.
