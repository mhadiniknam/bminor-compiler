#include "bminor/ast.hpp"
#include "bminor/common.hpp"
#include "bminor/highlighter.hpp"
#include "bminor/intellisense.hpp"
#include "bminor/lexer.hpp"
#include "bminor/parser.hpp"
#include "bminor/semantic_analyzer.hpp"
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

void testPhase2SymbolTableAndTwoPassForwardRefs() {
    std::string src =
        "g: integer = 10;\n"
        "square: function integer (n: integer);\n"
        "main: function integer () = {\n"
        "    x: integer = square(g);\n"
        "    return x;\n"
        "}\n"
        "square: function integer (n: integer) = {\n"
        "    return n * n;\n"
        "}\n";

    bminor::DiagnosticEngine diag;
    bminor::Lexer lexer(src, "two_pass.bminor", diag);
    auto parserTokens = bminor::Lexer::filterTrivia(lexer.tokenizeAll());
    bminor::Parser parser(parserTokens, diag);
    auto program = parser.parseProgram();

    bminor::SemanticAnalyzer sem(diag);
    sem.analyze(program.get());

    assert(!diag.hasErrors());
    assert(diag.diagnostics().empty());

    const auto* gSym = sem.symbolTable().globalScope()->lookupLocal("g");
    assert(gSym != nullptr);
    assert(gSym->kind == bminor::SymbolKind::Variable);
    assert(gSym->type.kind == bminor::TypeInfo::Kind::Integer);
    assert(gSym->isInitialized && gSym->isUsed);
    assert(gSym->references.size() == 1);

    const auto* sqSym = sem.symbolTable().globalScope()->lookupLocal("square");
    assert(sqSym != nullptr);
    assert(sqSym->kind == bminor::SymbolKind::Function);
    assert(sqSym->hasDefinition);
    assert(sqSym->references.size() == 1);
    assert(sqSym->signatureString() == "(integer) -> integer");

    // Prototype mismatch must produce an error
    std::string badProto =
        "f: function integer (a: integer);\n"
        "f: function boolean (a: integer) = { return true; }\n";
    bminor::DiagnosticEngine badDiag;
    bminor::Lexer badLex(badProto, "badproto.bminor", badDiag);
    bminor::Parser badParse(bminor::Lexer::filterTrivia(badLex.tokenizeAll()), badDiag);
    auto badProg = badParse.parseProgram();
    bminor::SemanticAnalyzer badSem(badDiag);
    badSem.analyze(badProg.get());
    assert(badDiag.hasErrors());
}

void testPhase2ScopeResolutionAndShadowing() {
    std::string src =
        "x: integer = 10;\n"
        "main: function integer () = {\n"
        "    x: integer = 20;\n"
        "    y: integer;\n"
        "    z: integer;\n"
        "    if (x > 0) {\n"
        "        print x, y;\n"
        "    }\n"
        "    x: integer = 30;\n"
        "    return missing_var;\n"
        "}\n";

    bminor::DiagnosticEngine diag;
    bminor::Lexer lexer(src, "scope.bminor", diag);
    bminor::Parser parser(bminor::Lexer::filterTrivia(lexer.tokenizeAll()), diag);
    auto program = parser.parseProgram();

    bminor::SemanticAnalyzer sem(diag);
    sem.analyze(program.get());

    bool hasShadowWarning = false;
    bool hasUninitWarning = false;
    bool hasUnusedInfo = false;
    bool hasDupError = false;
    bool hasUndefError = false;

    for (const auto& d : diag.diagnostics()) {
        if (d.errorClass == "Variable shadows outer declaration" &&
            d.severity == bminor::DiagnosticSeverity::Warning) {
            hasShadowWarning = true;
        } else if (d.errorClass == "Use before initialization" &&
                   d.severity == bminor::DiagnosticSeverity::Warning) {
            hasUninitWarning = true;
        } else if (d.errorClass == "Unused variable" &&
                   d.severity == bminor::DiagnosticSeverity::Info) {
            hasUnusedInfo = true;
        } else if (d.errorClass == "Duplicate declaration" &&
                   d.severity == bminor::DiagnosticSeverity::Error) {
            hasDupError = true;
        } else if (d.errorClass == "Undefined symbol" &&
                   d.severity == bminor::DiagnosticSeverity::Error) {
            hasUndefError = true;
        }
    }

    assert(hasShadowWarning);
    assert(hasUninitWarning);
    assert(hasUnusedInfo);
    assert(hasDupError);
    assert(hasUndefError);
}

