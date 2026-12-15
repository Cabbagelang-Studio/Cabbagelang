# Refer

`Refer` is a built-in reference to an existing storage slot. It is used for output parameters and low-level interop.

## Public API

| Member | Return | Description |
|---|---:|---|
| `typeId()` | `long` | Runtime type identifier of the referenced slot |
| `slotSize()` | `long` | Storage size in bytes |

A `Refer` can be constructed from supported lvalues, including variables and indexed/member storage. Cast a `Refer` to the target type to read or write the referred value.

```cbg
int number = 5;
Refer ref = number;
(int)ref = 12;
```

The referent must remain alive while the reference is used. A type mismatch when reading/writing is a runtime type error.
