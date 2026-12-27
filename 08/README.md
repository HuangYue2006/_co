# 第 11 週：虛擬機（下）流程與函數呼叫

[vm2asm.c](vm2asm.c) 把一個或多個 `.vm` 翻成一個 `.asm`。

- **call**：把返回位址、LCL、ARG、THIS、THAT 存進堆疊，再跳到函數。
- **return**：把回傳值放到 ARG[0]，還原上面存的值，跳回去。
- **省空間**：`call` 和 `return` 各只產生一份共用副程式，否則大程式會超過 32K 的 ROM。
- 有 `Sys.init` 時，自動在開頭加上 `SP=256; call Sys.init`。

```bash
gcc -o vm2asm vm2asm.c
./vm2asm FunctionCalls/NestedCall/NestedCall.asm FunctionCalls/NestedCall/*.vm
```

**測試**：6 個官方 `.tst` 全部通過。

**限制**：`gt`、`lt` 用相減判斷，兩數差超過 16 位元範圍時會判斷錯誤。
