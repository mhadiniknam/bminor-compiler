#pragma once

#include "bminor/common.hpp"
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

namespace bminor {

struct Symbol;

/// Full B-Minor semantic type representation (primitives, arrays, functions, error).
struct TypeInfo {
    enum class Kind {
        Integer,
        Boolean,
        Char,
        String,
        Void,
        Array,
        Function,
        Unknown,
        Error
    };

    Kind kind = Kind::Unknown;
    std::shared_ptr<TypeInfo> elementType;              // For Array
    std::optional<long long> arraySize;                 // Optional size for Array
    std::shared_ptr<TypeInfo> returnType;               // For Function
    std::vector<std::shared_ptr<TypeInfo>> paramTypes;  // For Function

    bool isError() const { return kind == Kind::Error || kind == Kind::Unknown; }
    bool isNumeric() const { return kind == Kind::Integer; }
    bool isBoolean() const { return kind == Kind::Boolean; }
    bool isEqualityComparable() const {
        return kind == Kind::Integer || kind == Kind::Boolean ||
               kind == Kind::Char || kind == Kind::String;
    }

    bool equals(const TypeInfo& other) const {
        if (kind != other.kind) return false;
        if (kind == Kind::Array) {
            if (!elementType || !other.elementType) return false;
            return elementType->equals(*other.elementType);
        }
        if (kind == Kind::Function) {
            if (!returnType || !other.returnType) return false;
            if (!returnType->equals(*other.returnType)) return false;
            if (paramTypes.size() != other.paramTypes.size()) return false;
            for (size_t i = 0; i < paramTypes.size(); ++i) {
                if (!paramTypes[i] || !other.paramTypes[i]) return false;
                if (!paramTypes[i]->equals(*other.paramTypes[i])) return false;
            }
            return true;
        }
        return true;
    }

    std::string toString() const {
        switch (kind) {
            case Kind::Integer: return "integer";
            case Kind::Boolean: return "boolean";
            case Kind::Char:    return "char";
            case Kind::String:  return "string";
            case Kind::Void:    return "void";
            case Kind::Unknown: return "<unknown>";
            case Kind::Error:   return "<error>";
            case Kind::Array:
                return "array [" + (arraySize ? std::to_string(*arraySize) : "") + "] " +
                       (elementType ? elementType->toString() : "<unknown>");
            case Kind::Function: {
                std::string s = "(";
                for (size_t i = 0; i < paramTypes.size(); ++i) {
                    if (i > 0) s += ", ";
                    s += paramTypes[i] ? paramTypes[i]->toString() : "<unknown>";
                }
                s += ") -> " + (returnType ? returnType->toString() : "<unknown>");
                return s;
            }
        }
        return "<unknown>";
    }

    static TypeInfo makePrimitive(Kind k) {
        TypeInfo t;
        t.kind = k;
        return t;
    }
    static TypeInfo makeInteger() { return makePrimitive(Kind::Integer); }
    static TypeInfo makeBoolean() { return makePrimitive(Kind::Boolean); }
    static TypeInfo makeChar()    { return makePrimitive(Kind::Char); }
    static TypeInfo makeString()  { return makePrimitive(Kind::String); }
    static TypeInfo makeVoid()    { return makePrimitive(Kind::Void); }
    static TypeInfo makeUnknown() { return makePrimitive(Kind::Unknown); }
    static TypeInfo makeError()   { return makePrimitive(Kind::Error); }
    static TypeInfo makeArray(TypeInfo elem, std::optional<long long> size = std::nullopt) {
        TypeInfo t;
        t.kind = Kind::Array;
        t.elementType = std::make_shared<TypeInfo>(std::move(elem));
        t.arraySize = size;
        return t;
    }
    static TypeInfo makeFunction(TypeInfo ret, std::vector<TypeInfo> params) {
        TypeInfo t;
        t.kind = Kind::Function;
        t.returnType = std::make_shared<TypeInfo>(std::move(ret));
        for (auto& p : params) {
            t.paramTypes.push_back(std::make_shared<TypeInfo>(std::move(p)));
        }
        return t;
    }
};

struct AstNode {
    SourceLocation location;
    std::optional<TypeInfo> typeAnnotation; // nullopt until Semantic Analysis

    explicit AstNode(SourceLocation loc) : location(std::move(loc)) {}
    virtual ~AstNode() = default;

    virtual void dump(std::ostream& os, int indent = 0) const = 0;
};

using AstNodePtr = std::unique_ptr<AstNode>;

// ============================================================================
// Type AST Node
// ============================================================================

struct Expr;
using ExprPtr = std::unique_ptr<Expr>;

struct TypeNode : public AstNode {
    enum class BaseKind {
        Integer,
        Boolean,
        Char,
        String,
        Void,
        Array
    };

    BaseKind kind;
    ExprPtr arraySize;                    // Optional size expression for arrays
    std::unique_ptr<TypeNode> elementType; // For BaseKind::Array

