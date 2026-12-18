# `cbg/Algorithms/String/ACAM.cbg`

Import with `import "Algorithms/String/ACAM";`. Package: `cbg_algorithms_string`.

Aho-Corasick automaton over the letters `a` to `z`. Patterns are registered first, `build()` finishes the failure links, then one pass over a text reports every pattern occurrence, overlapping and nested ones included.

## API

| Signature | Description |
|---|---|
| `__init__()` | Create an automaton with no patterns |
| `add(String pattern)` | Register a pattern; returns its identifier, `0` for the first one |
| `build()` | Compute the failure links; call once between `add` and matching |
| `counts(String text)` | Occurrences per pattern, indexed by identifier |
| `count(String text)` | Total occurrences of all patterns |
| `contains(String text)` | Whether any registered pattern occurs |
| `patternAt(int identifier)` | The pattern behind an identifier |
| `size()` | Number of registered patterns |
| `nodes()` | Number of automaton states |

```cbg
import "Algorithms/String/ACAM";
import "IO";

ACAM machine = new ACAM();
machine.add("aba");
machine.add("ba");
machine.build();
Array counts = machine.counts("ababa");
IO.printf("%d %d %d\n", machine.count("ababa"), (int)counts[0], (int)counts[1]);
// 4 2 2
```

## Errors

Only the letters `a` to `z` are accepted; any other character raises `ArgumentException`, as does an empty pattern and a null pattern raises `NullPointerException`. Adding a pattern after `build()` raises `SystemException`, and so does matching before `build()`. `patternAt` with an unknown identifier raises `RangeException`.
