# Cabbagelang

> A statically typed, object-oriented language that compiles to native code.

Cabbagelang (Cbg for short) uses `.cbg` source files and ships a compiler named `cabbage`.

The compiler is written in C++17. A hand-written lexer and recursive-descent parser produce an AST, which is lowered directly to LLVM IR; LLVM emits the object file, and the result is linked into a static executable by LLD on Linux or the MinGW-w64 gcc driver on Windows. The runtime (`libcabbagelang_gc.a`, C11) provides a generational garbage collector and a thin C interop layer.

## Features

- **Static typing**: `bool`, `byte`, `char`, `short`, `int`, `long`, `float`, `double`, `String`, and user classes; type errors are caught at compile time.
- **Object-oriented**: classes, single and multiple inheritance, `public` / `protected` / `private` / `shared` (package-private), static members, the `__init__` constructor, and the `__del__` destructor.
- **Operator overloading**: arithmetic, comparison, bitwise, shift, assignment, compound assignment, subscript, and unary operators.
- **Functions**: default arguments, variadic parameters (`...`), `inline`; variadic arguments are read inside the function body with `System.args()`.
- **Object model**: `Generic` boxing, writable `Refer` references, first-class `Function` objects, and `Iterator`.
- **Conversions**: built-in numeric casts plus user-defined `cast Target : Source` functions.
- **Exceptions**: `try` / `catch` / `finally` / `throw`, with a complete built-in exception hierarchy.
- **Control flow**: `if`, `while`, `do while`, `for`, `foreach`, `switch`, `break`, `continue`, and `goto` / `label`.
- **Packages and imports**: `package` declares a namespace, and `import "module"` imports source files by path.
- **C interop**: `Unsafe.syscall_C("function", Types.int, argument)` calls libc or any linked C function directly.
- **Automatic memory management**: a generational, non-moving mark-sweep GC with write barriers and SATB; allocation is automatic and user code never calls `free`.
- **Runtime-checked semantics**: out-of-range indices, null access, division by zero, invalid shifts, and mismatched unboxing raise catchable exceptions instead of corrupting memory; `Unsafe` is the explicit opt-out.
- **Built for algorithms**: `Generic` arrays, iterator ranges with `foreach`, first-class comparators, and a standard library with containers, sorting, big integers, DSU, graphs, modular arithmetic, and sparse tables.
- **Static linking**: generated executables embed the runtime and libc, so they have no external dependencies at run time.

## Runtime and Algorithms

### Garbage Collection

- **Generational and non-moving**: young and old generations are managed separately, and young objects are promoted after surviving two minor collections (promotion age 2 by default). The collector never relocates live objects, so addresses stay stable. Default thresholds are a 4 MiB young generation and a 16 MiB minimum old-generation trigger.
- **Write barrier + SATB**: mutator stores into old objects are recorded, so a major collection marks from a consistent snapshot. Setting `CABBAGELANG_GC_BARRIER=conservative` falls back to scanning the whole old generation instead of relying on the remembered set, which is useful when debugging the collector.
- **Precise heap tracing**: the compiler emits a type descriptor for every class — either a pointer-offset map or a custom trace function — so the collector follows exactly the fields that hold references. Thread stacks and registers are scanned conservatively as roots, together with explicit shadow-stack roots and registered globals.
- **Dedicated GC thread**: one runtime thread coordinates collections. Major collections mark stop-the-world, then sweep incrementally; mutator threads register with the runtime and park at safepoints.
- **Tracing, so cycles are reclaimed**: unreachable object cycles are collected, not leaked the way reference counting would leak them. Set `CABBAGELANG_GC_TRACE=1` to print collection timings and heap sizes.

The collector lives in `libcabbagelang_gc.a` and is statically linked into every program; there is no external GC dependency.

### Runtime-Checked Semantics

Safety checks are compiled into the generated code and raise the same exception types user code can catch:

