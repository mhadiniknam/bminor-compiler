#include "bminor/ast.hpp"
#include "bminor/common.hpp"
#include "bminor/highlighter.hpp"
#include "bminor/intellisense.hpp"
#include "bminor/lexer.hpp"
#include "bminor/parser.hpp"
#include "bminor/semantic_analyzer.hpp"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

void printUsage(const char* prog) {
    std::cerr << "Usage: " << prog << " <input-file | -> [options]\n"
              << "Options:\n"
              << "  --html                     Shortcut for --format html\n"
              << "  --format <ansi|html>       Output format (default: ansi)\n"
              << "  -o <file>                  Write highlighted output to <file>\n"
              << "  --tokens, --dump-tokens    Print token stream to stderr\n"
              << "  --ast, --dump-ast          Print annotated AST to stderr\n"
              << "  --symbols, --dump-symbols  Print hierarchical symbol table to stderr\n"
              << "  --diagnostics-json         Print structured diagnostics as JSON\n"
              << "  --complete <line:col>      Run context-aware code completion at line:col\n"
              << "  --hover <line:col>         Show symbol hover info at line:col\n"
              << "  --no-highlight             Skip syntax-highlighted output\n"
              << "  -h, --help                 Show this help message\n\n"
              << "Examples:\n"
              << "  " << prog << " tests/samples/factorial.bminor\n"
              << "  " << prog << " tests/samples/factorial.bminor --symbols --ast\n"
              << "  " << prog << " tests/samples/factorial.bminor --complete 6:20 --no-highlight\n"
              << "  " << prog << " tests/samples/factorial.bminor --hover 6:16 --no-highlight\n";
}

bool readInput(const std::string& path, std::string& out) {
    std::ostringstream ss;
    if (path == "-") {
        ss << std::cin.rdbuf();
        out = ss.str();
        return true;
    }
    std::ifstream ifs(path);
    if (!ifs) return false;
    ss << ifs.rdbuf();
    out = ss.str();
    return true;
}

bool parseLineCol(const std::string& spec, int& line, int& col) {
    size_t colon = spec.find(':');
    if (colon == std::string::npos) return false;
    try {
        line = std::stoi(spec.substr(0, colon));
        col = std::stoi(spec.substr(colon + 1));
        return line > 0 && col > 0;
    } catch (...) {
        return false;
    }
}

