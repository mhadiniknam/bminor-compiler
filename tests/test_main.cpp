#include "bminor/ast.hpp"
#include "bminor/common.hpp"
#include "bminor/highlighter.hpp"
#include "bminor/lexer.hpp"
#include "bminor/parser.hpp"
#include <cassert>
#include <iostream>
#include <sstream>
#include <string>

namespace {

int testsRun = 0;
int testsPassed = 0;

#define RUN_TEST(fn)                                                    \
    do {                                                                \
        ++testsRun;                                                     \
        fn();                                                           \
        ++testsPassed;                                                  \
        std::cout << "[PASS] " << #fn << "\n";                          \
    } while (0)

void testLexerMaximalMunchAndPriority() {
    std::string src = "return return_val <= == ++ true true_flag 42 'a' '\\n' \"hi\\n\"";
    bminor::DiagnosticEngine diag;
    bminor::Lexer lexer(src, "test.bminor", diag);
    auto tokens = bminor::Lexer::filterTrivia(lexer.tokenizeAll());

    assert(!diag.hasErrors());
    assert(tokens.size() == 12); // 11 tokens + Eof
    assert(tokens[0].type == bminor::TokenType::KwReturn);
    assert(tokens[1].type == bminor::TokenType::Identifier && tokens[1].lexeme == "return_val");
    assert(tokens[2].type == bminor::TokenType::LessEqual && tokens[2].lexeme == "<=");
    assert(tokens[3].type == bminor::TokenType::EqualEqual && tokens[3].lexeme == "==");
    assert(tokens[4].type == bminor::TokenType::PlusPlus && tokens[4].lexeme == "++");
    assert(tokens[5].type == bminor::TokenType::BoolLiteral && tokens[5].lexeme == "true");
    assert(tokens[6].type == bminor::TokenType::Identifier && tokens[6].lexeme == "true_flag");
    assert(tokens[7].type == bminor::TokenType::IntLiteral && tokens[7].lexeme == "42");
    assert(tokens[8].type == bminor::TokenType::CharLiteral && tokens[8].lexeme == "'a'");
    assert(tokens[9].type == bminor::TokenType::CharLiteral && tokens[9].lexeme == "'\\n'");
    assert(tokens[10].type == bminor::TokenType::StringLiteral && tokens[10].lexeme == "\"hi\\n\"");
    assert(tokens[11].type == bminor::TokenType::Eof);
}

void testLexerErrorRecovery() {
    std::string src =
        "x: integer = @;\n"
        "s: string = \"unterminated\n"
        "y: integer = 10;\n"
        "/* unterminated comment";
    bminor::DiagnosticEngine diag;
    bminor::Lexer lexer(src, "err.bminor", diag);
    auto tokens = bminor::Lexer::filterTrivia(lexer.tokenizeAll());

    assert(diag.hasErrors());
    assert(diag.diagnostics().size() == 3);
    assert(diag.diagnostics()[0].location.line == 1);
    assert(diag.diagnostics()[0].location.column == 14); // '@'

    bool foundY = false;
    bool found10 = false;
    for (const auto& t : tokens) {
        if (t.type == bminor::TokenType::Identifier && t.lexeme == "y") foundY = true;
        if (t.type == bminor::TokenType::IntLiteral && t.lexeme == "10") found10 = true;
    }
    assert(foundY && found10);
}

void testParserFactorialAndAst() {
    std::string src =
        "factorial: function integer ( n: integer ) = {\n"
        "    if (n <= 1) return 1;\n"
        "    return n * factorial(n - 1);\n"
        "}\n";
    bminor::DiagnosticEngine diag;
    bminor::Lexer lexer(src, "fact.bminor", diag);
    auto allTokens = lexer.tokenizeAll();
    auto parserTokens = bminor::Lexer::filterTrivia(allTokens);

    bminor::Parser parser(parserTokens, diag);
    auto program = parser.parseProgram();

    assert(!diag.hasErrors());
    assert(program != nullptr);
    assert(program->declarations.size() == 1);

    auto* fn = dynamic_cast<bminor::FuncDecl*>(program->declarations[0].get());
    assert(fn != nullptr);
    assert(fn->name == "factorial");
    assert(fn->location.line == 1 && fn->location.column == 1);
    assert(!fn->typeAnnotation.has_value());
    assert(fn->params.size() == 1);
    assert(fn->params[0]->name == "n");
    assert(fn->body != nullptr);
    assert(fn->body->statements.size() == 2);

    auto* ret2 = dynamic_cast<bminor::ReturnStmt*>(fn->body->statements[1].get());
    assert(ret2 != nullptr);
    auto* mul = dynamic_cast<bminor::BinaryExpr*>(ret2->value.get());
    assert(mul != nullptr && mul->op == "*");
    auto* call = dynamic_cast<bminor::CallExpr*>(mul->right.get());
    assert(call != nullptr && call->callee == "factorial");
    assert(call->args.size() == 1);
}

void testParserComplexConstructs() {
    std::string src =
        "arr: array [5] integer = {1, 2, 3, 4, 5};\n"
        "proto: function void ( s: string );\n"
        "main: function integer () = {\n"
        "    i: integer;\n"
        "    for (i = 0; i < 5; i++) {\n"
        "        print arr[i], \"\\n\";\n"
        "    }\n"
        "    while (i > 0) {\n"
        "        i--;\n"
        "    }\n"
        "    return 2 ^ 3 ^ 2;\n"
        "}\n";
    bminor::DiagnosticEngine diag;
    bminor::Lexer lexer(src, "complex.bminor", diag);
    auto parserTokens = bminor::Lexer::filterTrivia(lexer.tokenizeAll());
    bminor::Parser parser(parserTokens, diag);
    auto program = parser.parseProgram();

    assert(!diag.hasErrors());
    assert(program->declarations.size() == 3);
    auto* proto = dynamic_cast<bminor::FuncDecl*>(program->declarations[1].get());
    assert(proto != nullptr && proto->body == nullptr);
}

void testParserPanicModeRecovery() {
    std::string src =
        "main: function integer () = {\n"
        "    x: integer = ;\n"
        "    y: integer = 42;\n"
        "    if (y > 0 {\n"
        "        return y;\n"
        "    }\n"
        "    return 0;\n"
        "}\n";
    bminor::DiagnosticEngine diag;
    bminor::Lexer lexer(src, "recovery.bminor", diag);
    auto parserTokens = bminor::Lexer::filterTrivia(lexer.tokenizeAll());
    bminor::Parser parser(parserTokens, diag);
    auto program = parser.parseProgram();

    assert(diag.hasErrors());
    assert(program != nullptr);
    assert(program->declarations.size() == 1);
    auto* mainFn = dynamic_cast<bminor::FuncDecl*>(program->declarations[0].get());
    assert(mainFn != nullptr && mainFn->body != nullptr);
    // Despite errors on x and if, y and return 0 were still parsed!
    assert(mainFn->body->statements.size() >= 3);
}

void testAstLevelSyntaxHighlighting() {
    std::string src =
        "// Compute factorial\n"
        "factorial: function integer ( n: integer ) = {\n"
        "    if (n <= 1) return 1;\n"
        "    return n * factorial(n - 1);\n"
        "}\n";
    bminor::DiagnosticEngine diag;
    bminor::Lexer lexer(src, "hl.bminor", diag);
    auto allTokens = lexer.tokenizeAll();
    auto parserTokens = bminor::Lexer::filterTrivia(allTokens);
    bminor::Parser parser(parserTokens, diag);
    auto program = parser.parseProgram();

    assert(!diag.hasErrors());

    bminor::SyntaxHighlighter hl(allTokens, program.get(), parser.errorLocations());
    std::string html = hl.renderHtml("test");
    std::string ansi = hl.renderAnsi();

    // Function name must be classified as 'fn', variable 'n' as 'var'
    assert(html.find("<span class=\"fn\">factorial</span>") != std::string::npos);
    assert(html.find("<span class=\"var\">n</span>") != std::string::npos);
    assert(html.find("<span class=\"kw\">return</span>") != std::string::npos);
    assert(html.find("<span class=\"type\">integer</span>") != std::string::npos);
    assert(html.find("<span class=\"cmt\">// Compute factorial</span>") != std::string::npos);
    assert(html.find("<pre class=\"bminor-code\">") != std::string::npos);

    // ANSI output must include yellow (\x1b[33m) for factorial and bold blue (\x1b[1;34m) for keywords
    assert(ansi.find("\x1b[33mfactorial\x1b[0m") != std::string::npos);
    assert(ansi.find("\x1b[1;34mreturn\x1b[0m") != std::string::npos);
}

} // namespace

int main() {
    RUN_TEST(testLexerMaximalMunchAndPriority);
    RUN_TEST(testLexerErrorRecovery);
    RUN_TEST(testParserFactorialAndAst);
    RUN_TEST(testParserComplexConstructs);
    RUN_TEST(testParserPanicModeRecovery);
    RUN_TEST(testAstLevelSyntaxHighlighting);

    std::cout << "\nSummary: " << testsPassed << "/" << testsRun << " tests passed.\n";
    return (testsPassed == testsRun) ? 0 : 1;
}
