# B-Minor Lexical Specification (Phase 1)

## 1. Formal Regular Expressions

Let:
- `letter   = [a-zA-Z_]`
- `digit    = [0-9]`
- `ws_char  = [ \t\r\n\v\f]`
- `escape   = \\[^\n]` (handles `\n`, `\t`, `\r`, `\\`, `\"`, `\'`, `\0`, etc.)

| Token Category | Token Types | Formal Regular Expression |
|---|---|---|
| **Control / Decl Keywords** | `KwElse`, `KwFor`, `KwFunction`, `KwIf`, `KwPrint`, `KwReturn`, `KwWhile` | `else \| for \| function \| if \| print \| return \| while` |
| **Type Keywords** | `KwArray`, `KwBoolean`, `KwChar`, `KwInteger`, `KwString`, `KwVoid` | `array \| boolean \| char \| integer \| string \| void` |
| **Boolean Literals** | `BoolLiteral` | `true \| false` |
| **Identifiers** | `Identifier` | `[a-zA-Z_][a-zA-Z0-9_]*` |
| **Integer Literals** | `IntLiteral` | `[0-9]+` |
| **String Literals** | `StringLiteral` | `"([^"\\\n] \| \\[^\n])*"` |
| **Character Literals** | `CharLiteral` | `'([^'\\\n] \| \\[^\n])'` |
| **Multi-char Operators** | `PlusPlus`, `MinusMinus`, `LessEqual`, `GreaterEqual`, `EqualEqual`, `BangEqual`, `AmpAmp`, `PipePipe` | `\+\+ \| -- \| <= \| >= \| == \| != \| && \| \|\|` |
| **Single-char Operators** | `Plus`, `Minus`, `Star`, `Slash`, `Percent`, `Caret`, `Less`, `Greater`, `Bang`, `Assign` | `\+ \| - \| \* \| / \| % \| \^ \| < \| > \| ! \| =` |
| **Delimiters** | `LParen`, `RParen`, `LBrace`, `RBrace`, `LBracket`, `RBracket`, `Colon`, `Semicolon`, `Comma` | `\( \| \) \| \{ \| \} \| \[ \| \] \| : \| ; \| ,` |
| **Line Comments** | `LineComment` | `//[^\n]*` |
| **Block Comments** | `BlockComment` | `/\*([^*] \| \*+[^*/])*\*+/` |
| **Whitespace** | `Whitespace` | `[ \t\r\n\v\f]+` |

## 2. Disambiguation Rules

1. **Longest Match (Maximal Munch)**:
   - At any input position, the lexer consumes the longest possible valid lexeme.
   - Examples:
     - `<=` is scanned as a single `LessEqual` token, never `<` (`Less`) followed by `=` (`Assign`).
     - `++` is scanned as `PlusPlus`, never two `Plus` tokens.
     - `return_val` is scanned as a single `Identifier`, never `KwReturn` followed by `_val`.
2. **Keyword-before-Identifier Priority**:
   - After scanning a full `[a-zA-Z_][a-zA-Z0-9_]*` lexeme, the lexer checks the finite keyword/boolean-literal table before classifying the token as `Identifier`.
   - Examples: `return` → `KwReturn`, `integer` → `KwInteger`, `true` → `BoolLiteral`.

## 3. Trivia Preservation & Error Recovery

- **Trivia (`Whitespace`, `LineComment`, `BlockComment`)**:
  - `Lexer::tokenizeAll()` preserves trivia tokens with exact `SourceLocation` (file, line, column, length) so the AST-level `SyntaxHighlighter` can reconstruct the original source code verbatim and style comments.
  - `Lexer::filterTrivia()` strips trivia before passing tokens to the `Parser`.
- **Error Recovery**:
  - Unknown characters (e.g., `@`, `#`, `$`) emit a `TokenType::Invalid` token with exact `SourceLocation`, report a lexical error to `DiagnosticEngine`, advance past the character, and continue scanning.
  - Unterminated string literals (hitting `\n` or `EOF`), empty/multi-char/unterminated character literals, and unterminated block comments (hitting `EOF` before `*/`) emit `TokenType::Invalid`, report a descriptive error, and allow scanning to continue without crashing.
