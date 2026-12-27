# 第 13 週：nand2tetris 作業系統的設計與運作原理

Jack OS 是 8 個 Jack 類別組成的函式庫。它沒有多工、檔案系統或權限保護，作用是讓程式不必直接操作硬體。

| 類別 | 功能 | 做法 |
|---|---|---|
| Sys | 開機、停機、等待 | 依序初始化各類別，再呼叫 `Main.main` |
| Memory | 記憶體配置 | 用鏈結串列管理空閒區塊 |
| Math | 乘、除、開根號 | 用加法和位元運算組出來 |
| Screen | 畫點、線、方形、圓 | 直接寫入螢幕記憶體 |
| Output | 顯示文字 | 把 8×11 的字型貼到螢幕 |
| Keyboard | 讀鍵盤 | 反覆讀取 RAM[24576] |
| String、Array | 字串、陣列 | 向 Memory 要空間 |

## 開機流程

`SP=256` → `Sys.init` → Memory → Math → Screen → Output → Keyboard → `Main.main` → `Sys.halt`

Memory 要最先初始化，因為其他類別都需要配置記憶體。

## 記憶體配置圖

| 位址 | 用途 |
|---|---|
| 0–15 | SP、LCL、ARG、THIS、THAT、temp 等 |
| 16–255 | static 變數 |
| 256–2047 | 堆疊 |
| 2048–16383 | 堆積（heap），`Memory.alloc` 管理的範圍 |
| 16384–24575 | 螢幕 |
| 24576 | 鍵盤 |

## 運作原理

- **Memory**：每個區塊前面有一格記錄大小。`alloc` 找第一個夠大的區塊，從尾端切一塊出來；`deAlloc` 把區塊放回串列，並和相鄰的空閒區塊合併，避免記憶體越切越碎。
- **Math**：乘法像直式乘法，`y` 的某個位元是 1 就加上左移後的 `x`，最多 16 次。除法遞迴把除數加倍，再逐步還原。開根號從高位元開始試。
- **Screen**：每個 word 是 16 個像素，像素 (x, y) 在 `16384 + y*32 + x/16`。畫水平線時整個 word 一起寫，不必一點一點畫。斜線用 Bresenham 演算法，只需要加減法。
- **Output**：畫面共 23 行、64 列。一個 word 放兩個字，所以寫入時要保留另一半。
- **Keyboard**：沒有中斷，只能一直讀（polling）。`readChar` 等到按下再放開，才算一個字。

## 測試

用自己的編譯器編譯後，Array、Math、Memory、MemoryDiag 的官方 `.tst` 都通過。Screen、Output、String 的畫面與官方圖片目視相符；Keyboard、Sys 用模擬按鍵跑完，但 `Sys.wait` 的實際秒數沒有校正，會隨模擬器的速度改變。
