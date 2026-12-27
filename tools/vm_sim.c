// VM 模擬器： vm_sim a.vm b.vm ... [選項]，選項見 sim.h
// 直接執行 VM 指令，從 Sys.init 開始，用來測試第 11、12 章。
#include "sim.h"

enum { ADD, SUB, NEG, EQ, GT, LT, AND, OR, NOT, PUSH, POP, GOTO, IFGOTO, FUNCTION, CALL, RETURN };
static const char *opName[] = {"add","sub","neg","eq","gt","lt","and","or","not","push","pop",
                               "goto","if-goto","function","call","return"};
enum { LCL_S = 1, ARG_S, THIS_S, THAT_S, CONST_S, STATIC_S, TEMP_S, POINTER_S };
static const char *segName[] = {"","local","argument","this","that","constant","static","temp","pointer"};

typedef struct { int op, a, b; char *target; } Ins;
typedef struct { char *name; int addr; } Label;
static Ins *code;
static Label *labels;
static int ncode, nlabels, pc;
#define MAX 200000

static void die(const char *m, const char *s) { fprintf(stderr, "VM 錯誤：%s %s\n", m, s); exit(1); }
static char *dup2s(const char *a, const char *b) {
    char *s = malloc(strlen(a) + strlen(b) + 2);
    if (!s) die("記憶體不足", "");
    sprintf(s, "%s$%s", a, b);
    return s;
}
static int byName(const void *a, const void *b) { return strcmp(((Label *)a)->name, ((Label *)b)->name); }
static int resolve(char *name) {
    Label k = {name, 0}, *r = bsearch(&k, labels, (size_t)nlabels, sizeof(Label), byName);
    if (!r) die("找不到", name);
    return r->addr;
}

static void load(int n, char **files) {
    char line[1024], op[64], a[256], b[64], func[256] = "";
    int staticBase = 16;
    code = calloc(MAX, sizeof(Ins));
    labels = calloc(MAX, sizeof(Label));
    if (!code || !labels) die("記憶體不足", "");
    for (int i = 0; i < n; i++) {
        int maxStatic = -1;
        FILE *f = fopen(files[i], "r");
        if (!f) { perror(files[i]); exit(1); }
        while (fgets(line, sizeof line, f)) {
            char *c = strstr(line, "//");
            if (c) *c = '\0';
            int k = sscanf(line, "%63s %255s %63s", op, a, b);
            if (k <= 0) continue;
            if (ncode == MAX || nlabels == MAX) die("程式太大", files[i]);
            if (!strcmp(op, "label")) { labels[nlabels++] = (Label){dup2s(func, a), ncode}; continue; }
            Ins *p = &code[ncode++];
            for (p->op = 0; p->op <= RETURN && strcmp(opName[p->op], op); p->op++) ;
            if (p->op > RETURN) die("不認得的指令", op);
            if (p->op == PUSH || p->op == POP) {
                for (p->a = 1; p->a <= POINTER_S && strcmp(segName[p->a], a); p->a++) ;
                if (p->a > POINTER_S) die("不認得的區段", a);
                p->b = atoi(b);
                if (p->a == STATIC_S) {
                    if (p->b > maxStatic) maxStatic = p->b;
                    p->b += staticBase;
                }
            } else if (p->op == FUNCTION) {
                strcpy(func, a);
                p->b = atoi(b);
                labels[nlabels++] = (Label){dup2s(a, ""), ncode - 1};
            } else if (p->op == CALL) { p->b = atoi(b); p->target = dup2s(a, ""); }
            else if (p->op == GOTO || p->op == IFGOTO) p->target = dup2s(func, a);
        }
        fclose(f);
        staticBase += maxStatic + 1;
    }
    if (staticBase > 256) die("static 變數太多", "");
    qsort(labels, (size_t)nlabels, sizeof(Label), byName);
    for (int i = 0; i < ncode; i++) if (code[i].target) code[i].a = resolve(code[i].target);
    pc = resolve("Sys.init$");
    RAM[0] = 256;
}

#define SP RAM[0]
static void push(int v) {
    if (SP >= 2048) die("堆疊溢位", "");
    RAM[SP++] = (int16_t)v;
}
static int16_t pop(void) { return RAM[--SP]; }
static int address(int seg, int i) {
    switch (seg) {
        case STATIC_S:  return i;
        case TEMP_S:    return 5 + i;
        case POINTER_S: return 3 + i;
        default:        return (RAM[seg] + i) & 32767;     // LCL ARG THIS THAT 在 RAM[1..4]
    }
}
static void step(void) {
    Ins *p = &code[pc++];
    int16_t x, y;
    switch (p->op) {
        case NEG: push(-pop()); break;
        case NOT: push(~pop()); break;
        case PUSH: push(p->a == CONST_S ? p->b : readRAM(address(p->a, p->b))); break;
        case POP:  y = pop(); RAM[address(p->a, p->b)] = y; break;
        case GOTO: pc = p->a; break;
        case IFGOTO: if (pop()) pc = p->a; break;
        case FUNCTION: for (int i = 0; i < p->b; i++) push(0); break;
        case CALL:
            push(pc);
            for (int i = 1; i <= 4; i++) push(RAM[i]);
            RAM[2] = (int16_t)(SP - 5 - p->b);
            RAM[1] = SP;
            pc = p->a;
            break;
        case RETURN: {
            int frame = RAM[1], ret = (uint16_t)RAM[frame - 5];
            RAM[RAM[2]] = pop();
            SP = (int16_t)(RAM[2] + 1);
            for (int i = 1; i <= 4; i++) RAM[i] = RAM[frame - 5 + i];
            pc = ret;
            break;
        }
        default:
            y = pop(); x = pop();
            push(p->op == ADD ? x + y : p->op == SUB ? x - y : p->op == AND ? (x & y) : p->op == OR ? (x | y)
                 : p->op == EQ ? -(x == y) : p->op == GT ? -(x > y) : -(x < y));
    }
}
