# `cbg/Algorithms/String/Manacher.cbg`

Import with `import "Algorithms/String/Manacher";`. Package: `cbg_algorithms_string`.

One linear scan records the radius of every odd and every even palindrome, so any palindrome question about the text is answered by a lookup afterwards.

## API

| Signature | Description |
|---|---|
| `__init__(String text)` | Scan the text and fill both radius arrays |
| `size()` | Length of the text |
| `oddRadii()` | Copy of the odd radii: `odd[i] * 2 - 1` is the longest odd palindrome centred on character `i` |
| `evenRadii()` | Copy of the even radii: `even[i] * 2` is the longest even palindrome centred on the gap in front of character `i` |
| `oddAt(int center)` | One odd radius |
| `evenAt(int center)` | One even radius |
| `longestLength()` | Length of the longest palindromic substring |
| `longestPalindrome()` | The longest palindromic substring itself, the leftmost one when several tie |
| `count()` | Number of palindromic substrings, counted with multiplicity, as a `long` |
| `isPalindrome(int left, int right)` | Whether `text[left..right]` is a palindrome, both ends inclusive |

```cbg
import "Algorithms/String/Manacher";
import "IO";

Manacher scan = new Manacher("abacaba");
IO.printf("%d %s %ld\n", scan.longestLength(), scan.longestPalindrome(), scan.count());
// 7 abacaba 12
```

## Errors

A null text raises `NullPointerException`. `oddAt`, `evenAt`, and `isPalindrome` raise `RangeException` when an index or range falls outside the text.
