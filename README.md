# 《巫術 8》（Wizardry 8）繁體中文補丁

本專案為經典角色扮演遊戲《巫術 8》（*Wizardry 8*）的**繁體中文（台灣慣用語）中文化補丁**。

安裝過程**不修改任何原版遊戲封裝檔（`DATA.SLF`）或執行檔（`Wiz8.exe`）**，提供一鍵安裝與一鍵還原工具，並完全相容原版英文存檔。

---

## 版本選擇（開始前請先看這裡！）

本專案提供兩條各自獨立的版本線，**強烈推薦絕大多數玩家選擇「寬螢幕原版（`wide-v1.0.0`）」**：

| 版本線 | 對應基底 | 適合誰？ | 下載位置 |
|---|---|---|---|
| **⭐ 寬螢幕原版 `wide-v1.0.0`（推薦主力）** | **Steam / GOG 官方原版 1.2.4**<br>＋ 開源 [`wiz8-widescreen`](https://github.com/abr17/wiz8-widescreen) | **大多數新玩家與純原版玩家**<br>• 原生 **Direct3D 11**（免設 `3DSetup`、免裝模擬器）<br>• 真 **16:9～32:9 寬螢幕不拉伸**<br>• 已修安帕尼樓梯與 **22+ 項原版 Bug**<br>• 內附 **Fan-Patch 1.28 舊存檔一鍵轉檔工具** | **[下載最新寬螢幕版（`wide-v1.0.0`）](https://github.com/RubberSoul1126/wizardry8-zhtw/releases/latest)** |
| **Fan-Patch 1.28 專用版 `v1.0.5`** | **Fan-Patch 1.28**（build 6850 / 6735） | **已裝 Fan-Patch 1.28 的老玩家**<br>• 需要 7 名傭兵、Parallel World 大型模組、或 Fan-Patch 專屬戰鬥加速與擴充設定 | **[下載 Fan-Patch 版（`v1.0.5`）](https://github.com/RubberSoul1126/wizardry8-zhtw/releases/tag/v1.0.5)**<br>（[設定指南](docs/fanpatch-setup.md)） |

> **不知道選哪一個？**  
> 剛買 Steam / GOG 原版、還沒裝過任何補丁 → 直接選 **寬螢幕原版（`wide-v1.0.0`）**！  
> 已經用 Fan-Patch 版（`v1.0.x`）玩到一半想搬家 → 只要沒開 7 傭兵或大型模組，用寬螢幕版內附的 **`Convert_FP128_Saves.bat`** 即可把存檔無損轉過來繼續玩！  
> *(兩條版本線的內建更新檢查各自獨立：寬螢幕版僅追蹤 `wide-v*`，Fan-Patch 版僅追蹤 `v1.*`，互不干擾。)*

---

## 實機畫面預覽

### 寬螢幕原版（`wide-v1.0.0` — 16:9 真寬螢幕）

![16:9 寬螢幕主選單與繁體中文版本提示](docs/W8-zhtw-wide-menu.jpg)
*16:9 真寬螢幕主選單（搭配 `wiz8-widescreen v1.0.5`）：畫面不拉伸、保留原版質感，右下角顯示「繁體中文寬螢幕版 v1.0」與「回報問題」按鈕，並內建寬螢幕線獨立版本更新檢查。*

![16:9 寬螢幕 NPC 對話與中英對照關鍵字清單](docs/W8-zhtw-wide-dialogue.jpg)
*安帕尼基地營「亞米爾將軍（General Yamir）」16:9 寬螢幕對話實機畫面：左右隊員狀態列延伸至兩側、中間 3D 視野自然擴展；上方繁中對話框自動斷行、專有名詞採「中文 (English)」對照，右側雙語關鍵字清單並列呈現並自動換行，下方輸入欄維持英文以確保對話判定與存檔 100% 相容。*

### Fan-Patch 1.28 版（`v1.0.5` — 4:3 經典比例）

![修道院開局與下方訊息紀錄框](docs/W8-zhtw-pic1.png)
*修道院開局戰鬥畫面：完整顯示繁體中文戰鬥紀錄，英文與數字保留原版美術字型。*

![角色與裝備物品詳情介面](docs/W8-zhtw-pic2.png)
*中後期存檔的角色與裝備檢視畫面：角色屬性、背包欄位、道具名稱、法術效果與詳細說明皆已完整繁體中文化並自動換行。*

---

## 一、安裝方式（請依版本線二選一）

### 方案 A：寬螢幕原版（`wide-v1.0.0` — 推薦主力）

1. **準備乾淨的官方原版《巫術 8》（1.2.4）**
   - Steam 版或 GOG 版皆可，請勿與 Fan-Patch 1.28 混裝在同一個資料夾。
2. **安裝開源寬螢幕補丁 `wiz8-widescreen`**（本繁中版已實測對應 **`v1.0.5`**）
   - 至 **[abr17/wiz8-widescreen Releases](https://github.com/abr17/wiz8-widescreen/releases/latest)** 下載 **`Wiz8WideSetup.exe`**。
   - 執行後選好遊戲資料夾按 **Install** 即可，**不需要**再去跑 `3DSetup.exe`。
   - 詳細圖文步驟與進遊戲後的推薦勾選，請看 **[`wiz8-widescreen` 中文安裝與設定指南](docs/widescreen-setup.md)**。
3. **安裝繁體中文寬螢幕版並啟動**
   - 到本頁右側 **[Releases](https://github.com/RubberSoul1126/wizardry8-zhtw/releases/latest)** 下載 **`Wizardry8-zhtw-wide-v1.0.0.zip`**。
   - 解壓縮到桌面或任意資料夾，點兩下執行 **`Install_ZhTW.bat`**（純英文提示，繁中／簡中／英文 Windows 皆不亂碼），選擇遊戲資料夾（包含 `Wiz8.exe` 的那一層）。
   - 直接執行 **`Wiz8.exe`**（或從 Steam 按「開始遊戲」），進遊戲後可到 **OPTIONS → 影像 / 實驗功能**（已完整中文化）調整無邊框／視窗、解析度、視距與原版錯誤修正。

---

### 方案 B：Fan-Patch 1.28 專用版（`v1.0.5`）

1. **準備正版遊戲並安裝 Fan-Patch 1.28**
   - GOG 版或 Steam 版皆可。
   - 至 ModDB 下載 Fan-Patch 1.28：
     - [ModDB - Wizardry 8 Fan-Patch v1.28 (build 6709)](https://www.moddb.com/games/wizardry-8/downloads/wizardry-8-fan-patch-v128-build-6709)（或至 [ModDB - Wizardry 8 下載專區](https://www.moddb.com/games/wizardry-8/downloads) 搜尋最新版）
   - 解壓覆蓋到《巫術 8》遊戲資料夾，確認出現 `Wiz8_v128.exe` 與 `Wiz8.dll`。
   - 建議先開一次 `Wiz8_v128.exe` 點右側 **Check for updates** 升級到 **`build 6850`**（`build 6735` 亦可相容）。詳細啟動器設定請看 **[Fan-Patch 1.28 建議設定指南](docs/fanpatch-setup.md)**。
2. **安裝繁體中文 Fan-Patch 版**
   - 前往 **[v1.0.5 Release 頁面](https://github.com/RubberSoul1126/wizardry8-zhtw/releases/tag/v1.0.5)** 下載 **`Wizardry8-zhtw-v1.0.5.zip`**。
   - 解壓縮後點兩下執行 **`install_zhtw.bat`**，選擇遊戲資料夾完成安裝（若為 Win11 且仍用舊版 `build 6735`，依提示輸入 `Y` 可一併消除啟動亂碼彈窗）。
3. **啟動遊戲**
   - 執行遊戲資料夾裡的 **`Wiz8_v128.exe`**，確認啟動器左側勾選 **`On CFAgent`**、左下角語系下拉選單維持 **`English`**，按下 **Play** 即可遊玩。

---

## 二、這個中文化包含什麼？

### 完整的繁體中文內容（兩版本線皆包含）
- **介面與選單**：主選單、創角、職業、種族、屬性、技能、戰鬥、商店、系統設定，以及 **`wiz8-widescreen` 新增的影像／實驗功能** 或 **Fan-Patch 1.28 擴充設定**（依所選版本線）。
- **裝備、法術、怪物與任務日誌**：所有道具名稱與說明、法術名稱與效果、怪物名稱、冒險事件日誌（並以濃墨黑褐／朱砂紅雙色區分已完成與進行中的任務，比原版更好閱讀）。
- **全部訊息與語音字幕**：探索提示、戰鬥紀錄、全 36 組隊員個性語音字幕。
- **全 165 位 NPC 對話與關鍵字清單**：完整翻譯 6,968 句 NPC 對話，右側對話關鍵字清單以「**中文 原英文**」並列顯示並自動換行（種族、陣營與純音譯地名亦採中英對照），方便搭配網路英文攻略查詢，且不影響原版關鍵字判定與存檔。

### 各版本線專屬整合與貼心工具
- **寬螢幕原版（`wide-v1.0.0`）**：
  - **與 `wiz8-widescreen` 零衝突共存**：由 `winmm.dll` 透明代理載入（避開對方的 `version.dll`），並於執行期動態接管 `wiz8hy.dll` 的文字繪製函式，未來 `wiz8-widescreen` 更新時具備高度相容性。
  - **獨立更新提醒與一鍵回報**：背景靜默檢查 `wide-v*` 新版補丁（可在 `wiz8_zh_tw.ini` 關閉），主選單右下角可直接點「回報問題」開啟 GitHub Issues。
  - **Fan-Patch 1.28 舊存檔無損轉換工具（`Convert_FP128_Saves.bat`）**：免裝 Python 即可一鍵將標準 Fan-Patch 存檔轉回原版 1.2.4 格式（自動備份原檔、保留原檔名）。
- **Fan-Patch 1.28 版（`v1.0.5`）**：
  - **高解析視窗滑鼠縮放（建議開啟）**：修正高解析視窗模式下鼠標卡在右下死區的問題（`ScaleMouseCursor=1`，僅於視窗模式生效、全螢幕不介入）。
  - **獨立更新提醒與一鍵回報**：背景檢查 `v1.*` 新版補丁與主選單一鍵回報。
  - **舊版 `build 6735` 相容修補**：自動消除離開遊戲錯誤提示音與 Win11 啟動俄文亂碼彈窗（升級至 **`build 6850`** 後官方已內建修正，本補丁亦無縫相容）。

---

## 三、常見問題（Q&A）

**Q：原本玩到一半的英文原版存檔可以繼續玩嗎？**
可以！兩個版本都完全相容原版 1.2.4 存檔，隨時安裝或還原都不會影響存檔。

**Q：我之前是用你們的 Fan-Patch 1.28 繁中版（`v1.0.x`），存檔能搬來寬螢幕版嗎？**
可以！只要你沒有在 Fan-Patch 開啟「7 名傭兵」或「Parallel World 大型模組」等超出原版規格的擴充功能，執行寬螢幕版壓縮包裡的 **`Convert_FP128_Saves.bat`** 即可一鍵無損轉換（技術細節見 [Fan-Patch 1.28 存檔格式筆記](docs/fp128-save-format.md)）。

**Q：如果想換回英文原版怎麼辦？**
- **寬螢幕原版**：執行安裝包裡的 **`Uninstall_ZhTW.bat`**，會自動移除 `winmm.dll` 與繁中覆寫檔，保留原版與 `wiz8-widescreen`。
- **Fan-Patch 1.28 版**：執行安裝包裡的 **`uninstall_zhtw.bat`**，會自動移除繁中覆寫檔並還原原本的 `cfagent1.28.dll`（與 `Wiz8.dll`）。

**Q：可以更換中文字型或調整任務日誌顏色嗎？**
可以！用記事本打開遊戲資料夾裡的 `wiz8_zh_tw.ini`：
- 預設使用 Windows 內建的**新細明體（`PMingLiU`）**，免安裝任何字型即可清晰顯示。
- 如果你想改用開源點陣字 **[俐方體 Cubic 11](https://github.com/ACh-K/Cubic-11)**，只要把下載的 `Cubic_11.ttf` 放到遊戲目錄的 `Data\FONTS\`，再把 `wiz8_zh_tw.ini` 裡方案 B 的分號 `;` 拿掉即可切換。
- 任務日誌的已完成／進行中顏色（`DoneColor` / `ActiveColor`）也可直接在 `wiz8_zh_tw.ini` 裡調整。

**Q：遇到當機、閃退、亂碼或翻譯錯誤該怎麼回報？**
- **中文化相關問題**（翻譯錯字、亂碼、斷行、對話關鍵字或安裝繁中補丁後才出現的異常）：歡迎到本專案 **[Issues 頁面](https://github.com/RubberSoul1126/wizardry8-zhtw/issues)** 點選 **New issue**，並附上：
  1. **使用的版本與環境**：例如 `寬螢幕原版 wide-v1.0.0`（或 `Fan-Patch 版 v1.0.5`）、Steam / GOG、Windows 10 / 11、在什麼地點或操作時發生。
  2. **畫面截圖**。
  3. **紀錄檔（`wiz8_zh_tw.log`）**：位於遊戲資料夾內，每次啟動會自動產生。
- **寬螢幕／D3D11 顯示引擎本體問題**（若先執行 `Uninstall_ZhTW.bat` 還原回英文版後仍會發生）：屬 `wiz8-widescreen` 本體範圍，請直接向原作者 **[abr17/wiz8-widescreen Issues](https://github.com/abr17/wiz8-widescreen/issues)** 回報。

---

<details>
<summary><strong>給開發者與想幫忙修錯字的朋友（點擊展開）</strong></summary>

### 專案目錄結構

```text
wizardry8-zhtw/
├── config/
│   └── wiz8_zh_tw.ini              # 預設設定檔範本
├── docs/                           # 截圖、寬螢幕／Fan-Patch 設定指南與存檔格式技術筆記
├── installer/                      # 一鍵安裝／還原／存檔轉換腳本
├── src/
│   ├── wiz8_zh_tw.cpp              # 繁中字型渲染、CJK 斷行、關鍵字雙語顯示核心（支援 1.2.4 與 1.28 雙目標）
│   ├── winmm_proxy.h / winmm.def   # 寬螢幕原版（1.2.4 / wiz8-widescreen）透明 winmm.dll 代理層
│   ├── build_wide.bat              # 編譯寬螢幕原版 build\winmm.dll
│   └── build.bat                   # 編譯 Fan-Patch 1.28 版 build\cfagent1.28.dll
├── tools/
│   ├── convert_fp128_save.py       # Fan-Patch 1.28 (.SAV) 轉回原版 1.2.4 存檔轉換工具
│   ├── build_release.py            # 從原始碼編譯並套用到指定遊戲目錄
│   ├── make_release_zip.py         # 打包 GitHub Releases 安裝 ZIP
│   ├── stringdata_tool.py          # STRINGDATA.DAT 拆解／打包
│   ├── dbs_tool.py                 # *.DBS 資料庫拆解／打包
│   ├── msg_tool.py                 # MESSAGES\*.MSG 與 QUOTES\*.MSG 拆解／打包
│   ├── nsf_tool.py                 # NPC SCRIPTS\*.NSF 拆解／打包
│   └── keywords_tool.py            # 產生 NPC 對話關鍵字對照表 keywords_zh_tw.txt
└── translations/
    ├── glossary.md                 # 專有名詞譯名規範
    ├── stringdata.json             # UI 介面字串譯稿
    ├── messages.json               # 系統訊息與語音字幕譯稿
    ├── npc_scripts.json            # 全 165 個 NPC 對話譯稿（6,968 筆）
    ├── keywords.json               # NPC 對話關鍵字清單譯稿（1,143 筆）
    └── dbs/                        # 道具、法術、怪物、任務日誌資料庫譯稿
```

### 從原始碼自行編譯

需求：Visual Studio 2022（C++ x86 工具組）、Python 3.10+。

```powershell
# 編譯寬螢幕原版（1.2.4 / wiz8-widescreen）DLL（輸出至 build\winmm.dll）
src\build_wide.bat

# 編譯 Fan-Patch 1.28 版 DLL（輸出至 build\cfagent1.28.dll）
src\build.bat
```

### 協助修正譯文
歡迎直接修改 `translations/` 底下的 JSON 檔或 [translations/glossary.md](translations/glossary.md) 提交 Pull Request，請留意保留原文字串中的格式化佔位符（如 `%s`、`%d`、`%S`）與專有名詞一致性。

</details>

---

## 致謝與聲明

- 感謝以下社群專案讓本中文化成為可能：
  - **[abr17/wiz8-widescreen](https://github.com/abr17/wiz8-widescreen)** & **[abr17/wiz8-d3d11](https://github.com/abr17/wiz8-d3d11)**（開源真寬螢幕引擎與原生 Direct3D 11 渲染驅動）
  - **[agluszak/wizardry-8-decomp](https://github.com/agluszak/wizardry-8-decomp)** & **[abr17/wizardry-8-decomp](https://github.com/abr17/wizardry-8-decomp)**（反編譯原始碼參考，協助精準對接原版 1.2.4、斷行、對話關鍵字雙語顯示與存檔格式分析）
  - **Wizardry 8 Fan-Patch 1.28**（v1.x 版本線支援基礎）
  - **[munument1/Wizardry8-KR](https://github.com/munument1/Wizardry8-KR)**（DLL 掛鉤與字型渲染架構啟發）
- *Wizardry 8* 原版遊戲與資產版權皆屬原權利人所有，本專案僅提供中文化補丁與開源工具，不含任何原版遊戲執行檔或封裝資產，請支持正版遊戲。
- 本專案原創原始碼與工具以 [MIT License](LICENSE) 釋出。
