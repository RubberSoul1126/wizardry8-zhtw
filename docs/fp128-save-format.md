# Fan-Patch 1.28 存檔格式與轉回原版 1.2.4 技術筆記

本文記錄 **Wizardry 8 Fan-Patch 1.28（build 6735 / 6850）** 與 **官方原版 1.2.4（GOG / Steam）** 之間 `.SAV` 存檔二進位格式的精確差異，以及無損轉換方法，供未來 **v2.0 寬螢幕原版繁中補丁** 提供玩家遷移舊存檔使用。

## 實測驗證結論

於 2026-12-31 使用兩份實際 Fan-Patch 1.28 存檔（初期新局與後期 168 NPC 進度）實測轉回原版 1.2.4，並在 `Wiz8.exe` (1.2.4) + `abr17/wiz8-widescreen` (v1.0.5) 下**成功載入進遊戲**。

> **適用前提**：存檔未使用 Fan-Patch 專屬的結構擴充玩法（例如 7 名傭兵、Parallel World 大型模組、或改寫 `W8Character` / `GSTA` 大小的擴充選項）。標準原版角色與設定下，`GSTA`（70,982 bytes）與 `W8Character`（`0x1862` bytes）皆與原版 100% 相同。

---

## 四項二進位格式差異

### 1. 檔案檔頭 Magic Bytes（偏移 `0x00`）
- **原版 1.2.4**：`RIFF`（`52 49 46 46`）
- **Fan-Patch 1.28**：`WIZ8`（`57 49 5A 38`）
- 原版 `W8Chunk::OpenExistingRiff` 與 `wiz8-widescreen` 的 `IsSaveFileWhole` 都會檢查開頭 4 bytes 是否為 `RIFF`，不符會直接隱藏該存檔。
- 檔頭結構（14 bytes）：`magic[4]` + `uint16 version (0x00FF)` + `uint32 body_size (= file_size - 10)` + `uint32 chunk_count`。

### 2. 額外區塊 `FPAT`
- Fan-Patch 1.28 在頂層區塊中多寫入一個 13-byte payload 的 `FPAT` 區塊（例：`4f 1a 00 00 e8 03 00 00 00 74 00 00 00`，前 4 bytes `0x1a4f = 6735` 為 build 號）。
- 轉換時移除整個 `FPAT` 區塊，並同步遞減 `chunk_count` 與更新 `body_size`。

### 3. 版本區塊 `GVER`（12 bytes）
- **原版 1.2.4**：`uint32[3] = { 1, 2, 4 }`
- **Fan-Patch 1.28**：`uint32[3] = { 1, 2, 8 }`
- 原版 `OptionsScreen.cpp` 載入前會檢查 `major + minor * 0.1f + patch * 0.01f <= 1.24f`，因此必須將 `GVER` 改回 `{ 1, 2, 4 }`。

### 4. NPC 狀態區塊 `NPCT`（關鍵結構差異）
- **原版 1.2.4**（`W8NpcState`，`0x13D` = 317 bytes，見反編譯 `include/wiz8/layouts/npc_state.h`）：
  - `+0x27`：`W8Character*`（非 0 時緊接 `uint32 size (0x1862)` + `W8Character[0x1862]`）
  - `+0x2C`：`uint8 partner_index`（此 NPC 在 `g_npc_states` 中的索引）
  - `+0x2E`：`uint8 name_style`（NPC 資料庫編號，決定載入哪一份 `.nsf` 對話腳本）
  - `+0x30`：`int16 item_ids[40]`（80 bytes，空位填 `-1` = `0xFFFF`）
  - `+0x115`：`uint8 item_weights[40]`（40 bytes，空位填 `0`）
- **Fan-Patch 1.28**：
  - 為了突破 NPC 數量（255）與 40 筆物品上限，將原本 `+0x30` 的空出區域改存：
    - `+0x30`：`uint32 partner_index`（原本的 `+0x2C` 被歸零）
    - `+0x34`：`uint32 name_style`（原本的 `+0x2E` 被歸零）
    - `+0x38`：`uint32 item_cnt`
    - `+0x3C`：動態陣列指標（執行期指標，讀檔可忽略；`+0x40..+0x7F` 與 `+0x115..+0x13C` 皆為 0）
  - 並在每筆 317 bytes 的 `W8NpcState` 後面、RPC `W8Character` 之前，額外寫入 **`item_cnt * 3` bytes**。
  - 每 3 bytes 為一組 `(int16 item_id, uint8 item_weight)`，剛好對應原版的 `item_ids[k]` 與 `item_weights[k]`。
  - 若未還原 `item_cnt * 3`，會觸發 `NPC Manager.cpp line 535` 斷言；若未還原 `+0x2E`（`name_style`），隊伍中招募的 NPC（RPC）會綁錯 NPC 編號導致 `script_file == NULL`，進戰鬥一講話就在 `RunNpcScriptLine`（`0x00525FCD`）當機。
- **轉換還原步驟**：
  1. 讀取每個 NPC 的 317 bytes `W8NpcState`，先取出 `partner_index = uint32 @ +0x30`、`name_style = uint32 @ +0x34`、`item_cnt = uint32 @ +0x38`。
  2. 將 `partner_index` 寫回 `+0x2C`、`name_style` 寫回 `+0x2E`（確認皆 `<= 255`）。
  3. 讀取緊接其後的 `item_cnt * 3` bytes，解包成 `(item_id, item_weight)`（取前 40 筆）。
  4. 寫回原版固定陣列：`item_ids[40]`（`+0x30`，不足 40 筆補 `-1`）與 `item_weights[40]`（`+0x115`，不足補 `0`）。
  5. 移除外掛的 `item_cnt * 3` bytes，保留 RPC 的 `0x1862` 角色區塊與尾端 `LoadNpcItemLists`（每筆 `0x14` bytes）不變。
  6. 驗證解析指標必須精準等於 `NPCT` 區塊尾端（0 位元組誤差）。

---

## 轉換工具使用方式

已實作於 [`tools/convert_fp128_save.py`](../tools/convert_fp128_save.py)，預設**非破壞性**（不會覆蓋原檔）：

```powershell
# 檢視存檔資訊（不修改任何檔案）
python tools/convert_fp128_save.py "D:\Games\Wizardry8\Saves" --inspect

# 轉換單一存檔（輸出為 <檔名> Vanilla.SAV）
python tools/convert_fp128_save.py "D:\Games\Wizardry8\Saves\Dean Game.SAV"

# 整批轉換整個 Saves 資料夾到另一個資料夾（保留原檔名）
python tools/convert_fp128_save.py "D:\Games\Wizardry8\Saves" --out-dir "D:\Games\Wizardry8_Wide\Saves"
```
