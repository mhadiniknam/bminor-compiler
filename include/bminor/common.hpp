#pragma once

#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace bminor {

/// Position and span of a token, AST node, or diagnostic in the source file.
struct SourceLocation {
    std::string filename;
    int line = 1;
    int column = 1;
    int length = 0;

    std::string toString() const {
        return filename + ":" + std::to_string(line) + ":" + std::to_string(column);
    }
};

enum class DiagnosticSeverity {
    Error,
    Warning,
    Info
};

inline std::string severityToString(DiagnosticSeverity sev) {
    switch (sev) {
        case DiagnosticSeverity::Error:   return "error";
        case DiagnosticSeverity::Warning: return "warning";
        case DiagnosticSeverity::Info:    return "info";
    }
    return "error";
}

struct Diagnostic {
    DiagnosticSeverity severity = DiagnosticSeverity::Error;
    std::string phase;      // "lexical", "syntax", or "semantic"
    std::string errorClass; // e.g. "Undefined symbol", "Type mismatch in assignment"
    SourceLocation location;
    std::string message;
};

/// Collects structured lexical, syntax, and semantic diagnostics so compilation
/// can recover, report all issues, and emit human- or machine-readable output.
class DiagnosticEngine {
public:
    void report(DiagnosticSeverity severity,
                std::string phase,
                std::string errorClass,
                const SourceLocation& loc,
                std::string message) {
        diagnostics_.push_back(Diagnostic{
            severity, std::move(phase), std::move(errorClass), loc, std::move(message)});
    }

    void reportLexError(const SourceLocation& loc, const std::string& msg,
                        const std::string& errClass = "Lexical error") {
        report(DiagnosticSeverity::Error, "lexical", errClass, loc, msg);
    }

    void reportSyntaxError(const SourceLocation& loc, const std::string& msg,
                           const std::string& errClass = "Syntax error") {
        report(DiagnosticSeverity::Error, "syntax", errClass, loc, msg);
    }

    void reportSemanticError(const SourceLocation& loc, const std::string& errClass,
                             const std::string& msg) {
        report(DiagnosticSeverity::Error, "semantic", errClass, loc, msg);
    }

    void reportSemanticWarning(const SourceLocation& loc, const std::string& errClass,
                               const std::string& msg) {
        report(DiagnosticSeverity::Warning, "semantic", errClass, loc, msg);
    }

    void reportSemanticInfo(const SourceLocation& loc, const std::string& errClass,
                            const std::string& msg) {
        report(DiagnosticSeverity::Info, "semantic", errClass, loc, msg);
    }

    bool hasErrors() const {
        for (const auto& d : diagnostics_) {
            if (d.severity == DiagnosticSeverity::Error) return true;
        }
        return false;
    }

    const std::vector<Diagnostic>& diagnostics() const { return diagnostics_; }
    void clear() { diagnostics_.clear(); }

    void printAll(std::ostream& os) const {
        for (const auto& d : diagnostics_) {
            os << d.location.toString() << ": " << severityToString(d.severity)
               << " (" << d.phase;
            if (!d.errorClass.empty()) {
                os << ": " << d.errorClass;
            }
            os << "): " << d.message << "\n";
        }
    }

    void printJson(std::ostream& os) const {
        os << "[\n";
        for (size_t i = 0; i < diagnostics_.size(); ++i) {
            const auto& d = diagnostics_[i];
            int len = d.location.length > 0 ? d.location.length : 1;
            os << "  {\n"
               << "    \"severity\": \"" << severityToString(d.severity) << "\",\n"
               << "    \"phase\": \"" << escapeJson(d.phase) << "\",\n"
               << "    \"errorClass\": \"" << escapeJson(d.errorClass) << "\",\n"
               << "    \"message\": \"" << escapeJson(d.message) << "\",\n"
               << "    \"file\": \"" << escapeJson(d.location.filename) << "\",\n"
               << "    \"line\": " << d.location.line << ",\n"
               << "    \"column\": " << d.location.column << ",\n"
               << "    \"length\": " << len << "\n"
               << "  }" << (i + 1 < diagnostics_.size() ? "," : "") << "\n";
        }
        os << "]\n";
    }

private:
    std::vector<Diagnostic> diagnostics_;

    static std::string escapeJson(const std::string& s) {
        std::ostringstream out;
        for (char c : s) {
            switch (c) {
                case '"':  out << "\\\""; break;
                case '\\': out << "\\\\"; break;
                case '\n': out << "\\n"; break;
                case '\r': out << "\\r"; break;
                case '\t': out << "\\t"; break;
                default:   out << c; break;
            }
        }
        return out.str();
    }
};

} // namespace bminor
