# NullPointerException

`NullPointerException` is a built-in subclass of [`Exception`](Exception.md).

## Construction

```cbg
throw new NullPointerException("description");
```

The constructor accepts one `String message` argument. The inherited `what()` method returns that message as a `String`.

## API

| Member | Return | Description |
|---|---:|---|
| `what()` | `String` | Return the exception message |

The compiler/runtime raises this exception type for the corresponding checked failure. User code can also construct and throw it explicitly.