    TypeNode(SourceLocation loc,
             BaseKind k,
             ExprPtr size = nullptr,
             std::unique_ptr<TypeNode> elem = nullptr)
        : AstNode(std::move(loc)),
          kind(k),
          arraySize(std::move(size)),
          elementType(std::move(elem)) {}

    void dump(std::ostream& os, int indent = 0) const override;
    std::string summary() const;
};

using TypeNodePtr = std::unique_ptr<TypeNode>;

// ============================================================================
// Expressions
// ============================================================================

struct Expr : public AstNode {
    using AstNode::AstNode;
};

struct IntLiteralExpr : public Expr {
    long long value;

    IntLiteralExpr(SourceLocation loc, long long val)
        : Expr(std::move(loc)), value(val) {}

    void dump(std::ostream& os, int indent = 0) const override;
};

struct BoolLiteralExpr : public Expr {
    bool value;

    BoolLiteralExpr(SourceLocation loc, bool val)
        : Expr(std::move(loc)), value(val) {}

    void dump(std::ostream& os, int indent = 0) const override;
};

struct CharLiteralExpr : public Expr {
    std::string rawLexeme;

    CharLiteralExpr(SourceLocation loc, std::string raw)
        : Expr(std::move(loc)), rawLexeme(std::move(raw)) {}

    void dump(std::ostream& os, int indent = 0) const override;
};

struct StringLiteralExpr : public Expr {
    std::string rawLexeme;

    StringLiteralExpr(SourceLocation loc, std::string raw)
        : Expr(std::move(loc)), rawLexeme(std::move(raw)) {}

    void dump(std::ostream& os, int indent = 0) const override;
};

struct IdentifierExpr : public Expr {
    std::string name;
    Symbol* resolvedSymbol = nullptr;

    IdentifierExpr(SourceLocation loc, std::string ident)
        : Expr(std::move(loc)), name(std::move(ident)) {}

    void dump(std::ostream& os, int indent = 0) const override;
};

struct AssignExpr : public Expr {
    ExprPtr target;
    ExprPtr value;

    AssignExpr(SourceLocation loc, ExprPtr tgt, ExprPtr val)
        : Expr(std::move(loc)), target(std::move(tgt)), value(std::move(val)) {}

    void dump(std::ostream& os, int indent = 0) const override;
};

struct BinaryExpr : public Expr {
    std::string op;
    ExprPtr left;
    ExprPtr right;

    BinaryExpr(SourceLocation loc, std::string oper, ExprPtr lhs, ExprPtr rhs)
        : Expr(std::move(loc)),
          op(std::move(oper)),
          left(std::move(lhs)),
          right(std::move(rhs)) {}

    void dump(std::ostream& os, int indent = 0) const override;
};

struct UnaryExpr : public Expr {
    std::string op;
    ExprPtr operand;

    UnaryExpr(SourceLocation loc, std::string oper, ExprPtr expr)
        : Expr(std::move(loc)), op(std::move(oper)), operand(std::move(expr)) {}

    void dump(std::ostream& os, int indent = 0) const override;
};

struct PostfixExpr : public Expr {
    std::string op; // "++" or "--"
    ExprPtr operand;

    PostfixExpr(SourceLocation loc, std::string oper, ExprPtr expr)
        : Expr(std::move(loc)), op(std::move(oper)), operand(std::move(expr)) {}

    void dump(std::ostream& os, int indent = 0) const override;
};

struct CallExpr : public Expr {
    std::string callee;
    SourceLocation calleeLocation;
    std::vector<ExprPtr> args;
    Symbol* resolvedSymbol = nullptr;

    CallExpr(SourceLocation loc,
             std::string fnName,
             SourceLocation fnLoc,
             std::vector<ExprPtr> arguments)
        : Expr(std::move(loc)),
          callee(std::move(fnName)),
          calleeLocation(std::move(fnLoc)),
          args(std::move(arguments)) {}

    void dump(std::ostream& os, int indent = 0) const override;
};

struct IndexExpr : public Expr {
    ExprPtr array;
    ExprPtr index;

    IndexExpr(SourceLocation loc, ExprPtr arr, ExprPtr idx)
        : Expr(std::move(loc)), array(std::move(arr)), index(std::move(idx)) {}

    void dump(std::ostream& os, int indent = 0) const override;
};

struct ArrayInitExpr : public Expr {
    std::vector<ExprPtr> elements;

    ArrayInitExpr(SourceLocation loc, std::vector<ExprPtr> elems)
        : Expr(std::move(loc)), elements(std::move(elems)) {}

    void dump(std::ostream& os, int indent = 0) const override;
};

// ============================================================================
// Statements & Declarations
// ============================================================================

struct Stmt : public AstNode {
    using AstNode::AstNode;
};

using StmtPtr = std::unique_ptr<Stmt>;

struct Decl : public Stmt {
    using Stmt::Stmt;
};

using DeclPtr = std::unique_ptr<Decl>;

struct ParamDecl : public AstNode {
    std::string name;
    SourceLocation nameLocation;
    TypeNodePtr type;
    Symbol* resolvedSymbol = nullptr;

