# B-Minor Compiler Front-End, Semantic Analyzer & IntelliSense (Phases 1 & 2)

C++17 implementation of Phases 1 & 2 of the Compiler Design course project:
- **Lexical Analyzer (`bminor::Lexer`)**: Hand-crafted DFA-based scanner with Maximal Munch, Keyword-before-Identifier priority, trivia preservation, and non-fatal error recovery.
- **Recursive-Descent Parser (`bminor::Parser`)**: Top-down LL parser for B-Minor with Panic-Mode Error Recovery and AST construction (`SourceLocation` + `TypeInfo` annotation slot on every node).
- **Symbol Table & Semantic Analyzer (`bminor::SymbolTable`, `bminor::SemanticAnalyzer`)**: Two-pass hierarchical scope resolution (Global → Function → Block), forward function prototypes, shadowing & initialization checks, strict B-Minor type checking, and structured diagnostics (`error`/`warning`/`info` with JSON export).
- **IntelliSense Engine (`bminor::IntelliSenseEngine`)**: Context-aware code completion (scope filtering, prefix/fuzzy ranking, argument expected-type ranking, type positions) and symbol hover information.
- **AST-Level Syntax Highlighter (`bminor::SyntaxHighlighter`)**: Context-sensitive highlighting driven by the AST with **ANSI Terminal** and standalone **HTML/CSS** outputs.

## Build & Test

### Using Make
```bash
make
make test
```

*(Note: on macOS setups where CommandLineTools SDK and Xcode clang versions differ, pass `SDKROOT=/Applications/Xcode.app/Contents/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk` before `make`.)*

### Using CMake
```bash
cmake -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## CLI Usage

```bash
# ANSI terminal highlighting (default)
./bminor_ide tests/samples/factorial.bminor

# Standalone HTML/CSS output
./bminor_ide tests/samples/factorial.bminor --html -o factorial.html

# Inspect tokens, type-annotated AST, and hierarchical symbol table
./bminor_ide tests/samples/semantic_demo.bminor --tokens --ast --symbols

# Context-aware IntelliSense completion and hover at line:col
./bminor_ide tests/samples/semantic_demo.bminor --complete 8:34 --hover 8:27 --no-highlight

# Machine-readable JSON diagnostics (lexical, syntax, semantic)
./bminor_ide tests/samples/errors_recovery.bminor --diagnostics-json --no-highlight
```

## Documentation
- [Lexical Rules & Regular Expressions](docs/lexical_rules.md)
- [B-Minor EBNF Grammar](docs/grammar.ebnf)
- [Grammar, Parsing Strategy & AST Design](docs/grammar_and_design.md)
- [Semantic Analysis, Type System & IntelliSense](docs/semantic_and_intellisense.md)