| Operation | Exception |
| --- | --- |
| `values[i]` outside an `Array`, `String`, or library container | `RangeException` |
| Field, element, or character access through a `null` reference | `NullPointerException` |
| Integer `/` or `%` by zero; `MIN / -1` overflow; shift count outside the type's width | `ArithmeticException` |
| Reading a `Generic` box or a `Refer` as the wrong type | `TypeException` |

Because these are ordinary throws rather than signals or segmentation faults, they participate in `try` / `catch` / `finally` like any other exception. Repetitive machinery is provided as runtime support rather than open-coded at every use site: string concatenation and formatting, array growth, iterator stepping, the exception hierarchy, and the libffi call bridge. `Unsafe` (`syscall_C`, `addressOf`, `objectAddress`) deliberately bypasses these checks.

### Built for Algorithms

`Array` stores `Generic` elements, so one container type serves every value type, and the iterator protocol powers both `foreach` and explicit `Iterator` loops. `Algorithms.sort` sorts a range through its iterators with a heapsort and accepts an optional comparator; a comparator receives two `double` values and returns non-zero when the first should come first:

```cbg
import "IO";
import "Algorithms";
import "Algorithms/DSU";

class Main() {
    static int descending(double left, double right) {
        return left > right;
    }

    static void main() {
        Array scores = Array.Array(72, 95, 88);
        Function comparator = Main.descending;
        Algorithms.sort(scores.begin(), scores.end(), comparator);
        foreach (int score : scores) IO.printf("%d ", score);   // 95 88 72

        DSU groups = new DSU(4);
        groups.unite(0, 1);
        groups.unite(1, 2);
        IO.printf("%d %d\n", groups.sets(), groups.sizeOf(0));   // 2 3
    }
}
```

Beyond arrays, the standard library ships ordered and unordered sets and maps, `Deque`, `Stack`, `Queue`, `PriorityQueue`, `BitSet`, arbitrary-precision `BigInt`, `DSU`, `Graph` with shortest paths, spanning trees, topological order and components, `ModInt`, and `SparseTable` — enough for most contest-style algorithm work without reaching for C.

## Setup

### Requirements

- CMake ≥ 3.10
- A C++17 compiler (MSVC 2022, clang, or gcc)
- LLVM and LLD development packages (`find_package(LLVM CONFIG)`, `find_package(LLD CONFIG)`; the development environment uses LLVM 20.1.2)
- libffi development files (`ffi.h` and `libffi`)
- On Windows: MinGW-w64 (for `bin/gcc.exe`, used to build the runtime and link generated programs) and Visual Studio 2022

On Debian or Ubuntu the Linux build dependencies are:

```bash
sudo apt install build-essential cmake libffi-dev llvm-dev liblld-dev
```

### Install

Build the compiler and install it in one step:

```bash
make && sudo ./install.sh
```

`make` produces `./cabbage` and `./libcabbagelang_gc.a` in the repository root; `install.sh` then installs the whole runtime layout under `/usr/local`:

| Path | Contents |
| --- | --- |
| `/usr/local/lib/cabbage/cabbage` | the compiler |
| `/usr/local/lib/cabbage/libcabbagelang_gc.a` | GC and C runtime, used at link time |
| `/usr/local/lib/cabbage/cbg/` | the standard library |
| `/usr/local/lib/cabbage/lang/`, `config.ini` | diagnostic messages and configuration |
| `/usr/local/bin/cabbage` | symlink to the compiler |

Afterwards `cabbage` is on `PATH` and works from any directory. Installer options:

```bash
./install.sh --help                     # all options
sudo ./install.sh --prefix /usr         # install under /usr instead of /usr/local
sudo ./install.sh --skip-build          # reuse an existing build
./install.sh --destdir /tmp/stage       # stage a package tree, touch nothing
sudo ./install.sh --uninstall           # remove an installation
```

`install.sh` is a plain POSIX shell script; read it before running it if you want to do the same steps by hand.

### Build Only

Linux:

```bash
make            # configure and build; outputs ./cabbage and libcabbagelang_gc.a in the repo root
make configure  # delete build/ and reconfigure
make run ARGS="hello.cbg"
```

Windows:

```bat
make -f Makefile.win
```

