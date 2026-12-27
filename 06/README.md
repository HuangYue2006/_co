# 第 10 週：組譯器

[asm.c](asm.c) 把 `.asm` 翻成 `.hack`，分兩趟：

1. **第一趟**：記下每個 `(LABEL)` 的指令位址。
2. **第二趟**：逐行翻譯。`@xxx` 查符號表，沒見過的變數從 RAM[16] 開始配置；`dest=comp;jump` 查對照表。

```bash
gcc -o asm asm.c && ./asm add/Add.asm add/Add.hack
```

**測試**：Add、Max、Rect 和第 5 章官方的 `.hack` 相同；Pong 沒有官方答案，改為確認有符號與無符號（`PongL`）兩版結果一致。
