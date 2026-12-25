# B-Minor Semantic Analysis, Type System & IntelliSense (Phase 2)

## 1. Hierarchical Symbol Table & Two-Pass Strategy

Implemented in [`include/bminor/symbol_table.hpp`](../include/bminor/symbol_table.hpp) and [`src/symbol_table.cpp`](../src/symbol_table.cpp):

- **`Symbol` Fields**: `name`, `kind` (`Variable`, `Function`, `Parameter`), `type` (`TypeInfo`), `scope` (`Scope*`), `definitionLoc`, `references` (`vector<SourceLocation>`), `paramNames`, `isPrototype`, `hasDefinition`, `isInitialized`, and `isUsed`.
- **Scope Hierarchy**: `Global Scope` → `Function Scope [name]` → nested `Block Scope` nodes, each recording `[startLoc, endLoc]` spans so the IntelliSense engine can locate the exact innermost enclosing scope at any `(line, column)`.
- **Two-Pass Global Resolution** ([`src/semantic_analyzer.cpp`](../src/semantic_analyzer.cpp)):
  1. **Pass 1 (`registerTopLevelDeclarations`)**: Scans top-level variables, function prototypes, and function definitions into `Global Scope`. Verifies prototype-vs-definition signature equality and catches duplicate global declarations.
  2. **Pass 2 (`analyzeDecl`)**: Walks global initializers, function bodies, and nested blocks sequentially using lexical scope lookup (`Scope::lookup()` from innermost scope outward).

### Scope & Name Rules
- **Undefined symbol**: Error if an identifier is not found in any enclosing scope, or if a global variable is referenced before its declaration line.
- **Duplicate declaration**: Error when redeclaring a name in the *same* scope.
- **Shadowing**: Warning (`Variable shadows outer declaration`) when declaring a name in an inner scope that already exists in an outer scope; inner references bind strictly to the inner `Symbol`.
- **Use before initialization**: Warning when reading a variable whose `isInitialized == false`.
- **Unused variable**: Info diagnostic for any `Variable` or `Parameter` with `isUsed == false`.

## 2. Strict B-Minor Type System

`TypeInfo` ([`include/bminor/ast.hpp`](../include/bminor/ast.hpp)) represents `integer`, `boolean`, `char`, `string`, `void`, `array [N?] T`, `function (params) -> ret`, and `Error` (poison type to prevent cascading errors):

- **No implicit conversions** between `integer`, `boolean`, `char`, and `string`.
- **Arithmetic** (`+`, `-`, `*`, `/`, `%`, `^`, unary `-`, postfix `++`/`--`): `integer` operands only → `integer`.
- **Logical** (`&&`, `||`, unary `!`): `boolean` operands only → `boolean`.
- **Relational ordering** (`<`, `<=`, `>`, `>=`): `integer` operands only → `boolean`.
- **Equality** (`==`, `!=`): exact same type, restricted to `integer`, `boolean`, `char`, `string` (not `void`, `array`, or `function`) → `boolean`.
- **Assignments / Calls / Returns / Arrays / Conditions**:
  - Assignments check l-value assignability and strict type equality.
  - Function calls verify argument count and per-argument strict type equality.
  - `return` statements match the enclosing function's return type (`void` rejects values; non-`void` requires a matching value).
  - Array indexing requires `array` target and `integer` index; `if`/`while`/`for` conditions require `boolean`.

## 3. Context-Aware IntelliSense Engine

Implemented in [`include/bminor/intellisense.hpp`](../include/bminor/intellisense.hpp) and [`src/intellisense.cpp`](../src/intellisense.cpp):

- **Code Completion (`completeAt(line, column)`)**:
  - Works even on incomplete/in-progress lines by combining lexer tokens around the cursor with the recovered `SymbolTable`.
  - Supports **statement/expression start**, **prefix filtering & fuzzy subsequence ranking**, **function argument expected-type ranking** (inspecting the enclosing `CallExpr` parameter type), and **type positions** (`x: |`, `f: function |`, `array [N] |`).
  - Enforces lexical visibility: out-of-scope block variables and local variables declared after the cursor are excluded.
- **Hover Information (`hoverAt(line, column)`)**:
  - Resolves the exact `Symbol` at `(line, column)` (declaration or reference), returning its `name`, `kind`, `type`, full `signature`, `definitionLoc`, enclosing `scopeName`, initialization/usage flags, and reference count.

## 4. Limitations & Design Notes

- **Control-Flow Initialization**: `isInitialized` is tracked lexically along statement order rather than via full CFG path-sensitive data-flow analysis (reserved for Phase 3).
- **Variable Shadowing in Same Line / Self-Initializer**: `x: integer = x;` evaluates the initializer before inserting `x` into the local scope so self-referential initializers are caught as undefined.