`Makefile.win` defaults to `LLVM=D:/clang`, `MINGW=D:/MinGW64`, and the `Visual Studio 17 2022` generator. Override them on the command line or through environment variables:

```bat
make -f Makefile.win LLVM=D:/llvm MINGW=D:/MinGW64
set LLVM_DIR=D:/llvm
set CABBAGELANG_MINGW=D:/MinGW64
```

### Runtime Layout

The compiler and its runtime resources must live together:

- `cabbage` (`cabbage.exe` on Windows)
- `cbg/`, the standard library
- `config.ini` and `lang/en_US.lang` (diagnostic messages)
- `libcabbagelang_gc.a` (used at link time; its directory can also be set with `CABBAGELANG_LIB_DIR`)

`cbg/`, `config.ini`, and `lang/` are looked up next to the executable (`config.ini` and import paths also check the current directory first), so running `./cabbage` from the repo root just works, and an installation only has to keep the files beside the real binary. If startup reports a missing language file, check that these items sit beside `cabbage`.

### First Program

```cbg
// hello.cbg
package main;

import "IO";

class Main() {
    static void main() {
        IO.printLine("Hello, cabbage!");
    }
}
```

```bash
$ cabbage hello.cbg
$ ./hello              # Windows: .\hello.exe
Hello, cabbage!
```

`cabbage` compiles and links a `.cbg` file into an executable of the same name; use `-o` to rename it:

```bash
$ cabbage hello.cbg -o greetings
$ ./greetings
```

### Command Line

| Option | Description |
| --- | --- |
| `input` | The `.cbg` source file to compile |
| `-o, --output <path>` | Output name; defaults to the source file's name. With `-c` / `--asm`, names the object / assembly file |
| `-O, --optimize` | Run the LLVM O3 pipeline before emitting machine code (no O3 by default) |
| `-p, --parse-only` | Lex and parse only, then print the AST |
| `--ir` | Emit LLVM IR only and print it to stdout |
| `-c, --compile-only` | Compile to an object file only (default `<name>.o`) |
| `--asm` | Emit an assembly file only (default `<name>.s`) |
| `-h, --help` / `-v, --version` | Help / version information |

## Language Tour

### Program Structure

Every source file begins with a `package` declaration. `import` loads other source files by path, searched relative to the current file's directory, then the executable's directory, then its `cbg/` subdirectory; the `.cbg` suffix is omitted.

```cbg
package myapp;

import "IO";
import "Math";
import "Algorithms/Graph";
```

The program entry point is a static `main` method in a class named `Main`. It takes no parameters and returns `void` or `int`:

```cbg
class Main() {
    static void main() {
        IO.printLine("hi");
    }
}
```

### Variables, Types, and Literals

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

Literals support decimal and hexadecimal integers (`0xFF`), `l`-suffixed longs, floating-point numbers, characters, strings, and `true` / `false` / `null`. Use C-style casts between numeric types, e.g. `(int)3.9`; narrowing keeps the low bits, so `(byte)255` yields `-1`.

### Expressions and Statements

Operators and precedence follow C conventions: arithmetic, comparison, logical (`&&`, `||`, `!`, also written `and`, `or`, `not`), bitwise, shift, the ternary `?:`, assignment and compound assignment, `++` / `--`, and subscript `[]`.

```cbg
if (n % 2 == 0) {
    IO.printLine("even");
} else {
    IO.printLine("odd");
}

while (n > 0) n = n - 1;

do {
    n = n + 1;
} while (n < 4);

for (int i = 0; i < 10; i++) {
    if (i % 2 == 0) continue;
    if (i > 7) break;
}

foreach (int value : values) total = total + value;

switch (code) {
    case 1:
        IO.printLine("one");
        break;
    default:
        IO.printLine("other");
        break;
}
```

The `switch` subject must be an integer and every `case` must be an integer constant. When needed, `label again;` and `goto again;` provide an unconditional jump, and a bare `;` is a valid empty statement.

