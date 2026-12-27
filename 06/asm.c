// Hack 組譯器： asm <in.asm> <out.hack>
// 兩趟掃描：第一趟記錄標籤 (LABEL) 的位址，第二趟把每行指令翻成 16 位元機器碼。
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_SYM 20000
#define MAX_LINE 512
#define ROM_SIZE 32768

typedef struct { char name[256]; int addr; } Symbol;
static Symbol sym[MAX_SYM];
static int nsym = 0, lineNo = 0;

static void die(const char *msg, const char *s) {
    fprintf(stderr, "第 %d 行錯誤：%s: %s\n", lineNo, msg, s);
    exit(1);
}

/* ---------- 符號表 ---------- */
static int find(const char *name) {
    for (int i = 0; i < nsym; i++)
        if (strcmp(sym[i].name, name) == 0) return sym[i].addr;
    return -1;
}
static void add(const char *name, int addr) {
    if (nsym == MAX_SYM) die("符號太多", name);
    if (strlen(name) >= sizeof sym[0].name) die("符號太長", name);
    strcpy(sym[nsym].name, name);
    sym[nsym++].addr = addr;
}
static void initSymbols(void) {
    const char *names[] = {"SP", "LCL", "ARG", "THIS", "THAT"};
    char r[8];
    for (int i = 0; i < 5; i++) add(names[i], i);
    for (int i = 0; i < 16; i++) { sprintf(r, "R%d", i); add(r, i); }
    add("SCREEN", 16384);
    add("KBD", 24576);
}

/* ---------- C 指令對照表 ---------- */
typedef struct { const char *name, *bits; } Code;
static const Code compTable[] = {            // a + cccccc
    {"0","0101010"},   {"1","0111111"},   {"-1","0111010"},  {"D","0001100"},
    {"A","0110000"},   {"!D","0001101"},  {"!A","0110001"},  {"-D","0001111"},
    {"-A","0110011"},  {"D+1","0011111"}, {"A+1","0110111"}, {"D-1","0001110"},
    {"A-1","0110010"}, {"D+A","0000010"}, {"D-A","0010011"}, {"A-D","0000111"},
    {"D&A","0000000"}, {"D|A","0010101"},
    {"M","1110000"},   {"!M","1110001"},  {"-M","1110011"},  {"M+1","1110111"},
    {"M-1","1110010"}, {"D+M","1000010"}, {"D-M","1010011"}, {"M-D","1000111"},
    {"D&M","1000000"}, {"D|M","1010101"},
    // 加法、AND、OR 可交換，所以也接受反過來的寫法
    {"A+D","0000010"}, {"A&D","0000000"}, {"A|D","0010101"},
    {"M+D","1000010"}, {"M&D","1000000"}, {"M|D","1010101"},
    {NULL, NULL}};
static const Code jumpTable[] = {
    {"","000"}, {"JGT","001"}, {"JEQ","010"}, {"JGE","011"}, {"JLT","100"},
    {"JNE","101"}, {"JLE","110"}, {"JMP","111"}, {NULL, NULL}};

static const char *lookup(const Code *t, const char *name, const char *what) {
    for (; t->name; t++) if (strcmp(t->name, name) == 0) return t->bits;
    die(what, name);
    return NULL;
}

/* 讀一行並去掉註解與空白；檔案結束回傳 0 */
static int readLine(FILE *f, char *out) {
    char buf[MAX_LINE];
    if (!fgets(buf, sizeof buf, f)) return 0;
    lineNo++;
    char *c = strstr(buf, "//");
    if (c) *c = '\0';
    for (char *p = buf; *p; p++) if (!isspace((unsigned char)*p)) *out++ = *p;
    *out = '\0';
    return 1;
}

static void emitA(FILE *out, const char *s) {
    static int nextVar = 16;                 // 變數從 RAM[16] 開始配置
    int v;
    if (isdigit((unsigned char)*s)) {
        char *end;
        long n = strtol(s, &end, 10);
        if (*end || n > 32767) die("常數不合法", s);
        v = (int)n;
    } else {
        if (!*s) die("缺少符號", "@");
        v = find(s);
        if (v < 0) { v = nextVar++; add(s, v); }
    }
    for (int i = 15; i >= 0; i--) fputc('0' + ((v >> i) & 1), out);
    fputc('\n', out);
}

static void emitC(FILE *out, char *s) {      // dest=comp;jump
    const char *dest = "", *comp = s, *jump = "";
    char *semi = strchr(s, ';'), *eq = strchr(s, '=');
    if (semi) { *semi = '\0'; jump = semi + 1; }
    if (eq)   { *eq = '\0'; dest = s; comp = eq + 1; }
    if (dest[strspn(dest, "AMD")]) die("dest 不合法", dest);
    fprintf(out, "111%s%c%c%c%s\n", lookup(compTable, comp, "comp 不合法"),
            strchr(dest, 'A') ? '1' : '0', strchr(dest, 'D') ? '1' : '0',
            strchr(dest, 'M') ? '1' : '0', lookup(jumpTable, jump, "jump 不合法"));
}

int main(int argc, char **argv) {
    if (argc != 3) { fprintf(stderr, "用法: asm in.asm out.hack\n"); return 1; }
    FILE *in = fopen(argv[1], "r");
    if (!in) { perror(argv[1]); return 1; }
    char s[MAX_LINE];
    int pc = 0;
    initSymbols();

    // 第一趟：只處理標籤
    while (readLine(in, s)) {
        if (!*s) continue;
        if (*s == '(') {
            char *r = strchr(s, ')');
            if (!r) die("標籤少了右括號", s);
            *r = '\0';
            if (find(s + 1) >= 0) die("標籤重複", s + 1);
            add(s + 1, pc);
        } else pc++;
    }
    if (pc > ROM_SIZE) fprintf(stderr, "警告：共 %d 個指令，超過 ROM 的 32K\n", pc);

    // 第二趟：產生機器碼
    FILE *out = fopen(argv[2], "w");
    if (!out) { perror(argv[2]); return 1; }
    rewind(in);
    lineNo = 0;
    while (readLine(in, s)) {
        if (!*s || *s == '(') continue;
        if (*s == '@') emitA(out, s + 1); else emitC(out, s);
    }
    fclose(in);
    fclose(out);
    return 0;
}
