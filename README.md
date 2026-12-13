# Wizardry 8 繁體中文化專案（wizardry8-zhtw）

針對經典 CRPG《巫術 8》（*Wizardry 8*）**Fan-Patch 1.28 build 6735** 所打造的繁體中文（台灣慣用語）在地化與引擎掛鉤專案。

本專案採**非破壞性覆寫**設計：不修改原版 `DATA.SLF`、`ENG.SLF` 或 `Wiz8_v128.exe`，透過代理載入 `cfagent1.28.dll`（並串接原本的 `cfagent1.28_orig.dll`）與 `Data\` 下的鬆散檔案覆寫，安全實現完整的繁體中文顯示與現代 Windows 體驗修正。

---

## 主要特色

### 完整繁體中文化內容
- **系統介面與 UI**（`STRINGDATA.DAT`）：選單、創角、職業、種族、屬性、技能、戰鬥與設定介面。
- **資料庫**（`DATABASES\*.DBS`）：道具名稱與說明、法術名稱與說明、怪物名稱、任務與冒險事件日誌（`FACT.DBS`）。
- **訊息與語音字幕**（`MESSAGES\*.MSG`）：全區域事件訊息、戰鬥記錄與角色性格語音字幕。
- **全 NPC 對話腳本**（`NPC SCRIPTS\*.NSF`）：共 165 個腳本、6,968 筆對話完整翻譯，並保留原版腳本指令、英文關鍵字觸發邏輯與 Fan-Patch `NPC_ZANT.NSF` 修正。
- **NPC 對話關鍵字清單**（`keywords_zh_tw.txt`）：共 1,143 筆雙語對照（`中文 原英文`），僅改變右側清單顯示與自動換行，底層排序、存檔、分類與下方輸入框維持純英文，不影響任何 NPC 對話判定。
- **專有名詞一致性**：種族、陣營與純音譯地名採用「中文（English）」對照策略，方便搭配英文攻略查閱，詳見 [translations/glossary.md](translations/glossary.md)。

### 引擎渲染與現代 Windows 修正（`cfagent1.28.dll`）
- **原位點陣中文渲染**：攔截 SGP 字型量測與繪製函式，英文與數字保留原版 `.sti` 美術字型，中文以 GDI 點陣快取精準對齊原版行高與動態 16BPP 調色盤顏色（含羊皮紙任務日誌雙色區分已完成／進行中任務）。
- **完整 CJK 自動斷行**：修正一般文字框（`W8TextBuffer`）、下方訊息通知列（`ShowNotice`）、畫面上方 NPC 對話氣泡（`PortraitQuote`）與右側對話關鍵字清單的中文斷行、捲動與滑鼠點選判定。
- **高解析度視窗／全螢幕滑鼠比例縮放**（`[Fixes] ScaleMouseCursor=1`）：修正 OpenGLa 高解析視窗（如 2K 視窗）或全螢幕下，游標被鎖在左上 `640×480`、其餘區域成為隱形死區導致進遊戲後要晃動十幾秒才看到游標的問題。
- **消除離開遊戲錯誤提示音**（`[Fixes] SuppressExitErrorBeep=1`）：修正 Fan-Patch 1.28 啟動器借用 `gzErrorMsg` 緩衝區儲存設定後未清空，導致每次正常離開遊戲都會靜默呼叫 `MessageBoxA(..., "0", "Error", MB_ICONERROR)` 發出 Windows 錯誤音效的 bug。
- **Windows 11 啟動亂碼彈窗修正工具**（[tools/fix_wiz8dll_win11_popup.py](tools/fix_wiz8dll_win11_popup.py)）：選用補丁，修正 Fan-Patch 1.28 的 `Wiz8.dll` 在 Windows 11 下誤判 `CreateThread(DialogLanguageBox2)` 失敗而跳出俄文亂碼彈窗的問題（會自動備份 `Wiz8.dll.orig`）。

---

## 系統需求

- 正版 *Wizardry 8*（GOG / Steam 皆可）
- **Wizardry 8 Fan-Patch 1.28 build 6735**（以 `Wiz8_v128.exe` 啟動）
- Windows 10 / 11（預設使用繁體 Windows 內建 **新細明體 `PMingLiU`**，免額外安裝字型）
- 若要自行從原始碼編譯：
  - Visual Studio 2022（含 C++ 桌面開發 / x86 MSVC 工具組）
  - Python 3.10+

---

## 快速安裝（從原始碼建置並套用）

1. 先確認你的遊戲目錄已經安裝好 **Wizardry 8 + Fan-Patch 1.28 build 6735**（內含 `Wiz8_v128.exe`、`Wiz8.dll`、`cfagent1.28.dll`、`Data\DATA.SLF`）。
2. 下載本專案並執行一鍵編譯與安裝腳本：

```powershell
git clone https://github.com/<your-username>/wizardry8-zhtw.git
cd wizardry8-zhtw
python tools\build_release.py install --game-dir "C:\GOG Games\Wizardry 8"
```

若在 Windows 11 啟動 `Wiz8_v128.exe` 會跳出俄文亂碼彈窗，可加上 `--fix-win11-popup`：

```powershell
python tools\build_release.py install --game-dir "C:\GOG Games\Wizardry 8" --fix-win11-popup
```

> 腳本會自動將原本的 `cfagent1.28.dll` 備份為 `cfagent1.28_orig.dll`，部署新的繁中掛鉤 DLL 與 `wiz8_zh_tw.ini`，並從你本機的 `DATA.SLF` / `ENG.SLF` 產生鬆散繁中覆寫檔到 `Data\` 目錄。

---

## 設定檔說明（`wiz8_zh_tw.ini`）

安裝後可在遊戲目錄的 `wiz8_zh_tw.ini`（範本見 [config/wiz8_zh_tw.ini](config/wiz8_zh_tw.ini)）調整以下選項：

- **`[Font]` / `[Journal]`**：預設使用系統內建 `PMingLiU`（新細明體）；也支援免安裝直接讀取自訂 `.ttf` 字型（例如開源點陣字 [俐方體 Cubic 11](https://github.com/ACh-K/Cubic-11)，將 `Cubic_11.ttf` 放到 `Data\FONTS\` 並取消 INI 內對應兩行註解即可切換）。
- **`[Journal]` 配色**：可自訂 `DoneColor`（已完成任務／標題，預設 `1C120A` 濃墨黑褐）與 `ActiveColor`（進行中任務，預設 `A51212` 朱砂紅）。
- **`[Fixes]`**：
  - `SuppressExitErrorBeep=1`：消除離開遊戲時的系統錯誤音效。
  - `ScaleMouseCursor=1`：啟用高解析視窗／全螢幕滑鼠比例縮放。

---

## 專案目錄結構

```text
wizardry8-zhtw/
├── config/
│   └── wiz8_zh_tw.ini              # 預設設定檔範本
├── src/
│   ├── wiz8_zh_tw.cpp              # 繁中字型渲染、CJK 斷行、關鍵字對照與引擎修正 DLL
│   └── build.bat                   # MSVC x86 一鍵編譯腳本
├── tools/
│   ├── build_release.py            # 一鍵編譯並安裝中文化補丁到指定遊戲目錄
│   ├── stringdata_tool.py          # STRINGDATA.DAT 拆解／打包
│   ├── dbs_tool.py                 # *.DBS 資料庫拆解／打包
│   ├── msg_tool.py                 # MESSAGES\*.MSG 拆解／打包
│   ├── nsf_tool.py                 # NPC SCRIPTS\*.NSF 拆解／打包
│   ├── keywords_tool.py            # 產生 NPC 對話關鍵字雙語對照表
│   └── fix_wiz8dll_win11_popup.py  # Fan-Patch 1.28 Win11 啟動亂碼彈窗修正工具
├── translations/
│   ├── glossary.md                 # 專有名詞譯名規範
│   ├── stringdata.json             # UI 介面字串譯稿
│   ├── messages.json               # 系統訊息與語音字幕譯稿
│   ├── npc_scripts.json            # 全 165 個 NPC 對話譯稿（6,968 筆）
│   ├── keywords.json               # NPC 對話關鍵字清單譯稿（1,143 筆）
│   └── dbs/                        # 道具、法術、怪物、任務日誌資料庫譯稿
├── LICENSE                         # MIT License
└── README.md
```

---

## 致謝與版權聲明

- 本專案之引擎分析與中文化技術參考了以下優秀社群專案，謹致謝忱：
  - **Wizardry 8 Fan-Patch 1.28**
  - [munument1/Wizardry8-KR](https://github.com/munument1/Wizardry8-KR)（韓文化 DLL 掛鉤架構啟發）
  - [agluszak/wizardry-8-decomp](https://github.com/agluszak/wizardry-8-decomp)（反編譯原始碼參考，協助精準定位 UI、斷行與輸入處理函式）
- *Wizardry 8* 原版遊戲與所有遊戲資產版權皆屬原權利人所有；本儲存庫**不包含**任何原版遊戲執行檔、`.SLF` 封裝檔或二進位資產，需搭配正版遊戲本體使用。
- 本專案原創之原始碼與工具以 [MIT License](LICENSE) 釋出。
