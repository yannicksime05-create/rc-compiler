# rc

`rc` is a small statically-typed toy language and its compiler, written in C++. Source
written in `rc` is lexed, parsed into an AST, type-checked by a semantic analyser, and
then **transpiled to C++**, which can be compiled with any C++14 (or later) compiler.

> This README describes the project as it currently stands, including parts that are
> still work-in-progress. See [Known limitations / TODO](#known-limitations--todo) for
> the honest state of things.

## Pipeline

```
source.rc
   │
   ▼
 Lexer            (src/lexer.cpp)        →  std::vector<Token>
   │
   ▼
 Parser           (src/parser.cpp)       →  AST (Program)
   │
   ├──▶ Printer            (src/printer.cpp)            – dumps the AST for debugging
   │
   ▼
 SemanticAnalyser (src/semantic_analyser.cpp) – scoping, type resolution & checking
   │
   ▼
 CppGenerator     (src/cpp_generator.cpp)     – emits C++ source (out.cpp)
   │
   ▼
 g++ -std=c++17 out.cpp -o out
```

All of the above stages implement a common `Visitor` interface (`include/ast.h`), so
adding a new pass over the AST just means writing a new `Visitor` subclass.

## Headers in the generated code

The generated file always starts with `#include <iostream>`. Everything else is added
only when the program needs it: the semantic analyser fills a `TranslationFlags`
(`include/flags.h`) while it walks the AST, and `CppGenerator::generate` writes just the
`#include`s whose flag is set.

| Flag                    | Header added                     | Set when                                                                 |
|-------------------------|----------------------------------|--------------------------------------------------------------------------|
| `need_cstdint`          | `<cstdint>`                      | a variable, parameter or return type is `byte`, `ubyte`, `ushort`, `uint` or `ulong` |
| `need_array`            | `<array>`                        | a variable, parameter or return type is an array                         |
| `need_string_overloads` | `"include/string_overloads.h"`   | a `string` variable, parameter or return type is declared, or a string literal appears |

The flags come from the types written in the source (variables, parameters and return
types, looking through `auto`) and from string literals, so a program that uses none of
them generates a file with `<iostream>` alone.

## Language features

### Types
`int`, `float`, `double`, `bool`, `char`, `string`, `void` and `auto`, plus a set of
fixed-size integer types — see [Numeric types](#numeric-types) below. Arrays are
declared with a fixed size per dimension and transpile to `std::array` — see
[Arrays](#arrays):

```rc
int[3] arr = [1, 2, 3];
int[3][4] matrix;
```

`const` is supported as a qualifier and is enforced by the semantic analyser
(`const` and `auto` variables must be initialized at declaration).

### Declarations

```rc
int x = 5, y = 10;

int add(int a, int b = 1) {
    return a + b;
}
```

Functions can be called before they're defined, so `main` can sit at the top of a file
with its helpers below it — see
[Functions can be called before their definition](#functions-can-be-called-before-their-definition).

### Expressions
Full C-like precedence chain: comma, assignment (`= += -= *= /= %= &= |= ^= <<= >>=`),
ternary `?:`, `||`, `&&`, bitwise `| ^ &`, equality, comparison, shift, `+ -`, `* / %`,
prefix `! ~ - ++ --`, and postfix `() [] . ++ --`.

String values get a few overloaded operators when transpiled — see the
[String operators](#string-operators) section below.

### Statements
`{}` compound blocks, expression statements, `if`/`else`, `switch`/`case` (including
multi-label cases like `case 1, 2, 3:`), `while`, `do...while`, `for` (classic and range-based), `break`, `continue`,
and `return`.

The range-based `for` iterates over an array; the thing after the `:` has to be an
array, otherwise the analyser reports `range must be of an array type`:

```rc
int[3] v = [1, 2, 3];
for(int x : v) print("{}\n", x);
```

`print(...)` supports a format-string form validated at semantic-analysis time by
counting `{}` placeholders against the number of arguments:

```rc
print("n = {}, m = {}\n", n, m);
```

## Numeric types

Beyond plain `int`/`float`/`double`, rc has a set of fixed-size integer types. They're
meant to map onto a predictable, fixed-width C++ type each — no platform-dependent
sizing:

| rc type  | C++ type   | Signedness |
|----------|------------|------------|
| `byte`   | `int8_t`   | signed     |
| `short`  | `short`    | signed     |
| `int`    | `int`      | signed     |
| `long`   | `long long`| signed     |
| `ubyte`  | `uint8_t`  | unsigned   |
| `ushort` | `uint16_t` | unsigned   |
| `uint`   | `uint32_t` | unsigned   |
| `ulong`  | `uint64_t` | unsigned   |

### Literal bases

Integer literals can be decimal, hexadecimal (`0xFF`), binary (`0b1010`) or octal
(`0o17`). The C-style leading-zero octal (`017`) is rejected by the lexer
(`C-style octal numbers are discouraged!`).

### Suffixes

Integer literals can carry a suffix that fixes which type the literal itself is. The
pattern is an optional `u` (unsigned) followed by at most one width marker —
`l` (long), `o` (byte, as in "octet"), or `s` (short); no width marker means `int`:

| Suffix     | Literal's type |
|------------|-----------------|
| *(none)*   | `int`    |
| `l`        | `long`   |
| `o`        | `byte`   |
| `s`        | `short`  |
| `u`        | `uint`   |
| `ul`       | `ulong`  |
| `uo`       | `ubyte`  |
| `us`       | `ushort` |

```rc
int a = 10;
long b = 10000000000l;
byte c = 5o;
short d = 1000s;

uint e = 42u;
ulong f = 10000000000ul;
ubyte g = 200uo;
ushort h = 50000us;
```

Anything else (`lu`, `os`, `uu`, …) is rejected at the lexer level with an "Unknown
suffix" error — `u` has to come first, and only one width marker is allowed.

`o` was picked over the more obvious `b` specifically to dodge a conflict: hex digits
already include `a`–`f`, so a trailing `b` right after a hex literal (e.g. `0x10b`)
would get consumed as part of the hex digits rather than read as a suffix, with no
way to syntactically separate them. `o` isn't a hex digit, so it doesn't have that
problem.

### Planned: 128-bit types

A 128-bit integer and a 128-bit float are expected to be added later, with a
dedicated literal suffix — `q` — for the float128 literal (e.g. `1.5q`). Neither
exists yet: standard C++ has no built-in 128-bit float and no portable built-in
128-bit integer either, so both need more work before they can transpile cleanly.
Of the two, float128 has at least some commented-out scaffolding already in
`type_checker.cpp` (a `BT::FLOAT128` enum value, a `KW_QUAD` keyword resolving to it,
and `"quad"` as its printed name) — so `quad` looks like the intended keyword, though
nothing is wired up yet. 128-bit integers have no trace in the code at all so far.

### Signed/unsigned mixing is an error

Mixing a signed and an unsigned numeric type is rejected by the semantic analyser,
whatever the operator: arithmetic (`+ - * / %`), bitwise (`& | ^ << >>`), comparisons
(`< <= > >= == !=`), and assignment, initialization and compound assignment
(`= += -= *= /=` …). Unlike C++, which silently converts the signed operand and can
produce surprising results, rc wants you to say what you mean:

```rc
int a = -1;
ulong b = 1ul;

a + b;           // error: can't mix a signed operand (int) with an unsigned one (ulong)
a == b;          // error: same rule for comparisons
b += a;          // error: ... and for compound assignment
ulong c = a;     // error: invalid conversion from 'int' to 'ulong'
ulong d = -1;    // error: same thing — the literal -1 is an int
```

## String operators

`string` gets four extra operators, backed by overloads in
`include/string_overloads.h` (which the generated `.cpp` file `#include`s whenever the
program has a string, see [Headers in the generated code](#headers-in-the-generated-code)):

| Operator | Meaning | Left | Right | Result |
|---|---|---|---|---|
| `-` | trim | `string` | `string` | `string` |
| `*` | repeat | `string` | `int` | `string` |
| `/` | split *(currently disabled — see below)* | `string` | `string` or `int` | array of `string` |
| `+` | concatenate | `string` | `string`, `char`, or numeric | `string` |

`-`, `*=`, `/=` (and their `=`-suffixed compound-assignment forms) behave the same
way as the binary operator, just written in-place:

```rc
string s = "  hi  ";
s = s - " ";            // trim: "hi"
s -= " ";                // same, compound form

string r = s * 3;        // repeat: "hihihi"
r *= 2;                   // repeat in place

string label = "n = ";
string msg = label + 5;     // concatenate: "n = 5.000000" (the numeric side is widened
                          // to double, so it comes out as std::to_string(5.0))
```

### Quirks worth knowing

These came up while cross-checking `type_checker.cpp`'s rules against the actual
`operator` implementations in `string_overloads.h` — they're real, verified behavior,
not just theoretical edge cases:

- **`/` (split) doesn't type-check right now.** `TypeChecker::resolve_binary` (and
  the `/=` case in `resolve_assignment`) explicitly returns `nullptr` for the
  string-split case, with a `// TODO: requires dynamic array support` comment — so
  `s / ","` or `s /= 2` will currently fail semantic analysis with a type-mismatch
  error, even though the `operator/` overload itself still exists and works fine in
  `string_overloads.h`. This'll presumably come back once arrays aren't fixed-size
  only.

## Semantic rules & syntax notes

A few behaviors are enforced by `SemanticAnalyser` and aren't obvious just from the
grammar. These are the ones worth knowing before you hit them as an error message.

### Functions can be called before their definition

Order doesn't matter for functions: any function can call any other, wherever it's
defined, including mutual recursion. The semantic analyser works in two passes —
pass 1 registers every function's signature and parameters, pass 2 analyses global
variables and function bodies — and the transpiler writes the C++ prototypes (default
values included) up front, so the generated code doesn't depend on the order either.

```rc
int main() {
  print("{}\n", is_even(10));   // is_even is defined below
  return 0;
}

bool is_even(int n) {
  if(n == 0) return true;
  return is_odd(n - 1);          // is_odd is defined further down
}

bool is_odd(int n) {
  if(n == 0) return false;
  return is_even(n - 1);
}
```

Two things are **not** hoisted:

- **`auto`-returning functions.** An `auto` return type is only known once the body has
  been analysed, so such a function has to be defined *before* any call to it —
  including a recursive call from its own body. Otherwise: `return type of 'f' is not
  deduced yet: declare it before this call or give it an explicit return type`. Give
  the function an explicit return type if it needs to be called from above (or from
  itself).
- **Global variables.** They're analysed in source order along with the function
  bodies, so a function can only use globals declared *above* it.

### Arrays

Arrays have a fixed size and transpile to `std::array`. They have one special member,
`.length`, which is the declared size of the array (`.size()` in the generated C++):

```rc
int[4] arr = [10, 20, 30, 40];
int[2][2] square = [[1, 2], [3, 4]];   // nested literals for nested arrays
int[2][3] grid;

arr.length        // 4
grid.length       // 2  – the outermost dimension
grid[0].length    // 3  – each subscript peels off one dimension

for(ulong i = 0ul; i < arr.length; i++) sum += arr[i];
```

- `.length` has type **`ulong`**, so it follows the
  [signed/unsigned rule](#signedunsigned-mixing-is-an-error) everywhere: `i < arr.length`
  with an `int` counter, `arr.length - 1` and `int n = arr.length;` are all errors. Use
  `ulong` for the counter (`ulong i = 0ul`) and for arithmetic (`arr.length - 1ul`).
- `.length` only exists on arrays. On anything else the expression has no type, and
  you get  a `no such member` error.

Multidimensional arrays can be accessed with a comma-separated list of indices
which then translates to c++'s classic subscript operator.

```rc
int[2][2] square = [[1, 2], [3, 4]];

grid[0][0]      // 1
grid[0, 0]      // 1
```

- The number of elements in the list is checked against the dimension of the array
  and the analyser throws a `too many indices in subscript` error if the former is greater
  than the latter (`arr[0, 0]`).
- Subscripts with a literal index (`arr[3]` above) are bounds-checked at compile time:
  `index out of bounds. Array's size is 4`.

### `print` placeholders must match

If the **first argument to `print` is a string literal**, it's treated as a format
string: every `{}` in it must line up with one extra argument, in order, and every
extra argument must have a `{}` for it. Get this wrong and semantic analysis throws.

```rc
print(x);               // ok   – no format string, just streams x
print("x = {}", x);     // ok   – 1 placeholder, 1 argument
print("x = {");         // ok   – unmatched "{" alone isn't a placeholder
print("x = {}");        // ok   – "{}" present but no argument requested for it,
                         //        so it's ignored and printed as literal text
print("x = ", x);       // error – 0 placeholders but 1 argument provided
print("x = {", x);      // error – 0 placeholders but 1 argument provided
```

If the first argument **isn't** a string literal, no placeholder checking happens at
all — every argument is just streamed to `std::cout` in order.

### `auto` in functions

- `auto` is **forbidden as a parameter type**. `void f(auto x)` is a semantic error.
- `auto` **is** allowed as a return type. The type of the function's *first* `return`
  statement fixes what `auto` resolves to for the rest of the function; every later
  `return` must be type-compatible with that first one.

```rc
auto pick(bool b) {
    if(b) return 1;       // first return seen → auto resolves to int
    return 2;              // ok, also int

    return "oops";         // reported as a type mismatch against int
}
```

Note the asymmetry with most other checks in this codebase: mismatched later
`return`s are reported as non-fatal errors (printed to stderr), not thrown — so
compilation continues rather than aborting on the first bad `return`. Also, an
`auto`-returning function still needs **at least one** `return` statement; with zero
returns, analysis throws (same as any other non-`void` return type).

### `switch` case syntax

`switch` supports two ways of grouping case labels onto a shared body, and they can
be mixed:

- **Stacked keywords**, C-style fallthrough grouping: `case a: case b: { ... }`
- **Comma list**, all in one label: `case a, b, c: { ... }`

```rc
switch(n) {
    case 0:
    case 1: {           // stacked: 0 and 1 share this body
        break;
    }

    case 3, 4: {         // comma list: 3 and 4 share this body
    }

    case 5, 6:
    case 7, 8: {          // both forms combined: 5, 6, 7, 8 share this body
    }

    default: { break; }
}
```

Each `case` clause (stacked group or comma list) owns exactly one compound-statement
body — you can't attach a label without a `{ }` after it. As in C++, if a clause's
body doesn't `break`, execution falls through into the next clause.

## Example

A short program touching the main features. `test.rc`:

```rc
const int LIMIT = 3;

// 'auto' return type: deduced from the first return statement,
// so the function has to be defined before it is called.
auto sum_to(int n) {
  int acc = 0;
  for(int i = 1; i <= n; i++) acc += i;
  return acc;
}

int main() {
  // Functions can be called before their definition (see below main).
  greet("Yannick");
  print("5! = {}, sum_to(4) = {}\n", factorial(5), sum_to(4));

  // Numeric types, literal suffixes, hex and binary literals
  byte b = 5o;
  ulong big = 10000000000ul;
  int mask = 0xFF, bits = 0b1010;
  print("b = {}, big = {}, mask = {}, bits = {}\n", b, big, mask, bits);

  // Arrays, '.length', nested arrays and range-for
  int[4] arr = [10, 20, 30, 40];
  int[2][2] grid = [[1, 2], [3, 4]];
  int sum = 0;
  for(int x : arr) sum += x;
  print("length = {}, sum = {}, grid[1][0] = {}\n", arr.length, sum, grid[1][0]);

  // Strings and their operators
  string dash = "-";
  print("{}\n", dash * 3 + "abc" + dash * 3);

  // Operators, parentheses, ternary
  double avg = (2.5 + 1) / 2;
  int flag = avg > 1 && !(sum == 0) ? 1 : 0;
  print("avg = {}, flag = {}\n", avg, flag);

  // Loops and switch (stacked labels and comma lists)
  int total = 0;
  for(int i = 0; i < LIMIT; i++) {
    if(i == 1) continue;
    total += i;
  }
  switch(total) {
    case 0:
    case 1: { print("small\n"); break; }
    case 2, 3: { print("medium\n"); break; }
    default: { print("big\n"); }
  }

  return 0;
}

// Defined after main, but callable from it. Default values work too.
void greet(const string name, int times = 1) {
  for(int i = 0; i < times; i++) print("Hi {}!\n", name);
}

int factorial(int n) {
  if(n <= 1) return 1;
  return n * factorial(n - 1);
}
```

generates (abridged) `out.cpp`:

```cpp
#include <iostream>
#include <cstdint>
#include <array>
#include "include/string_overloads.h"
auto sum_to(int n);
void greet(const std::string& name, int times = 1);
int factorial(int n);

const int LIMIT = 3;
// ...

int main() {
    greet(std::string("Yannick"));
    std::cout << "5! = " << factorial(5) << ", sum_to(4) = " << sum_to(4) << "\n";
    // ...
    int8_t b = 5;
    std::cout << "" << static_cast<int>(b) << " " << big << " " << mask << " " << bits << "\n";
    std::array<int, 4> arr = {{ 10, 20, 30, 40 }};
    std::array<std::array<int, 2>, 2> grid = {{ {{ 1, 2 }}, {{ 3, 4 }} }};
    for(int x : arr) sum += x;
    std::cout << "length = " << arr.size() << ", sum = " << sum << ", grid[1][0] = " << grid[1][0] << "\n";
    // ...
    std::cout << "" << dash * 3 + std::string("abc") + dash * 3 << "\n";
    double avg = (2.5 + 1) / 2;
    int flag = avg > 1 && !(sum == 0) ? 1 : 0;
    // ...
    return 0;
}

void greet(const std::string& name, int times) {
    for(int i = 0; i < times; i++) std::cout << "Hi " << name << "!\n";
}

// ...
```

and, once compiled with `g++ -std=c++14 out.cpp`, prints:

```
Hi Yannick!
5! = 120, sum_to(4) = 10
5 10000000000 255 10
length = 4, sum = 100, grid[1][0] = 3
---abc---
avg = 1.75, flag = 1
medium
```

## Building & running

```sh
g++ -Iinclude main.cpp src/*.cpp -o rc
```

Running the compiler:
1. Lexes and parses `transpilation_test.rc`.
2. Prints the AST to stdout via `Printer` (debug output).
3. Runs `SemanticAnalyser::analyze()`.
4. Writes the transpiled C++ to `out.cpp`.
5. (Optional, currently commented out in `main.cpp`) invokes `g++` on `out.cpp`.

## Project structure

```
include/
  ast.h, ast_base.h        – AST node definitions + Visitor interface
  token.h                  – TokenType enum, Token/Location structs
  lexer.h                  – Lexer class
  parser.h                 – Parser class (Pratt/precedence-climbing expression parser)
  printer.h                – AST dump for debugging
  semantic_analyser.h       – scope-aware type checker
  cpp_generator.h          – AST → C++ source
  scope.h, symbol.h, types.h – scope/symbol tables and the Type hierarchy
  flags.h                  – TranslationFlags: which headers the generated C++ needs
  string_overloads.h       – helper operators (trim/repeat/split) used by generated code
src/
  *.cpp                    – implementations for the above
ebnfs/
  declarations.txt, expressions.txt, statements.txt – grammar notes (partly aspirational,
  see limitations below)
tests/
  
main.cpp                   – wires the pipeline together
transpilation_test.rc      – current scratch input file for main.cpp
out.cpp                    – last generated output (checked in as a working example)
```

## Known limitations / TODO

This section exists so the README doesn't overstate what's implemented. Pulled
directly from gaps in the current source, each one reproduced:

- **Grammar files describe more than the parser implements.** `ebnfs/declarations.txt`
  lists `class`, `struct`, `enum`, `namespace`, `typedef`/`using`, `template`,
  `concept`, `import`/`export`, `friend`, and `static_assert` declarations, and
  `ebnfs/statements.txt` lists `labeled-statement` — none of these exist in the
  lexer/parser/AST yet.

## Roadmap ideas

- Align the parser with (or trim down) the EBNF files so they stay a source of truth
  rather than aspirational notes.
