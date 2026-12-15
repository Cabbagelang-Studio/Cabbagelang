# String

`String` is the built-in string class. String literals produce `String` values.

## Public API

| Member | Return | Description |
|---|---:|---|
| `length()` | `int` | String length |
| `size()` | `int` | String length |
| `operator[](int)` | `char` | Checked character access |
| `operator=(String)` | `String` | String assignment |
| `operator+=(String)` | `String` | Append another string |
| `operator+=(char)` | `String` | Append a character |
| `operator+(String)` | `String` | Concatenate strings |
| `fromCString(long)` | `String` | Create a string from a C string address |
| comparison operators | `bool` | Compare strings |

## Example

```cbg
String greeting = "Hello";
greeting += ", ";
greeting += "world!";
char first = greeting[0];
```

`fromCString` accepts a native C-string address and therefore belongs to the unsafe/interop boundary. Index access is checked.
