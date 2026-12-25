#include "bminor/symbol_table.hpp"
#include <unordered_set>

namespace bminor {

namespace {

bool posAfterOrEqual(int line, int col, const SourceLocation& loc) {
    if (line != loc.line) return line > loc.line;
    return col >= loc.column;
}

bool posBeforeOrEqual(int line, int col, const SourceLocation& loc) {
    int endCol = loc.column + (loc.length > 0 ? loc.length : 1);
    if (line != loc.line) return line < loc.line;
    return col <= endCol;
}

bool locCovers(const SourceLocation& loc, int line, int col) {
    if (loc.line != line) return false;
    int len = loc.length > 0 ? loc.length : 1;
    return col >= loc.column && col < loc.column + len;
}

void pad(std::ostream& os, int indent) {
    for (int i = 0; i < indent; ++i) os << "  ";
}

} // namespace

Scope::Scope(Kind kind, std::string name, Scope* parent, SourceLocation startLoc, SourceLocation endLoc)
    : kind_(kind),
      name_(std::move(name)),
      parent_(parent),
      startLoc_(std::move(startLoc)),
      endLoc_(std::move(endLoc)) {}

Symbol* Scope::declare(std::unique_ptr<Symbol> sym) {
    if (!sym) return nullptr;
    if (byName_.find(sym->name) != byName_.end()) {
        return nullptr;
    }
    sym->scope = this;
    Symbol* raw = sym.get();
    byName_[raw->name] = raw;
    symbols_.push_back(std::move(sym));
    return raw;
}

Symbol* Scope::lookupLocal(const std::string& name) const {
    auto it = byName_.find(name);
    return (it != byName_.end()) ? it->second : nullptr;
}

Symbol* Scope::lookup(const std::string& name) const {
    for (const Scope* cur = this; cur != nullptr; cur = cur->parent_) {
        if (Symbol* found = cur->lookupLocal(name)) {
            return found;
        }
    }
    return nullptr;
}

Symbol* Scope::lookupOuter(const std::string& name) const {
    return parent_ ? parent_->lookup(name) : nullptr;
}

Scope* Scope::addChild(std::unique_ptr<Scope> child) {
    Scope* raw = child.get();
    children_.push_back(std::move(child));
    return raw;
}

bool Scope::containsPosition(int line, int column) const {
    if (kind_ == Kind::Global) {
        return true;
    }
    if (startLoc_.line <= 0) {
        return false;
    }
    if (!posAfterOrEqual(line, column, startLoc_)) {
        return false;
    }
    if (endLoc_.line <= 0) {
        return true;
    }
    return posBeforeOrEqual(line, column, endLoc_);
}

SymbolTable::SymbolTable()
    : globalScope_(std::make_unique<Scope>(Scope::Kind::Global, "Global Scope", nullptr, SourceLocation{"", 1, 1, 0})) {}

Scope* SymbolTable::createChildScope(Scope* parent,
                                     Scope::Kind kind,
                                     std::string name,
                                     SourceLocation startLoc,
                                     SourceLocation endLoc) {
    if (!parent) parent = globalScope_.get();
    return parent->addChild(std::make_unique<Scope>(kind, std::move(name), parent, std::move(startLoc), std::move(endLoc)));
}

Scope* SymbolTable::findScopeAt(int line, int column) const {
    return findScopeRecursive(globalScope_.get(), line, column);
}

Scope* SymbolTable::findScopeRecursive(Scope* scope, int line, int column) const {
    for (const auto& child : scope->children()) {
        if (child->containsPosition(line, column)) {
            return findScopeRecursive(child.get(), line, column);
        }
    }
    return scope;
}

std::vector<const Symbol*> SymbolTable::visibleSymbolsAt(int line, int column) const {
    std::vector<const Symbol*> result;
    std::unordered_set<std::string> seen;

    Scope* innermost = findScopeAt(line, column);
    for (const Scope* cur = innermost; cur != nullptr; cur = cur->parent()) {
        for (const auto& sym : cur->symbols()) {
            if (seen.count(sym->name)) {
                continue;
            }
            // Local variables and non-function globals declared *after* the cursor aren't visible yet.
            if (sym->kind != SymbolKind::Function && sym->definitionLoc.line > 0) {
                if (!posAfterOrEqual(line, column, sym->definitionLoc)) {
                    continue;
                }
            }
            seen.insert(sym->name);
            result.push_back(sym.get());
        }
    }
    return result;
}

const Symbol* SymbolTable::findSymbolAt(int line, int column) const {
    return findSymbolRecursive(globalScope_.get(), line, column);
}

const Symbol* SymbolTable::findSymbolRecursive(const Scope* scope, int line, int column) const {
    for (const auto& sym : scope->symbols()) {
        if (locCovers(sym->definitionLoc, line, column)) {
            return sym.get();
        }
        for (const auto& ref : sym->references) {
            if (locCovers(ref, line, column)) {
                return sym.get();
            }
        }
    }
    for (const auto& child : scope->children()) {
        if (const Symbol* found = findSymbolRecursive(child.get(), line, column)) {
            return found;
        }
    }
    return nullptr;
}

void SymbolTable::dump(std::ostream& os) const {
    dumpScope(globalScope_.get(), os, 0);
}

void SymbolTable::dumpScope(const Scope* scope, std::ostream& os, int indent) const {
    pad(os, indent);
    os << scope->name();
    if (scope->kind() != Scope::Kind::Global && scope->startLoc().line > 0) {
        os << " (" << scope->startLoc().line << ":" << scope->startLoc().column;
        if (scope->endLoc().line > 0) {
            os << " - " << scope->endLoc().line << ":" << scope->endLoc().column;
        }
        os << ")";
    }
    os << "\n";

    if (scope->symbols().empty() && scope->children().empty()) {
        pad(os, indent + 1);
        os << "(empty)\n";
        return;
    }

    for (const auto& sym : scope->symbols()) {
        pad(os, indent + 1);
        os << "[" << symbolKindToString(sym->kind) << "] '" << sym->name
           << "' : " << sym->type.toString()
           << "  (defined at " << sym->definitionLoc.line << ":" << sym->definitionLoc.column;
        if (sym->kind == SymbolKind::Function && sym->isPrototype && !sym->hasDefinition) {
            os << ", prototype";
        }
        os << ", init=" << (sym->isInitialized ? "yes" : "no")
           << ", used=" << (sym->isUsed ? "yes" : "no") << ")\n";
        if (!sym->references.empty()) {
            pad(os, indent + 2);
            os << "refs: ";
            for (size_t i = 0; i < sym->references.size(); ++i) {
                if (i > 0) os << ", ";
                os << sym->references[i].line << ":" << sym->references[i].column;
            }
            os << "\n";
        }
    }

    for (const auto& child : scope->children()) {
        dumpScope(child.get(), os, indent + 1);
    }
}

} // namespace bminor
