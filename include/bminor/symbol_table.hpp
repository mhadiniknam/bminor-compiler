#pragma once

#include "bminor/ast.hpp"
#include "bminor/common.hpp"
#include <memory>
#include <ostream>
#include <string>
#include <unordered_map>
#include <vector>

namespace bminor {

class Scope;

enum class SymbolKind {
    Variable,
    Function,
    Parameter
};

inline std::string symbolKindToString(SymbolKind kind) {
    switch (kind) {
        case SymbolKind::Variable:  return "variable";
        case SymbolKind::Function:  return "function";
        case SymbolKind::Parameter: return "parameter";
    }
    return "unknown";
}

/// Entry in the hierarchical Symbol Table (Phase 2).
struct Symbol {
    std::string name;
    SymbolKind kind = SymbolKind::Variable;
    TypeInfo type;
    Scope* scope = nullptr;
    SourceLocation definitionLoc;
    std::vector<SourceLocation> references;
    std::vector<std::string> paramNames; // For functions (useful for Hover & completion)
    bool isPrototype = false;
    bool hasDefinition = false;
    bool isInitialized = false;
    bool isUsed = false;

    std::string signatureString() const {
        if (kind == SymbolKind::Function) {
            return type.toString();
        }
        return "";
    }
};

/// Lexical scope node forming a tree (Global -> Function -> Block).
class Scope {
public:
    enum class Kind {
        Global,
        Function,
        Block
    };

    Scope(Kind kind, std::string name, Scope* parent, SourceLocation startLoc, SourceLocation endLoc = {});

    Kind kind() const { return kind_; }
    const std::string& name() const { return name_; }
    Scope* parent() const { return parent_; }
    const SourceLocation& startLoc() const { return startLoc_; }
    const SourceLocation& endLoc() const { return endLoc_; }
    void setEndLoc(const SourceLocation& loc) { endLoc_ = loc; }

    const std::vector<std::unique_ptr<Symbol>>& symbols() const { return symbols_; }
    const std::vector<std::unique_ptr<Scope>>& children() const { return children_; }

    /// Adds a symbol to this scope. Returns nullptr if a symbol with the same name
    /// already exists in this scope.
    Symbol* declare(std::unique_ptr<Symbol> sym);

    Symbol* lookupLocal(const std::string& name) const;
    Symbol* lookup(const std::string& name) const;
    Symbol* lookupOuter(const std::string& name) const;

    Scope* addChild(std::unique_ptr<Scope> child);

    bool containsPosition(int line, int column) const;

private:
    Kind kind_;
    std::string name_;
    Scope* parent_ = nullptr;
    SourceLocation startLoc_;
    SourceLocation endLoc_;

    std::vector<std::unique_ptr<Symbol>> symbols_;
    std::unordered_map<std::string, Symbol*> byName_;
    std::vector<std::unique_ptr<Scope>> children_;
};

/// Manages the global scope tree, position queries for IntelliSense, and pretty-printing.
class SymbolTable {
public:
    SymbolTable();

    Scope* globalScope() const { return globalScope_.get(); }

    Scope* createChildScope(Scope* parent,
                            Scope::Kind kind,
                            std::string name,
                            SourceLocation startLoc,
                            SourceLocation endLoc = {});

    /// Finds the innermost scope enclosing (line, column). Falls back to globalScope().
    Scope* findScopeAt(int line, int column) const;

    /// Collects all symbols visible at (line, column), respecting shadowing and
    /// sequential local declaration order.
    std::vector<const Symbol*> visibleSymbolsAt(int line, int column) const;

    /// Finds the symbol defined or referenced at (line, column), if any.
    const Symbol* findSymbolAt(int line, int column) const;

    void dump(std::ostream& os) const;

private:
    std::unique_ptr<Scope> globalScope_;

    Scope* findScopeRecursive(Scope* scope, int line, int column) const;
    const Symbol* findSymbolRecursive(const Scope* scope, int line, int column) const;
    void dumpScope(const Scope* scope, std::ostream& os, int indent) const;
};

} // namespace bminor