`foreach` works with any class that declares `int size()` and `Generic __iterator_at(int)`; `String` iterates over characters, while `Array` and the standard containers iterate over their contents (`Map` iterates over keys). A custom container only needs those two methods:

```cbg
class Range() {
    int from;
    int to;

    int size() { return self.to - self.from; }

    Generic __iterator_at(int index) { return self.from + index; }
}
```

### Classes, Inheritance, and Access Control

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

    String speak() {
        return self.name + " barks";
    }
}
```

- `new Dog("Rex")` allocates an object and calls `__init__`; uninitialized fields take default values (`0` for numbers, an empty string for `String`, `null` for references).
- `self` refers to the current object; `super` refers to the direct base class. Multiple inheritance is written `class Both(Left, Right)`.
- Access levels: `public` (default), `protected`, `private`, and `shared` (visible only within the same `package`).
- Static members are accessed through the class name (`Counter.total`); instance members through an object.
- Method resolution uses the expression's **static type**; there is no virtual dispatch. Assigning a `Dog` to an `Animal` variable and calling `speak()` runs `Animal.speak`.
- Class objects have reference semantics: assignment aliases the same object unless you define `operator=` to copy the contents.
- `__del__` is a destructor declaration: no parameters, returns `void`, and cannot be `static`; the compiler validates the signature.

### Operator Overloading

```cbg
class Vec() {
    int x;
    int y;

    void __init__(int x, int y) {
        self.x = x;
        self.y = y;
    }

    Vec operator+(Vec other) {
        return new Vec(self.x + other.x, self.y + other.y);
    }

    Vec operator-() {
        return new Vec(0 - self.x, 0 - self.y);
    }

    bool operator==(Vec other) {
        return self.x == other.x && self.y == other.y;
    }

    Generic operator[](int index) {
        return index == 0 ? self.x : self.y;
    }
}
```

You can overload arithmetic, comparison, bitwise, shift, subscript, assignment (`operator=`), and compound assignment operators; `operator+` / `operator-` work as both binary and unary operators. Overloads must be instance methods and cannot be `static`.

### Default and Variadic Parameters

```cbg
static String wrap(String text, char open = '[', char close = ']') {
    String answer = "";
    answer += open;
    answer += text;
    answer += close;
    return answer;
}
```

Default values must be constant expressions, and `...` may only appear at the end of the parameter list. A function with an ellipsis reads its actual arguments with `System.args()` — that is how `IO.printf` is implemented:

```cbg
static int printf(String format, ...) {
    String text = IO.formatToString(format, System.args());
    ...
}
```

### Exceptions

```cbg
try {
    Array small = Array.Array(1);
    int crash = (int)small[3];
} catch (RangeException error) {
    IO.printLine("out of range");
} catch (Exception error) {
    IO.printLine(error.what());
} finally {
    IO.printLine("done");
}
```

`throw` accepts only `Exception` and its subclasses. Built-in exceptions include `NullPointerException`, `TypeException`, `RangeException`, `ArgumentException`, `SystemException`, and `ArithmeticException`; division by zero, out-of-range access, and calls through null references throw the corresponding type. `finally` runs on the normal path, on `return`, and on the exception path.

### Boxing, References, and Function Objects

`Generic` boxes a single value (numbers, characters, booleans, strings, and so on); an explicit conversion is needed to get it back out:

```cbg
Generic boxed = 42;
long value = Generic.toLong(boxed);
double number = Generic.toDouble(boxed);
IO.printf("%ld\n", value);
```

`Refer` is a writable reference to a variable, field, or array element:

```cbg
int slot = 7;
Refer ref = slot;
(int)ref = 9;              // slot == 9
```

`Function` is a first-class function object that can hold a static function and write its result into a `Refer`:

```cbg
Function power = Math.pow;
double result = 0.0;
Refer into = result;
power.invokeInto(Array.Array(2.0, 10.0), into);   // result == 1024.0
```

`Array` and `String` have value semantics: assignment copies their contents. An `Array` stores `Generic` elements, so it can mix values of different types:

```cbg
Array values = Array.Array(10, 20, 30);
values.push_back("forty");
int first = (int)values[0];
String word = (String)values[3];
```

`String` provides `size` / `length` / subscript / `+` / `+=` and comparison operators; `Array` provides `size`, `capacity`, `reserve`, `push_back`, `pop_back`, `at`, `clear`, and `shrinkToFit`.

### Cast Functions and quote

Define a conversion from `Source` to `Target` with `cast Target : Source`; inside the body, `source` is the input value:

```cbg
class Temperature() {
    int degrees;

