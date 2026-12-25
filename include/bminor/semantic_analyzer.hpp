#pragma once

#include "bminor/ast.hpp"
#include "bminor/common.hpp"
#include "bminor/symbol_table.hpp"
#include <vector>

namespace bminor {

/// Two-pass Semantic Analyzer for B-Minor:
///   Pass 1: Registers top-level variables, function prototypes, and function definitions.
///   Pass 2: Resolves lexical scopes, checks strict B-Minor types, annotates AST nodes,
///           and collects semantic errors/warnings/info diagnostics.
class SemanticAnalyzer {
public:
    SemanticAnalyzer(DiagnosticEngine& diagnostics);

    void analyze(Program* program);

    const SymbolTable& symbolTable() const { return symbolTable_; }
    SymbolTable& symbolTable() { return symbolTable_; }

    /// Locations of semantic errors (can be used by IDE/highlighter).
    const std::vector<SourceLocation>& errorLocations() const { return errorLocations_; }

private:
    DiagnosticEngine& diagnostics_;
    SymbolTable symbolTable_;
    Scope* currentScope_ = nullptr;
    TypeInfo currentReturnType_ = TypeInfo::makeVoid();
    std::vector<SourceLocation> errorLocations_;

    void reportError(const SourceLocation& loc, const std::string& errClass, const std::string& msg);

    TypeInfo resolveTypeNode(const TypeNode* typeNode);

    // Pass 1
    void registerTopLevelDeclarations(Program* program);
    void registerGlobalVar(VarDecl* var);
    void registerFuncSignature(FuncDecl* fn);

    // Pass 2
    void analyzeDecl(Decl* decl);
    void analyzeGlobalVarInit(VarDecl* var);
    void analyzeLocalVar(VarDecl* var);
    void analyzeFuncBody(FuncDecl* fn);

    void analyzeStmt(Stmt* stmt);
    void analyzeBlock(BlockStmt* block, const std::string& scopeLabel, bool createNewScope = true);

    TypeInfo analyzeExpr(Expr* expr, bool isWriteTarget = false);
    TypeInfo analyzeIdentifier(IdentifierExpr* id, bool isWriteTarget);
    TypeInfo analyzeAssign(AssignExpr* assign);
    TypeInfo analyzeBinary(BinaryExpr* bin);
    TypeInfo analyzeUnary(UnaryExpr* un);
    TypeInfo analyzePostfix(PostfixExpr* post);
    TypeInfo analyzeCall(CallExpr* call);
    TypeInfo analyzeIndex(IndexExpr* idx);
    TypeInfo analyzeArrayInit(ArrayInitExpr* arr, const TypeInfo* expectedElemType = nullptr);

    void checkUnusedSymbols(const Scope* scope);
};

} // namespace bminor
