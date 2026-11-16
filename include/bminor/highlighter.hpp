#pragma once

#include "bminor/ast.hpp"
#include "bminor/token.hpp"
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace bminor {

enum class HighlightCategory {
    Keyword,      // Bold blue
    TypeName,     // Teal / cyan
    Variable,     // White / default
    FunctionName, // Yellow / gold
    IntLiteral,   // Orange
    StringOrChar, // Warm green
    BoolLiteral,  // Orange
    Operator,     // Light gray
    Delimiter,    // Default / subtle
    Comment,      // Dim gray, italic
    Error,        // Red underline
    Whitespace    // Unstyled
};

/// AST-level Syntax Highlighter for B-Minor.
/// Walks the AST to distinguish function names from variables and marks errors,
/// then renders the exact source code in ANSI terminal or standalone HTML/CSS.
class SyntaxHighlighter {
public:
    SyntaxHighlighter(const std::vector<Token>& allTokens,
                      const Program* ast,
                      const std::vector<SourceLocation>& syntaxErrorLocations = {});

    std::string renderAnsi() const;
    std::string renderHtml(const std::string& title = "B-Minor Syntax Highlighting") const;

private:
    const std::vector<Token>& allTokens_;
    std::map<std::pair<int, int>, HighlightCategory> astOverrides_;

    void collectAstOverrides(const Program* program,
                             const std::vector<SourceLocation>& syntaxErrorLocations);
    void visitDecl(const Decl* decl);
    void visitStmt(const Stmt* stmt);
    void visitExpr(const Expr* expr);
    void visitType(const TypeNode* type);

    void setOverride(const SourceLocation& loc, HighlightCategory cat);
    HighlightCategory classifyToken(const Token& tok) const;

    static std::string ansiPrefix(HighlightCategory cat);
    static std::string htmlClass(HighlightCategory cat);
    static std::string escapeHtml(const std::string& text);
};

} // namespace bminor
