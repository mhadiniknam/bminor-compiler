#pragma once

#include "bminor/common.hpp"
#include "bminor/token.hpp"
#include <string>
#include <vector>

namespace bminor {

/// Hand-crafted DFA-based Lexical Analyzer for B-Minor.
/// Implements Maximal Munch (Longest Match), Keyword-before-Identifier priority,
/// and non-fatal error recovery (producing INVALID tokens and continuing).
class Lexer {
public:
    Lexer(std::string source, std::string filename, DiagnosticEngine& diagnostics);

    /// Tokenizes the entire input stream, including trivia (whitespace and comments)
    /// and a trailing Eof token.
    std::vector<Token> tokenizeAll();

    /// Tokenizes and filters out trivia (whitespace and comments) for the Parser,
    /// while keeping Eof at the end.
    static std::vector<Token> filterTrivia(const std::vector<Token>& allTokens);

private:
    std::string source_;
    std::string filename_;
    DiagnosticEngine& diagnostics_;

    size_t pos_ = 0;
    int line_ = 1;
    int column_ = 1;

    bool isAtEnd() const { return pos_ >= source_.size(); }
    char peek(size_t offset = 0) const;
    char advance();

    SourceLocation currentLocation() const;
    Token makeToken(TokenType type, size_t startPos, int startLine, int startCol) const;

    Token scanNextToken();
    Token scanWhitespace(size_t startPos, int startLine, int startCol);
    Token scanLineComment(size_t startPos, int startLine, int startCol);
    Token scanBlockComment(size_t startPos, int startLine, int startCol);
    Token scanIdentifierOrKeyword(size_t startPos, int startLine, int startCol);
    Token scanNumber(size_t startPos, int startLine, int startCol);
    Token scanString(size_t startPos, int startLine, int startCol);
    Token scanChar(size_t startPos, int startLine, int startCol);
    Token scanOperatorOrDelimiter(size_t startPos, int startLine, int startCol);
};

} // namespace bminor
