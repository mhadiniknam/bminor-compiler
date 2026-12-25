#include "bminor/intellisense.hpp"
#include <algorithm>
#include <cctype>

namespace bminor {

namespace {

std::string toLower(const std::string& s) {
    std::string out = s;
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

bool isBeforePos(const SourceLocation& loc, int line, int col) {
    if (loc.line != line) return loc.line < line;
    return loc.column < col;
}

bool tokenContainsCursor(const Token& tok, int line, int col) {
    if (tok.location.line != line) return false;
    int endCol = tok.location.column + tok.location.length;
    return col >= tok.location.column && col <= endCol;
}

bool isTypePosition(const std::vector<Token>& tokens, int lastIdx) {
    if (lastIdx < 0) return false;
    const Token& prev = tokens[static_cast<size_t>(lastIdx)];
    if (prev.type == TokenType::Colon || prev.type == TokenType::KwFunction) {
        return true;
    }
    // Check `array [ ... ] <cursor>`
    if (prev.type == TokenType::RBracket) {
        int depth = 0;
        for (int i = lastIdx; i >= 0; --i) {
            if (tokens[static_cast<size_t>(i)].type == TokenType::RBracket) ++depth;
            else if (tokens[static_cast<size_t>(i)].type == TokenType::LBracket) {
                --depth;
                if (depth == 0) {
                    return i > 0 && tokens[static_cast<size_t>(i - 1)].type == TokenType::KwArray;
                }
            }
        }
    }
    return false;
}

struct ActiveCallInfo {
    std::string callee;
    size_t argIndex = 0;
};

std::optional<ActiveCallInfo> findEnclosingCall(const std::vector<Token>& tokens, int lastIdx) {
    int parenDepth = 0;
    size_t commaCount = 0;

    for (int i = lastIdx; i >= 0; --i) {
        TokenType t = tokens[static_cast<size_t>(i)].type;
        if (t == TokenType::RParen) {
            ++parenDepth;
        } else if (t == TokenType::LParen) {
            if (parenDepth == 0) {
                if (i > 0 && tokens[static_cast<size_t>(i - 1)].type == TokenType::Identifier) {
                    // Ignore function declarations (`foo: function integer (`)
                    if (i >= 2 && tokens[static_cast<size_t>(i - 2)].type == TokenType::Colon) {
                        return std::nullopt;
                    }
                    return ActiveCallInfo{tokens[static_cast<size_t>(i - 1)].lexeme, commaCount};
                }
                return std::nullopt;
            }
            --parenDepth;
        } else if (t == TokenType::Comma && parenDepth == 0) {
            ++commaCount;
        } else if (t == TokenType::Semicolon || t == TokenType::LBrace || t == TokenType::RBrace) {
            return std::nullopt;
        }
    }
    return std::nullopt;
}

std::string formatFunctionHoverSignature(const Symbol* sym) {
    std::string sig = "function " + sym->name + "(";
    for (size_t i = 0; i < sym->type.paramTypes.size(); ++i) {
        if (i > 0) sig += ", ";
        std::string pname = (i < sym->paramNames.size() && !sym->paramNames[i].empty())
                                ? sym->paramNames[i]
                                : ("arg" + std::to_string(i + 1));
        std::string ptype = sym->type.paramTypes[i] ? sym->type.paramTypes[i]->toString() : "<unknown>";
        sig += pname + ": " + ptype;
    }
    sig += ") -> ";
    sig += sym->type.returnType ? sym->type.returnType->toString() : "<unknown>";
    return sig;
}

} // namespace

IntelliSenseEngine::IntelliSenseEngine(const std::vector<Token>& allTokens,
                                       const SymbolTable& symbolTable)
    : symbolTable_(symbolTable) {
    for (const auto& tok : allTokens) {
        if (!tok.isTrivia() && tok.type != TokenType::Eof) {
            codeTokens_.push_back(tok);
        }
    }
}

int IntelliSenseEngine::matchScore(const std::string& candidate, const std::string& prefix) {
    if (prefix.empty()) return 50;

    if (candidate.rfind(prefix, 0) == 0) {
        return 100 - static_cast<int>(candidate.size() - prefix.size()); // Exact case prefix
    }

    std::string candLow = toLower(candidate);
    std::string prefLow = toLower(prefix);
    if (candLow.rfind(prefLow, 0) == 0) {
        return 80 - static_cast<int>(candidate.size() - prefix.size()); // Case-insensitive prefix
    }

    // Subsequence fuzzy match (e.g. "fact" -> "factorial" or "rv" -> "return_val")
    size_t pi = 0;
    for (char c : candLow) {
        if (pi < prefLow.size() && c == prefLow[pi]) {
            ++pi;
        }
    }
    if (pi == prefLow.size()) {
        return 30;
    }

    return 0;
}

CompletionResult IntelliSenseEngine::completeAt(int line, int column) const {
    CompletionResult result;

    // Locate the token under the cursor (for identifier prefix) and the last token before it.
    int anchorIdx = -1;
    for (size_t i = 0; i < codeTokens_.size(); ++i) {
        const Token& tok = codeTokens_[i];
        if ((tok.type == TokenType::Identifier || tok.isKeyword() || tok.isTypeKeyword() ||
             tok.type == TokenType::BoolLiteral) &&
            tokenContainsCursor(tok, line, column)) {
            int offset = column - tok.location.column;
            if (offset > 0) {
                result.prefix = tok.lexeme.substr(0, static_cast<size_t>(offset));
            }
            anchorIdx = static_cast<int>(i) - 1;
            break;
        }
        if (isBeforePos(tok.location, line, column)) {
            anchorIdx = static_cast<int>(i);
        } else {
            break;
        }
    }

    // 1. Type position (`x: |`, `f: function |`, `array [5] |`)
    if (isTypePosition(codeTokens_, anchorIdx)) {
        result.contextKind = CompletionContextKind::TypePosition;
        static const std::vector<std::string> kTypes = {
            "integer", "boolean", "char", "string", "void", "array"
        };
        for (const auto& tname : kTypes) {
            int score = matchScore(tname, result.prefix);
            if (score > 0) {
                result.items.push_back(CompletionItem{tname, "type", "B-Minor type", false, score});
            }
        }
        std::sort(result.items.begin(), result.items.end(), [](const CompletionItem& a, const CompletionItem& b) {
            if (a.score != b.score) return a.score > b.score;
            return a.label < b.label;
        });
        return result;
    }

    // 2. Check if cursor is inside a function call argument list
    std::optional<TypeInfo> expectedArgType;
    if (auto callInfo = findEnclosingCall(codeTokens_, anchorIdx)) {
        Scope* scope = symbolTable_.findScopeAt(line, column);
        if (Symbol* fnSym = scope->lookup(callInfo->callee)) {
            if (fnSym->kind == SymbolKind::Function &&
                callInfo->argIndex < fnSym->type.paramTypes.size() &&
                fnSym->type.paramTypes[callInfo->argIndex]) {
                result.contextKind = CompletionContextKind::FunctionArgument;
                result.activeFunction = fnSym->name;
                expectedArgType = *fnSym->type.paramTypes[callInfo->argIndex];
                result.expectedType = expectedArgType->toString();
            }
        }
    }

    // 3. Query visible symbols from the enclosing lexical scope
    std::vector<const Symbol*> visible = symbolTable_.visibleSymbolsAt(line, column);
    for (const Symbol* sym : visible) {
        int score = matchScore(sym->name, result.prefix);
        if (score <= 0) continue;

        bool typeMatch = false;
        if (expectedArgType.has_value()) {
            if (sym->type.equals(*expectedArgType)) {
                typeMatch = true;
                score += 200; // Prioritize exact variable/parameter type match
            } else if (sym->kind == SymbolKind::Function && sym->type.returnType &&
                       sym->type.returnType->equals(*expectedArgType)) {
                typeMatch = true;
                score += 150; // Prioritize functions returning the expected type
            }
        }

        std::string detail = (sym->kind == SymbolKind::Function)
                                 ? sym->signatureString()
                                 : sym->type.toString();

        result.items.push_back(CompletionItem{
            sym->name,
            symbolKindToString(sym->kind),
            detail,
            typeMatch,
            score
        });
    }

    std::sort(result.items.begin(), result.items.end(), [](const CompletionItem& a, const CompletionItem& b) {
        if (a.score != b.score) return a.score > b.score;
        return a.label < b.label;
    });

    return result;
}

std::optional<HoverInfo> IntelliSenseEngine::hoverAt(int line, int column) const {
    const Symbol* sym = symbolTable_.findSymbolAt(line, column);
    if (!sym) return std::nullopt;

    HoverInfo info;
    info.name = sym->name;
    info.kind = symbolKindToString(sym->kind);
    info.type = sym->type.toString();
    info.signature = (sym->kind == SymbolKind::Function)
                         ? formatFunctionHoverSignature(sym)
                         : (sym->name + ": " + sym->type.toString());
    info.definitionLoc = sym->definitionLoc;
    info.scopeName = sym->scope ? sym->scope->name() : "Global Scope";
    info.isInitialized = sym->isInitialized;
    info.isUsed = sym->isUsed;
    info.referenceCount = sym->references.size();
    return info;
}

} // namespace bminor
