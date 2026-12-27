# 第 12 週：Jack 編譯器（上）語法分析

- [lexer.h](lexer.h)：把原始碼切成 token，並跳過空白與註解。
- [jack_analyzer.c](jack_analyzer.c)：遞迴下降分析，每條語法規則對應一個函數，輸出 XML 語法樹。

```bash
gcc -o jack_analyzer jack_analyzer.c
./jack_analyzer Square/Main.jack MainT.xml Main.xml
```

**測試**：輸出放在各資料夾的 `output/`，14 個檔案和官方 `.xml` 內容相同。
