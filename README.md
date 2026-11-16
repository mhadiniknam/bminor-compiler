# B-Minor Compiler Front-End & AST Syntax Highlighter (Phase 1)

C++17 implementation of Phase 1 of the Compiler Design course project:
- **Lexical Analyzer (`bminor::Lexer`)**: Hand-crafted DFA-based scanner with Maximal Munch, Keyword-before-Identifier priority, trivia preservation, and non-fatal error recovery.
- **Recursive-Descent Parser (`bminor::Parser`)**: Top-down LL parser for B-Minor with Panic-Mode Error Recovery and AST construction (`SourceLocation` + nullable `TypeInfo` annotation slot on every node).
- **AST-Level Syntax Highlighter (`bminor::SyntaxHighlighter`)**: Context-sensitive highlighting driven by the AST (distinguishing function declarations/calls from variable identifiers and marking lexical/syntactic errors) with **ANSI Terminal** and standalone **HTML/CSS** outputs.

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
./bminor_ide tests/samples/factorial.bminor --format html -o factorial.html

# Inspect tokens and AST
./bminor_ide tests/samples/factorial.bminor --dump-tokens --dump-ast

# Error recovery demo
./bminor_ide tests/samples/errors_recovery.bminor
```

## Documentation
- [Lexical Rules & Regular Expressions](docs/lexical_rules.md)
- [B-Minor EBNF Grammar](docs/grammar.ebnf)
- [Grammar, Parsing Strategy & AST Design](docs/grammar_and_design.md)
