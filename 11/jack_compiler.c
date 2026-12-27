// Jack 編譯器： jack_compiler <a.jack> [b.jack ...]   每個檔案在原處產生同名的 .vm
// 結構和第 10 章的分析器相同，只是把「輸出 XML」換成「查符號表、輸出 VM 指令」。
#include "../10/lexer.h"

#define NAME 256
#define MAX_VARS 1024

static FILE *out;
static char className[NAME];
static int labelId;
#define E(...) (fprintf(out, __VA_ARGS__), fputc('\n', out))

/* ---------- 符號表 ---------- */
typedef enum { STATIC, FIELD, ARGUMENT, LOCAL } Kind;
typedef struct { char name[NAME], type[NAME]; Kind kind; int index; } Var;
static const char *segment[] = {"static", "this", "argument", "local"};
static Var vars[MAX_VARS];
static int nvars, nClassVars, count[4];

static void copyName(char *dst, const char *s) {
    if (strlen(s) >= NAME) fail("較短的名稱");
    strcpy(dst, s);
}
static Var *find(const char *name) {        // 從後往前找，區域變數會蓋過類別變數
    for (int i = nvars - 1; i >= 0; i--) if (!strcmp(vars[i].name, name)) return &vars[i];
    return NULL;
}
static Var *mustFind(const char *name) {
    Var *v = find(name);
    if (!v) { fprintf(stderr, "%s:%d: 變數 '%s' 沒有宣告\n", srcName, tok.line, name); exit(1); }
    return v;
}
static void define(const char *name, const char *type, Kind kind) {
    if (nvars == MAX_VARS) fail("較少的變數");
    Var *v = &vars[nvars++];
    copyName(v->name, name);
    copyName(v->type, type);
    v->kind = kind;
    v->index = count[kind]++;
}
static void pushVar(Var *v) { E("push %s %d", segment[v->kind], v->index); }
static void popVar(Var *v)  { E("pop %s %d", segment[v->kind], v->index); }

/* ---------- 讀取 token ---------- */
static void expect(const char *s) { if (!is(s)) fail(s); next(); }
static void getName(char *dst) {
    if (tok.type != IDENTIFIER) fail("識別字");
    copyName(dst, tok.text);
    next();
}
static void getType(char *dst) {
    if (is("int") || is("char") || is("boolean")) { copyName(dst, tok.text); next(); }
    else getName(dst);
}

/* ---------- 運算式 ---------- */
static void expression(void);
static int expressionList(void) {           // 回傳參數個數
    int n = 0;
    if (is(")")) return 0;
    expression(); n++;
    while (is(",")) { next(); expression(); n++; }
    return n;
}

static void call(const char *first) {       // first 已讀入，接著是 (...) 或 .name(...)
    char target[NAME * 2 + 2], sub[NAME];
    int nArgs = 0;
    if (is(".")) {
        next();
        getName(sub);
        Var *v = find(first);
        if (v) { pushVar(v); nArgs = 1; }   // 物件.方法()：先推物件當 this
        snprintf(target, sizeof target, "%s.%s", v ? v->type : first, sub);
    } else {                                // 方法()：對象是目前的物件
        E("push pointer 0");
        nArgs = 1;
        snprintf(target, sizeof target, "%s.%s", className, first);
    }
    expect("(");
    nArgs += expressionList();
    expect(")");
    E("call %s %d", target, nArgs);
}

static void term(void) {
    if (tok.type == INT_CONST) { E("push constant %s", tok.text); next(); }
    else if (tok.type == STR_CONST) {       // 字串常數：建立 String 再逐字加入
        E("push constant %d\ncall String.new 1", (int)strlen(tok.text));
        for (char *p = tok.text; *p; p++)
            E("push constant %d\ncall String.appendChar 2", (unsigned char)*p);
        next();
    }
    else if (is("true"))  { E("push constant 0\nnot"); next(); }
    else if (is("false") || is("null")) { E("push constant 0"); next(); }
    else if (is("this"))  { E("push pointer 0"); next(); }
    else if (is("("))     { next(); expression(); expect(")"); }
    else if (is("-"))     { next(); term(); E("neg"); }
    else if (is("~"))     { next(); term(); E("not"); }
    else {
        char name[NAME];
        getName(name);
        if (is("[")) {                      // 陣列元素 name[expr]
            Var *v = mustFind(name);
            next(); expression(); expect("]");
            pushVar(v);
            E("add\npop pointer 1\npush that 0");
        }
        else if (is("(") || is(".")) call(name);
        else pushVar(mustFind(name));
    }
}