    String toString() {
        return IO.strPrintf("%dC", self.degrees);
    }
}

cast Temperature : int {
    Temperature made = new Temperature();
    made.degrees = source;
    return made;
}
```

It can then be used like a built-in cast:

```cbg
Temperature reading = (Temperature)37;
IO.printLine(reading.toString());   // 37C
```

`quote` forward-declares a class that is defined later (an undefined quote is an error):

```cbg
quote Later;

class Holder() {
    Later item;
}

class Later() {
    int value;
}
```

### C Interop

`Unsafe.syscall_C` calls a linked C function directly: list the argument types first, then the values in order; the result is a `long`:

```cbg
long absolute = Unsafe.syscall_C("abs", Types.int, -5);
long space = Unsafe.syscall_C("malloc", Types.size, 64l);
```

The constants in `Types` describe C ABI types: `int`, `short`, `long`, `float`, `double`, `char`, `byte`, `bool`, `void`, `uint`, `ushort`, `ulong`, `ptr` / `pointer`, `struct`, `cLong`, `cULong`, `size`, `cChar`, and `varargs`. `Unsafe.addressOf(refer)` and `Unsafe.objectAddress(object)` take addresses. The standard library's IO, Time, and Random modules are built on this layer.

### Other

- `inline` may prefix a function declaration as an inlining hint.
- Both `//` and `/* ... */` comments are supported.
- A class declaration itself may be marked `public` / `private`.
- `inline`, `volatile`, and `const` are keywords, written and placed much like their C++ counterparts.

## Standard Library

The following classes are provided by the compiler and need no `import`: `String`, `Array`, `Generic`, `Refer`, `Function`, `Iterator`, `System` (`args`, `getenv`, `setenv`, `system`, `platform`, `exit`), `Types`, `Unsafe`, and `Exception` with its subclasses.

Modules under `cbg/` declare `package cbg;` and are imported by module name:

