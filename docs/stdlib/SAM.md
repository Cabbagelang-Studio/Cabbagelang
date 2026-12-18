# `cbg/Algorithms/String/SAM.cbg`

Import with `import "Algorithms/String/SAM";`. Package: `cbg_algorithms_string`.

Suffix automaton over the letters `a` to `z`. One pass over the text builds every state; end position counts are then pushed backwards along the suffix links, so occurrence queries are a single walk through the automaton.

## API

| Signature | Description |
|---|---|
| `__init__(String text)` | Build the automaton of the text |
| `size()` | Number of states |
| `distinctSubstrings()` | Number of distinct substrings, as a `long` |
| `contains(String pattern)` | Whether the pattern is a substring |
| `occurrences(String pattern)` | How many times the pattern occurs, overlapping occurrences included |
| `longestCommonSubstring(String other)` | Length of the longest substring shared with another text |
| `longestRepeatedLength()` | Length of the longest substring occurring at least twice |

```cbg
import "Algorithms/String/SAM";
import "IO";

SAM machine = new SAM("ababa");
IO.printf("%ld %d %d\n", machine.distinctSubstrings(), machine.occurrences("aba"), machine.longestRepeatedLength());
// 9 2 3
```

## Errors

Only the letters `a` to `z` are accepted; any other character raises `ArgumentException`. A null text raises `NullPointerException`, and so does a null argument to the pattern queries.