    ParamDecl(SourceLocation loc,
              std::string paramName,
              SourceLocation nameLoc,
              TypeNodePtr paramType)
        : AstNode(std::move(loc)),
          name(std::move(paramName)),
          nameLocation(std::move(nameLoc)),
          type(std::move(paramType)) {}

    void dump(std::ostream& os, int indent = 0) const override;
};

using ParamDeclPtr = std::unique_ptr<ParamDecl>;

struct VarDecl : public Decl {
    std::string name;
    SourceLocation nameLocation;
    TypeNodePtr type;
    ExprPtr initializer; // nullable
    Symbol* resolvedSymbol = nullptr;

    VarDecl(SourceLocation loc,
            std::string varName,
            SourceLocation nameLoc,
            TypeNodePtr varType,
            ExprPtr init = nullptr)
        : Decl(std::move(loc)),
          name(std::move(varName)),
          nameLocation(std::move(nameLoc)),
          type(std::move(varType)),
          initializer(std::move(init)) {}

    void dump(std::ostream& os, int indent = 0) const override;
};

struct BlockStmt : public Stmt {
    std::vector<StmtPtr> statements;
    SourceLocation endLocation;

    BlockStmt(SourceLocation loc, std::vector<StmtPtr> stmts, SourceLocation endLoc = {})
        : Stmt(std::move(loc)), statements(std::move(stmts)), endLocation(std::move(endLoc)) {}

    void dump(std::ostream& os, int indent = 0) const override;
};

struct FuncDecl : public Decl {
    std::string name;
    SourceLocation nameLocation;
    TypeNodePtr returnType;
    std::vector<ParamDeclPtr> params;
    std::unique_ptr<BlockStmt> body; // nullptr if prototype
    Symbol* resolvedSymbol = nullptr;

    FuncDecl(SourceLocation loc,
             std::string fnName,
             SourceLocation nameLoc,
             TypeNodePtr retType,
             std::vector<ParamDeclPtr> parameters,
             std::unique_ptr<BlockStmt> fnBody = nullptr)
        : Decl(std::move(loc)),
          name(std::move(fnName)),
          nameLocation(std::move(nameLoc)),
          returnType(std::move(retType)),
          params(std::move(parameters)),
          body(std::move(fnBody)) {}

    void dump(std::ostream& os, int indent = 0) const override;
};

struct IfStmt : public Stmt {
    ExprPtr condition;
    StmtPtr thenBranch;
    StmtPtr elseBranch; // nullable

    IfStmt(SourceLocation loc, ExprPtr cond, StmtPtr thenBr, StmtPtr elseBr = nullptr)
        : Stmt(std::move(loc)),
          condition(std::move(cond)),
          thenBranch(std::move(thenBr)),
          elseBranch(std::move(elseBr)) {}

    void dump(std::ostream& os, int indent = 0) const override;
};

struct ForStmt : public Stmt {
    ExprPtr init;      // nullable
    ExprPtr condition; // nullable
    ExprPtr step;      // nullable
    StmtPtr body;

    ForStmt(SourceLocation loc,
            ExprPtr initExpr,
            ExprPtr condExpr,
            ExprPtr stepExpr,
            StmtPtr bodyStmt)
        : Stmt(std::move(loc)),
          init(std::move(initExpr)),
          condition(std::move(condExpr)),
          step(std::move(stepExpr)),
          body(std::move(bodyStmt)) {}

    void dump(std::ostream& os, int indent = 0) const override;
};

struct WhileStmt : public Stmt {
    ExprPtr condition;
    StmtPtr body;

    WhileStmt(SourceLocation loc, ExprPtr cond, StmtPtr bodyStmt)
        : Stmt(std::move(loc)),
          condition(std::move(cond)),
          body(std::move(bodyStmt)) {}

    void dump(std::ostream& os, int indent = 0) const override;
};

struct ReturnStmt : public Stmt {
    ExprPtr value; // nullable

    ReturnStmt(SourceLocation loc, ExprPtr val = nullptr)
        : Stmt(std::move(loc)), value(std::move(val)) {}

    void dump(std::ostream& os, int indent = 0) const override;
};

struct PrintStmt : public Stmt {
    std::vector<ExprPtr> args;

    PrintStmt(SourceLocation loc, std::vector<ExprPtr> arguments)
        : Stmt(std::move(loc)), args(std::move(arguments)) {}

    void dump(std::ostream& os, int indent = 0) const override;
};

struct ExprStmt : public Stmt {
    ExprPtr expr;

    ExprStmt(SourceLocation loc, ExprPtr expression)
        : Stmt(std::move(loc)), expr(std::move(expression)) {}

    void dump(std::ostream& os, int indent = 0) const override;
};

struct Program : public AstNode {
    std::vector<DeclPtr> declarations;

    explicit Program(SourceLocation loc) : AstNode(std::move(loc)) {}

    void dump(std::ostream& os, int indent = 0) const override;
};

} // namespace bminor