| Module | Import | Contents |
| --- | --- | --- |
| IO | `import "IO";` | `printLine`, `printf`, `scanf`, `getLine`, `getChar`, `putChar`, `strPrintf`, `strScanf`, `formatToString` |
| Math | `import "Math";` | `Pi`, `E`, `Tau`; `abs`, `min`, `max`, `clamp`, `gcd`; `pow`, `sqrt`, `exp`, `log`; trigonometric and hyperbolic functions; rounding and sign functions |
| Random | `import "Random";` | MT19937; `seed`, `seedRandom`, `getState`, `setState`; `randint`, `randrange`, `randbelow`, `choice`, `sample`, `shuffled`; distributions such as `uniform`, `normalvariate`, `gauss`, `expovariate`, and `betavariate` |
| Time | `import "Time";` | `time`, `timeNs`, `monotonic`, `perfCounter`, `processTime`, `sleep`; `clockGetTime`; `gmtime`, `localtime`, `mktime`, `timegm`; `strftime`, `strptime`, `ctime`, `asctime`; timezone information |
| Tk | `import "Tk";` | Tcl/Tk 8.6 wrapper: `available`, `init`, `eval`, `result`, `error`, `getVar`, `setVar`, `pump`, `mainLoop`, `close`, `window`, `widget`, `after` |
| Algorithms | `import "Algorithms";` | `swap`, `sort`, `order`, `popcount`, `clz`, `ctz`, `bitWidth`, `rotl`, `rotr`; `Deque`, `Stack`, `Queue`, `PriorityQueue`, `BitSet`, `Set` / `MultiSet`, `Map` / `MultiMap`, and their `Unordered*` variants |
| Algorithms/BigInt | `import "Algorithms/BigInt";` | Arbitrary-precision integers: `of`, `parse`, `add`, `subtract`, `multiply`, `negate`, `compareTo`, `toString` |
| Algorithms/DSU | `import "Algorithms/DSU";` | Disjoint-set union: `add`, `find`, `unite`, `same`, `sizeOf`, `elementsOf` |
| Algorithms/Graph | `import "Algorithms/Graph";` | `Graph`: `addVertex`, `addEdge`, `addArc`, `shortestPaths`, `Floyd`, `minimumSpanningTree`, `totalWeight`, `topologicalOrder`, `stronglyConnectedComponents`, `vertexBiconnectedComponents`, `edgeBiconnectedComponents` |
| Algorithms/ModInt | `import "Algorithms/ModInt";` | Modular integers: `of`, `add`, `subtract`, `multiply`, `pow`, `inverse` |
| Algorithms/SparseTable | `import "Algorithms/SparseTable";` | Static range queries: `query(left, right)`, returning a `double` |
| Algorithms/String | `import "Algorithms/String";` | Umbrella for the string algorithms below: `KMP`, `Manacher`, `Trie`, `ACAM`, `SA`, `SAM`, `ZFunction` |
| Algorithms/String/KMP | `import "Algorithms/String/KMP";` | Prefix function and matching: `find`, `findAll`, `countOf`, `period`, `isPeriodic` |
| Algorithms/String/Manacher | `import "Algorithms/String/Manacher";` | Palindromic radii, `longestPalindrome`, `longestLength`, `count`, `isPalindrome` |
| Algorithms/String/Trie | `import "Algorithms/String/Trie";` | Prefix tree: `insert`, `contains`, `startsWith`, `countOf`, `prefixCount`, `erase`, `words` |
| Algorithms/String/ACAM | `import "Algorithms/String/ACAM";` | Aho-Corasick: `add`, `build`, `counts`, `count`, `contains`, `patternAt` |
| Algorithms/String/SA | `import "Algorithms/String/SA";` | Suffix array with Kasai LCP: `suffixes`, `lcp`, `find`, `findAll`, `distinctSubstrings`, `longestRepeatedSubstring` |
| Algorithms/String/SAM | `import "Algorithms/String/SAM";` | Suffix automaton: `distinctSubstrings`, `contains`, `occurrences`, `longestCommonSubstring`, `longestRepeatedLength` |
| Algorithms/String/ZFunction | `import "Algorithms/String/ZFunction";` | Z table, `longestBorder`, `period`, `matches`, and static `search` / `table` |
| Math/LinearAlgebra | `import "Math/LinearAlgebra";` | Dense and sparse linear algebra with a `LinearAlgebra` facade over `Vector`, `Matrix`, `LU`, `QR`, `Cholesky`, `SVD`, `Eigen`, `Schur`, `Solver`, `SparseMatrix`, `Quaternion`, `Transform` and `Plane` |
| Math/LinearAlgebra/Vector | `import "Math/LinearAlgebra/Vector";` | Dense vectors: arithmetic, `dot`, `cross`, norms, elementwise maps, `slice`, `concat`, sorting |
| Math/LinearAlgebra/Matrix | `import "Math/LinearAlgebra/Matrix";` | Dense matrices in row or column major order: products, `transpose`, `submatrix`, `kron`, `determinant`, `inverse`, norms |
| Math/LinearAlgebra/Complex | `import "Math/LinearAlgebra/Complex";` | Complex scalars: `add`, `multiply`, `divide`, `magnitude`, `argument`, `squareRoot`, `power` |
| Math/LinearAlgebra/Decomposition | `import "Math/LinearAlgebra/Decomposition";` | `LU`, `QR`, `Cholesky`, `SVD`, `SymmetricEigen`, `Eigen` and `Schur` factorisations |
| Math/LinearAlgebra/Solver | `import "Math/LinearAlgebra/Solver";` | `solve`, `solveMany`, `leastSquares`, `inverse`, `pseudoInverse`, `rank`, `condition`, `determinant`, `nullSpace`, `minimumNorm` |
| Math/LinearAlgebra/Sparse | `import "Math/LinearAlgebra/Sparse";` | Compressed sparse row `SparseMatrix` with `fromTriplets`, `multiply`, `transpose`, `conjugateGradient` |
| Math/LinearAlgebra/Geometry | `import "Math/LinearAlgebra/Geometry";` | `Quaternion`, `Transform` and `Plane` for graphics, robotics and simulation |

