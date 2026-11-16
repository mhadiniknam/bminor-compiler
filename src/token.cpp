#include "bminor/token.hpp"

namespace bminor {

std::string tokenTypeToString(TokenType type) {
    switch (type) {
        case TokenType::KwElse:        return "KW_ELSE";
        case TokenType::KwFor:         return "KW_FOR";
        case TokenType::KwFunction:    return "KW_FUNCTION";
        case TokenType::KwIf:          return "KW_IF";
        case TokenType::KwPrint:       return "KW_PRINT";
        case TokenType::KwReturn:      return "KW_RETURN";
        case TokenType::KwWhile:       return "KW_WHILE";
        case TokenType::KwArray:       return "KW_ARRAY";
        case TokenType::KwBoolean:     return "KW_BOOLEAN";
        case TokenType::KwChar:        return "KW_CHAR";
        case TokenType::KwInteger:     return "KW_INTEGER";
        case TokenType::KwString:      return "KW_STRING";
        case TokenType::KwVoid:        return "KW_VOID";
        case TokenType::Identifier:    return "IDENT";
        case TokenType::IntLiteral:    return "INT";
        case TokenType::BoolLiteral:   return "BOOL";
        case TokenType::CharLiteral:   return "CHAR";
        case TokenType::StringLiteral: return "STRING";
        case TokenType::Plus:          return "PLUS";
        case TokenType::Minus:         return "MINUS";
        case TokenType::Star:          return "STAR";
        case TokenType::Slash:         return "SLASH";
        case TokenType::Percent:       return "PERCENT";
        case TokenType::Caret:         return "CARET";
        case TokenType::PlusPlus:      return "PLUS_PLUS";
        case TokenType::MinusMinus:    return "MINUS_MINUS";
        case TokenType::Less:          return "LESS";
        case TokenType::LessEqual:     return "LESS_EQUAL";
        case TokenType::Greater:       return "GREATER";
        case TokenType::GreaterEqual:  return "GREATER_EQUAL";
        case TokenType::EqualEqual:    return "EQUAL_EQUAL";
        case TokenType::BangEqual:     return "BANG_EQUAL";
        case TokenType::AmpAmp:        return "AMP_AMP";
        case TokenType::PipePipe:      return "PIPE_PIPE";
        case TokenType::Bang:          return "BANG";
        case TokenType::Assign:        return "ASSIGN";
        case TokenType::LParen:        return "LPAREN";
        case TokenType::RParen:        return "RPAREN";
        case TokenType::LBrace:        return "LBRACE";
        case TokenType::RBrace:        return "RBRACE";
        case TokenType::LBracket:      return "LBRACKET";
        case TokenType::RBracket:      return "RBRACKET";
        case TokenType::Colon:         return "COLON";
        case TokenType::Semicolon:     return "SEMICOLON";
        case TokenType::Comma:         return "COMMA";
        case TokenType::Whitespace:    return "WHITESPACE";
        case TokenType::LineComment:   return "LINE_COMMENT";
        case TokenType::BlockComment:  return "BLOCK_COMMENT";
        case TokenType::Invalid:       return "INVALID";
        case TokenType::Eof:           return "EOF";
    }
    return "UNKNOWN";
}

} // namespace bminor
