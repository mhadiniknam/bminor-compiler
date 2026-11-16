#include "bminor/ast.hpp"
#include "bminor/common.hpp"
#include "bminor/highlighter.hpp"
#include "bminor/lexer.hpp"
#include "bminor/parser.hpp"
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

void printUsage(const char* prog) {
    std::cerr << "Usage: " << prog << " <input-file | -> [options]\n"
              << "Options:\n"
              << "  --html                 Shortcut for --format html\n"
              << "  --format <ansi|html>   Output format (default: ansi)\n"
              << "  -o <file>              Write highlighted output to <file>\n"
              << "  --tokens, --dump-tokens  Print token stream to stderr\n"
              << "  --ast, --dump-ast      Print AST to stderr\n"
              << "  --no-highlight         Skip syntax-highlighted output\n"
              << "  -h, --help             Show this help message\n\n"
              << "Examples:\n"
              << "  " << prog << " tests/samples/factorial.bminor\n"
              << "  " << prog << " tests/samples/factorial.bminor --html -o out.html\n"
              << "  " << prog << " tests/samples/factorial.bminor --ast\n";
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
    bool noHighlight = false;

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

    if (dumpAst && ast) {
        std::cerr << "=== AST ===\n";
        ast->dump(std::cerr);
    }

    // 3. Report Diagnostics (if any)
    if (!diagnostics.diagnostics().empty()) {
        std::cerr << "=== DIAGNOSTICS ===\n";
        diagnostics.printAll(std::cerr);
    }

    // 4. AST-Level Syntax Highlighting
    if (!noHighlight) {
        bminor::SyntaxHighlighter highlighter(allTokens, ast.get(), parser.errorLocations());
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
