# `cbg/Algorithms/String/Trie.cbg`

Import with `import "Algorithms/String/Trie";`. Package: `cbg_algorithms_string`.

Prefix tree over the letters `a` to `z`. Each node keeps a child link per letter, a duplicate counter for words ending there, and a counter of how many inserted words pass through it.

## API

| Signature | Description |
|---|---|
| `__init__()` | Create an empty tree |
| `insert(String word)` | Add one copy of `word` |
| `contains(String word)` | Whether `word` was inserted at least once |
| `startsWith(String prefix)` | Whether any inserted word begins with `prefix` |
| `countOf(String word)` | How many times `word` was inserted |
| `prefixCount(String prefix)` | How many insertions begin with `prefix` |
| `erase(String word)` | Remove one copy of `word`; returns whether a copy was removed |
| `longestPrefix(String text)` | Length of the longest inserted word that is a prefix of `text`, zero when none is |
| `words()` | All inserted words in alphabet order, duplicates separate |
| `wordsWithPrefix(String prefix)` | The same enumeration restricted to one prefix |
| `size()` | Number of insertions, duplicates counted |
| `nodes()` | Number of nodes, the root included |
| `clear()` | Empty the tree |

```cbg
import "Algorithms/String/Trie";
import "IO";

Trie tree = new Trie();
tree.insert("cabbage");
tree.insert("cab");
IO.printf("%d %d %d\n", tree.countOf("cab"), tree.prefixCount("ca"), tree.longestPrefix("cabbages"));
// 1 2 7
```

## Errors

Only the letters `a` to `z` are accepted; any other character raises `ArgumentException`. A null word, prefix, or text raises `NullPointerException`.
