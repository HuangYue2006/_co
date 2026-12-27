// VM 轉 Hack 組合語言： vm2asm <out.asm> <a.vm> [b.vm ...]
// 第 7 章（算術、記憶體存取）與第 8 章（流程、函數呼叫）都在這一支。
// 只要某個檔案定義了 Sys.init，就會在開頭加上啟動碼：SP=256; call Sys.init 0
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FILE *out;
static char file[256];              // 目前的檔名（static 變數用）
static char func[256] = "";         // 目前的函數名（標籤用）
static int uid = 0;                 // 產生不重複標籤
static int useCall = 0, useReturn = 0;

#define E(...) (fprintf(out, __VA_ARGS__), fputc('\n', out))

static void die(const char *msg, const char *s) {
    fprintf(stderr, "%s.vm 錯誤：%s: %s\n", file, msg, s);
    exit(1);
}

static void pushD(void) { E("@SP\nAM=M+1\nA=A-1\nM=D"); }    // *SP++ = D
static void popD(void)  { E("@SP\nAM=M-1\nD=M"); }           // D = *--SP

/* ---------- 第 7 章：算術與邏輯 ---------- */
static void binary(const char *op) { popD(); E("A=A-1\nM=%s", op); }

static void compare(const char *jump) {      // 成立放 -1 (true)，否則放 0
    popD();
    E("A=A-1\nD=M-D\nM=-1");
    E("@$$CMP%d\nD;%s\n@SP\nA=M-1\nM=0\n($$CMP%d)", uid, jump, uid);
    uid++;
}

static void arithmetic(const char *c) {
    if      (!strcmp(c, "add")) binary("D+M");
    else if (!strcmp(c, "sub")) binary("M-D");
    else if (!strcmp(c, "and")) binary("D&M");
    else if (!strcmp(c, "or"))  binary("D|M");
    else if (!strcmp(c, "neg")) E("@SP\nA=M-1\nM=-M");
    else if (!strcmp(c, "not")) E("@SP\nA=M-1\nM=!M");
    else if (!strcmp(c, "eq"))  compare("JEQ");
    else if (!strcmp(c, "gt"))  compare("JGT");
    else if (!strcmp(c, "lt"))  compare("JLT");
    else die("不認得的指令", c);
}

/* ---------- 第 7 章：push / pop ---------- */
static const char *basePointer(const char *seg) {   // 基底位址存在指標裡的區段
    if (!strcmp(seg, "local"))    return "LCL";
    if (!strcmp(seg, "argument")) return "ARG";
    if (!strcmp(seg, "this"))     return "THIS";
    if (!strcmp(seg, "that"))     return "THAT";
    return NULL;
}
static int fixedAddress(const char *seg, int i, char *a) {  // 位址固定的區段
    if (!strcmp(seg, "temp"))         sprintf(a, "%d", 5 + i);
    else if (!strcmp(seg, "pointer")) sprintf(a, "%d", 3 + i);
    else if (!strcmp(seg, "static"))  sprintf(a, "%s.%d", file, i);
    else return 0;
    return 1;
}
static void push(const char *seg, int i) {
    char a[300];
    const char *base = basePointer(seg);
    if (!strcmp(seg, "constant")) E("@%d\nD=A", i);
    else if (base && i == 0)      E("@%s\nA=M\nD=M", base);
    else if (base)                E("@%s\nD=M\n@%d\nA=D+A\nD=M", base, i);
    else if (fixedAddress(seg, i, a)) E("@%s\nD=M", a);
    else die("不認得的區段", seg);
    pushD();
}
static void pop(const char *seg, int i) {
    char a[300];
    const char *base = basePointer(seg);
    if (base && i == 0) { popD(); E("@%s\nA=M\nM=D", base); }
    else if (base) {                                 // 先把目標位址存到 R13
        E("@%s\nD=M\n@%d\nD=D+A\n@R13\nM=D", base, i);
        popD();
        E("@R13\nA=M\nM=D");
    }
    else if (fixedAddress(seg, i, a)) { popD(); E("@%s\nM=D", a); }
    else die("不能 pop 到這個區段", seg);
}

/* ---------- 第 8 章：函數呼叫 ----------
 * call 與 return 的程式碼很長，每次都展開會塞爆 32K 的 ROM，
 * 所以只產生一份共用副程式 ($$CALL, $$RETURN)，呼叫處用幾個指令跳過去。 */
