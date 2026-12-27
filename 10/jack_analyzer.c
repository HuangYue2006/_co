// Jack 語法分析器： jack_analyzer <in.jack> <tokens.xml> <tree.xml>
// 用遞迴下降法，每個語法規則對應一個函數。
#include "lexer.h"

static FILE *out;
static int depth = 0;

static void indent(void) { for (int i = 0; i < depth; i++) fputs("  ", out); }
static void open(const char *t)  { indent(); fprintf(out, "<%s>\n", t); depth++; }
static void close(const char *t) { depth--; indent(); fprintf(out, "</%s>\n", t); }

static void writeToken(void) {
    static const char *tag[] = {"keyword", "symbol", "integerConstant", "stringConstant", "identifier"};
    fprintf(out, "<%s> ", tag[tok.type]);
    for (char *p = tok.text; *p; p++) {
        if      (*p == '<') fputs("&lt;", out);
        else if (*p == '>') fputs("&gt;", out);
        else if (*p == '&') fputs("&amp;", out);
        else fputc(*p, out);
    }
    fprintf(out, " </%s>\n", tag[tok.type]);
}
static void eat(void) { indent(); writeToken(); next(); }       // 輸出目前 token 並前進
static void expect(const char *s) { if (!is(s)) fail(s); eat(); }
static void name(void) { if (tok.type != IDENTIFIER) fail("識別字"); eat(); }
static void type(void) {
    if (is("int") || is("char") || is("boolean")) eat(); else name();
}

static void expression(void);
static void expressionList(void) {
    open("expressionList");
    if (!is(")")) { expression(); while (is(",")) { eat(); expression(); } }
    close("expressionList");
}
static void callRest(void) {                // 名稱之後的 .name(...) 或 (...)
    if (is(".")) { eat(); name(); }
    expect("("); expressionList(); expect(")");
}
static void term(void) {
    open("term");
    if (tok.type == INT_CONST || tok.type == STR_CONST) eat();
    else if (is("true") || is("false") || is("null") || is("this")) eat();
    else if (is("(")) { eat(); expression(); expect(")"); }
    else if (is("-") || is("~")) { eat(); term(); }
    else {
        name();
        if (is("[")) { eat(); expression(); expect("]"); }
        else if (is("(") || is(".")) callRest();
    }
    close("term");
}
static void expression(void) {
    open("expression");
    term();
    while (isOp()) { eat(); term(); }
    close("expression");
}

static void statements(void);
static void block(void) { expect("{"); statements(); expect("}"); }
static void statements(void) {
    open("statements");
    for (;;) {
        if (is("let")) {
            open("letStatement");
            eat(); name();
            if (is("[")) { eat(); expression(); expect("]"); }
            expect("="); expression(); expect(";");
            close("letStatement");
        } else if (is("if")) {
            open("ifStatement");
            eat(); expect("("); expression(); expect(")"); block();
            if (is("else")) { eat(); block(); }
            close("ifStatement");
        } else if (is("while")) {
            open("whileStatement");
            eat(); expect("("); expression(); expect(")"); block();
            close("whileStatement");
        } else if (is("do")) {
            open("doStatement");
            eat(); name(); callRest(); expect(";");
            close("doStatement");
        } else if (is("return")) {
            open("returnStatement");
            eat();
            if (!is(";")) expression();
            expect(";");
            close("returnStatement");
        } else break;
    }
    close("statements");
}

static void varList(const char *tag) {      // static/field/var 型別 a, b, c;
    open(tag);
    eat(); type(); name();
    while (is(",")) { eat(); name(); }
    expect(";");
    close(tag);
}
static void subroutine(void) {
    open("subroutineDec");
    eat();
    if (is("void")) eat(); else type();
    name(); expect("(");
    open("parameterList");
    if (!is(")")) { type(); name(); while (is(",")) { eat(); type(); name(); } }
    close("parameterList");
    expect(")");
    open("subroutineBody");
    expect("{");
    while (is("var")) varList("varDec");
    statements();
    expect("}");
    close("subroutineBody");
    close("subroutineDec");
}
static void class(void) {
    open("class");
    expect("class"); name(); expect("{");
    while (is("static") || is("field")) varList("classVarDec");
    while (is("constructor") || is("function") || is("method")) subroutine();
    expect("}");
    if (tok.type != END) fail("檔案結尾");
    close("class");
}

static FILE *create(const char *path) {
    FILE *f = fopen(path, "w");
    if (!f) { perror(path); exit(1); }
    return f;
}
int main(int argc, char **argv) {
    if (argc != 4) { fprintf(stderr, "用法: jack_analyzer in.jack tokens.xml tree.xml\n"); return 1; }
    openSource(argv[1]);                    // 第一次：只輸出 token
    out = create(argv[2]);
    fputs("<tokens>\n", out);
    while (tok.type != END) { writeToken(); next(); }
    fputs("</tokens>\n", out);
    fclose(out);

    openSource(argv[1]);                    // 第二次：輸出語法樹
    out = create(argv[3]);
    class();
    fclose(out);
    return 0;
}
