# `cbg/Algorithms/String/SA.cbg`

Import with `import "Algorithms/String/SA";`. Package: `cbg_algorithms_string`.

Suffix array plus the Kasai longest common prefix array. The suffixes are ordered by doubling over rank pairs combined with counting sort, which runs in `O(n log n)` regardless of the alphabet.

## API

| Signature | Description |
|---|---|
| `__init__(String text)` | Build the suffix array and the LCP array |
| `size()` | Length of the text |
| `source()` | The text |
| `suffixes()` | Copy of the suffix array: rank to start position |
| `ranks()` | Copy of the inverse array: start position to rank |
| `lcp()` | Copy of the LCP array: `lcp[k]` is the shared prefix of suffixes `k - 1` and `k`, `lcp[0]` is zero |
| `at(int place)` | Start position of the suffix with this rank |
| `rankOf(int position)` | Rank of the suffix starting at this position |
| `lcpAt(int place)` | One LCP entry |
| `find(String pattern)` | Start index of the leftmost occurrence, or `-1` |
| `findAll(String pattern)` | Every start index in ascending order, overlapping matches included |
| `contains(String pattern)` | Whether the pattern occurs |
| `distinctSubstrings()` | Number of distinct substrings, as a `long` |
| `longestRepeatedLength()` | Length of the longest substring occurring at least twice, zero when none does |
| `longestRepeatedSubstring()` | That substring, first one by rank when several tie |
| `longestCommonPrefix(int first, int second)` | Length of the shared prefix of the suffixes starting at two positions |

```cbg
import "Algorithms/String/SA";
import "IO";

SA table = new SA("cabbage");
IO.printf("%d %ld %d\n", table.find("bb"), table.distinctSubstrings(), table.longestCommonPrefix(1, 4));
// 2 26 1
```

Any byte values are accepted, the text is not restricted to lowercase letters.

## Errors

A null text raises `NullPointerException`, and an empty pattern passed to `find`, `findAll`, or `contains` raises `ArgumentException`. `at`, `rankOf`, `lcpAt`, and `longestCommonPrefix` raise `RangeException` for positions outside the text.
