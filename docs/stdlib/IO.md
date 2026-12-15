# `cbg/IO.cbg`

Import with `import "IO";`.

## Public API

| Signature | Description |
|---|---|
| `putChar(int c)` | Write one character; returns status |
| `getChar()` | Read one character |
| `printLine(String s)` | Print a string followed by a newline; returns status |
| `getLine()` | Read a line as `String` |
| `printf(String format, ...)` | Formatted output; returns status |
| `scanf(String format, ...)` | Formatted input; returns number of assignments |
| `strPrintf(String format, ...)` | Format into a `String` |
| `strScanf(String text, String format, ...)` | Scan from a string |
| `formatToString(String format, Array args)` | Format an array of boxed arguments |

## Examples

```cbg
IO.printLine("hello");
IO.printf("value=%d\n", 42);
String message = IO.strPrintf("value=%d", 42);
```

The module implements format parsing and numeric formatting in Cabbagelang code. The supported conversions and flags are defined by the parser in `IO.cbg`; arguments must match their conversion specifiers. Formatted input writes through `Refer` arguments.