Ordered containers (`Set`, `Map`, `PriorityQueue`, and so on) compare and order their elements numerically, so `Map` keys must be numeric. `UnorderedSet` / `UnorderedMap` are unordered and find keys by equality with a linear scan, so they accept non-numeric keys such as strings:

```cbg
Map numbers = new Map();
numbers.put(1, "one");
IO.printLine((String)numbers[1]);

UnorderedMap ages = new UnorderedMap();
ages.put("cabbage", 4);
IO.printf("%d\n", (int)ages["cabbage"]);
```

## Project Layout

```
Cabbagelang/
├─ src/                     Compiler source
│  ├─ Main.cc               Driver: argument parsing, compilation, linking
│  ├─ lexer/                Lexical analysis
│  ├─ parser/               Recursive-descent parsing and the AST
│  ├─ codegen/              AST → LLVM IR
│  ├─ compiler/             Translation units and recursive imports
│  ├─ linker/               LLD / MinGW linking, libc and libffi detection
│  ├─ Cabbagelang/          Built-in classes and runtime (gc.c, UnsafeRuntime.c, ...)
│  ├─ include/              Header files
│  ├─ args/ utils/ symbols/ log/
│  ├─ lib/include/          argparse and mINI header-only dependencies
│  └─ CMakeLists.txt
├─ cbg/                     Standard library (.cbg)
├─ test/                    205 test programs (some with .in input files)
├─ lang/en_US.lang          Diagnostic code → message mapping
├─ config.ini               Runtime configuration (currently only selects the language file)
├─ Makefile                 POSIX build
├─ Makefile.win             Windows build
├─ install.sh               Linux installer used by Setup
├─ docs/                    Design docs (placeholder)
└─ LICENSE                  MIT
```

## Testing

Each test is a self-contained `.cbg` program with its own assertions; it prints `PASS <name>` when everything succeeds. `make test` compiles and runs every case under `test/`, checks for that line, and prints the full log on failure; a matching `.in` file is fed to the program on stdin.

```bash
make test
make test-if_statement_0     # run a single case
```

When debugging the front end, inspect the AST or the IR directly:

```bash
./cabbage -p test/if_statement_0.cbg
./cabbage --ir test/if_statement_0.cbg
```

## Design Notes and Current Limitations

- There is no separate IR layer: the AST is lowered directly to LLVM IR, and `--ir` prints the module handed to LLVM.
- Methods are not dispatched virtually; overloads are resolved at compile time by argument type, so a base-class variable calls the base-class method.
- `Generic` boxing stands in for generics: containers are weakly typed, values must be converted explicitly on the way out, and a type mismatch throws `TypeException`.
- Ordered containers accept only numeric keys; use an `Unordered*` container for string keys.
- The main development and validation platforms are Linux x86_64 and Windows x86_64 (MinGW-w64). LLVM also registers AArch64, ARM, RISC-V, WebAssembly, BPF, NVPTX, and other targets, but the runtime and linking flow have not been adapted to them yet.
- The standard library and documentation are still growing; `docs/TODO` is an empty placeholder for now.

## Contributing

- Style: 4-space indentation; UpperCamelCase for source files and classes (`CodeGen.cc`), lowerCamelCase for functions and variables.
- Run `make test` before submitting; for new syntax, add a self-contained case under `test/` as well.
- Diagnostics go through `compilation_error` / `compiler_fatal`; when adding an error code, update `lang/en_US.lang` at the same time.

## License

MIT License, Copyright (c) 2027 Cabbagelang Studio. See [LICENSE](LICENSE).

Author: Kangbo Hua (Cabbagelang Studio).
