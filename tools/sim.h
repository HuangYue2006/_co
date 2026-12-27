// 兩個模擬器共用的部分：RAM、鍵盤、螢幕輸出、.tst 測試腳本
// 用法一： sim <程式...> --test x.tst                 執行官方測試腳本並比對 .cmp
// 用法二： sim <程式...> [--steps N] [--keys "字"] [--poke 位址=值] [--dump 位址,個數] [--screen x.pbm]
#ifndef SIM_H
#define SIM_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdint.h>

static int16_t RAM[32768];
static void load(int n, char **files);      // 由各模擬器實作
static void step(void);

/* 鍵盤：每個字先放開 50 次讀取、再按住 50 次，跟著程式讀鍵盤的速度走 */
#define KBD 24576
static const char *keys = "";
static int keyReads = 0;
static int16_t readRAM(int a) {
    a &= 32767;
    if (a != KBD || !*keys) return RAM[a];
    int k = (unsigned char)keys[0], len = 1;
    if (k == '\\' && keys[1] == 'n') { k = 128; len = 2; }
    if (k == '\\' && keys[1] == 'b') { k = 129; len = 2; }
    int down = keyReads >= 50;
    if (++keyReads == 100) { keyReads = 0; keys += len; }
    return (int16_t)(down ? k : 0);
}

/* ---------- .tst 腳本 ---------- */
static char *script, dirName[1024], word[1024];
static FILE *outFile;
static char outPath[2048], cmpPath[2048];
static struct { int addr, l, w, r; char name[64]; } col[64];
static int ncol;

static int getWord(void) {
    for (;;) {
        while (isspace((unsigned char)*script)) script++;
        if (script[0] == '/' && script[1] == '/') { while (*script && *script != '\n') script++; }
        else break;
    }
    if (!*script) return 0;
    int n = 0;
    if (*script == '"') {
        script++;
        while (*script && *script != '"') if (n < 1000) word[n++] = *script++; else script++;
        if (*script) script++;
    } else if (strchr(",;{}", *script)) word[n++] = *script++;
    else while (*script && !isspace((unsigned char)*script) && !strchr(",;{}", *script) && n < 1000)
        word[n++] = *script++;
    word[n] = '\0';
    return 1;
}
static void pad(int n) { while (n-- > 0) fputc(' ', outFile); }
static void header(void) {
    fputc('|', outFile);
    for (int i = 0; i < ncol; i++) {
        int width = col[i].l + col[i].w + col[i].r, len = (int)strlen(col[i].name);
        if (len > width) len = width;
        pad((width - len) / 2);
        fprintf(outFile, "%.*s", len, col[i].name);
        pad(width - len - (width - len) / 2);
        fputc('|', outFile);
    }
    fputc('\n', outFile);
}
static void row(void) {
    fputc('|', outFile);
    for (int i = 0; i < ncol; i++) {
        pad(col[i].l);
        fprintf(outFile, "%*d", col[i].w, RAM[col[i].addr]);
        pad(col[i].r);
        fputc('|', outFile);
    }
    fputc('\n', outFile);
}
static void runScript(void) {
    while (getWord()) {
        if (!strcmp(word, "output-file")) {
            getWord();
            snprintf(outPath, sizeof outPath, "%s/%s", dirName, word);
            outFile = fopen(outPath, "w");
            if (!outFile) { perror(outPath); exit(1); }
        } else if (!strcmp(word, "compare-to")) {
            getWord();
            snprintf(cmpPath, sizeof cmpPath, "%s/%s", dirName, word);
        } else if (!strcmp(word, "output-list")) {
            ncol = 0;
            while (getWord() && word[0] != ';' && word[0] != ',') {
                if (sscanf(word, "RAM[%d]%%D%d.%d.%d", &col[ncol].addr, &col[ncol].l, &col[ncol].w, &col[ncol].r) != 4) {
                    fprintf(stderr, "不支援的輸出格式: %s\n", word); exit(1);
                }
                *strchr(word, '%') = '\0';
                snprintf(col[ncol++].name, sizeof col[0].name, "%.63s", word);
            }
            header();
        } else if (!strcmp(word, "set")) {
            int a;
            getWord();
            if (sscanf(word, "RAM[%d]", &a) != 1) { fprintf(stderr, "不支援 set %s\n", word); exit(1); }
            getWord();
            RAM[a & 32767] = (int16_t)atoi(word);
        } else if (!strcmp(word, "repeat")) {       // 只會用來重複 ticktock / vmstep
            getWord();
            long n = atol(word);
            while (getWord() && word[0] != '}') ;
            while (n-- > 0) step();
        } else if (!strcmp(word, "output")) row();
        else if (!strcmp(word, "echo")) getWord();
    }
}
static int sameFile(const char *a, const char *b) {     // 忽略 \r；答案檔的 * 代表任意字元
    FILE *f = fopen(a, "r"), *g = fopen(b, "r");
    if (!f || !g) { perror(b); return 0; }
    int x, y;
    do {
        do x = fgetc(f); while (x == '\r');
        do y = fgetc(g); while (y == '\r');
    } while ((x == y || (y == '*' && x != EOF)) && y != EOF);
    fclose(f); fclose(g);
    return x == y;
}
static char *readAll(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    char *buf = calloc(1, 1 << 20);
    if (!buf || fread(buf, 1, (1 << 20) - 1, f) == 0) { perror(path); exit(1); }
    fclose(f);
    return buf;
}

static void saveScreen(const char *path) {              // 512x256 黑白圖
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    fprintf(f, "P1\n512 256\n");
    for (int y = 0; y < 256; y++) {
        for (int x = 0; x < 512; x++) {
            fputc('0' + ((RAM[16384 + y * 32 + x / 16] >> (x % 16)) & 1), f);
            if (x % 64 == 63) fputc('\n', f);
        }
    }
    fclose(f);
}

int main(int argc, char **argv) {
    int n = 1;
    long steps = 10000000;
    const char *test = NULL, *screen = NULL;
    int dumpAt = 0, dumpN = 0;
    while (n < argc && strncmp(argv[n], "--", 2)) n++;
    if (n == 1) { fprintf(stderr, "用法見 tools/sim.h 開頭\n"); return 1; }
    load(n - 1, argv + 1);
    for (int i = n; i + 1 < argc; i += 2) {
        char *o = argv[i], *v = argv[i + 1];
        int a, b;
        if (!strcmp(o, "--test")) test = v;
        else if (!strcmp(o, "--steps")) steps = atol(v);
        else if (!strcmp(o, "--keys")) keys = v;
        else if (!strcmp(o, "--screen")) screen = v;
        else if (!strcmp(o, "--poke") && sscanf(v, "%d=%d", &a, &b) == 2) RAM[a & 32767] = (int16_t)b;
        else if (!strcmp(o, "--dump") && sscanf(v, "%d,%d", &dumpAt, &dumpN) == 2) ;
        else { fprintf(stderr, "不認得的選項 %s\n", o); return 1; }
    }
    if (test) {
        snprintf(dirName, sizeof dirName, "%s", test);
        char *s = strrchr(dirName, '/');
        if (s) *s = '\0'; else strcpy(dirName, ".");
        script = readAll(test);
        runScript();
        fclose(outFile);
        int ok = sameFile(outPath, cmpPath);
        printf("%s %s\n", ok ? "通過" : "失敗", test);
        return !ok;
    }
    while (steps-- > 0) step();
    for (int i = 0; i < dumpN; i++) printf("RAM[%d]=%d\n", dumpAt + i, RAM[(dumpAt + i) & 32767]);
    if (screen) saveScreen(screen);
    return 0;
}
#endif
