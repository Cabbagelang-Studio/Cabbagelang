# Language Reference

This page follows the language tour and feature contract documented in the supplied repository README, cross-checked against the parser, code generator, built-in implementations, and `test/*.cbg`.

## Program structure, packages, and imports

Every source file begins with a package declaration. `import` loads a source file by path; omit the `.cbg` suffix. Lookup is relative to the importing file, then the executable directory, then its `cbg/` directory.

```cbg
package myapp;

import "IO";
import "Math";
import "Algorithms/Graph";
```

The entry point is a static `main` method in a class named `Main`. It accepts no parameters and returns `void` or `int`.

## Types, declarations, and literals

Built-in types: `bool`, `byte`, `char`, `short`, `int`, `long`, `float`, `double`, `String`, and user-defined classes.

```cbg
int count = 0;
long big = 1234567890123l;
double ratio = 2.5;
char letter = 'c';
bool ready = true;
String name = "cabbage";
const int limit = 8;
volatile int ticks = 0;
```

Literals include decimal and hexadecimal integers (`0xFF`), `l`-suffixed long integers, floating-point numbers, character and string literals, `true`, `false`, and `null`. Numeric casts use C-style syntax. Narrowing conversions keep the low bits; `(byte)255` yields `-1`.

Default field initialization: numeric values are zero, `String` values are empty strings, and other references are `null`.

## Expressions and operators

Precedence follows C conventions. Supported operators include arithmetic, comparison, logical (`&&`, `||`, `!`, plus `and`, `or`, `not` spellings), bitwise, shifts, ternary `?:`, assignment and compound assignment, `++`/`--`, and subscript `[]`.

Operator overloading supports arithmetic, comparison, bitwise, shift, subscript, assignment, compound assignment, and unary `+`/`-`. Overloads are instance methods and cannot be `static`.

## Statements and control flow

Supported statements include blocks, empty statements, declarations, expressions, `if`/`else`, `while`, `do while`, `for`, `foreach`, `switch`, `break`, `continue`, `return`, `throw`, `try`/`catch`/`finally`, and `goto`/`label`.

`switch` requires an integer selector and integer constant case labels. A bare semicolon is a valid empty statement.

`foreach` works with classes declaring `int size()` and `Generic __iterator_at(int)`. `String` iterates over characters; `Array` and standard containers iterate over contents; `Map` iterates over keys.

## Classes, inheritance, and access control

```cbg
class Animal() {
    protected String name;

    void __init__(String name) {
        self.name = name;
    }

    String speak() {
        return self.name + " makes a sound";
    }
}

class Dog(Animal) {
    void __init__(String name) {
        super.__init__(name);
    }
}
```

- `new Dog("Rex")` allocates an object and calls `__init__`.
- `self` refers to the current object; `super` refers to the direct base class.
- Multiple inheritance is written `class Both(Left, Right)`.
- Access: `public` (default), `protected`, `private`, `shared` (package-visible).
- Static members are accessed through the class name.
- Method resolution uses the expression's static type; there is no virtual dispatch.
- Class values have reference semantics: assignment aliases the same object unless `operator=` is overloaded.
- `__del__` must have no parameters, return `void`, and cannot be static.

## Functions and parameters

Functions may use `static` and `inline`. Default arguments must be constant expressions. A variadic `...` parameter can only be last; read the extra arguments in the function body with `System.args()`.

```cbg
static String wrap(String text, char open = '[', char close = ']') {
    String answer = "";
    answer += open;
    answer += text;
    answer += close;
    return answer;
}
```

## Exceptions

`throw` accepts only `Exception` or a subclass. Built-in subclasses are `NullPointerException`, `TypeException`, `RangeException`, `ArgumentException`, `SystemException`, and `ArithmeticException`. `finally` runs on normal completion, `return`, and exception propagation.

## Boxing, references, and function objects

`Generic` boxes values and requires explicit conversion when unboxing. `Refer` is a writable reference to a variable, field, or array element. `Function` is a first-class callable; `invokeInto` writes its result into a `Refer`.

`Array` and `String` have value semantics. `Array` stores `Generic` elements and can mix value types.

## User-defined casts and forward declarations

Define conversion from `Source` to `Target` with `cast Target : Source`; the input is named `source` inside the body.

```cbg
cast Temperature : int {
    Temperature result = new Temperature();
    result.degrees = source;
    return result;
}
```

`quote Name;` forward-declares a class that is defined later. A quoted class that is never defined is an error.

## C interop

`Unsafe.syscall_C` calls a linked C function. Supply the function name followed by alternating type descriptors and values. The return carrier is `long`.

```cbg
long absolute = Unsafe.syscall_C("abs", Types.int, -5);
long space = Unsafe.syscall_C("malloc", Types.size, 64l);
```

`Types` provides C ABI descriptors, including `int`, `short`, `long`, floating-point types, pointer, struct, C `long`, `size`, and variadic descriptors. ABI details are platform-dependent.

## Memory management and runtime checks

The runtime uses a generational, non-moving mark-sweep collector with write barriers and SATB. Allocation is automatic; ordinary language code does not call `free`.

Runtime checks raise catchable exceptions for out-of-range access, null access, integer division/modulo by zero, signed division overflow, invalid shift counts, and mismatched `Generic`/`Refer` unboxing. `Unsafe` deliberately bypasses some of these protections.

## Comments and class declarations

Both `//` and `/* ... */` comments are supported. Class declarations may be marked `public` or `private`. `const`, `volatile`, and `inline` are language keywords.

## Known limitations

- There is no separate intermediate-representation layer; the AST is lowered directly to LLVM IR.
- Methods are not virtually dispatched; method selection is compile-time/static-type based.
- `Generic` boxing provides heterogeneous containers, not compile-time parametric generics.
- Ordered containers compare keys numerically; use unordered containers for nonnumeric keys such as strings.
