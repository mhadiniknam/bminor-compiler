#include "bminor/ast.hpp"

namespace bminor {

namespace {

void pad(std::ostream& os, int indent) {
    for (int i = 0; i < indent; ++i) os << "  ";
}

void dumpHeader(std::ostream& os,
                int indent,
                const char* name,
                const SourceLocation& loc,
                const std::string& detail = "",
                const std::optional<TypeInfo>& typeAnn = std::nullopt) {
    pad(os, indent);
    os << name << "(";
    if (!detail.empty()) os << detail << ", ";
    if (typeAnn.has_value()) os << "type=" << typeAnn->toString() << ", ";
    os << "loc=" << loc.line << ":" << loc.column << ")\n";
}

void dumpLabeled(std::ostream& os, int indent, const char* label, const AstNode* node) {
    if (!node) return;
    pad(os, indent);
    os << label << ":\n";
    node->dump(os, indent + 1);
}

} // namespace

std::string TypeNode::summary() const {
    switch (kind) {
        case BaseKind::Integer: return "integer";
        case BaseKind::Boolean: return "boolean";
        case BaseKind::Char:    return "char";
        case BaseKind::String:  return "string";
        case BaseKind::Void:    return "void";
        case BaseKind::Array:   return "array [] " + (elementType ? elementType->summary() : "<unknown>");
    }
    return "<unknown>";
}

void TypeNode::dump(std::ostream& os, int indent) const {
    dumpHeader(os, indent, "Type", location, summary());
    dumpLabeled(os, indent + 1, "size", arraySize.get());
    if (elementType) elementType->dump(os, indent + 1);
}

void IntLiteralExpr::dump(std::ostream& os, int indent) const {
    dumpHeader(os, indent, "IntLiteral", location, "value=" + std::to_string(value), typeAnnotation);
}

void BoolLiteralExpr::dump(std::ostream& os, int indent) const {
    dumpHeader(os, indent, "BoolLiteral", location, std::string("value=") + (value ? "true" : "false"), typeAnnotation);
}

void CharLiteralExpr::dump(std::ostream& os, int indent) const {
    dumpHeader(os, indent, "CharLiteral", location, "value=" + rawLexeme, typeAnnotation);
}

void StringLiteralExpr::dump(std::ostream& os, int indent) const {
    dumpHeader(os, indent, "StringLiteral", location, "value=" + rawLexeme, typeAnnotation);
}

void IdentifierExpr::dump(std::ostream& os, int indent) const {
    dumpHeader(os, indent, "Identifier", location, "name='" + name + "'", typeAnnotation);
}

void AssignExpr::dump(std::ostream& os, int indent) const {
    dumpHeader(os, indent, "AssignExpr", location, "", typeAnnotation);
    dumpLabeled(os, indent + 1, "target", target.get());
    dumpLabeled(os, indent + 1, "value", value.get());
}

void BinaryExpr::dump(std::ostream& os, int indent) const {
    dumpHeader(os, indent, "BinaryExpr", location, "op='" + op + "'", typeAnnotation);
    dumpLabeled(os, indent + 1, "left", left.get());
    dumpLabeled(os, indent + 1, "right", right.get());
}

void UnaryExpr::dump(std::ostream& os, int indent) const {
    dumpHeader(os, indent, "UnaryExpr", location, "op='" + op + "'", typeAnnotation);
    if (operand) operand->dump(os, indent + 1);
}

void PostfixExpr::dump(std::ostream& os, int indent) const {
    dumpHeader(os, indent, "PostfixExpr", location, "op='" + op + "'", typeAnnotation);
    if (operand) operand->dump(os, indent + 1);
}

void CallExpr::dump(std::ostream& os, int indent) const {
    dumpHeader(os, indent, "CallExpr", calleeLocation, "callee='" + callee + "'", typeAnnotation);
    for (size_t i = 0; i < args.size(); ++i) {
        if (!args[i]) continue;
        pad(os, indent + 1);
        os << "args[" << i << "]:\n";
        args[i]->dump(os, indent + 2);
    }
}

void IndexExpr::dump(std::ostream& os, int indent) const {
    dumpHeader(os, indent, "IndexExpr", location, "", typeAnnotation);
    dumpLabeled(os, indent + 1, "array", array.get());
    dumpLabeled(os, indent + 1, "index", index.get());
}

void ArrayInitExpr::dump(std::ostream& os, int indent) const {
    dumpHeader(os, indent, "ArrayInitExpr", location, "", typeAnnotation);
    for (size_t i = 0; i < elements.size(); ++i) {
        if (!elements[i]) continue;
        pad(os, indent + 1);
        os << "[" << i << "]:\n";
        elements[i]->dump(os, indent + 2);
    }
}

void ParamDecl::dump(std::ostream& os, int indent) const {
    dumpHeader(os, indent, "ParamDecl", location,
               "name='" + name + "', type=" + (type ? type->summary() : "<null>"));
}

void VarDecl::dump(std::ostream& os, int indent) const {
    dumpHeader(os, indent, "VarDecl", location,
               "name='" + name + "', type=" + (type ? type->summary() : "<null>"));
    dumpLabeled(os, indent + 1, "init", initializer.get());
}

void BlockStmt::dump(std::ostream& os, int indent) const {
    dumpHeader(os, indent, "BlockStmt", location);
    for (const auto& s : statements) {
        if (s) s->dump(os, indent + 1);
    }
}

void FuncDecl::dump(std::ostream& os, int indent) const {
    dumpHeader(os, indent, "FuncDecl", location,
               "name='" + name + "', returnType=" + (returnType ? returnType->summary() : "<null>"));
    for (const auto& p : params) {
        if (p) p->dump(os, indent + 1);
    }
    if (body) body->dump(os, indent + 1);
}

void IfStmt::dump(std::ostream& os, int indent) const {
    dumpHeader(os, indent, "IfStmt", location);
    dumpLabeled(os, indent + 1, "cond", condition.get());
    dumpLabeled(os, indent + 1, "then", thenBranch.get());
    dumpLabeled(os, indent + 1, "else", elseBranch.get());
}

void ForStmt::dump(std::ostream& os, int indent) const {
    dumpHeader(os, indent, "ForStmt", location);
    dumpLabeled(os, indent + 1, "init", init.get());
    dumpLabeled(os, indent + 1, "cond", condition.get());
    dumpLabeled(os, indent + 1, "step", step.get());
    dumpLabeled(os, indent + 1, "body", body.get());
}

void WhileStmt::dump(std::ostream& os, int indent) const {
    dumpHeader(os, indent, "WhileStmt", location);
    dumpLabeled(os, indent + 1, "cond", condition.get());
    dumpLabeled(os, indent + 1, "body", body.get());
}

void ReturnStmt::dump(std::ostream& os, int indent) const {
    dumpHeader(os, indent, "ReturnStmt", location);
    dumpLabeled(os, indent + 1, "value", value.get());
}

void PrintStmt::dump(std::ostream& os, int indent) const {
    dumpHeader(os, indent, "PrintStmt", location);
    for (size_t i = 0; i < args.size(); ++i) {
        if (!args[i]) continue;
        pad(os, indent + 1);
        os << "args[" << i << "]:\n";
        args[i]->dump(os, indent + 2);
    }
}

void ExprStmt::dump(std::ostream& os, int indent) const {
    dumpHeader(os, indent, "ExprStmt", location);
    if (expr) expr->dump(os, indent + 1);
}

void Program::dump(std::ostream& os, int indent) const {
    dumpHeader(os, indent, "Program", location);
    for (const auto& d : declarations) {
        if (d) d->dump(os, indent + 1);
    }
}

} // namespace bminor