void testPhase2StrictTypeChecking() {
    // Valid B-Minor equality on boolean/char/string and array indexing
    std::string validSrc =
        "arr: array [3] integer = {1, 2, 3};\n"
        "check: function boolean (a: boolean, b: boolean) = {\n"
        "    if (a == b && 'x' != 'y' && \"hi\" == \"hi\") {\n"
        "        return arr[0] < arr[1];\n"
        "    }\n"
        "    return false;\n"
        "}\n";
    bminor::DiagnosticEngine validDiag;
    bminor::Lexer vLex(validSrc, "valid_types.bminor", validDiag);
    bminor::Parser vParse(bminor::Lexer::filterTrivia(vLex.tokenizeAll()), validDiag);
    auto vProg = vParse.parseProgram();
    bminor::SemanticAnalyzer vSem(validDiag);
    vSem.analyze(vProg.get());
    assert(!validDiag.hasErrors());

    // Invalid strict-typing examples (no implicit conversions)
    std::string badSrc =
        "foo: function integer (c: char) = {\n"
        "    x: integer = \"hi\";\n"
        "    y: integer = true;\n"
        "    b: boolean = 'a' < 'b';\n"
        "    if (x) { return false; }\n"
        "    return foo(65);\n"
        "}\n"
        "bar: function void () = {\n"
        "    return 1;\n"
        "}\n";
    bminor::DiagnosticEngine badDiag;
    bminor::Lexer bLex(badSrc, "bad_types.bminor", badDiag);
    bminor::Parser bParse(bminor::Lexer::filterTrivia(bLex.tokenizeAll()), badDiag);
    auto bProg = bParse.parseProgram();
    bminor::SemanticAnalyzer bSem(badDiag);
    bSem.analyze(bProg.get());

    assert(badDiag.hasErrors());
    int semanticErrors = 0;
    for (const auto& d : badDiag.diagnostics()) {
        if (d.phase == "semantic" && d.severity == bminor::DiagnosticSeverity::Error) {
            ++semanticErrors;
        }
    }
    assert(semanticErrors >= 6);
}

