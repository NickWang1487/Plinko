# Plinko 彈珠台遊戲 (Assembly Language Project)

本專案為組合語言課程（Assembly Language）之實作專題，結合 **32-bit x86 組合語言（NASM）** 與 **C++（Raylib）** 開發的桌上型彈珠台（Plinko）遊戲。透過底層組合語言處理核心運算與遊戲邏輯，並搭配 C++ 與 Raylib 驅動圖形渲染與手繪美術介面。

---

## 遊戲特色與介面設計

遊戲畫面採用三欄式版面配置與原創極簡線條手繪美術風格：

* **中央彈珠台主舞台（Plinko Pegboard）**：模擬彈珠落下、碰撞釘陣與掉入底部不同倍率獎池的物理軌跡與計分判定。
* **左側事件面板（Event Panel）**：即時顯示局內觸發的隨機事件、特殊加成狀態或遊戲日誌。
* **右側商店介面（Shop Interface）**：提供玩家使用獲得的積分購買升級道具、解鎖特殊彈珠或強化盤面收益。
* **原創手繪視覺資源**：包含自製遊戲背景、UI 面板與物件貼圖。

---

## 技術架構 (Tech Stack)

| 類別 | 採用技術 / 工具 | 用途說明 |
| :--- | :--- | :--- |
| **核心邏輯** | 32-bit x86 Assembly (`NASM`) | 負責關鍵數值計算、狀態判定與底層邏輯實作 |
| **圖形與視窗** | C++ / `Raylib` | 負責視窗管理、2D 貼圖渲染、音效播放與輸入偵測 |
| **編譯工具鏈** | `MinGW` (32-bit) | 連結 NASM 產生的目的檔（`.obj`）與 C++ 程式碼 |
| **開發環境** | Visual Studio Code (Windows) | 程式碼編輯、Git 版本控制與本地編譯測試 |

---

## 專案目錄結構

```text
Plinko/
├── .vscode/
│   └── c_cpp_properties.json   # VS Code C/C++ 與 Raylib 標頭檔路徑設定
├── build.bat                   # Windows 一鍵組譯與編譯腳本
├── logic.asm                   # x86 組合語言核心邏輯模組
├── main.cpp                    # C++ 主程式與 Raylib 畫面渲染
├── .gitignore                  # Git 忽略清單（排除 .exe、.obj 等編譯產物）
└── README.md                   # 專案說明文件
```

---

## 環境建置與編譯指南

### 1. 前置需求
* Windows 作業系統
* **NASM**（Netwide Assembler，需加入系統環境變數 `PATH`）
* **MinGW-w64 (32-bit)** 編譯器（`g++`）
* **Raylib**（32-bit 開發函式庫與標頭檔）

### 2. 取得專案（建議存放於 `C:\` 本機目錄）
為避免 OneDrive 同步機制導致編譯時發生檔案鎖定（File-locking）或產生多餘暫存檔，請將專案 Clone 至本機 `C:\` 路徑下：

```bash
cd C:\
git clone [https://github.com/NickWang1487/Plinko.git](https://github.com/NickWang1487/Plinko.git)
cd Plinko
```

### 3. 編譯與執行
在專案根目錄下直接執行 `build.bat`，或透過終端機手動編譯：

```bash
# 方式一：執行一鍵編譯腳本
./build.bat

# 方式二：手動組譯並連結執行檔
nasm -f win32 logic.asm -o logic.obj
g++ -m32 main.cpp logic.obj -o plinko.exe -lraylib -lopengl32 -lgdi32 -lwinmm
./plinko.exe
```

---

## 團隊協作規範

1. **禁止直接推送至 `main` 分支**：所有功能開發與 Bug 修復皆須從最新的 `main` 開立獨立分支（例如 `feat/shop-ui`、`fix/collision`）。
2. **透過 Pull Request 合併**：完成本機測試並 Push 分支後，於 GitHub 發起 Pull Request，由專案管理員（@NickWang1487）審查並執行 Merge。
3. **避免上傳編譯產物**：請勿將 `.exe`、`.obj` 等本機編譯產物納入版控，以維持儲存庫整潔。
