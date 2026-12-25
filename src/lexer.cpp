#include "bminor/lexer.hpp"
#include <cctype>
#include <unordered_map>

namespace bminor {

namespace {

const std::unordered_map<std::string, TokenType>& keywordMap() {
    static const std::unordered_map<std::string, TokenType> kKeywords = {
        {"array",    TokenType::KwArray},
        {"boolean",  TokenType::KwBoolean},
        {"char",     TokenType::KwChar},
        {"else",     TokenType::KwElse},
        {"false",    TokenType::BoolLiteral},
        {"for",      TokenType::KwFor},
        {"function", TokenType::KwFunction},
        {"if",       TokenType::KwIf},
        {"integer",  TokenType::KwInteger},
        {"print",    TokenType::KwPrint},
        {"return",   TokenType::KwReturn},
        {"string",   TokenType::KwString},
        {"true",     TokenType::BoolLiteral},
        {"void",     TokenType::KwVoid},
        {"while",    TokenType::KwWhile},
    };
    return kKeywords;
}

bool isIdentStart(char c) {
    return (std::isalpha(static_cast<unsigned char>(c)) != 0) || c == '_';
}

bool isIdentContinue(char c) {
    return (std::isalnum(static_cast<unsigned char>(c)) != 0) || c == '_';
}

bool isSpaceChar(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f';
}

} // namespace

Lexer::Lexer(std::string source, std::string filename, DiagnosticEngine& diagnostics)
    : source_(std::move(source)),
      filename_(std::move(filename)),
      diagnostics_(diagnostics) {}

char Lexer::peek(size_t offset) const {
    if (pos_ + offset >= source_.size()) {
        return '\0';
    }
    return source_[pos_ + offset];
}

char Lexer::advance() {
    char c = source_[pos_++];
    if (c == '\n') {
        ++line_;
        column_ = 1;
    } else {
        ++column_;
    }
    return c;
}

SourceLocation Lexer::currentLocation() const {
    return SourceLocation{filename_, line_, column_, 0};
}

Token Lexer::makeToken(TokenType type, size_t startPos, int startLine, int startCol) const {
    std::string lexeme = source_.substr(startPos, pos_ - startPos);
    SourceLocation loc{filename_, startLine, startCol, static_cast<int>(lexeme.size())};
    return Token{type, std::move(lexeme), std::move(loc)};
}

std::vector<Token> Lexer::tokenizeAll() {
    std::vector<Token> tokens;
    while (!isAtEnd()) {
        tokens.push_back(scanNextToken());
    }
    tokens.push_back(Token{TokenType::Eof, "", currentLocation()});
    return tokens;
}

std::vector<Token> Lexer::filterTrivia(const std::vector<Token>& allTokens) {
    std::vector<Token> filtered;
    filtered.reserve(allTokens.size());
    for (const auto& tok : allTokens) {
        if (!tok.isTrivia()) {
            filtered.push_back(tok);
        }
    }
    if (filtered.empty() || filtered.back().type != TokenType::Eof) {
        filtered.push_back(Token{TokenType::Eof, "", SourceLocation{}});
    }
    return filtered;
}

Token Lexer::scanNextToken() {
    size_t startPos = pos_;
    int startLine = line_;
    int startCol = column_;

    char c = peek();

    if (isSpaceChar(c)) {
        return scanWhitespace(startPos, startLine, startCol);
    }

    if (c == '/' && peek(1) == '/') {
        return scanLineComment(startPos, startLine, startCol);
    }

    if (c == '/' && peek(1) == '*') {
        return scanBlockComment(startPos, startLine, startCol);
    }

    if (isIdentStart(c)) {
        return scanIdentifierOrKeyword(startPos, startLine, startCol);
    }

    if (std::isdigit(static_cast<unsigned char>(c)) != 0) {
        return scanNumber(startPos, startLine, startCol);
    }

    if (c == '"') {
        return scanString(startPos, startLine, startCol);
    }

    if (c == '\'') {
        return scanChar(startPos, startLine, startCol);
    }

    return scanOperatorOrDelimiter(startPos, startLine, startCol);
}

Token Lexer::scanWhitespace(size_t startPos, int startLine, int startCol) {
    while (!isAtEnd() && isSpaceChar(peek())) {
        advance();
    }
    return makeToken(TokenType::Whitespace, startPos, startLine, startCol);
}

Token Lexer::scanLineComment(size_t startPos, int startLine, int startCol) {
    advance(); // '/'
    advance(); // '/'
    while (!isAtEnd() && peek() != '\n') {
        advance();
    }
    return makeToken(TokenType::LineComment, startPos, startLine, startCol);
}

Token Lexer::scanBlockComment(size_t startPos, int startLine, int startCol) {
    advance(); // '/'
    advance(); // '*'
    while (!isAtEnd()) {
        if (peek() == '*' && peek(1) == '/') {
            advance(); // '*'
            advance(); // '/'
            return makeToken(TokenType::BlockComment, startPos, startLine, startCol);
        }
        advance();
    }

    Token tok = makeToken(TokenType::Invalid, startPos, startLine, startCol);
    diagnostics_.reportLexError(tok.location, "unterminated block comment", "Unterminated block comment");
    return tok;
}

Token Lexer::scanIdentifierOrKeyword(size_t startPos, int startLine, int startCol) {
    // Maximal Munch: consume the full [a-zA-Z_][a-zA-Z0-9_]* lexeme first.
    while (!isAtEnd() && isIdentContinue(peek())) {
        advance();
    }
    std::string lexeme = source_.substr(startPos, pos_ - startPos);

    // Priority: Keywords take precedence over Identifiers.
    const auto& kw = keywordMap();
    auto it = kw.find(lexeme);
    TokenType type = (it != kw.end()) ? it->second : TokenType::Identifier;

    return Token{type, std::move(lexeme), SourceLocation{filename_, startLine, startCol, static_cast<int>(pos_ - startPos)}};
}

Token Lexer::scanNumber(size_t startPos, int startLine, int startCol) {
    while (!isAtEnd() && std::isdigit(static_cast<unsigned char>(peek())) != 0) {
        advance();
    }
    return makeToken(TokenType::IntLiteral, startPos, startLine, startCol);
}

Token Lexer::scanString(size_t startPos, int startLine, int startCol) {
    advance(); // opening '"'
    while (!isAtEnd()) {
        char c = peek();
        if (c == '"') {
            advance(); // closing '"'
            return makeToken(TokenType::StringLiteral, startPos, startLine, startCol);
        }
        if (c == '\n') {
            // Unterminated string literal before newline
            Token tok = makeToken(TokenType::Invalid, startPos, startLine, startCol);
            diagnostics_.reportLexError(tok.location, "unterminated string literal", "Unterminated string literal");
            return tok;
        }
        if (c == '\\') {
            advance(); // '\'
            if (!isAtEnd() && peek() != '\n') {
                advance(); // escaped character
            }
        } else {
            advance();
        }
    }

    Token tok = makeToken(TokenType::Invalid, startPos, startLine, startCol);
    diagnostics_.reportLexError(tok.location, "unterminated string literal", "Unterminated string literal");
    return tok;
}

Token Lexer::scanChar(size_t startPos, int startLine, int startCol) {
    advance(); // opening '\''

    if (isAtEnd() || peek() == '\n') {
        Token tok = makeToken(TokenType::Invalid, startPos, startLine, startCol);
        diagnostics_.reportLexError(tok.location, "unterminated character literal", "Unterminated character literal");
        return tok;
    }

    if (peek() == '\'') {
        advance(); // closing '\''
        Token tok = makeToken(TokenType::Invalid, startPos, startLine, startCol);
        diagnostics_.reportLexError(tok.location, "empty character literal", "Empty character literal");
        return tok;
    }

    if (peek() == '\\') {
        advance(); // '\'
        if (isAtEnd() || peek() == '\n') {
            Token tok = makeToken(TokenType::Invalid, startPos, startLine, startCol);
            diagnostics_.reportLexError(tok.location, "unterminated character literal", "Unterminated character literal");
            return tok;
        }
        advance(); // escaped char
    } else {
        advance(); // single char
    }

    if (!isAtEnd() && peek() == '\'') {
        advance(); // closing '\''
        return makeToken(TokenType::CharLiteral, startPos, startLine, startCol);
    }

    // Consume until closing '\'' or newline/EOF so error recovery stays clean.
    while (!isAtEnd() && peek() != '\'' && peek() != '\n') {
        advance();
    }
    if (!isAtEnd() && peek() == '\'') {
        advance();
        Token tok = makeToken(TokenType::Invalid, startPos, startLine, startCol);
        diagnostics_.reportLexError(tok.location, "multi-character character literal", "Invalid character literal");
        return tok;
    }

    Token tok = makeToken(TokenType::Invalid, startPos, startLine, startCol);
    diagnostics_.reportLexError(tok.location, "unterminated character literal", "Unterminated character literal");
    return tok;
}

Token Lexer::scanOperatorOrDelimiter(size_t startPos, int startLine, int startCol) {
    char c = advance();
    char next = peek();

    // Maximal Munch: check two-character operators before single-character ones.
    switch (c) {
        case '+':
            if (next == '+') {
                advance();
                return makeToken(TokenType::PlusPlus, startPos, startLine, startCol);
            }
            return makeToken(TokenType::Plus, startPos, startLine, startCol);
        case '-':
            if (next == '-') {
                advance();
                return makeToken(TokenType::MinusMinus, startPos, startLine, startCol);
            }
            return makeToken(TokenType::Minus, startPos, startLine, startCol);
        case '*':
            return makeToken(TokenType::Star, startPos, startLine, startCol);
        case '/':
            return makeToken(TokenType::Slash, startPos, startLine, startCol);
        case '%':
            return makeToken(TokenType::Percent, startPos, startLine, startCol);
        case '^':
            return makeToken(TokenType::Caret, startPos, startLine, startCol);
        case '<':
            if (next == '=') {
                advance();
                return makeToken(TokenType::LessEqual, startPos, startLine, startCol);
            }
            return makeToken(TokenType::Less, startPos, startLine, startCol);
        case '>':
            if (next == '=') {
                advance();
                return makeToken(TokenType::GreaterEqual, startPos, startLine, startCol);
            }
            return makeToken(TokenType::Greater, startPos, startLine, startCol);
        case '=':
            if (next == '=') {
                advance();
                return makeToken(TokenType::EqualEqual, startPos, startLine, startCol);
            }
            return makeToken(TokenType::Assign, startPos, startLine, startCol);
        case '!':
            if (next == '=') {
                advance();
                return makeToken(TokenType::BangEqual, startPos, startLine, startCol);
            }
            return makeToken(TokenType::Bang, startPos, startLine, startCol);
        case '&':
            if (next == '&') {
                advance();
                return makeToken(TokenType::AmpAmp, startPos, startLine, startCol);
            }
            break;
        case '|':
            if (next == '|') {
                advance();
                return makeToken(TokenType::PipePipe, startPos, startLine, startCol);
            }
            break;
        case '(': return makeToken(TokenType::LParen, startPos, startLine, startCol);
        case ')': return makeToken(TokenType::RParen, startPos, startLine, startCol);
        case '{': return makeToken(TokenType::LBrace, startPos, startLine, startCol);
        case '}': return makeToken(TokenType::RBrace, startPos, startLine, startCol);
        case '[': return makeToken(TokenType::LBracket, startPos, startLine, startCol);
        case ']': return makeToken(TokenType::RBracket, startPos, startLine, startCol);
        case ':': return makeToken(TokenType::Colon, startPos, startLine, startCol);
        case ';': return makeToken(TokenType::Semicolon, startPos, startLine, startCol);
        case ',': return makeToken(TokenType::Comma, startPos, startLine, startCol);
        default: break;
    }

    Token tok = makeToken(TokenType::Invalid, startPos, startLine, startCol);
    diagnostics_.reportLexError(tok.location, std::string("unexpected character '") + tok.lexeme + "'", "Unrecognized character");
    return tok;
}

} // namespace bminor