std::string contextKindName(bminor::CompletionContextKind k) {
    switch (k) {
        case bminor::CompletionContextKind::StatementOrExpression: return "statement/expression";
        case bminor::CompletionContextKind::FunctionArgument:      return "function-argument";
        case bminor::CompletionContextKind::TypePosition:          return "type";
    }
    return "unknown";
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        printUsage(argv[0]);
        return 1;
    }

    std::string inputPath;
    std::string outputPath;
    std::string format = "ansi";
    bool dumpTokens = false;
    bool dumpAst = false;
    bool dumpSymbols = false;
    bool diagnosticsJson = false;
    bool noHighlight = false;
    std::pair<int, int> completePos{0, 0};
    std::pair<int, int> hoverPos{0, 0};

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            printUsage(argv[0]);
            return 0;
        } else if (arg == "--html") {
            format = "html";
        } else if (arg == "--format" && i + 1 < argc) {
            format = argv[++i];
            if (format != "ansi" && format != "html") {
                std::cerr << "Error: unsupported format '" << format << "' (use 'ansi' or 'html')\n";
                return 1;
            }
        } else if (arg == "-o" && i + 1 < argc) {
            outputPath = argv[++i];
        } else if (arg == "--tokens" || arg == "--dump-tokens") {
            dumpTokens = true;
        } else if (arg == "--ast" || arg == "--dump-ast") {
            dumpAst = true;
        } else if (arg == "--symbols" || arg == "--dump-symbols") {
            dumpSymbols = true;
        } else if (arg == "--diagnostics-json") {
            diagnosticsJson = true;
        } else if (arg == "--complete" && i + 1 < argc) {
            if (!parseLineCol(argv[++i], completePos.first, completePos.second)) {
                std::cerr << "Error: --complete requires <line:col> (e.g. 3:8)\n";
                return 1;
            }
        } else if (arg == "--hover" && i + 1 < argc) {
            if (!parseLineCol(argv[++i], hoverPos.first, hoverPos.second)) {
                std::cerr << "Error: --hover requires <line:col> (e.g. 6:16)\n";
                return 1;
            }
        } else if (arg == "--no-highlight") {
            noHighlight = true;
        } else if (arg.size() > 1 && arg[0] == '-') {
            std::cerr << "Error: unknown option '" << arg << "'\n";
            printUsage(argv[0]);
            return 1;
        } else {
            inputPath = arg;
        }
    }

    if (inputPath.empty()) {
        std::cerr << "Error: no input file provided\n";
        printUsage(argv[0]);
        return 1;
    }

    std::string source;
    if (!readInput(inputPath, source)) {
        std::cerr << "Error: could not open file '" << inputPath << "'\n";
        return 1;
    }

    std::string displayName = (inputPath == "-") ? "<stdin>" : inputPath;
    bminor::DiagnosticEngine diagnostics;

    // 1. Lexical Analysis
    bminor::Lexer lexer(source, displayName, diagnostics);
    auto allTokens = lexer.tokenizeAll();
    auto parserTokens = bminor::Lexer::filterTrivia(allTokens);

    if (dumpTokens) {
        std::cerr << "=== TOKENS ===\n";
        for (const auto& tok : parserTokens) {
            std::cerr << tok.location.line << ":" << tok.location.column
                      << "\t" << bminor::tokenTypeToString(tok.type)
                      << "\t" << tok.lexeme << "\n";
        }
    }

    // 2. Syntactic Analysis & AST Construction
    bminor::Parser parser(parserTokens, diagnostics);
    auto ast = parser.parseProgram();

    // 3. Semantic Analysis & Type Checking (Phase 2)
    bminor::SemanticAnalyzer semantic(diagnostics);
    semantic.analyze(ast.get());

    if (dumpAst && ast) {
        std::cerr << "=== AST ===\n";
        ast->dump(std::cerr);
    }

    if (dumpSymbols) {
        std::cerr << "=== SYMBOL TABLE ===\n";
        semantic.symbolTable().dump(std::cerr);
    }

    // 4. IntelliSense Queries (Phase 2)
    if (completePos.first > 0 || hoverPos.first > 0) {
        bminor::IntelliSenseEngine intellisense(allTokens, semantic.symbolTable());
        if (completePos.first > 0) {
            auto comp = intellisense.completeAt(completePos.first, completePos.second);
            std::cout << "=== COMPLETION AT " << completePos.first << ":" << completePos.second << " ===\n";
            std::cout << "context: " << contextKindName(comp.contextKind);
            if (!comp.prefix.empty()) std::cout << ", prefix='" << comp.prefix << "'";
            if (comp.activeFunction) std::cout << ", callee=" << *comp.activeFunction;
            if (comp.expectedType) std::cout << ", expectedType=" << *comp.expectedType;
            std::cout << "\n";
            for (const auto& item : comp.items) {
                std::cout << "  - " << item.label << " [" << item.kind << "] : " << item.detail;
                if (item.matchesExpectedType) std::cout << " (type match)";
                std::cout << "\n";
            }
        }
        if (hoverPos.first > 0) {
            auto hover = intellisense.hoverAt(hoverPos.first, hoverPos.second);
            std::cout << "=== HOVER AT " << hoverPos.first << ":" << hoverPos.second << " ===\n";
            if (!hover) {
                std::cout << "  (no symbol at position)\n";
            } else {
                std::cout << "  name: " << hover->name << "\n"
                          << "  kind: " << hover->kind << "\n"
                          << "  type: " << hover->type << "\n"
                          << "  signature: " << hover->signature << "\n"
                          << "  defined: " << hover->definitionLoc.toString() << "\n"
                          << "  scope: " << hover->scopeName << "\n"
                          << "  initialized: " << (hover->isInitialized ? "yes" : "no")
                          << ", used: " << (hover->isUsed ? "yes" : "no")
                          << ", refs: " << hover->referenceCount << "\n";
            }
        }
    }

    // 5. Report Diagnostics (if any)
    if (diagnosticsJson) {
        std::cerr << "=== DIAGNOSTICS (JSON) ===\n";
        diagnostics.printJson(std::cerr);
    } else if (!diagnostics.diagnostics().empty()) {
        std::cerr << "=== DIAGNOSTICS ===\n";
        diagnostics.printAll(std::cerr);
    }

    // 6. AST-Level Syntax Highlighting
    if (!noHighlight) {
        std::vector<bminor::SourceLocation> allErrLocs = parser.errorLocations();
        const auto& semErrs = semantic.errorLocations();
        allErrLocs.insert(allErrLocs.end(), semErrs.begin(), semErrs.end());

        bminor::SyntaxHighlighter highlighter(allTokens, ast.get(), allErrLocs);
        std::string rendered = (format == "html")
                                   ? highlighter.renderHtml(displayName)
                                   : highlighter.renderAnsi();

        if (outputPath.empty()) {
            std::cout << rendered;
        } else {
            std::ofstream ofs(outputPath);
            if (!ofs) {
                std::cerr << "Error: could not write output file '" << outputPath << "'\n";
                return 1;
            }
            ofs << rendered;
        }
    }

    return diagnostics.hasErrors() ? 1 : 0;
}
