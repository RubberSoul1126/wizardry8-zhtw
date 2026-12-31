# Wizardry 8 Fan-Patch 1.28 (build 6735) 建議設定指南

安裝好 **Fan-Patch 1.28** 後，啟動器（Launcher 1.6）裡的英文選項較多。其實大部分維持預設即可，只要照以下兩個步驟設定，就能在現代 Windows 上穩定遊玩。

---

## 第一步：先在遊戲資料夾執行 `3DSetup1_28c.exe`

> [!IMPORTANT]
> 請直接到遊戲資料夾裡點兩下執行 **`3DSetup1_28c.exe`**，**不要**從 `Wiz8_v128.exe` 啟動器裡按 `3DSetup` 按鈕。

| 項目 | 建議設定 | 說明 |
|---|---|---|
| **3D Video** | **`OpenGLa`**（或 `DirectX7`） | 現代顯卡建議優先選 `OpenGLa`；若在特定電腦的視窗模式遇到鍵盤移動延遲，改選 **`DirectX7`** 即可 |
| **Resolution** | **依螢幕選 4:3 解析度（32-bit）** | • **2K／4K 螢幕**：`1600×1200`<br>• **Full HD（1080p）螢幕**：`1280×960`（或 `1440×1080`）<br>• **HD（768p／筆電）螢幕**：`1024×768`（或 `800×600`） |
| **Audio / Sound** | **`Miles Fast 2D Positional Audio`** | 現代 Windows 相容性最好，較不易爆音或無聲 |

設定完成後儲存關閉，再接著進行第二步。

---

## 第二步：開啟 `Wiz8_v128.exe` 逐項核對啟動器設定

![Fan-Patch 1.28 Launcher 1.6 建議勾選畫面](fanpatch-launcher-setup.jpg)

以下依啟動器實際畫面的**由左到右、由上到下**順序，列出每一項是否要勾選：

### 左欄：核心與 Bug 修正

#### 【`1.28` 區塊】
1. **`On CFAgent`**：✅ **必勾**
   - 繁體中文補丁的載入口，**不勾就會變回英文版**。
2. **`Instantly starts`**：✅ **建議勾選**
   - 按下 `Play` 後直接啟動遊戲，減少等待。
3. **`Extra voicesets`（數字欄）**：🔢 **維持預設 `2`**
   - 擴充自訂語音包欄位數，保持預設即可。
4. **`Stamina loss on failed lock picking`**：⬜ **建議不勾**
   - 開鎖失敗是否扣除耐力；不勾維持原版規則，想增加挑戰才勾。
5. **`Umpani Base Camp building step fix`**：✅ **建議勾選**
   - 修正安帕尼營地門檻偶爾會卡住人物走不過去的原版 Bug。
6. **`Uncap enemy groups`**：⬜ **新手不勾**（老手想刷怪可勾）
   - 解除單群敵人數量上限（不勾維持原版上限，勾選後可能一次遇到數十隻敵人）。
7. **`Vanilla spell targetting`**：⬜ **建議不勾**
   - 不勾＝採用 Fan-Patch 改良後的法術視野／目標判定。
8. **`Unlock Races`**：⬜ **保持不勾**（預設反灰）
   - 解除種族職業限制的 Mod 選項。
9. **`Fixed Charm spell due to NPC reputation overflow`**：✅ **建議勾選**
   - 修正施放魅惑術時 NPC 好感度數值溢位的原版 Bug。

#### 【`1.26` 區塊】
10. **`Maximum resistance 200`**：⬜ **建議不勾**
    - 將抗性上限從原版 100 提高到 200；不勾維持原版遊戲平衡。
11. **`Attribute rollover fix`**：✅ **建議勾選**
    - 修正中後期疊加增益讓屬性超過 128 時數值歸 1 的溢位 Bug。