static void call(const char *f, int nArgs) {
    useCall = 1;
    E("@%d\nD=A\n@R14\nM=D", nArgs);                 // R14 = 參數個數
    E("@%s\nD=A\n@R13\nM=D", f);                     // R13 = 函數位址
    E("@$$RET%d\nD=A\n@$$CALL\n0;JMP\n($$RET%d)", uid, uid);   // D = 返回位址
    uid++;
}
static void function(const char *f, int nLocals) {
    snprintf(func, sizeof func, "%s", f);
    E("(%s)", f);
    for (int i = 0; i < nLocals; i++) E("@SP\nAM=M+1\nA=A-1\nM=0");
}
static void sharedRoutines(void) {
    const char *save[] = {"LCL", "ARG", "THIS", "THAT"};
    if (useCall) {
        E("($$CALL)");
        pushD();                                     // 存返回位址
        for (int i = 0; i < 4; i++) { E("@%s\nD=M", save[i]); pushD(); }
        E("@SP\nD=M\n@LCL\nM=D");                    // LCL = SP
        E("@R14\nD=D-M\n@5\nD=D-A\n@ARG\nM=D");      // ARG = SP - nArgs - 5
        E("@R13\nA=M\n0;JMP");
    }
    if (useReturn) {
        E("($$RETURN)");
        E("@LCL\nD=M\n@R13\nM=D");                   // R13 = frame
        E("@5\nA=D-A\nD=M\n@R14\nM=D");              // R14 = 返回位址（要先取，免得被回傳值蓋掉）
        popD();
        E("@ARG\nA=M\nM=D");                         // 回傳值放到 ARG[0]
        E("@ARG\nD=M+1\n@SP\nM=D");                  // SP = ARG + 1
        for (int i = 3; i >= 0; i--) E("@R13\nAM=M-1\nD=M\n@%s\nM=D", save[i]);
        E("@R14\nA=M\n0;JMP");
    }
}

/* ---------- 主程式 ---------- */
static void translate(const char *path) {
    char line[1024], op[64], a[256], b[64];
    FILE *in = fopen(path, "r");
    if (!in) { perror(path); exit(1); }
    const char *slash = strrchr(path, '/');
    snprintf(file, sizeof file, "%s", slash ? slash + 1 : path);
    char *dot = strrchr(file, '.');
    if (dot) *dot = '\0';
    func[0] = '\0';

    while (fgets(line, sizeof line, in)) {
        char *c = strstr(line, "//");
        if (c) *c = '\0';
        int n = sscanf(line, "%63s %255s %63s", op, a, b);
        if (n <= 0) continue;
        E("// %s%s%s%s%s", op, n > 1 ? " " : "", n > 1 ? a : "", n > 2 ? " " : "", n > 2 ? b : "");
        if (n == 3) {
            int i = atoi(b);
            if      (!strcmp(op, "push"))     push(a, i);
            else if (!strcmp(op, "pop"))      pop(a, i);
            else if (!strcmp(op, "function")) function(a, i);
            else if (!strcmp(op, "call"))     call(a, i);
            else die("不認得的指令", op);
        } else if (n == 2) {                         // 標籤加上函數名，避免撞名
            if      (!strcmp(op, "label"))   E("(%s$%s)", func, a);
            else if (!strcmp(op, "goto"))    E("@%s$%s\n0;JMP", func, a);
            else if (!strcmp(op, "if-goto")) { popD(); E("@%s$%s\nD;JNE", func, a); }
            else die("不認得的指令", op);
        } else if (!strcmp(op, "return")) { useReturn = 1; E("@$$RETURN\n0;JMP"); }
        else arithmetic(op);
    }
    fclose(in);
}

static int definesSysInit(const char *path) {
    char line[1024], op[64], a[256];
    int found = 0;
    FILE *in = fopen(path, "r");
    if (!in) { perror(path); exit(1); }
    while (!found && fgets(line, sizeof line, in))
        found = sscanf(line, "%63s %255s", op, a) == 2
                && !strcmp(op, "function") && !strcmp(a, "Sys.init");
    fclose(in);
    return found;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "用法: vm2asm out.asm a.vm [b.vm ...]\n"); return 1; }
    int boot = 0;
    for (int i = 2; i < argc; i++) boot |= definesSysInit(argv[i]);
    out = fopen(argv[1], "w");
    if (!out) { perror(argv[1]); return 1; }
    if (boot) { E("@256\nD=A\n@SP\nM=D"); call("Sys.init", 0); }
    for (int i = 2; i < argc; i++) translate(argv[i]);
    E("($$END)\n@$$END\n0;JMP");                       // 程式結束後停在這裡
    sharedRoutines();
    fclose(out);
    return 0;
}
