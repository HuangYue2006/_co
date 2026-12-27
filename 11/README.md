# 第 12 週：Jack 編譯器（下）產生 VM 程式碼

[jack_compiler.c](jack_compiler.c) 的結構和第 10 章相同，只是把輸出 XML 換成輸出 VM 指令。

- **符號表**：記錄變數的型別、種類與編號，對應到 `static`、`this`、`argument`、`local`。
- **運算式**：先輸出兩個運算元，再輸出運算子。乘除法呼叫 `Math.multiply`、`Math.divide`。
- **物件**：建構子用 `Memory.alloc` 配置空間；呼叫方法時，把物件當作第 0 個參數。

```bash
gcc -o jack_compiler jack_compiler.c && ./jack_compiler Pong/*.jack
```

**測試**：第 11 章的 6 個程式都能編譯。實際執行了 Average、ComplexArrays、ConvertToBin，結果正確；Pong 能啟動並顯示畫面。
