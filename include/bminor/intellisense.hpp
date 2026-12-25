#pragma once

#include "bminor/ast.hpp"
#include "bminor/common.hpp"
#include "bminor/symbol_table.hpp"
#include "bminor/token.hpp"
#include <optional>
#include <string>
#include <vector>

namespace bminor {

enum class CompletionContextKind {
    StatementOrExpression,
    FunctionArgument,
    TypePosition
};

struct CompletionItem {
    std::string label;
    std::string kind;   // "variable", "parameter", "function", "type"
    std::string detail; // type or function signature
    bool matchesExpectedType = false;
    int score = 0;
};

struct CompletionResult {
    CompletionContextKind contextKind = CompletionContextKind::StatementOrExpression;
    std::string prefix;
    std::optional<std::string> activeFunction;
    std::optional<std::string> expectedType;
    std::vector<CompletionItem> items;
};

struct HoverInfo {
    std::string name;
    std::string kind;
    std::string type;
    std::string signature;
    SourceLocation definitionLoc;
    std::string scopeName;
    bool isInitialized = false;
    bool isUsed = false;
    size_t referenceCount = 0;
};

/// Context-aware IntelliSense engine providing scope-aware code completion
/// (with prefix filtering, expected argument type ranking, and type suggestions)
/// and symbol hover information.
class IntelliSenseEngine {
public:
    IntelliSenseEngine(const std::vector<Token>& allTokens,
                       const SymbolTable& symbolTable);

    CompletionResult completeAt(int line, int column) const;
    std::optional<HoverInfo> hoverAt(int line, int column) const;

private:
    std::vector<Token> codeTokens_; // non-trivia tokens (excluding Eof)
    const SymbolTable& symbolTable_;

    static int matchScore(const std::string& candidate, const std::string& prefix);
};

} // namespace bminor
