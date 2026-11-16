#include "bminor/highlighter.hpp"
#include <sstream>

namespace bminor {

SyntaxHighlighter::SyntaxHighlighter(const std::vector<Token>& allTokens,
                                     const Program* ast,
                                     const std::vector<SourceLocation>& syntaxErrorLocations)
    : allTokens_(allTokens) {
    collectAstOverrides(ast, syntaxErrorLocations);
}

void SyntaxHighlighter::setOverride(const SourceLocation& loc, HighlightCategory cat) {
    if (loc.line > 0 && loc.column > 0) {
        astOverrides_[{loc.line, loc.column}] = cat;
    }
}

void SyntaxHighlighter::collectAstOverrides(const Program* program,
                                            const std::vector<SourceLocation>& syntaxErrorLocations) {
    if (program) {
        for (const auto& decl : program->declarations) {
            visitDecl(decl.get());
        }
    }
    for (const auto& errLoc : syntaxErrorLocations) {
        setOverride(errLoc, HighlightCategory::Error);
    }
}

void SyntaxHighlighter::visitDecl(const Decl* decl) {
    if (!decl) return;

    if (const auto* fn = dynamic_cast<const FuncDecl*>(decl)) {
        setOverride(fn->nameLocation, HighlightCategory::FunctionName);
        visitType(fn->returnType.get());
        for (const auto& p : fn->params) {
            if (p) {
                setOverride(p->nameLocation, HighlightCategory::Variable);
                visitType(p->type.get());
            }
        }
        if (fn->body) {
            visitStmt(fn->body.get());
        }
    } else if (const auto* var = dynamic_cast<const VarDecl*>(decl)) {
        setOverride(var->nameLocation, HighlightCategory::Variable);
        visitType(var->type.get());
        visitExpr(var->initializer.get());
    }
}

void SyntaxHighlighter::visitType(const TypeNode* type) {
    if (!type) return;
    if (type->arraySize) {
        visitExpr(type->arraySize.get());
    }
    if (type->elementType) {
        visitType(type->elementType.get());
    }
}

void SyntaxHighlighter::visitStmt(const Stmt* stmt) {
    if (!stmt) return;

    if (const auto* decl = dynamic_cast<const Decl*>(stmt)) {
        visitDecl(decl);
    } else if (const auto* block = dynamic_cast<const BlockStmt*>(stmt)) {
        for (const auto& s : block->statements) {
            visitStmt(s.get());
        }
    } else if (const auto* ifs = dynamic_cast<const IfStmt*>(stmt)) {
        visitExpr(ifs->condition.get());
        visitStmt(ifs->thenBranch.get());
        visitStmt(ifs->elseBranch.get());
    } else if (const auto* fors = dynamic_cast<const ForStmt*>(stmt)) {
        visitExpr(fors->init.get());
        visitExpr(fors->condition.get());
        visitExpr(fors->step.get());
        visitStmt(fors->body.get());
    } else if (const auto* whiles = dynamic_cast<const WhileStmt*>(stmt)) {
        visitExpr(whiles->condition.get());
        visitStmt(whiles->body.get());
    } else if (const auto* rets = dynamic_cast<const ReturnStmt*>(stmt)) {
        visitExpr(rets->value.get());
    } else if (const auto* prints = dynamic_cast<const PrintStmt*>(stmt)) {
        for (const auto& arg : prints->args) {
            visitExpr(arg.get());
        }
    } else if (const auto* exprs = dynamic_cast<const ExprStmt*>(stmt)) {
        visitExpr(exprs->expr.get());
    }
}

void SyntaxHighlighter::visitExpr(const Expr* expr) {
    if (!expr) return;

    if (const auto* id = dynamic_cast<const IdentifierExpr*>(expr)) {
        setOverride(id->location, HighlightCategory::Variable);
    } else if (const auto* call = dynamic_cast<const CallExpr*>(expr)) {
        setOverride(call->calleeLocation, HighlightCategory::FunctionName);
        for (const auto& arg : call->args) {
            visitExpr(arg.get());
        }
    } else if (const auto* assign = dynamic_cast<const AssignExpr*>(expr)) {
        visitExpr(assign->target.get());
        visitExpr(assign->value.get());
    } else if (const auto* bin = dynamic_cast<const BinaryExpr*>(expr)) {
        visitExpr(bin->left.get());
        visitExpr(bin->right.get());
    } else if (const auto* un = dynamic_cast<const UnaryExpr*>(expr)) {
        visitExpr(un->operand.get());
    } else if (const auto* post = dynamic_cast<const PostfixExpr*>(expr)) {
        visitExpr(post->operand.get());
    } else if (const auto* idx = dynamic_cast<const IndexExpr*>(expr)) {
        visitExpr(idx->array.get());
        visitExpr(idx->index.get());
    } else if (const auto* arr = dynamic_cast<const ArrayInitExpr*>(expr)) {
        for (const auto& e : arr->elements) {
            visitExpr(e.get());
        }
    }
}

HighlightCategory SyntaxHighlighter::classifyToken(const Token& tok) const {
    if (tok.type == TokenType::Invalid) {
        return HighlightCategory::Error;
    }

    auto it = astOverrides_.find({tok.location.line, tok.location.column});
    if (it != astOverrides_.end()) {
        return it->second;
    }

    if (tok.type == TokenType::Whitespace) {
        return HighlightCategory::Whitespace;
    }
    if (tok.type == TokenType::LineComment || tok.type == TokenType::BlockComment) {
        return HighlightCategory::Comment;
    }
    if (tok.isKeyword()) {
        return HighlightCategory::Keyword;
    }
    if (tok.isTypeKeyword()) {
        return HighlightCategory::TypeName;
    }
    if (tok.type == TokenType::IntLiteral) {
        return HighlightCategory::IntLiteral;
    }
    if (tok.type == TokenType::BoolLiteral) {
        return HighlightCategory::BoolLiteral;
    }
    if (tok.type == TokenType::StringLiteral || tok.type == TokenType::CharLiteral) {
        return HighlightCategory::StringOrChar;
    }
    if (tok.isOperator()) {
        return HighlightCategory::Operator;
    }
    if (tok.type == TokenType::Identifier) {
        return HighlightCategory::Variable;
    }
    return HighlightCategory::Delimiter;
}

std::string SyntaxHighlighter::ansiPrefix(HighlightCategory cat) {
    switch (cat) {
        case HighlightCategory::Keyword:      return "\x1b[1;34m";    // Bold blue
        case HighlightCategory::TypeName:     return "\x1b[36m";      // Teal / cyan
        case HighlightCategory::Variable:     return "\x1b[97m";      // White
        case HighlightCategory::FunctionName: return "\x1b[33m";      // Yellow / gold
        case HighlightCategory::IntLiteral:   return "\x1b[38;5;208m";// Orange
        case HighlightCategory::StringOrChar: return "\x1b[32m";      // Warm green
        case HighlightCategory::BoolLiteral:  return "\x1b[38;5;208m";// Orange
        case HighlightCategory::Operator:     return "\x1b[37m";      // Light gray
        case HighlightCategory::Delimiter:    return "\x1b[37m";      // Light gray
        case HighlightCategory::Comment:      return "\x1b[2;3;90m";  // Dim gray, italic
        case HighlightCategory::Error:        return "\x1b[4;31m";    // Red underline
        case HighlightCategory::Whitespace:   return "";
    }
    return "";
}

std::string SyntaxHighlighter::htmlClass(HighlightCategory cat) {
    switch (cat) {
        case HighlightCategory::Keyword:      return "kw";
        case HighlightCategory::TypeName:     return "type";
        case HighlightCategory::Variable:     return "var";
        case HighlightCategory::FunctionName: return "fn";
        case HighlightCategory::IntLiteral:   return "lit num";
        case HighlightCategory::StringOrChar: return "lit str";
        case HighlightCategory::BoolLiteral:  return "lit bool";
        case HighlightCategory::Operator:     return "op";
        case HighlightCategory::Delimiter:    return "delim";
        case HighlightCategory::Comment:      return "cmt";
        case HighlightCategory::Error:        return "err";
        case HighlightCategory::Whitespace:   return "";
    }
    return "";
}

std::string SyntaxHighlighter::escapeHtml(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (char c : text) {
        switch (c) {
            case '&':  out += "&amp;"; break;
            case '<':  out += "&lt;"; break;
            case '>':  out += "&gt;"; break;
            case '"':  out += "&quot;"; break;
            case '\'': out += "&#39;"; break;
            default:   out += c; break;
        }
    }
    return out;
}

std::string SyntaxHighlighter::renderAnsi() const {
    std::ostringstream os;
    for (const auto& tok : allTokens_) {
        if (tok.type == TokenType::Eof) {
            continue;
        }
        HighlightCategory cat = classifyToken(tok);
        std::string prefix = ansiPrefix(cat);
        if (prefix.empty()) {
            os << tok.lexeme;
        } else {
            os << prefix << tok.lexeme << "\x1b[0m";
        }
    }
    return os.str();
}

std::string SyntaxHighlighter::renderHtml(const std::string& title) const {
    std::ostringstream os;
    os << "<!DOCTYPE html>\n"
       << "<html lang=\"en\">\n"
       << "<head>\n"
       << "  <meta charset=\"UTF-8\">\n"
       << "  <meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n"
       << "  <title>" << escapeHtml(title) << "</title>\n"
       << "  <style>\n"
       << "    body { background: #1e1e1e; color: #d4d4d4; font-family: 'Fira Code', 'JetBrains Mono', Consolas, monospace; margin: 24px; }\n"
       << "    pre.bminor-code { background: #252526; border: 1px solid #3c3c3c; border-radius: 8px; padding: 16px; overflow-x: auto; line-height: 1.5; font-size: 14px; }\n"
       << "    .kw   { color: #569cd6; font-weight: bold; }\n"
       << "    .type { color: #4ec9b0; }\n"
       << "    .var  { color: #d4d4d4; }\n"
       << "    .fn   { color: #dcdcaa; }\n"
       << "    .lit.num  { color: #f39c12; }\n"
       << "    .lit.bool { color: #f39c12; }\n"
       << "    .lit.str  { color: #98c379; }\n"
       << "    .op   { color: #b0b0b0; }\n"
       << "    .delim{ color: #c5c5c5; }\n"
       << "    .cmt  { color: #7f848e; font-style: italic; }\n"
       << "    .err  { color: #f44747; text-decoration: underline wavy #f44747; }\n"
       << "  </style>\n"
       << "</head>\n"
       << "<body>\n"
       << "<pre class=\"bminor-code\">";

    for (const auto& tok : allTokens_) {
        if (tok.type == TokenType::Eof) {
            continue;
        }
        HighlightCategory cat = classifyToken(tok);
        std::string cls = htmlClass(cat);
        if (cls.empty()) {
            os << escapeHtml(tok.lexeme);
        } else {
            os << "<span class=\"" << cls << "\">" << escapeHtml(tok.lexeme) << "</span>";
        }
    }

    os << "</pre>\n"
       << "</body>\n"
       << "</html>\n";
    return os.str();
}

} // namespace bminor
