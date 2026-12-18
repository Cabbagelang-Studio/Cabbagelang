# `cbg/Algorithms/String.cbg`

Import with `import "Algorithms/String";`. Package: `cbg_algorithms_string`.

This file is the umbrella of the string algorithms: it imports every module below and defines nothing else, so one import brings the whole toolkit into scope and still allows importing a single module when only one part is needed.

| Source file | Package | Contents | Reference |
|---|---|---|---|
| `Algorithms/String/KMP.cbg` | `cbg_algorithms_string` | Prefix function, substring search, periods | [KMP.md](KMP.md) |
| `Algorithms/String/Manacher.cbg` | `cbg_algorithms_string` | Palindromic radii, longest palindrome, palindrome counting | [Manacher.md](Manacher.md) |
| `Algorithms/String/Trie.cbg` | `cbg_algorithms_string` | Prefix tree with counts and word enumeration | [Trie.md](Trie.md) |
| `Algorithms/String/ACAM.cbg` | `cbg_algorithms_string` | Aho-Corasick multi pattern matching | [ACAM.md](ACAM.md) |
| `Algorithms/String/SA.cbg` | `cbg_algorithms_string` | Suffix array, Kasai LCP, distinct and repeated substrings | [SA.md](SA.md) |
| `Algorithms/String/SAM.cbg` | `cbg_algorithms_string` | Suffix automaton with occurrence counts | [SAM.md](SAM.md) |
| `Algorithms/String/ZFunction.cbg` | `cbg_algorithms_string` | Z table, borders, periods, pattern search | [ZFunction.md](ZFunction.md) |

## Quick start

```cbg
import "Algorithms/String";
import "IO";

KMP matcher = new KMP("aba");
IO.printf("%d %d\n", matcher.find("xxababa"), matcher.countOf("ababa"));

SA table = new SA("cabbage");
IO.printf("%d %ld\n", table.find("bb"), table.distinctSubstrings());

SAM machine = new SAM("ababa");
IO.printf("%d %d\n", machine.occurrences("aba"), machine.longestRepeatedLength());

Manacher scan = new Manacher("abacaba");
IO.printLine(scan.longestPalindrome());
```

`Trie` and `ACAM` report `ArgumentException` for anything but the letters `a` to `z`, and so does `SAM` for its text and its patterns. `KMP`, `Manacher`, `SA`, and `ZFunction` compare raw characters and accept any byte values.