void testPhase2IntelliSenseCompletionAndHover() {
    std::string src =
        "global_num: integer = 100;\n"
        "add: function integer (a: integer, s: string) = {\n"
        "    result: integer = a + global_num;\n"
        "    if (result > 0) {\n"
        "        inner_flag: boolean = true;\n"
        "        print inner_flag;\n"
        "    }\n"
        "    res\n"
        "    return result;\n"
        "}\n"
        "caller: function integer () = {\n"
        "    num_arg: integer = 5;\n"
        "    str_arg: string = \"ok\";\n"
        "    v: integer = add(num_arg, str_arg);\n"
        "    return add(num_arg, );\n"
        "}\n";

    bminor::DiagnosticEngine diag;
    bminor::Lexer lexer(src, "intellisense.bminor", diag);
    auto allTokens = lexer.tokenizeAll();
    bminor::Parser parser(bminor::Lexer::filterTrivia(allTokens), diag);
    auto program = parser.parseProgram();

    bminor::SemanticAnalyzer sem(diag);
    sem.analyze(program.get());

    bminor::IntelliSenseEngine engine(allTokens, sem.symbolTable());

    // 1. Prefix completion inside `add` at line 8, col 8 (`    res|`):
    //    should suggest `result`, NOT `inner_flag` (out of scope!) and NOT `num_arg`.
    auto compPrefix = engine.completeAt(8, 8);
    assert(compPrefix.prefix == "res");
    bool sawResult = false;
    bool sawInnerFlag = false;
    for (const auto& item : compPrefix.items) {
        if (item.label == "result") sawResult = true;
        if (item.label == "inner_flag") sawInnerFlag = true;
    }
    assert(sawResult && !sawInnerFlag);

    // 2. Function argument expected-type ranking at line 15, col 25 (`return add(num_arg, |);`):
    auto compArg = engine.completeAt(15, 25);
    assert(compArg.contextKind == bminor::CompletionContextKind::FunctionArgument);
    assert(compArg.activeFunction.has_value() && *compArg.activeFunction == "add");
    assert(compArg.expectedType.has_value() && *compArg.expectedType == "string");
    assert(!compArg.items.empty());
    assert(compArg.items[0].label == "str_arg" && compArg.items[0].matchesExpectedType);

    // 3. Hover on `add` call at line 14, col 20 (`    v: integer = add(num_arg, str_arg);`):
    auto hoverAdd = engine.hoverAt(14, 20);
    assert(hoverAdd.has_value());
    assert(hoverAdd->name == "add");
    assert(hoverAdd->kind == "function");
    assert(hoverAdd->signature == "function add(a: integer, s: string) -> integer");

    // 4. Hover on `result` at line 9, col 12:
    auto hoverRes = engine.hoverAt(9, 12);
    assert(hoverRes.has_value());
    assert(hoverRes->name == "result");
    assert(hoverRes->type == "integer");
    assert(hoverRes->definitionLoc.line == 3);

    // 5. Type position completion (`x: |`):
    std::string typeSrc = "main: function void () = {\n    x: \n}\n";
    bminor::DiagnosticEngine tDiag;
    bminor::Lexer tLex(typeSrc, "type_comp.bminor", tDiag);
    auto tTokens = tLex.tokenizeAll();
    bminor::Parser tParse(bminor::Lexer::filterTrivia(tTokens), tDiag);
    auto tProg = tParse.parseProgram();
    bminor::SemanticAnalyzer tSem(tDiag);
    tSem.analyze(tProg.get());
    bminor::IntelliSenseEngine tEngine(tTokens, tSem.symbolTable());
    auto compType = tEngine.completeAt(2, 8);
    assert(compType.contextKind == bminor::CompletionContextKind::TypePosition);
    assert(!compType.items.empty());
    assert(compType.items[0].kind == "type");
}

void testPhase2StructuredDiagnosticsJson() {
    std::string src =
        "main: function integer () = {\n"
        "    x: integer = \"bad\";\n"
        "    return 0;\n"
        "}\n";
    bminor::DiagnosticEngine diag;
    bminor::Lexer lexer(src, "diag.bminor", diag);
    bminor::Parser parser(bminor::Lexer::filterTrivia(lexer.tokenizeAll()), diag);
    auto program = parser.parseProgram();
    bminor::SemanticAnalyzer sem(diag);
    sem.analyze(program.get());

    std::ostringstream json;
    diag.printJson(json);
    std::string out = json.str();
    assert(out.find("\"severity\": \"error\"") != std::string::npos);
    assert(out.find("\"phase\": \"semantic\"") != std::string::npos);
    assert(out.find("\"errorClass\": \"Type mismatch in assignment\"") != std::string::npos);
    assert(out.find("\"file\": \"diag.bminor\"") != std::string::npos);
    assert(out.find("\"length\":") != std::string::npos);
}

} // namespace

int main() {
    RUN_TEST(testLexerMaximalMunchAndPriority);
    RUN_TEST(testLexerErrorRecovery);
    RUN_TEST(testParserFactorialAndAst);
    RUN_TEST(testParserComplexConstructs);
    RUN_TEST(testParserPanicModeRecovery);
    RUN_TEST(testAstLevelSyntaxHighlighting);
    RUN_TEST(testPhase2SymbolTableAndTwoPassForwardRefs);
    RUN_TEST(testPhase2ScopeResolutionAndShadowing);
    RUN_TEST(testPhase2StrictTypeChecking);
    RUN_TEST(testPhase2IntelliSenseCompletionAndHover);
    RUN_TEST(testPhase2StructuredDiagnosticsJson);

    std::cout << "\nSummary: " << testsPassed << "/" << testsRun << " tests passed.\n";
    return (testsPassed == testsRun) ? 0 : 1;
}
