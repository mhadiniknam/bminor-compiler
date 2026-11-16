#pragma once

#include "bminor/common.hpp"
#include <string>

namespace bminor {

enum class TokenType {
    // Keywords (control & declaration)
    KwElse,
    KwFor,
    KwFunction,
    KwIf,
    KwPrint,
    KwReturn,
    KwWhile,

    // Type keywords
    KwArray,
    KwBoolean,
    KwChar,
    KwInteger,
    KwString,
    KwVoid,

    // Identifiers & Literals
    Identifier,
    IntLiteral,
    BoolLiteral,
    CharLiteral,
    StringLiteral,

    // Operators
    Plus,         // +
    Minus,        // -
    Star,         // *
    Slash,        // /
    Percent,      // %
    Caret,        // ^
    PlusPlus,     // ++
    MinusMinus,   // --
    Less,         // <
    LessEqual,    // <=
    Greater,      // >
    GreaterEqual, // >=
    EqualEqual,   // ==
    BangEqual,    // !=
    AmpAmp,       // &&
    PipePipe,     // ||
    Bang,         // !
    Assign,       // =

    // Delimiters
    LParen,       // (
    RParen,       // )
    LBrace,       // {
    RBrace,       // }
    LBracket,     // [
    RBracket,     // ]
    Colon,        // :
    Semicolon,    // ;
    Comma,        // ,

    // Trivia (preserved for exact source reconstruction and comment highlighting)
    Whitespace,
    LineComment,
    BlockComment,

    // Error & End of File
    Invalid,
    Eof
};

struct Token {
    TokenType type = TokenType::Invalid;
    std::string lexeme;
    SourceLocation location;

    bool isTrivia() const {
        return type == TokenType::Whitespace ||
               type == TokenType::LineComment ||
               type == TokenType::BlockComment;
    }

    bool isTypeKeyword() const {
        return type == TokenType::KwArray ||
               type == TokenType::KwBoolean ||
               type == TokenType::KwChar ||
               type == TokenType::KwInteger ||
               type == TokenType::KwString ||
               type == TokenType::KwVoid;
    }

    bool isKeyword() const {
        return type == TokenType::KwElse ||
               type == TokenType::KwFor ||
               type == TokenType::KwFunction ||
               type == TokenType::KwIf ||
               type == TokenType::KwPrint ||
               type == TokenType::KwReturn ||
               type == TokenType::KwWhile;
    }

    bool isOperator() const {
        return type == TokenType::Plus || type == TokenType::Minus ||
               type == TokenType::Star || type == TokenType::Slash ||
               type == TokenType::Percent || type == TokenType::Caret ||
               type == TokenType::PlusPlus || type == TokenType::MinusMinus ||
               type == TokenType::Less || type == TokenType::LessEqual ||
               type == TokenType::Greater || type == TokenType::GreaterEqual ||
               type == TokenType::EqualEqual || type == TokenType::BangEqual ||
               type == TokenType::AmpAmp || type == TokenType::PipePipe ||
               type == TokenType::Bang || type == TokenType::Assign;
    }
};

std::string tokenTypeToString(TokenType type);

} // namespace bminor
