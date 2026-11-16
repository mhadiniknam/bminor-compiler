#pragma once

#include <iostream>
#include <string>
#include <vector>

namespace bminor {

/// Position of a token or AST node in the source file.
struct SourceLocation {
    std::string filename;
    int line = 1;
    int column = 1;
    int length = 0;

    std::string toString() const {
        return filename + ":" + std::to_string(line) + ":" + std::to_string(column);
    }
};

struct Diagnostic {
    std::string phase; // "lexical" or "syntax"
    SourceLocation location;
    std::string message;
};

/// Collects lexical and syntax errors so compilation can recover and continue.
class DiagnosticEngine {
public:
    void reportLexError(const SourceLocation& loc, const std::string& msg) {
        errors_.push_back({"lexical", loc, msg});
    }

    void reportSyntaxError(const SourceLocation& loc, const std::string& msg) {
        errors_.push_back({"syntax", loc, msg});
    }

    bool hasErrors() const { return !errors_.empty(); }
    const std::vector<Diagnostic>& diagnostics() const { return errors_; }

    void printAll(std::ostream& os) const {
        for (const auto& d : errors_) {
            os << d.location.toString() << ": error (" << d.phase << "): " << d.message << "\n";
        }
    }

private:
    std::vector<Diagnostic> errors_;
};

} // namespace bminor