#### 【左下角：診斷、音效與語言】
12. **`Engine diagnostics`**：⬜ **不勾**（除錯診斷模式，平時不要開）
13. **`Without sound`**：⬜ **不勾**（靜音啟動，平時不要開）
14. **`3DSetup` 按鈕**：請改在第一步於資料夾外直接執行 `3DSetup1_28c.exe`。
15. **`VIDEOCFG` 文字欄**：**留空**（自動讀取 `3DSetup1_28c.exe` 存好的設定）。
16. **左下角語言下拉選單**：🌐 **請選 `English`**（若不小心變成俄文，從這裡切回 `English`；繁中補丁需在英文基底下運作）。

---

### 中欄：啟動、快速存檔、略過動畫與快取

17. **`Play` 按鈕**：全部設好後點這裡進遊戲。
18. **`Parallel world` 按鈕／右上 `Parallel World - Original` 勾選框**：⬜ **不勾**（維持原版遊戲，不要切換為其他大型英文改版 Mod）。
19. **`Quick Save name/total`**：🔢 **維持預設 `Quick`／`3`**（快速存檔名稱與輪替保留數量）。
20. **`Skip video`（略過開場動畫）**：
    - **`All`**：✅ **建議選 `All`**（開場與過場動畫目前沒有中文字幕，且若視窗模式漏勾 `Full screen mode video` 容易因舊版 Bink 解碼器閃退，選 `All` 最穩）
    - 若想保留動畫，再改選 `Sir-Tech Logo`，並務必確認右側有勾選 `Full screen mode video`。
21. **`Clearing image caching STI`**：🔽 **維持 `No`**
    - 把圖片快取留在記憶體中，切換背包、商店與對話介面較不卡頓。

---

### 右欄：更新與視窗模式設定

22. **`Check for updates` 按鈕**：線上檢查並更新至最新 **`build 6850`**（`build 6850` 已官方修正 Win11 啟動亂碼彈窗、離開錯誤提示音與高 FPS 移動延遲，且與繁體中文補丁完全相容）。
23. **`Site` 按鈕**：開啟 Fan-Patch 相關社群頁面。
24. **`Skip Launcher dialog`**：⬜ **建議不勾**（若勾選，下次開啟會直接進遊戲而不再顯示這個設定視窗）。
25. **右下角顯示模式設定區**：
    - **`Windowed mode`**：依個人喜好二選一
      - ✅ **勾選**＝視窗模式（可隨時切出來查攻略）
      - ⬜ **不勾**＝傳統全螢幕模式
    - *(以下僅「視窗模式」需要設定，玩全螢幕可略過)*
    - **`Full screen mode video`**：✅ **建議勾選**（視窗模式下若不勾，播放開場或過場動畫時容易因舊版 `BINKW32.DLL` 相容性而閃退）
    - **`Save Window proportions`**：✅ **建議勾選**（依比例開啟視窗且可直接用滑鼠拖拉大小；`Centre` 與 `Set XYWH` 保持不勾即可）
    - **`Keep running when window is inactive`**：⬜ **視個人習慣**（不勾＝切去別的視窗時遊戲暫停；勾選＝切出去遊戲照跑）
    - **`Remember`**（記住視窗位置與大小）：
      - `X and Y positions`：視個人需求勾選（若想每次記住移動後的位置可勾 `Constantly`）
      - `Width and Height`：✅ **建議勾選 `Constantly`**（拉大縮小視窗後，下次開遊戲自動記住尺寸）
    - **`Maintain aspect ratio when manually resizing window`**：✅ **視窗模式必勾**（拖拉視窗邊框縮放時自動鎖定 4:3 比例，畫面與中文字不變形）
    - **`Always on top`**：⬜ **建議不勾**（避免遊戲視窗一直壓住其他程式）

---

## 補充提醒

- **不要手動開啟 Windows 相容性模式**：不要對 `Wiz8_v128.exe` 按右鍵設定 WinXP／Win7 相容性，Fan-Patch 1.28 已針對現代 Windows 改寫，開相容性反而容易閃退。
- **Windows 11 啟動跳出俄文亂碼視窗**：執行繁中補丁 `install_zhtw.bat` 時，照提示輸入 **`Y`** 即可一鍵修好。
- **回主頁**：[返回《巫術 8》繁體中文補丁首頁](../README.md)
