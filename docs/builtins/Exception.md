# Exception

`Exception` is the root of the built-in exception hierarchy.

## Construction

`Exception.__init__(String message)` initializes the exception message.

## Public API

| Member | Return | Description |
|---|---:|---|
| `what()` | `String` | Return the exception message |

## Built-in subclasses

- [NullPointerException](NullPointerException.md)
- [TypeException](TypeException.md)
- [RangeException](RangeException.md)
- [ArgumentException](ArgumentException.md)
- [SystemException](SystemException.md)
- [ArithmeticException](ArithmeticException.md)

Each subclass inherits `what()` and has a constructor accepting a `String message`.

## Example

```cbg
try {
    throw new Exception("something went wrong");
} catch (Exception error) {
    IO.printLine(error.what());
}
```
