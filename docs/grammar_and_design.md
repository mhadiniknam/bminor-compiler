# B-Minor Grammar, Parsing Strategy & AST Design

## 1. Parsing Strategy: Recursive-Descent (Top-Down LL)

The parser (`bminor::Parser`) is a hand-written **Recursive-Descent Parser** corresponding directly to the EBNF grammar in [`grammar.ebnf`](grammar.ebnf).

### Left-Recursion Elimination
- All left-recursive expression rules (e.g., `additive -> additive + multiplicative`) are transformed into EBNF repetition `{ ... }` (implemented as `while` loops in C++), preserving left-associativity for `+`, `-`, `*`, `/`, `%`, `<`, `<=`, `>`, `>=`, `==`, `!=`, `&&`, and `||`.
- Right-associative operators (`=` assignment and `^` exponentiation) use right recursion (`[ "=" , assignment ]` and `[ "^" , exponent ]`).

### FIRST / FOLLOW Conflict Resolution
1. **Local Variable Declaration vs. Expression Statement**:
   - Both `declaration` (`x: integer = 5;`) and `expr_stmt` (`x = 5;`, `x();`, `x[0] = 1;`) begin with `IDENT`.
   - Resolved deterministically with **2-token lookahead (`LL(2)`)**: `parseStatement()` checks `peek(0) == Identifier && peek(1) == Colon` to enter `parseDeclaration()`, and otherwise parses `parseExprStmt()`.
2. **Dangling-Else**:
   - In `if ( cond ) stmt [ else stmt ]`, `else` is greedily matched to the innermost open `if` statement, which is standard in C-like and B-Minor grammars.
3. **Postfix Calls, Indexing, and Increment/Decrement**:
   - Unified under `postfix = primary { "(" [ arg_list ] ")" | "[" expr "]" | "++" | "--" }`, eliminating any prefix overlap on `IDENT`.

## 2. AST Design

Every AST node inherits from `bminor::AstNode` (`include/bminor/ast.hpp`) and stores:
- `SourceLocation location` (filename, 1-based line, 1-based column, token length).
- `std::optional<TypeInfo> typeAnnotation` (`std::nullopt` in Phase 1; reserved for Phase 2 Semantic Analysis).

Identifier-bearing nodes (`FuncDecl`, `VarDecl`, `ParamDecl`, `CallExpr`) also store the exact `SourceLocation` of the identifier token so that `SyntaxHighlighter` can classify function names vs. variables purely from the AST.

## 3. Panic-Mode Error Recovery

When an unexpected token is encountered:
1. `Parser` records the error in `DiagnosticEngine` with the token's exact `SourceLocation` and records the location in `errorLocations_` for red-underline highlighting.
2. `synchronize()` skips tokens until a safe synchronization point is reached:
   - `;` (consumes it and resumes the enclosing block/program),
   - `}` (stops before it so `parseBlockStmt()` can close cleanly),
   - Statement/declaration starters (`if`, `for`, `while`, `return`, `print`, or `IDENT :`), or `EOF`.