static void expression(void) {              // Jack 沒有運算優先順序，由左到右計算
    term();
    while (isOp()) {
        char op = tok.text[0];
        next();
        term();
        switch (op) {
            case '+': E("add"); break;
            case '-': E("sub"); break;
            case '&': E("and"); break;
            case '|': E("or");  break;
            case '<': E("lt");  break;
            case '>': E("gt");  break;
            case '=': E("eq");  break;
            case '*': E("call Math.multiply 2"); break;
            case '/': E("call Math.divide 2");   break;
        }
    }
}

/* ---------- 敘述 ---------- */
static void statements(void);
static void condition(void) { expect("("); expression(); expect(")"); E("not"); }
static void block(void)     { expect("{"); statements(); expect("}"); }

static void letStatement(void) {
    char name[NAME];
    next();
    getName(name);
    Var *v = mustFind(name);
    if (is("[")) {
        next(); expression(); expect("]");
        pushVar(v);
        E("add");                           // 目標位址先留在堆疊上
        expect("="); expression();
        E("pop temp 0\npop pointer 1\npush temp 0\npop that 0");
    } else {
        expect("="); expression();
        popVar(v);
    }
    expect(";");
}
static void ifStatement(void) {
    int id = labelId++;
    next();
    condition();
    E("if-goto ELSE%d", id);
    block();
    if (is("else")) {
        E("goto ENDIF%d\nlabel ELSE%d", id, id);
        next();
        block();
        E("label ENDIF%d", id);
    } else E("label ELSE%d", id);
}
static void whileStatement(void) {
    int id = labelId++;
    next();
    E("label WHILE%d", id);
    condition();
    E("if-goto ENDWHILE%d", id);
    block();
    E("goto WHILE%d\nlabel ENDWHILE%d", id, id);
}
static void doStatement(void) {
    char name[NAME];
    next();
    getName(name);
    call(name);
    expect(";");
    E("pop temp 0");                        // 丟掉不用的回傳值
}
static void returnStatement(void) {
    next();
    if (is(";")) E("push constant 0"); else expression();
    expect(";");
    E("return");
}
static void statements(void) {
    for (;;) {
        if      (is("let"))    letStatement();
        else if (is("if"))     ifStatement();
        else if (is("while"))  whileStatement();
        else if (is("do"))     doStatement();
        else if (is("return")) returnStatement();
        else return;
    }
}

/* ---------- 宣告 ---------- */
static void varList(Kind kind) {
    char type[NAME], name[NAME];
    next();
    getType(type);
    getName(name); define(name, type, kind);
    while (is(",")) { next(); getName(name); define(name, type, kind); }
    expect(";");
}
static void subroutine(void) {
    char type[NAME], name[NAME], pname[NAME];
    int isMethod = is("method"), isConstructor = is("constructor");
    nvars = nClassVars;                     // 清掉上一個副程式的變數
    count[ARGUMENT] = count[LOCAL] = 0;
    labelId = 0;
    if (isMethod) define("this", className, ARGUMENT);
    next();
    if (is("void")) next(); else getType(type);
    getName(name);
    expect("(");
    while (!is(")")) {
        getType(type); getName(pname); define(pname, type, ARGUMENT);
        if (is(",")) { next(); if (is(")")) fail("參數"); }
        else if (!is(")")) fail(")");
    }
    expect(")");
    expect("{");
    while (is("var")) varList(LOCAL);
    E("function %s.%s %d", className, name, count[LOCAL]);
    if (isConstructor)                      // 建構子：配置物件，this 指向它
        E("push constant %d\ncall Memory.alloc 1\npop pointer 0", count[FIELD]);
    if (isMethod) E("push argument 0\npop pointer 0");
    statements();
    expect("}");
}
static void compileClass(void) {
    nvars = 0;
    memset(count, 0, sizeof count);
    expect("class");
    getName(className);
    expect("{");
    while (is("static") || is("field")) varList(is("static") ? STATIC : FIELD);
    nClassVars = nvars;
    while (is("constructor") || is("function") || is("method")) subroutine();
    expect("}");
    if (tok.type != END) fail("檔案結尾");
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "用法: jack_compiler a.jack [b.jack ...]\n"); return 1; }
    for (int i = 1; i < argc; i++) {
        char path[4096];
        size_t n = strlen(argv[i]);
        if (n < 5 || n >= sizeof path || strcmp(argv[i] + n - 5, ".jack")) {
            fprintf(stderr, "不是 .jack 檔: %s\n", argv[i]);
            return 1;
        }
        strcpy(path, argv[i]);
        strcpy(path + n - 5, ".vm");
        openSource(argv[i]);
        out = fopen(path, "w");
        if (!out) { perror(path); return 1; }
        compileClass();
        fclose(out);
        free(src);
    }
    return 0;
}
