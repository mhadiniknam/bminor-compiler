#pragma once

#include "bminor/ast.hpp"
#include "bminor/common.hpp"
#include "bminor/token.hpp"
#include <memory>
#include <vector>

namespace bminor {

/// Recursive-Descent (LL) Parser for B-Minor.
/// Builds an AST with SourceLocation on every node and uses Panic-Mode Recovery
/// to report syntax errors and continue parsing.
class Parser {
public:
    Parser(std::vector<Token> tokens, DiagnosticEngine& diagnostics);

    std::unique_ptr<Program> parseProgram();

    /// Locations of tokens that triggered syntax errors (for AST/IDE error highlighting).
    const std::vector<SourceLocation>& errorLocations() const { return errorLocations_; }

private:
    std::vector<Token> tokens_;
    DiagnosticEngine& diagnostics_;
    size_t current_ = 0;
    std::vector<SourceLocation> errorLocations_;

    // Token navigation
    const Token& peek(size_t offset = 0) const;
    const Token& previous() const;
    bool isAtEnd() const;
    bool check(TokenType type) const;
    bool match(TokenType type);
    const Token& advance();

    bool expect(TokenType type, const std::string& message);
    void reportErrorAtCurrent(const std::string& message,
                              const std::string& errClass = "Unexpected token");
    void synchronize();
    void synchronizeTopLevel();

    // Grammar productions
    DeclPtr parseDeclaration();
    DeclPtr parseVarDecl(const Token& nameTok, TypeNodePtr type);
    DeclPtr parseFuncDecl(const Token& nameTok);
    std::vector<ParamDeclPtr> parseParamList();
    ParamDeclPtr parseParam();
    TypeNodePtr parseType();

    StmtPtr parseStatement();
    StmtPtr parseIfStmt();
    StmtPtr parseForStmt();
    StmtPtr parseWhileStmt();
    StmtPtr parseReturnStmt();
    StmtPtr parsePrintStmt();
    std::unique_ptr<BlockStmt> parseBlockStmt();
    StmtPtr parseExprStmt();

    ExprPtr parseExpr();
    ExprPtr parseAssignment();
    ExprPtr parseLogicalOr();
    ExprPtr parseLogicalAnd();
    ExprPtr parseEqualityAndRelational();
    ExprPtr parseAdditive();
    ExprPtr parseMultiplicative();
    ExprPtr parseExponent();
    ExprPtr parseUnary();
    ExprPtr parsePostfix();
    ExprPtr parsePrimary();
    std::vector<ExprPtr> parseArgList();
};

} // namespace bminor
