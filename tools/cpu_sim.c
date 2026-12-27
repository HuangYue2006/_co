// Hack CPU 模擬器： cpu_sim prog.hack [選項]，選項見 sim.h
#include "sim.h"

static uint16_t ROM[32768], A = 0, PC = 0;
static int16_t D = 0;

static void load(int n, char **files) {
    char line[64];
    int pc = 0;
    if (n != 1) { fprintf(stderr, "只能載入一個 .hack\n"); exit(1); }
    FILE *f = fopen(files[0], "r");
    if (!f) { perror(files[0]); exit(1); }
    while (fgets(line, sizeof line, f)) {
        if (line[0] != '0' && line[0] != '1') continue;
        if (pc == 32768) { fprintf(stderr, "程式超過 32K ROM\n"); exit(1); }
        ROM[pc++] = (uint16_t)strtol(line, NULL, 2);
    }
    fclose(f);
}

static void step(void) {
    uint16_t I = ROM[PC & 32767];
    if (!(I & 0x8000)) { A = I; PC++; return; }
    // ALU：和第 2 章一樣依 zx nx zy ny f no 六個控制位元計算
    int16_t x = D, y = (I & 0x1000) ? readRAM(A) : (int16_t)A, r;
    if (I & 0x800) x = 0;
    if (I & 0x400) x = (int16_t)~x;
    if (I & 0x200) y = 0;
    if (I & 0x100) y = (int16_t)~y;
    r = (I & 0x80) ? (int16_t)(x + y) : (int16_t)(x & y);
    if (I & 0x40) r = (int16_t)~r;
    int jump = ((I & 4) && r < 0) || ((I & 2) && r == 0) || ((I & 1) && r > 0);
    uint16_t target = A;
    if (I & 8)    RAM[A & 32767] = r;       // 要在改 A 之前寫入
    if (I & 0x20) A = (uint16_t)r;
    if (I & 0x10) D = r;
    PC = jump ? target : PC + 1;
}
