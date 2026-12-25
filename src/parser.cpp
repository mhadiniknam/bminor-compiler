#include "bminor/parser.hpp"
#include <cstdlib>

namespace bminor {

Parser::Parser(std::vector<Token> tokens, DiagnosticEngine& diagnostics)
    : tokens_(std::move(tokens)), diagnostics_(diagnostics) {
    if (tokens_.empty() || tokens_.back().type != TokenType::Eof) {
        tokens_.push_back(Token{TokenType::Eof, "", SourceLocation{}});
    }
}

const Token& Parser::peek(size_t offset) const {
    size_t idx = current_ + offset;
    if (idx >= tokens_.size()) {
        return tokens_.back();
    }
    return tokens_[idx];
}

const Token& Parser::previous() const {
    if (current_ == 0) {
        return tokens_.front();
    }
    return tokens_[current_ - 1];
}

bool Parser::isAtEnd() const {
    return peek().type == TokenType::Eof;
}

bool Parser::check(TokenType type) const {
    return peek().type == type;
}

bool Parser::match(TokenType type) {
    if (!check(type)) {
        return false;
    }
    advance();
    return true;
}

const Token& Parser::advance() {
    if (!isAtEnd()) {
        ++current_;
    }
    return previous();
}

void Parser::reportErrorAtCurrent(const std::string& message, const std::string& errClass) {
    const Token& tok = peek();
    if (tok.type != TokenType::Invalid) {
        diagnostics_.reportSyntaxError(tok.location, message, errClass);
    }
    if (tok.location.length > 0) {
        errorLocations_.push_back(tok.location);
    }
}

bool Parser::expect(TokenType type, const std::string& message) {
    if (check(type)) {
        advance();
        return true;
    }
    std::string errClass = (type == TokenType::RParen || type == TokenType::RBrace ||
                            type == TokenType::RBracket)
                               ? "Missing closing delimiter"
                               : "Unexpected token";
    reportErrorAtCurrent(message + ", got '" + (isAtEnd() ? "EOF" : peek().lexeme) + "'", errClass);
    return false;
}

void Parser::synchronize() {
    while (!isAtEnd()) {
        if (peek().type == TokenType::Semicolon) {
            advance();
            return;
        }
        switch (peek().type) {
            case TokenType::RBrace:
            case TokenType::KwIf:
            case TokenType::KwFor:
            case TokenType::KwWhile:
            case TokenType::KwReturn:
            case TokenType::KwPrint:
                return;
            default:
                break;
        }
        // Also stop if we see the start of a new declaration: IDENT ':'
        if (peek().type == TokenType::Identifier && peek(1).type == TokenType::Colon) {
            return;
        }
        advance();
    }
}

void Parser::synchronizeTopLevel() {
    while (!isAtEnd()) {
        if (peek().type == TokenType::Semicolon) {
            advance();
            return;
        }
        if (peek().type == TokenType::RBrace) {
            advance();
            return;
        }
        if (peek().type == TokenType::Identifier && peek(1).type == TokenType::Colon) {
            return;
        }
        advance();
    }
}

std::unique_ptr<Program> Parser::parseProgram() {
    SourceLocation startLoc = tokens_.front().location;
    auto program = std::make_unique<Program>(startLoc);

    while (!isAtEnd()) {
        if (check(TokenType::Semicolon)) {
            // Tolerate stray top-level semicolons after recovery
            advance();
            continue;
        }
        DeclPtr decl = parseDeclaration();
        if (decl) {
            program->declarations.push_back(std::move(decl));
        } else {
            synchronizeTopLevel();
        }
    }

    return program;
}

DeclPtr Parser::parseDeclaration() {
    if (!check(TokenType::Identifier)) {
        reportErrorAtCurrent("expected declaration identifier, got '" +
                             (isAtEnd() ? "EOF" : peek().lexeme) + "'");
        return nullptr;
    }

    Token nameTok = advance();
    if (!expect(TokenType::Colon, "expected ':' after identifier '" + nameTok.lexeme + "'")) {
        return nullptr;
    }

    if (check(TokenType::KwFunction)) {
        return parseFuncDecl(nameTok);
    }

    TypeNodePtr type = parseType();
    if (!type) {
        return nullptr;
    }
    return parseVarDecl(nameTok, std::move(type));
}

DeclPtr Parser::parseVarDecl(const Token& nameTok, TypeNodePtr type) {
    ExprPtr init = nullptr;
    if (match(TokenType::Assign)) {
        init = parseExpr();
    }
    if (!expect(TokenType::Semicolon, "expected ';' after variable declaration")) {
        synchronize();
    }
    return std::make_unique<VarDecl>(
        nameTok.location, nameTok.lexeme, nameTok.location, std::move(type), std::move(init));
}

DeclPtr Parser::parseFuncDecl(const Token& nameTok) {
    advance(); // consume 'function'
    TypeNodePtr retType = parseType();
    if (!retType) {
        return nullptr;
    }

    if (!expect(TokenType::LParen, "expected '(' after function return type")) {
        return nullptr;
    }

    std::vector<ParamDeclPtr> params;
    if (!check(TokenType::RParen)) {
        params = parseParamList();
    }

    if (!expect(TokenType::RParen, "expected ')' after parameter list")) {
        // Attempt to continue to body if '{' or '=' follows
    }

    std::unique_ptr<BlockStmt> body = nullptr;
    if (match(TokenType::Assign)) {
        body = parseBlockStmt();
    } else if (match(TokenType::Semicolon)) {
        // Function prototype
    } else {
        reportErrorAtCurrent("expected '=' or ';' after function signature, got '" +
                             (isAtEnd() ? "EOF" : peek().lexeme) + "'");
        if (check(TokenType::LBrace)) {
            body = parseBlockStmt();
        }
    }

    return std::make_unique<FuncDecl>(
        nameTok.location,
        nameTok.lexeme,
        nameTok.location,
        std::move(retType),
        std::move(params),
        std::move(body));
}

std::vector<ParamDeclPtr> Parser::parseParamList() {
    std::vector<ParamDeclPtr> params;
    do {
        ParamDeclPtr p = parseParam();
        if (p) {
            params.push_back(std::move(p));
        } else {
            // Skip until ',' or ')'
            while (!isAtEnd() && !check(TokenType::Comma) && !check(TokenType::RParen)) {
                advance();
            }
        }
    } while (match(TokenType::Comma));
    return params;
}

ParamDeclPtr Parser::parseParam() {
    if (!check(TokenType::Identifier)) {
        reportErrorAtCurrent("expected parameter name, got '" +
                             (isAtEnd() ? "EOF" : peek().lexeme) + "'");
        return nullptr;
    }
    Token nameTok = advance();
    if (!expect(TokenType::Colon, "expected ':' after parameter name")) {
        return nullptr;
    }
    TypeNodePtr type = parseType();
    if (!type) {
        return nullptr;
    }
    return std::make_unique<ParamDecl>(
        nameTok.location, nameTok.lexeme, nameTok.location, std::move(type));
}

TypeNodePtr Parser::parseType() {
    const Token& tok = peek();
    if (match(TokenType::KwInteger)) {
        return std::make_unique<TypeNode>(tok.location, TypeNode::BaseKind::Integer);
    }
    if (match(TokenType::KwBoolean)) {
        return std::make_unique<TypeNode>(tok.location, TypeNode::BaseKind::Boolean);
    }
    if (match(TokenType::KwChar)) {
        return std::make_unique<TypeNode>(tok.location, TypeNode::BaseKind::Char);
    }
    if (match(TokenType::KwString)) {
        return std::make_unique<TypeNode>(tok.location, TypeNode::BaseKind::String);
    }
    if (match(TokenType::KwVoid)) {
        return std::make_unique<TypeNode>(tok.location, TypeNode::BaseKind::Void);
    }
    if (match(TokenType::KwArray)) {
        SourceLocation arrLoc = tok.location;
        if (!expect(TokenType::LBracket, "expected '[' after 'array'")) {
            return nullptr;
        }
        ExprPtr sizeExpr = nullptr;
        if (!check(TokenType::RBracket)) {
            sizeExpr = parseExpr();
        }
        expect(TokenType::RBracket, "expected ']' in array type");
        TypeNodePtr elemType = parseType();
        if (!elemType) {
            return nullptr;
        }
        return std::make_unique<TypeNode>(
            arrLoc, TypeNode::BaseKind::Array, std::move(sizeExpr), std::move(elemType));
    }

    reportErrorAtCurrent("expected type specifier, got '" +
                         (isAtEnd() ? "EOF" : tok.lexeme) + "'");
    return nullptr;
}

StmtPtr Parser::parseStatement() {
    if (check(TokenType::LBrace)) {
        return parseBlockStmt();
    }
    if (check(TokenType::KwIf)) {
        return parseIfStmt();
    }
    if (check(TokenType::KwFor)) {
        return parseForStmt();
    }
    if (check(TokenType::KwWhile)) {
        return parseWhileStmt();
    }
    if (check(TokenType::KwReturn)) {
        return parseReturnStmt();
    }
    if (check(TokenType::KwPrint)) {
        return parsePrintStmt();
    }
    if (check(TokenType::Identifier) && peek(1).type == TokenType::Colon) {
        return parseDeclaration();
    }
    if (match(TokenType::Semicolon)) {
        // Empty statement
        return std::make_unique<ExprStmt>(previous().location, nullptr);
    }
    return parseExprStmt();
}

StmtPtr Parser::parseIfStmt() {
    Token ifTok = advance(); // 'if'
    expect(TokenType::LParen, "expected '(' after 'if'");
    ExprPtr cond = parseExpr();
    expect(TokenType::RParen, "expected ')' after if condition");
    StmtPtr thenBr = parseStatement();
    StmtPtr elseBr = nullptr;
    if (match(TokenType::KwElse)) {
        elseBr = parseStatement();
    }
    return std::make_unique<IfStmt>(
        ifTok.location, std::move(cond), std::move(thenBr), std::move(elseBr));
}

StmtPtr Parser::parseForStmt() {
    Token forTok = advance(); // 'for'
    expect(TokenType::LParen, "expected '(' after 'for'");

    ExprPtr init = nullptr;
    if (!check(TokenType::Semicolon)) {
        init = parseExpr();
    }
    expect(TokenType::Semicolon, "expected ';' after for-loop initializer");

    ExprPtr cond = nullptr;
    if (!check(TokenType::Semicolon)) {
        cond = parseExpr();
    }
    expect(TokenType::Semicolon, "expected ';' after for-loop condition");

    ExprPtr step = nullptr;
    if (!check(TokenType::RParen)) {
        step = parseExpr();
    }
    expect(TokenType::RParen, "expected ')' after for-loop clauses");

    StmtPtr body = parseStatement();
    return std::make_unique<ForStmt>(
        forTok.location, std::move(init), std::move(cond), std::move(step), std::move(body));
}

StmtPtr Parser::parseWhileStmt() {
    Token whileTok = advance(); // 'while'
    expect(TokenType::LParen, "expected '(' after 'while'");
    ExprPtr cond = parseExpr();
    expect(TokenType::RParen, "expected ')' after while condition");
    StmtPtr body = parseStatement();
    return std::make_unique<WhileStmt>(whileTok.location, std::move(cond), std::move(body));
}

StmtPtr Parser::parseReturnStmt() {
    Token retTok = advance(); // 'return'
    ExprPtr val = nullptr;
    if (!check(TokenType::Semicolon)) {
        val = parseExpr();
    }
    if (!expect(TokenType::Semicolon, "expected ';' after return statement")) {
        synchronize();
    }
    return std::make_unique<ReturnStmt>(retTok.location, std::move(val));
}

StmtPtr Parser::parsePrintStmt() {
    Token printTok = advance(); // 'print'
    std::vector<ExprPtr> args;
    if (!check(TokenType::Semicolon)) {
        args = parseArgList();
    }
    if (!expect(TokenType::Semicolon, "expected ';' after print statement")) {
        synchronize();
    }
    return std::make_unique<PrintStmt>(printTok.location, std::move(args));
}

std::unique_ptr<BlockStmt> Parser::parseBlockStmt() {
    SourceLocation lbraceLoc = peek().location;
    if (!expect(TokenType::LBrace, "expected '{' to start block")) {
        return nullptr;
    }

    std::vector<StmtPtr> stmts;
    while (!isAtEnd() && !check(TokenType::RBrace)) {
        StmtPtr stmt = parseStatement();
        if (stmt) {
            stmts.push_back(std::move(stmt));
        } else {
            synchronize();
        }
    }

    SourceLocation endLoc = previous().location;
    if (expect(TokenType::RBrace, "expected '}' at end of block")) {
        endLoc = previous().location;
    } else if (!tokens_.empty()) {
        endLoc = peek().location;
    }
    return std::make_unique<BlockStmt>(lbraceLoc, std::move(stmts), endLoc);
}

StmtPtr Parser::parseExprStmt() {
    SourceLocation startLoc = peek().location;
    ExprPtr expr = parseExpr();
    if (!expr) {
        synchronize();
        return nullptr;
    }
    if (!expect(TokenType::Semicolon, "expected ';' after expression")) {
        synchronize();
    }
    return std::make_unique<ExprStmt>(startLoc, std::move(expr));
}

ExprPtr Parser::parseExpr() {
    return parseAssignment();
}

ExprPtr Parser::parseAssignment() {
    ExprPtr lhs = parseLogicalOr();
    if (!lhs) {
        return nullptr;
    }

    if (match(TokenType::Assign)) {
        SourceLocation eqLoc = previous().location;
        ExprPtr rhs = parseAssignment(); // right-associative
        return std::make_unique<AssignExpr>(eqLoc, std::move(lhs), std::move(rhs));
    }
    return lhs;
}

ExprPtr Parser::parseLogicalOr() {
    ExprPtr expr = parseLogicalAnd();
    while (expr && match(TokenType::PipePipe)) {
        Token opTok = previous();
        ExprPtr rhs = parseLogicalAnd();
        expr = std::make_unique<BinaryExpr>(opTok.location, opTok.lexeme, std::move(expr), std::move(rhs));
    }
    return expr;
}

ExprPtr Parser::parseLogicalAnd() {
    ExprPtr expr = parseEqualityAndRelational();
    while (expr && match(TokenType::AmpAmp)) {
        Token opTok = previous();
        ExprPtr rhs = parseEqualityAndRelational();
        expr = std::make_unique<BinaryExpr>(opTok.location, opTok.lexeme, std::move(expr), std::move(rhs));
    }
    return expr;
}

ExprPtr Parser::parseEqualityAndRelational() {
    ExprPtr expr = parseAdditive();
    while (expr && (match(TokenType::EqualEqual) || match(TokenType::BangEqual) ||
                    match(TokenType::Less) || match(TokenType::LessEqual) ||
                    match(TokenType::Greater) || match(TokenType::GreaterEqual))) {
        Token opTok = previous();
        ExprPtr rhs = parseAdditive();
        expr = std::make_unique<BinaryExpr>(opTok.location, opTok.lexeme, std::move(expr), std::move(rhs));
    }
    return expr;
}

ExprPtr Parser::parseAdditive() {
    ExprPtr expr = parseMultiplicative();
    while (expr && (match(TokenType::Plus) || match(TokenType::Minus))) {
        Token opTok = previous();
        ExprPtr rhs = parseMultiplicative();
        expr = std::make_unique<BinaryExpr>(opTok.location, opTok.lexeme, std::move(expr), std::move(rhs));
    }
    return expr;
}

ExprPtr Parser::parseMultiplicative() {
    ExprPtr expr = parseExponent();
    while (expr && (match(TokenType::Star) || match(TokenType::Slash) || match(TokenType::Percent))) {
        Token opTok = previous();
        ExprPtr rhs = parseExponent();
        expr = std::make_unique<BinaryExpr>(opTok.location, opTok.lexeme, std::move(expr), std::move(rhs));
    }
    return expr;
}

ExprPtr Parser::parseExponent() {
    ExprPtr base = parseUnary();
    if (!base) {
        return nullptr;
    }
    if (match(TokenType::Caret)) {
        Token opTok = previous();
        ExprPtr exp = parseExponent(); // right-associative
        return std::make_unique<BinaryExpr>(opTok.location, opTok.lexeme, std::move(base), std::move(exp));
    }
    return base;
}

ExprPtr Parser::parseUnary() {
    if (match(TokenType::Minus) || match(TokenType::Bang)) {
        Token opTok = previous();
        ExprPtr operand = parseUnary();
        return std::make_unique<UnaryExpr>(opTok.location, opTok.lexeme, std::move(operand));
    }
    return parsePostfix();
}

ExprPtr Parser::parsePostfix() {
    ExprPtr expr = parsePrimary();
    if (!expr) {
        return nullptr;
    }

    while (true) {
        if (match(TokenType::LParen)) {
            std::vector<ExprPtr> args;
            if (!check(TokenType::RParen)) {
                args = parseArgList();
            }
            expect(TokenType::RParen, "expected ')' after function arguments");

            if (auto* id = dynamic_cast<IdentifierExpr*>(expr.get())) {
                expr = std::make_unique<CallExpr>(
                    id->location, id->name, id->location, std::move(args));
            } else {
                expr = std::make_unique<CallExpr>(
                    expr->location, "<expr>", expr->location, std::move(args));
            }
        } else if (match(TokenType::LBracket)) {
            ExprPtr idx = parseExpr();
            expect(TokenType::RBracket, "expected ']' after array index");
            expr = std::make_unique<IndexExpr>(expr->location, std::move(expr), std::move(idx));
        } else if (match(TokenType::PlusPlus) || match(TokenType::MinusMinus)) {
            Token opTok = previous();
            expr = std::make_unique<PostfixExpr>(opTok.location, opTok.lexeme, std::move(expr));
        } else {
            break;
        }
    }

    return expr;
}

ExprPtr Parser::parsePrimary() {
    if (match(TokenType::IntLiteral)) {
        const Token& tok = previous();
        long long val = std::strtoll(tok.lexeme.c_str(), nullptr, 10);
        return std::make_unique<IntLiteralExpr>(tok.location, val);
    }
    if (match(TokenType::BoolLiteral)) {
        const Token& tok = previous();
        return std::make_unique<BoolLiteralExpr>(tok.location, tok.lexeme == "true");
    }
    if (match(TokenType::CharLiteral)) {
        const Token& tok = previous();
        return std::make_unique<CharLiteralExpr>(tok.location, tok.lexeme);
    }
    if (match(TokenType::StringLiteral)) {
        const Token& tok = previous();
        return std::make_unique<StringLiteralExpr>(tok.location, tok.lexeme);
    }
    if (match(TokenType::Identifier)) {
        const Token& tok = previous();
        return std::make_unique<IdentifierExpr>(tok.location, tok.lexeme);
    }
    if (match(TokenType::LParen)) {
        ExprPtr inner = parseExpr();
        expect(TokenType::RParen, "expected ')' after parenthesized expression");
        return inner;
    }
    if (match(TokenType::LBrace)) {
        SourceLocation lbraceLoc = previous().location;
        std::vector<ExprPtr> elems;
        if (!check(TokenType::RBrace)) {
            elems = parseArgList();
        }
        expect(TokenType::RBrace, "expected '}' after array initializer");
        return std::make_unique<ArrayInitExpr>(lbraceLoc, std::move(elems));
    }

    reportErrorAtCurrent("expected expression, got '" +
                         (isAtEnd() ? "EOF" : peek().lexeme) + "'");
    return nullptr;
}

std::vector<ExprPtr> Parser::parseArgList() {
    std::vector<ExprPtr> args;
    do {
        ExprPtr arg = parseExpr();
        if (arg) {
            args.push_back(std::move(arg));
        }
    } while (match(TokenType::Comma));
    return args;
}

} // namespace bminor
