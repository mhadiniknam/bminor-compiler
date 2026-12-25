#include "bminor/semantic_analyzer.hpp"

namespace bminor {

namespace {

bool isDeclaredBefore(const SourceLocation& declLoc, const SourceLocation& useLoc) {
    if (declLoc.line != useLoc.line) return declLoc.line < useLoc.line;
    return declLoc.column <= useLoc.column;
}

bool isAssignableLValue(const Expr* expr) {
    return dynamic_cast<const IdentifierExpr*>(expr) != nullptr ||
           dynamic_cast<const IndexExpr*>(expr) != nullptr;
}

} // namespace

SemanticAnalyzer::SemanticAnalyzer(DiagnosticEngine& diagnostics)
    : diagnostics_(diagnostics), currentScope_(symbolTable_.globalScope()) {}

void SemanticAnalyzer::reportError(const SourceLocation& loc,
                                   const std::string& errClass,
                                   const std::string& msg) {
    diagnostics_.reportSemanticError(loc, errClass, msg);
    if (loc.length > 0) {
        errorLocations_.push_back(loc);
    }
}

void SemanticAnalyzer::analyze(Program* program) {
    if (!program) return;

    currentScope_ = symbolTable_.globalScope();
    registerTopLevelDeclarations(program);

    for (const auto& decl : program->declarations) {
        analyzeDecl(decl.get());
    }

    checkUnusedSymbols(symbolTable_.globalScope());
}

TypeInfo SemanticAnalyzer::resolveTypeNode(const TypeNode* typeNode) {
    if (!typeNode) return TypeInfo::makeError();

    switch (typeNode->kind) {
        case TypeNode::BaseKind::Integer: return TypeInfo::makeInteger();
        case TypeNode::BaseKind::Boolean: return TypeInfo::makeBoolean();
        case TypeNode::BaseKind::Char:    return TypeInfo::makeChar();
        case TypeNode::BaseKind::String:  return TypeInfo::makeString();
        case TypeNode::BaseKind::Void:    return TypeInfo::makeVoid();
        case TypeNode::BaseKind::Array: {
            std::optional<long long> arrSize;
            if (typeNode->arraySize) {
                TypeInfo szType = analyzeExpr(typeNode->arraySize.get());
                if (!szType.isError() && szType.kind != TypeInfo::Kind::Integer) {
                    reportError(typeNode->arraySize->location,
                                "Type mismatch in array size",
                                "array size must be of type 'integer', got '" + szType.toString() + "'");
                }
                if (auto* intLit = dynamic_cast<IntLiteralExpr*>(typeNode->arraySize.get())) {
                    arrSize = intLit->value;
                }
            }
            TypeInfo elem = resolveTypeNode(typeNode->elementType.get());
            if (elem.kind == TypeInfo::Kind::Void) {
                reportError(typeNode->location,
                            "Invalid array element type",
                            "array elements cannot have type 'void'");
                return TypeInfo::makeError();
            }
            return TypeInfo::makeArray(std::move(elem), arrSize);
        }
    }
    return TypeInfo::makeError();
}

// ============================================================================
// Pass 1: Global Declaration Scan
// ============================================================================

void SemanticAnalyzer::registerTopLevelDeclarations(Program* program) {
    for (const auto& decl : program->declarations) {
        if (auto* var = dynamic_cast<VarDecl*>(decl.get())) {
            registerGlobalVar(var);
        } else if (auto* fn = dynamic_cast<FuncDecl*>(decl.get())) {
            registerFuncSignature(fn);
        }
    }
}

void SemanticAnalyzer::registerGlobalVar(VarDecl* var) {
    TypeInfo varType = resolveTypeNode(var->type.get());
    var->typeAnnotation = varType;

    if (varType.kind == TypeInfo::Kind::Void) {
        reportError(var->nameLocation,
                    "Invalid variable type",
                    "variable '" + var->name + "' cannot have type 'void'");
    }

    if (symbolTable_.globalScope()->lookupLocal(var->name)) {
        reportError(var->nameLocation,
                    "Duplicate declaration",
                    "redeclaration of global variable '" + var->name + "'");
        return;
    }

    auto sym = std::make_unique<Symbol>();
    sym->name = var->name;
    sym->kind = SymbolKind::Variable;
    sym->type = varType;
    sym->definitionLoc = var->nameLocation;
    sym->isInitialized = (var->initializer != nullptr);
    var->resolvedSymbol = symbolTable_.globalScope()->declare(std::move(sym));
}

void SemanticAnalyzer::registerFuncSignature(FuncDecl* fn) {
    TypeInfo retType = resolveTypeNode(fn->returnType.get());
    std::vector<TypeInfo> paramTypes;
    std::vector<std::string> paramNames;
    paramTypes.reserve(fn->params.size());
    paramNames.reserve(fn->params.size());

    for (const auto& p : fn->params) {
        TypeInfo pt = resolveTypeNode(p->type.get());
        if (pt.kind == TypeInfo::Kind::Void) {
            reportError(p->nameLocation,
                        "Invalid parameter type",
                        "parameter '" + p->name + "' cannot have type 'void'");
        }
        p->typeAnnotation = pt;
        paramTypes.push_back(std::move(pt));
        paramNames.push_back(p->name);
    }

    TypeInfo fnType = TypeInfo::makeFunction(std::move(retType), std::move(paramTypes));
    fn->typeAnnotation = fnType;

    Symbol* existing = symbolTable_.globalScope()->lookupLocal(fn->name);
    if (existing) {
        if (existing->kind != SymbolKind::Function) {
            reportError(fn->nameLocation,
                        "Duplicate declaration",
                        "'" + fn->name + "' redeclared as a function");
            return;
        }
        if (!existing->type.equals(fnType)) {
            reportError(fn->nameLocation,
                        "Conflicting function declaration",
                        "signature of '" + fn->name + "' (" + fnType.toString() +
                        ") conflicts with previous declaration (" + existing->type.toString() + ")");
            return;
        }
        if (fn->body != nullptr) {
            if (existing->hasDefinition) {
                reportError(fn->nameLocation,
                            "Duplicate declaration",
                            "redefinition of function '" + fn->name + "'");
                return;
            }
            existing->hasDefinition = true;
            existing->paramNames = std::move(paramNames);
        }
        fn->resolvedSymbol = existing;
        return;
    }

    auto sym = std::make_unique<Symbol>();
    sym->name = fn->name;
    sym->kind = SymbolKind::Function;
    sym->type = fnType;
    sym->definitionLoc = fn->nameLocation;
    sym->paramNames = std::move(paramNames);
    sym->isPrototype = (fn->body == nullptr);
    sym->hasDefinition = (fn->body != nullptr);
    sym->isInitialized = true;
    fn->resolvedSymbol = symbolTable_.globalScope()->declare(std::move(sym));
}

// ============================================================================
// Pass 2: Resolution & Type Checking
// ============================================================================

void SemanticAnalyzer::analyzeDecl(Decl* decl) {
    if (!decl) return;
    if (auto* var = dynamic_cast<VarDecl*>(decl)) {
        if (currentScope_ == symbolTable_.globalScope()) {
            analyzeGlobalVarInit(var);
        } else {
            analyzeLocalVar(var);
        }
    } else if (auto* fn = dynamic_cast<FuncDecl*>(decl)) {
        analyzeFuncBody(fn);
    }
}

void SemanticAnalyzer::analyzeGlobalVarInit(VarDecl* var) {
    if (!var->initializer) return;

    TypeInfo expected = var->typeAnnotation.value_or(TypeInfo::makeError());
    TypeInfo initType;
    if (auto* arrInit = dynamic_cast<ArrayInitExpr*>(var->initializer.get())) {
        const TypeInfo* elemPtr = (expected.kind == TypeInfo::Kind::Array && expected.elementType)
                                      ? expected.elementType.get()
                                      : nullptr;
        initType = analyzeArrayInit(arrInit, elemPtr);
        if (expected.kind == TypeInfo::Kind::Array && expected.arraySize.has_value() &&
            static_cast<long long>(arrInit->elements.size()) != *expected.arraySize) {
            reportError(arrInit->location,
                        "Array initializer size mismatch",
                        "expected " + std::to_string(*expected.arraySize) + " elements, got " +
                        std::to_string(arrInit->elements.size()));
        }
    } else {
        initType = analyzeExpr(var->initializer.get());
    }

    if (!expected.isError() && !initType.isError() && !expected.equals(initType)) {
        reportError(var->initializer->location,
                    "Type mismatch in assignment",
                    "cannot initialize '" + expected.toString() + "' with '" + initType.toString() + "'");
    }
}

void SemanticAnalyzer::analyzeLocalVar(VarDecl* var) {
    TypeInfo varType = resolveTypeNode(var->type.get());
    var->typeAnnotation = varType;

    if (varType.kind == TypeInfo::Kind::Void) {
        reportError(var->nameLocation,
                    "Invalid variable type",
                    "variable '" + var->name + "' cannot have type 'void'");
    }

    if (var->initializer) {
        TypeInfo initType;
        if (auto* arrInit = dynamic_cast<ArrayInitExpr*>(var->initializer.get())) {
            const TypeInfo* elemPtr = (varType.kind == TypeInfo::Kind::Array && varType.elementType)
                                          ? varType.elementType.get()
                                          : nullptr;
            initType = analyzeArrayInit(arrInit, elemPtr);
        } else {
            initType = analyzeExpr(var->initializer.get());
        }
        if (!varType.isError() && !initType.isError() && !varType.equals(initType)) {
            reportError(var->initializer->location,
                        "Type mismatch in assignment",
                        "cannot initialize '" + varType.toString() + "' with '" + initType.toString() + "'");
        }
    }

    if (currentScope_->lookupLocal(var->name)) {
        reportError(var->nameLocation,
                    "Duplicate declaration",
                    "redeclaration of '" + var->name + "' in the same scope");
        return;
    }

    if (Symbol* shadowed = currentScope_->lookupOuter(var->name)) {
        diagnostics_.reportSemanticWarning(
            var->nameLocation,
            "Variable shadows outer declaration",
            "variable '" + var->name + "' shadows outer declaration at " +
            shadowed->definitionLoc.toString());
    }

    auto sym = std::make_unique<Symbol>();
    sym->name = var->name;
    sym->kind = SymbolKind::Variable;
    sym->type = varType;
    sym->definitionLoc = var->nameLocation;
    sym->isInitialized = (var->initializer != nullptr);
    var->resolvedSymbol = currentScope_->declare(std::move(sym));
}

void SemanticAnalyzer::analyzeFuncBody(FuncDecl* fn) {
    if (!fn->body) return; // Prototype only

    TypeInfo prevRet = currentReturnType_;
    if (fn->typeAnnotation && fn->typeAnnotation->returnType) {
        currentReturnType_ = *fn->typeAnnotation->returnType;
    } else {
        currentReturnType_ = TypeInfo::makeError();
    }

    Scope* fnScope = symbolTable_.createChildScope(
        symbolTable_.globalScope(),
        Scope::Kind::Function,
        "Function Scope [" + fn->name + "]",
        fn->body->location,
        fn->body->endLocation);

    Scope* savedScope = currentScope_;
    currentScope_ = fnScope;

    for (const auto& p : fn->params) {
        TypeInfo pt = p->typeAnnotation.value_or(resolveTypeNode(p->type.get()));
        if (fnScope->lookupLocal(p->name)) {
            reportError(p->nameLocation,
                        "Duplicate declaration",
                        "duplicate parameter name '" + p->name + "'");
            continue;
        }
        if (Symbol* shadowed = fnScope->lookupOuter(p->name)) {
            diagnostics_.reportSemanticWarning(
                p->nameLocation,
                "Variable shadows outer declaration",
                "parameter '" + p->name + "' shadows outer declaration at " +
                shadowed->definitionLoc.toString());
        }
        auto paramSym = std::make_unique<Symbol>();
        paramSym->name = p->name;
        paramSym->kind = SymbolKind::Parameter;
        paramSym->type = pt;
        paramSym->definitionLoc = p->nameLocation;
        paramSym->isInitialized = true;
        p->resolvedSymbol = fnScope->declare(std::move(paramSym));
    }

    // Statements directly inside the function body live in fnScope.
    analyzeBlock(fn->body.get(), "Function Scope [" + fn->name + "]", false);

    currentScope_ = savedScope;
    currentReturnType_ = prevRet;
}

void SemanticAnalyzer::analyzeBlock(BlockStmt* block, const std::string& scopeLabel, bool createNewScope) {
    if (!block) return;

    Scope* savedScope = currentScope_;
    if (createNewScope) {
        currentScope_ = symbolTable_.createChildScope(
            savedScope, Scope::Kind::Block, scopeLabel, block->location, block->endLocation);
    }

    for (const auto& s : block->statements) {
        analyzeStmt(s.get());
    }

    currentScope_ = savedScope;
}

void SemanticAnalyzer::analyzeStmt(Stmt* stmt) {
    if (!stmt) return;

    if (auto* decl = dynamic_cast<Decl*>(stmt)) {
        analyzeDecl(decl);
    } else if (auto* block = dynamic_cast<BlockStmt*>(stmt)) {
        analyzeBlock(block, "Block Scope");
    } else if (auto* ifs = dynamic_cast<IfStmt*>(stmt)) {
        TypeInfo condType = analyzeExpr(ifs->condition.get());
        if (!condType.isError() && condType.kind != TypeInfo::Kind::Boolean) {
            reportError(ifs->condition->location,
                        "Type mismatch in condition",
                        "'if' condition must be 'boolean', got '" + condType.toString() + "'");
        }
        if (auto* thenBlk = dynamic_cast<BlockStmt*>(ifs->thenBranch.get())) {
            analyzeBlock(thenBlk, "Block Scope [if-then]");
        } else {
            analyzeStmt(ifs->thenBranch.get());
        }
        if (ifs->elseBranch) {
            if (auto* elseBlk = dynamic_cast<BlockStmt*>(ifs->elseBranch.get())) {
                analyzeBlock(elseBlk, "Block Scope [if-else]");
            } else {
                analyzeStmt(ifs->elseBranch.get());
            }
        }
    } else if (auto* fors = dynamic_cast<ForStmt*>(stmt)) {
        if (fors->init) analyzeExpr(fors->init.get());
        if (fors->condition) {
            TypeInfo condType = analyzeExpr(fors->condition.get());
            if (!condType.isError() && condType.kind != TypeInfo::Kind::Boolean) {
                reportError(fors->condition->location,
                            "Type mismatch in condition",
                            "'for' condition must be 'boolean', got '" + condType.toString() + "'");
            }
        }
        if (fors->step) analyzeExpr(fors->step.get());
        if (auto* bodyBlk = dynamic_cast<BlockStmt*>(fors->body.get())) {
            analyzeBlock(bodyBlk, "Block Scope [for-body]");
        } else {
            analyzeStmt(fors->body.get());
        }
    } else if (auto* whiles = dynamic_cast<WhileStmt*>(stmt)) {
        TypeInfo condType = analyzeExpr(whiles->condition.get());
        if (!condType.isError() && condType.kind != TypeInfo::Kind::Boolean) {
            reportError(whiles->condition->location,
                        "Type mismatch in condition",
                        "'while' condition must be 'boolean', got '" + condType.toString() + "'");
        }
        if (auto* bodyBlk = dynamic_cast<BlockStmt*>(whiles->body.get())) {
            analyzeBlock(bodyBlk, "Block Scope [while-body]");
        } else {
            analyzeStmt(whiles->body.get());
        }
    } else if (auto* ret = dynamic_cast<ReturnStmt*>(stmt)) {
        if (currentReturnType_.kind == TypeInfo::Kind::Void) {
            if (ret->value) {
                analyzeExpr(ret->value.get());
                reportError(ret->location,
                            "Return type mismatch",
                            "void function cannot return a value");
            }
        } else if (!currentReturnType_.isError()) {
            if (!ret->value) {
                reportError(ret->location,
                            "Return type mismatch",
                            "function must return a value of type '" + currentReturnType_.toString() + "'");
            } else {
                TypeInfo valType = analyzeExpr(ret->value.get());
                if (!valType.isError() && !currentReturnType_.equals(valType)) {
                    reportError(ret->value->location,
                                "Return type mismatch",
                                "expected return type '" + currentReturnType_.toString() +
                                "', got '" + valType.toString() + "'");
                }
            }
        }
    } else if (auto* print = dynamic_cast<PrintStmt*>(stmt)) {
        for (const auto& arg : print->args) {
            TypeInfo t = analyzeExpr(arg.get());
            if (!t.isError() && (t.kind == TypeInfo::Kind::Void ||
                                 t.kind == TypeInfo::Kind::Function ||
                                 t.kind == TypeInfo::Kind::Array)) {
                reportError(arg->location,
                            "Type mismatch in print",
                            "cannot print expression of type '" + t.toString() + "'");
            }
        }
    } else if (auto* exprs = dynamic_cast<ExprStmt*>(stmt)) {
        if (exprs->expr) analyzeExpr(exprs->expr.get());
    }
}

TypeInfo SemanticAnalyzer::analyzeExpr(Expr* expr, bool isWriteTarget) {
    if (!expr) return TypeInfo::makeError();

    TypeInfo result = TypeInfo::makeError();

    if (dynamic_cast<IntLiteralExpr*>(expr)) {
        result = TypeInfo::makeInteger();
    } else if (dynamic_cast<BoolLiteralExpr*>(expr)) {
        result = TypeInfo::makeBoolean();
    } else if (dynamic_cast<CharLiteralExpr*>(expr)) {
        result = TypeInfo::makeChar();
    } else if (dynamic_cast<StringLiteralExpr*>(expr)) {
        result = TypeInfo::makeString();
    } else if (auto* id = dynamic_cast<IdentifierExpr*>(expr)) {
        result = analyzeIdentifier(id, isWriteTarget);
    } else if (auto* assign = dynamic_cast<AssignExpr*>(expr)) {
        result = analyzeAssign(assign);
    } else if (auto* bin = dynamic_cast<BinaryExpr*>(expr)) {
        result = analyzeBinary(bin);
    } else if (auto* un = dynamic_cast<UnaryExpr*>(expr)) {
        result = analyzeUnary(un);
    } else if (auto* post = dynamic_cast<PostfixExpr*>(expr)) {
        result = analyzePostfix(post);
    } else if (auto* call = dynamic_cast<CallExpr*>(expr)) {
        result = analyzeCall(call);
    } else if (auto* idx = dynamic_cast<IndexExpr*>(expr)) {
        result = analyzeIndex(idx);
    } else if (auto* arr = dynamic_cast<ArrayInitExpr*>(expr)) {
        result = analyzeArrayInit(arr);
    }

    expr->typeAnnotation = result;
    return result;
}

TypeInfo SemanticAnalyzer::analyzeIdentifier(IdentifierExpr* id, bool isWriteTarget) {
    Symbol* sym = currentScope_->lookup(id->name);
    if (!sym) {
        reportError(id->location,
                    "Undefined symbol",
                    "undeclared identifier '" + id->name + "'");
        return TypeInfo::makeError();
    }

    // Disallow referencing global variables declared *after* the current usage site.
    if (sym->kind == SymbolKind::Variable && sym->scope == symbolTable_.globalScope() &&
        !isDeclaredBefore(sym->definitionLoc, id->location)) {
        reportError(id->location,
                    "Undefined symbol",
                    "variable '" + id->name + "' used before its declaration at " +
                    sym->definitionLoc.toString());
        return TypeInfo::makeError();
    }

    id->resolvedSymbol = sym;
    sym->references.push_back(id->location);

    if (isWriteTarget) {
        sym->isInitialized = true;
    } else {
        sym->isUsed = true;
        if (sym->kind == SymbolKind::Variable && !sym->isInitialized) {
            diagnostics_.reportSemanticWarning(
                id->location,
                "Use before initialization",
                "variable '" + id->name + "' may be used before being initialized");
        }
    }

    return sym->type;
}

TypeInfo SemanticAnalyzer::analyzeAssign(AssignExpr* assign) {
    if (!isAssignableLValue(assign->target.get())) {
        reportError(assign->target ? assign->target->location : assign->location,
                    "Invalid assignment target",
                    "left-hand side of assignment must be a variable or array element");
        analyzeExpr(assign->target.get());
        analyzeExpr(assign->value.get());
        return TypeInfo::makeError();
    }

    // Evaluate RHS before marking a simple variable LHS as initialized so `x = x + 1`
    // still catches uninitialized `x` on the RHS.
    TypeInfo rhsType = analyzeExpr(assign->value.get());
    TypeInfo lhsType = analyzeExpr(assign->target.get(), /*isWriteTarget=*/true);

    if (lhsType.kind == TypeInfo::Kind::Function) {
        reportError(assign->target->location,
                    "Invalid assignment target",
                    "cannot assign to a function");
        return TypeInfo::makeError();
    }

    if (!lhsType.isError() && !rhsType.isError() && !lhsType.equals(rhsType)) {
        reportError(assign->location,
                    "Type mismatch in assignment",
                    "cannot assign '" + rhsType.toString() + "' to '" + lhsType.toString() + "'");
        return TypeInfo::makeError();
    }

    return lhsType.isError() ? TypeInfo::makeError() : lhsType;
}

TypeInfo SemanticAnalyzer::analyzeBinary(BinaryExpr* bin) {
    TypeInfo lhs = analyzeExpr(bin->left.get());
    TypeInfo rhs = analyzeExpr(bin->right.get());

    const std::string& op = bin->op;
    bool isArith = (op == "+" || op == "-" || op == "*" || op == "/" || op == "%" || op == "^");
    bool isLogic = (op == "&&" || op == "||");
    bool isRel   = (op == "<" || op == "<=" || op == ">" || op == ">=");
    bool isEq    = (op == "==" || op == "!=");

    if (lhs.isError() || rhs.isError()) {
        return TypeInfo::makeError();
    }

    if (isArith) {
        if (lhs.kind != TypeInfo::Kind::Integer || rhs.kind != TypeInfo::Kind::Integer) {
            reportError(bin->location,
                        "Type mismatch in arithmetic expression",
                        "operator '" + op + "' requires 'integer' operands, got '" +
                        lhs.toString() + "' and '" + rhs.toString() + "'");
            return TypeInfo::makeError();
        }
        return TypeInfo::makeInteger();
    }

    if (isLogic) {
        if (lhs.kind != TypeInfo::Kind::Boolean || rhs.kind != TypeInfo::Kind::Boolean) {
            reportError(bin->location,
                        "Type mismatch in logical expression",
                        "operator '" + op + "' requires 'boolean' operands, got '" +
                        lhs.toString() + "' and '" + rhs.toString() + "'");
            return TypeInfo::makeError();
        }
        return TypeInfo::makeBoolean();
    }

    if (isRel) {
        if (lhs.kind != TypeInfo::Kind::Integer || rhs.kind != TypeInfo::Kind::Integer) {
            reportError(bin->location,
                        "Type mismatch in comparison",
                        "relational operator '" + op + "' requires 'integer' operands, got '" +
                        lhs.toString() + "' and '" + rhs.toString() + "'");
            return TypeInfo::makeError();
        }
        return TypeInfo::makeBoolean();
    }

    if (isEq) {
        if (!lhs.isEqualityComparable() || !rhs.isEqualityComparable() || !lhs.equals(rhs)) {
            reportError(bin->location,
                        "Type mismatch in equality comparison",
                        "operator '" + op + "' cannot compare '" + lhs.toString() +
                        "' and '" + rhs.toString() + "'");
            return TypeInfo::makeError();
        }
        return TypeInfo::makeBoolean();
    }

    return TypeInfo::makeError();
}

TypeInfo SemanticAnalyzer::analyzeUnary(UnaryExpr* un) {
    TypeInfo opType = analyzeExpr(un->operand.get());
    if (opType.isError()) return TypeInfo::makeError();

    if (un->op == "-") {
        if (opType.kind != TypeInfo::Kind::Integer) {
            reportError(un->location,
                        "Type mismatch in unary expression",
                        "unary '-' requires 'integer' operand, got '" + opType.toString() + "'");
            return TypeInfo::makeError();
        }
        return TypeInfo::makeInteger();
    }

    if (un->op == "!") {
        if (opType.kind != TypeInfo::Kind::Boolean) {
            reportError(un->location,
                        "Type mismatch in unary expression",
                        "unary '!' requires 'boolean' operand, got '" + opType.toString() + "'");
            return TypeInfo::makeError();
        }
        return TypeInfo::makeBoolean();
    }

    return TypeInfo::makeError();
}

TypeInfo SemanticAnalyzer::analyzePostfix(PostfixExpr* post) {
    if (!isAssignableLValue(post->operand.get())) {
        reportError(post->location,
                    "Invalid postfix operand",
                    "operator '" + post->op + "' requires a variable or array element");
        analyzeExpr(post->operand.get());
        return TypeInfo::makeError();
    }

    TypeInfo opType = analyzeExpr(post->operand.get());
    if (opType.isError()) return TypeInfo::makeError();

    if (opType.kind != TypeInfo::Kind::Integer) {
        reportError(post->location,
                    "Type mismatch in postfix expression",
                    "operator '" + post->op + "' requires 'integer' operand, got '" + opType.toString() + "'");
        return TypeInfo::makeError();
    }
    return TypeInfo::makeInteger();
}

TypeInfo SemanticAnalyzer::analyzeCall(CallExpr* call) {
    std::vector<TypeInfo> argTypes;
    argTypes.reserve(call->args.size());
    for (const auto& arg : call->args) {
        argTypes.push_back(analyzeExpr(arg.get()));
    }

    Symbol* sym = currentScope_->lookup(call->callee);
    if (!sym) {
        reportError(call->calleeLocation,
                    "Undefined symbol",
                    "undeclared function '" + call->callee + "'");
        return TypeInfo::makeError();
    }

    call->resolvedSymbol = sym;
    sym->references.push_back(call->calleeLocation);
    sym->isUsed = true;

    if (sym->kind != SymbolKind::Function || sym->type.kind != TypeInfo::Kind::Function) {
        reportError(call->calleeLocation,
                    "Type mismatch in function call",
                    "'" + call->callee + "' is not a function");
        return TypeInfo::makeError();
    }

    const auto& paramTypes = sym->type.paramTypes;
    if (argTypes.size() != paramTypes.size()) {
        reportError(call->location,
                    "Wrong number of arguments",
                    "function '" + call->callee + "' expects " + std::to_string(paramTypes.size()) +
                    " argument(s), got " + std::to_string(argTypes.size()));
    }

    size_t count = std::min(argTypes.size(), paramTypes.size());
    for (size_t i = 0; i < count; ++i) {
        if (!argTypes[i].isError() && paramTypes[i] && !paramTypes[i]->isError() &&
            !argTypes[i].equals(*paramTypes[i])) {
            reportError(call->args[i]->location,
                        "Type mismatch in function call",
                        "argument " + std::to_string(i + 1) + " of '" + call->callee +
                        "' expects '" + paramTypes[i]->toString() + "', got '" +
                        argTypes[i].toString() + "'");
        }
    }

    return sym->type.returnType ? *sym->type.returnType : TypeInfo::makeError();
}

TypeInfo SemanticAnalyzer::analyzeIndex(IndexExpr* idx) {
    TypeInfo arrType = analyzeExpr(idx->array.get());
    TypeInfo idxType = analyzeExpr(idx->index.get());

    if (!idxType.isError() && idxType.kind != TypeInfo::Kind::Integer) {
        reportError(idx->index->location,
                    "Type mismatch in array index",
                    "array index must be 'integer', got '" + idxType.toString() + "'");
    }

    if (arrType.isError()) return TypeInfo::makeError();

    if (arrType.kind != TypeInfo::Kind::Array || !arrType.elementType) {
        reportError(idx->array->location,
                    "Type mismatch in array access",
                    "cannot index non-array type '" + arrType.toString() + "'");
        return TypeInfo::makeError();
    }

    return *arrType.elementType;
}

TypeInfo SemanticAnalyzer::analyzeArrayInit(ArrayInitExpr* arr, const TypeInfo* expectedElemType) {
    if (arr->elements.empty()) {
        return expectedElemType ? TypeInfo::makeArray(*expectedElemType, 0) : TypeInfo::makeError();
    }

    TypeInfo firstType = expectedElemType ? *expectedElemType : TypeInfo::makeUnknown();
    for (size_t i = 0; i < arr->elements.size(); ++i) {
        TypeInfo elemType = analyzeExpr(arr->elements[i].get());
        if (elemType.isError()) continue;
        if (firstType.kind == TypeInfo::Kind::Unknown) {
            firstType = elemType;
        } else if (!firstType.equals(elemType)) {
            reportError(arr->elements[i]->location,
                        "Type mismatch in array initializer",
                        "expected element of type '" + firstType.toString() +
                        "', got '" + elemType.toString() + "'");
        }
    }

    if (firstType.isError() || firstType.kind == TypeInfo::Kind::Unknown) {
        return TypeInfo::makeError();
    }
    return TypeInfo::makeArray(firstType, static_cast<long long>(arr->elements.size()));
}

void SemanticAnalyzer::checkUnusedSymbols(const Scope* scope) {
    if (!scope) return;

    for (const auto& sym : scope->symbols()) {
        if ((sym->kind == SymbolKind::Variable || sym->kind == SymbolKind::Parameter) && !sym->isUsed) {
            diagnostics_.reportSemanticInfo(
                sym->definitionLoc,
                "Unused variable",
                symbolKindToString(sym->kind) + " '" + sym->name + "' is declared but never read");
        }
    }

    for (const auto& child : scope->children()) {
        checkUnusedSymbols(child.get());
    }
}

} // namespace bminor
