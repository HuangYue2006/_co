// Jack 詞彙分析器（第 10 章的分析器與第 11 章的編譯器共用）
#ifndef LEXER_H
#define LEXER_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

typedef enum { KEYWORD, SYMBOL, INT_CONST, STR_CONST, IDENTIFIER, END } TokenType;
typedef struct { TokenType type; char text[1024]; int line; } Token;

static char *src, *cur;             // 原始碼與目前讀到的位置
static const char *srcName;
static int srcLine;
static Token tok;                   // 目前的 token

static void fail(const char *expected) {
    fprintf(stderr, "%s:%d: 預期 %s，卻看到 '%s'\n", srcName, tok.line, expected,
            tok.type == END ? "檔案結尾" : tok.text);
    exit(1);
}
static void lexFail(const char *msg) {
    fprintf(stderr, "%s:%d: %s\n", srcName, srcLine, msg);
    exit(1);
}

static int isKeyword(const char *s) {
    static const char *kw[] = {"class","constructor","function","method","field","static",
        "var","int","char","boolean","void","true","false","null","this","let","do","if",
        "else","while","return",NULL};
    for (int i = 0; kw[i]; i++) if (!strcmp(kw[i], s)) return 1;
    return 0;
}

static void skipSpace(void) {       // 跳過空白與兩種註解
    for (;;) {
        if (isspace((unsigned char)*cur)) { if (*cur == '\n') srcLine++; cur++; }
        else if (cur[0] == '/' && cur[1] == '/') { while (*cur && *cur != '\n') cur++; }
        else if (cur[0] == '/' && cur[1] == '*') {
            cur += 2;
            while (*cur && !(cur[0] == '*' && cur[1] == '/')) { if (*cur == '\n') srcLine++; cur++; }
            if (!*cur) lexFail("註解沒有結束");
            cur += 2;
        }
        else return;
    }
}

static void take(char *start, TokenType type) {     // [start, cur) 成為目前的 token
    size_t n = (size_t)(cur - start);
    if (n >= sizeof tok.text) lexFail("token 太長");
    memcpy(tok.text, start, n);
    tok.text[n] = '\0';
    tok.type = type;
}

static void next(void) {            // 讀下一個 token
    skipSpace();
    tok.line = srcLine;
    char *start = cur;
    if (!*cur) take(start, END);
    else if (isdigit((unsigned char)*cur)) {
        while (isdigit((unsigned char)*cur)) cur++;
        take(start, INT_CONST);
        if (strlen(tok.text) > 5 || atoi(tok.text) > 32767) lexFail("整數超過 32767");
    } else if (isalpha((unsigned char)*cur) || *cur == '_') {
        while (isalnum((unsigned char)*cur) || *cur == '_') cur++;
        take(start, IDENTIFIER);
        if (isKeyword(tok.text)) tok.type = KEYWORD;
    } else if (*cur == '"') {
        start = ++cur;
        while (*cur && *cur != '"' && *cur != '\n') cur++;
        if (*cur != '"') lexFail("字串沒有結束");
        take(start, STR_CONST);
        cur++;
    } else if (strchr("{}()[].,;+-*/&|<>=~", *cur)) { cur++; take(start, SYMBOL); }
    else lexFail("不合法的字元");
}

static int is(const char *s) {      // 目前 token 是不是某個關鍵字或符號
    return (tok.type == KEYWORD || tok.type == SYMBOL) && !strcmp(tok.text, s);
}
static int isOp(void) {
    return tok.type == SYMBOL && strchr("+-*/&|<>=", tok.text[0]) != NULL;
}

static void openSource(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    rewind(f);
    src = malloc((size_t)n + 1);
    if (!src || fread(src, 1, (size_t)n, f) != (size_t)n) { perror(path); exit(1); }
    src[n] = '\0';
    fclose(f);
    srcName = path; cur = src; srcLine = 1;
    next();
}
#endif
