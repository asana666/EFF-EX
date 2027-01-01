# EFF-EX 維護紀錄（上游同步與修正）

> **用途**：記錄 EFF-EX 每次同步上游與修正時做了什麼、目前狀態、還沒做完的事。之後接手時（不論人或 AI）先讀這份，不需要重新翻對話。
> 每次有新動作就更新「目前狀態」和「待辦」，並在「時間軸」最上面加一筆。
> 最後更新：2027-01-01 20:42（台北時間）

## 作業規則（使用者指定）

- 所有動作都要寫進這份紀錄。
- 一律用中文回答。
- **改完直接推 GitHub `main`，不用等使用者實測**（2026-12-22 14:57 指定）。推之前仍要通過編譯檢查；每次修改各自一個 commit，方便單獨回退。
- 出問題時用 `git revert` 回退該 commit 再推，不要用 force push 改寫歷史。
- 分工（2026-12-22 15:02 起）：Claude 沒有這個 repo 的推送權限，由 Claude 改好、過編譯檢查、寫進使用者資料夾並附上提交指令；使用者推送；使用者說推了之後，Claude 比對 GitHub 與檢查過的版本。
- **提交時不要弄掉子模組連結**：`EFF-Mod-Manager`、`tools/Blender`、`tools/AnimeStudio` 三個資料夾必須存在（空的也可以），否則 `git add -A` 會把連結當成刪除（`671ac98` 就是這樣掉的）。

## 目前狀態（2027-01-01）

| 項目 | 狀態 |
| --- | --- |
| 版本 | **EFF-EX v1.3.2**（`VERSION` 第一行 `1.3.2`、`EFF_EX_VERSION = "1.3.2"`），上游基準 ssice-a/EFF **v2.0.48**（`44b1db6`） |
| 版控遠端 | `main` 追蹤本機 D 槽裸倉 `local`（`D:\GitBackups\EFF-EX.git`）；GitHub `origin` 帳號停權申訴中，`upstream` 已設為匿名拉取 |
| 本機原始碼 | `C:\Users\asus\Desktop\EFF-EX\repo`（已通過 MSVC x64 完整建置與部署） |
| 換行 | 使用者資料夾由 Windows git checkout，檔案是 **CRLF**。之後寫入檔案請維持 CRLF，避免整檔 diff |
| 建置／實測 | **EFF-EX v1.3.2**（含多配色 `lazyParts` 切色＋`*_VFXInstance`／蝴蝶衝刺消隱同步＋戰鬥自發光保護 `7837d67`）已於 2027-01-01 實機驗證：`LAZY-PART-STALL=0`、`DEMAND-LIFETIME-RECLAIM=0`、`RENDERER-COMPOSITOR-GAP=0`、`avgFps=47.8～48.6` |
| 迴歸測試 | `runtime_shape_bridge_smoke`（monolithic 路徑，發布腳本 `prepare_local_release.ps1` 會跑）已可編譯，五種模式全過，見時間軸 2026-12-31 11:55。發布腳本整份尚未重跑 |
| 已知限制 | 3D 烘焙接縫（正反面交界、脖子、大腿內側）會斷字或拉出殘影，整理工作延後（見待辦）。身體貼圖解析度上限，見「已知問題」。開啟身體清晰水流時，皮膚會稍微變亮、偏冷（換成布料材質的限制，見時間軸 2026-12-31） |

## 待辦

- [ ] **搜尋框簡繁都能找**：12-31 16:22 新增並通過編譯與測試，等遊戲內實測（步驟見時間軸）。
- [x] **清晰水流開啟後身體仍有明暗差**：12-31 15:26 回報，已分析影片；使用者決定不做獨立一層，換成「自然」檔差距也差不多。結論：換材質本身的限制，維持現狀，不改程式（見時間軸）。
- [ ] **Ins 面板繁體中文**：12-31 15:13 新增並通過編譯與測試，使用者已提交並推送（`2c65db6`），等遊戲內實測（步驟見時間軸）。
- [ ] **UID 開關「記住我的選擇」**：12-31 14:55 新增並通過編譯與測試，等遊戲內實測（步驟見時間軸）。
- [ ] **併上游 v2.0.47**：12-31 14:35 合併並通過編譯與測試，等遊戲內實測（步驟見時間軸）。
- [x] **清晰水流的膚色與三檔**：12-31 修改（`7a8dbba`），使用者同日遊戲內實測，回報「水流與IK都正常」。
- [x] **腿長浮空（issue 1）**：12-31 修正（`55765d0`），使用者同日遊戲內實測，回報「水流與IK都正常」。
- [ ] （小問題，合併時發現，未改）**滑鼠／互動驅動的材質動畫可能不更新**：`eiem_entry_controls.h` 處理 `usesMouseTokens`／`usesInteractTokens` 的那段只累加 `stateRevisions`，沒有累加 EFF-EX 的 `materialStateRevisions`，而材質動畫看的是後者。由程式推得，還沒有遇到實際案例。
- [x] **`runtime_shape_bridge_smoke` 編譯失敗**：`f9f5d08` 就有的問題，12-31 以 `7179900` 修好並併入 `main`。
- [x] **臉部疊圖變慢／不出現**：14:30 修正，使用者 14:48 確認正常。
- [ ] **2026-12-22 12:50 的 6 項修正**：第 3 項（李芷妍衝刺）、第 4 項（自動對齊保留手調值）使用者已確認正常；第 1 項造成上一條的問題；磁碟快取的檔案數量尚未回報。
- [x] **併上游 v2.0.37**：2026-12-22 建置、實測並發布 v1.1。
- [x] **併上游 v2.0.43**：2026-12-28 推送為 `951fe50`，並於 2026-12-29 隨 EFF-EX v1.2 正式發布。
- [x] **各分頁「仅看在场角色」**：已統一整合進材質／淫紋／身材／表情／掛飾／物理分頁，於 v1.2 實測完成。
- [x] **下雨時淫紋、牛奶、塗鴉與發光消失**：已新增 `HGRP/CharacterNPR_VFX` 加法自發光殼層（`render_queue = 2950`），與身體清晰水流、半透衣物及降雪完全共存。
- [x] **胸部與臀部物理逐角色設定**：已升級為全域＋逐角色獨立參數與統一目標選單，並移除角色功能排除限制。
- [x] **切主控雨水／清晰水流 1 秒延遲與關閉殘留**：已 hook `TrySetCharacterPerDrawData`、過濾 `AddedMaterialController` 追加 VFX 疊加槽，並將清晰水流開關與雨水覆寫連動。
- [ ] **配飾掛 Mod 部件（伊冯玩具）**：
  - [x] 階段 1：`part:<pkg>/<Part>` 來源，蒙皮綁到目標角色自己的骨頭，沿用 Mod 的材質與形態鍵動畫（12:35）。
  - [x] 階段 2：每個角色的位置／旋轉／縮放，寫進每次掛載各自複製的網格綁定姿勢（12:35）。
  - [ ] 使用者在別禮、李芷妍上實測（步驟見時間軸 12:35）。第一次實測（12:52）沒有掛上，見時間軸 13:00。
  - [x] 階段 3：全身解剖地標一鍵自動對齊（胯下／雙胸對稱乳釘／背部翅膀／頸圈／頭部／四肢）＋胸骨別名與技能殘影過濾（20:40）。
- [ ] **3D 烘焙接縫整理（加強版 A）**：使用者已決定要做，但延後處理。分析見時間軸 2026-12-17 15:15。
  - 修改位置：`eiem_entry_material_overrides.h` 的 `Bake3DBodyGraffitiPng`（背景執行緒）。
  - 三種塗鴉、三種牛奶、自訂圖全部自動適用，**不需要逐張微調**，只有共用參數。
  1. 來源圖依連通區分塊；先小幅膨脹，讓同一個字、同一個圖形歸成一塊。
  2. 先跑一遍投影，記錄來源每個像素是否被身體取用，算出每塊的覆蓋率以及是否碰到交界。被切到的塊整塊拿掉，完整的整塊保留（覆蓋率門檻暫定 90%）。
  3. 超過面積上限的大塊只在接縫處淡出，不整塊拿掉。
  4. `suMin`／`suMax`／`svMin`／`svMax` 由 clamp 改成透明，消除條紋殘影。
  5. 脖子頂端（`cy > dyTop+0.08*S`）改成漸淡。
  6. 軀幹和手臂交界（`|x|≈armStart`）兩側漸淡。
  7. 拉伸過度的三角形淡出。
  - 驗收：三種款式各重新烘焙一次，截圖脖子、身體兩側、大腿內側。
- [ ] （之後再說）**B. UV 版型匯出**：輸出角色實際 UV 展開圖，讓使用者在上面直接畫，再用「自訂」以 UV 座標貼回，可完美對齊。每個身體模型、每種效果都要各畫一張。
- [ ] （可選）身體貼圖只有 2048 時，把身體合成畫布最低提高到 4096（`kMinBody`）。代價見「已知問題」。
- [ ] （可選）省資源，見「資源占用估算」（12-24 重新估算）：
  - 淫紋發光貼圖自 12-21 起畫布是 4096，每個角色約 21 MiB（舊估算的 85 MiB 已過時），其中只有約 0.2% 有圖案。可用 `_EmissionMap` 的 tiling 只存有圖案的範圍，需要先在遊戲裡確認 Shader 支援。
  - 淫紋的深色底會逼出一張身體合成圖（約 17～21 MiB）。可加「不畫底色」開關。
  - 合成後釋放快取，省 RAM。

## 時間軸（新的在上）

### 2027-01-01 20:42 — 發布 EFF-EX v1.3.2（修復多配色 `lazyParts` 切色消失／特殊衝刺殘留 與 戰鬥攻擊掉自發光）

- 以 `7837d67` 為功能基準升版至 **EFF-EX v1.3.2**（`src/eiem_version.h`、`VERSION`、`README.md`、`README_EN.md`，tag `eff-ex-v1.3.2`，避開上游舊 tag `v1.3.2`），打包本機發行包 `EFF-EX-v1.3.2.zip` 與 `RELEASE_NOTES_v1.3.2.md` 並推送至本機裸倉 `local`。
- **Issue 1：修復多配色 `lazyParts` 切換 `$color` 消失、重載震盪、變黑與特殊衝刺殘留（`7837d67`）**：
  - `src/eiem_entry_demand_material_switch.h`：新增 `CollectProtectedSwitchKeys()` 在 `ReclaimSwitchProxyVram()` 卸載共用貼圖前保護所有存活及排隊中（含 `prepared && !submitted`）的 `SwitchLoad` 依賴；`kMinIdleSwitchCache` 改為動態 `max(48, 活躍數×2)` 並在有切換進行中暫緩非強制 LRU 驅逐；`kMaxSubmitsPerFrame` 由 `2` 提升至 `4`，徹底消除 1.3 秒反覆重載震盪。
  - `src/eiem_entry_unity_api.h` ＋ `src/eiem_entry_renderer_compositor.h`：綁定 `UnityApi::matGetTexture`，新增 `IsStaleWrongTextureVfx()`（比對同 Shader 與 `_BaseMap`，拒收遊戲以出生期佔位材質建立的過期 `*_VFXInstance`，不原地改寫共用實例避免串色，同時豁免 `EFF_*` 疊圖合成貼圖）與 `TickStaleVfxVanish()`（每幀監聽被拒收舊 `*_VFXInstance` 與 `info.replacingMaterials[0]` 之 `VFX_CHARACTER_DISSOLVE`／alpha／dissolve 狀態，讓切色後的飾品在訣蝴蝶特殊衝刺期間同步隱身、結束即回歸）。
  - `src/eiem_entry_runtime_shapes.h` ＋ `src/entry_surface_controls_api.h`：於 `UpdateLazyMaterial()` 加入低噪音 `[LAZY-PART-STALL]` 異常卡隱形診斷（平常零輸出）。
- **Issue 2：修復戰鬥攻擊期僅綁 `_EmissionBrightness` 的部件偶發掉自發光（`7837d67`）**：
  - `src/eiem_entry_material_animation.h`：新增 `CaptureEmissionGuard()`，凡 Layer 2 綁定 `_EmissionBrightness`（或 `_EmissionColor`）且來源 authored 材質啟用 `_EMISSION` 與 `_UseEmission > 0.5`，自動將未由作者覆寫的 `_UseEmission`、`_AlbedoAffectEmissive`、`_EmissionColor` 收進同一份 MPB 與直接寫入清單（零額外 MPB，不影響靜態部件 SRP Batcher），擋住戰鬥 Global MPB 寫 `0` 透穿。
  - `src/eiem_entry_renderer_compositor.h`：新增 `MaterialAnimLayer::preserveEmissionKeyword` 與 `EnsureGameReplEmissionKeyword()`，於 `gameReplacingSlot0`（`*_VFXInstance`）期間持續確保 `_EMISSION` keyword 啟用。
- 實機驗證（潔淨 49-Binding 訣 Mod 連續切色＋蝴蝶特殊衝刺＋戰鬥普攻放招）：`LAZY-PART-STALL=0`、`DEMAND-LIFETIME-RECLAIM=0`、`RENDERER-COMPOSITOR-GAP=0`、`MATERIAL-ANIMATION-GAP=0`，`[SWITCH-VFX-STALE-REJECT]` 與 `[SWITCH-VFX-VANISH]` 精準觸發，`avgFps=47.8～48.6`、`shapes=0.32～0.37 ms`。

### 2027-01-01 12:03 — 發布 EFF-EX v1.3.1（同步上游 v2.0.48 ＋ 修復清晰水流搭配發光淫紋嚴重掉幀）

- 以 `21b206a` 為功能基準升版至 **EFF-EX v1.3.1**（`src/eiem_version.h`、`VERSION`、`README.md`、`README_EN.md`，tag `eff-ex-v1.3.1`，避開上游舊 tag `v1.3.1`），打包本機發行包 `EFF-EX-v1.3.1.zip` 與 `RELEASE_NOTES_v1.3.1.md` 並推送至本機裸倉 `local`。
- **發光淫紋外殼效能最佳化（`21b206a`）**：
  - 根因：開啟 `body_water_streaks=true` 時，`EFF_GlowOverlayShell` 建在角色 `LODGroup` 外且未過濾 `LOD1~3`／陰影代理，導致 4 檔 LOD 合計 134 個外殼每幀同時蒙皮與重複疊繪，且各自持有獨立 `Material`（134 份）並於 `TickFrame()` 每幀對 134 個殼進行多次 managed IL2CPP 呼叫，造成 FPS 從 `40.6` 暴跌至 `15.9`、`p95Ms` 飆至 `165.6 ms`、`surface` 耗時升至 `1.374 ms`。
  - 修正：
    1. `src/eiem_entry_material_overrides.h` 收集 `swappedSkinHosts` 時跳過 `M_actor_lod_*`（豁免 `_lod_0`）、`lod1~3`、`_lod_1~3`、`shadowproxy`、`hairshadow`，將外殼數由 `134` 降至 `61`。
    2. `src/eiem_entry_glow_overlay_shell.h` 依 `(character, glowTex, cullMode)` 池化共用 VFX Material（`134 → 3` 份），`TickFrame()` 每幀僅針對池化材質加 `1e-4f` dirty 門檻更新（靜態發光 0 次寫入），改用 `RendererCompositor::originalGetEnabled` 原生 icall，並在 `CreateShell()` 補上 `!pm->glowOn` 初始關閉防 1 幀閃現。
  - 實測結果：`body_water_streaks=true` 下 `mode=off` 恢復至 `39.8 FPS / p95 30.45 ms / surface 0.150 ms`，`mode=character`（搭配上游 v2.0.48）達 **`47.5～48.1 FPS / p95 23.80 ms / surface 0.135 ms`**。

### 2027-01-01 11:20 — 併入上游 EFF v2.0.48（修正 `[FORCE-LOD0]` 僅角色檔反向降級）

- 乾淨套用上游 `v2.0.47..v2.0.48`（`a75ed45..44b1db6`，13 個檔案，0 衝突）：
  - **PR #44（`a83bbce`）**：修正 `src/eiem_entry_force_lod.h` 中 `kForceLod0DistanceBias` 從 `100000.0f` 改為 `1.0e-7f`（`HGCullingSystem.SetArtTagLODBias` 為距離乘數，原值誤把非主控 AI 隊友距離放大 10 萬倍導致退回 LOD2/LOD3、EFMI 失效與陰影消失）。
  - **v2.0.48（`44b1db6`）**：分離 Stage 與遊戲原生的 NPC LOD 請求（`stagePins`）、修正 `F11` 與效能 A/B 測試取消時的殘留狀態。
- `test_zh_tw.py`（952 條）通過；MSVC x64 `build.bat` 通過（`12,834,304 bytes`，`SHA256: 27FA24EE319142BFCCCF7E49C9E78F31FBA5BDA576E248D90E8427677061C94E`），已部署至遊戲並推送至本機 `local`（`D:\GitBackups\EFF-EX.git`）。

### 2026-12-31 16:47 — 發布 EFF-EX v1.3 正式版

以 `2796c15` 為功能基準、升版 `VERSION` 至 `1.3` 並發布 **EFF-EX v1.3**（tag `v1.3`，同步上游 EFF v2.0.44 ～ v2.0.47）：

- 同步上游 EFF v2.0.44 ～ v2.0.47（強制 LOD0 鎖定、遊戲 UI 圖層與 UID 隱藏、外觀快捷鍵可見性、角色名稱讀表、材質恢復、GPU Compute 自檢與物理腳本預載）。
- 新增 Ins 面板繁體中文介面（`简 → 繁 → EN`）、搜尋框簡繁互通、UID 隱藏「記住我的選擇」，以及面板標題更新為 `EFF-EX v1.3`。
- 修復身材雕塑「雙腿修長」浮空問題（issue #1），並拉開身體清晰水流三檔差距、同步自訂膚色材質覆寫至水流材質。

### 2026-12-31 16:22 — 搜尋框打簡體或繁體都能找

使用者要求。例如打「伊冯」或「伊馮」都找得到伊馮，跟面板選哪個語言無關。**尚未在遊戲內實測。**

- **做法**：新增 `src/eiem_zh_search.h`。先照舊比對；找不到而且打的是中文時，用 Windows 內建的 `LCMapStringEx`（`LCMAP_SIMPLIFIED_CHINESE`）把兩邊都轉成簡體再比一次。不需要對照表，Mod 作者寫的名稱與遊戲讀到的名稱也適用。
- **套用範圍**：角色、Mod、動作、特效、外觀、參數、舞台角色、骨骼、形態鍵、掛飾部件、性能頁的 Mod 搜尋。屬性名、臉部通道、遊戲 UI 路徑只有英文，沒有改。
- **限制**：只認字的簡繁寫法，不認兩岸用詞不同（例如「默认」與「預設」）。
- **驗證**（暫存副本）：`build.bat`、正式 DLL 檢查、DLL 載入、`control_panel_smoke` 預設／`--zh-tw`／`--game-ui`／`--window` 通過。
  - `--window` 會開真的面板視窗，在角色搜尋框打簡體、繁體、代號，簡體與繁體介面各一次。把轉換關掉的對照版會失敗。其他搜尋框用同一個函式，沒有逐一在視窗裡打字。
  - 只有打中文時才轉換，每一列約 1 微秒（未最佳化的測試版）。
- **測試注意**：`control_panel_smoke` 要多帶一個參數（例如 `--window`）才會跑真實視窗那一段，不帶參數會略過。之前的紀錄都沒有跑到這段，這次補跑通過。
- **實測步驟**：角色搜尋框分別打「伊冯」「伊馮」「yvonne」，三種都要找得到。

### 2026-12-31 15:42 — 面板版本改為 v1.3

使用者要求把 Ins 面板左上角的 `EFF-EX v1.2` 改成 v1.3。

- 只改 `src/eiem_version.h` 的 `EFF_EX_VERSION`，這個值只有面板標題使用。上游版本號（2.0.47）不變。
- `VERSION` 沒有改：沒有程式讀它，內容還附了已發布的 v1.2 下載連結。發布 v1.3 時再一起改第一行與連結。
- 驗證（暫存副本）：`build.bat`、正式 DLL 檢查、DLL 載入、`control_panel_smoke` 通過；擷取面板確認標題顯示 v1.3。
- 清晰水流的明暗差：使用者確認維持現狀，也不做獨立一層。

### 2026-12-31 15:26 — 回報：清晰水流開啟後身體仍有明暗差（只分析，未改程式）

使用者回報合併前後都有。第一支影片是 0 位元組；第二支（15:30，11 秒）可看，以下原因仍是由程式與規則註解推得。

- **影片量到的結果**（晝雪、夜間、拍照模式、強化檔，同位置只開關「身體清晰水流效果」，螢幕 RGB 平均）

  | 位置 | 關閉 | 開啟 | 變亮 |
  | --- | --- | --- | --- |
  | 左小腿 | 170 / 163 / 161 | 178 / 174 / 173 | 約 6% |
  | 左大腿 | 177 / 175 / 173 | 182 / 184 / 181 | 約 4% |
  | 右大腿 | 187 / 181 / 178 | 188 / 184 / 181 | 約 1% |

  開啟後變亮、偏冷，皮膚邊緣原本的粉紅色消失。各部位差的幅度不同，所以乘一個固定係數無法完全消除。

- 合併沒有動到兩條水流規則（`7a8dbba` 與目前版本逐字相同），和「合併前後都有」一致。
- **主因**：開水流時身體從 `HGRP/CharacterNPR_Skin` 換成 `HGRP/CharacterNPR`。遊戲對皮膚與布料用不同的打光參數和陰影色，角色自己的陰影色表也被關掉，改用固定的 `_ShadowColorBrightness=0.54`。`7a8dbba` 只處理了底色與切檔變暗，沒有解決這點。
- **次要**：
  - `_SilkStockingsMaxAffect=0.08` 配黑色，身體邊緣最多壓暗約 8%。
  - `_Specular` 作用在整個身體，不只水痕。`7a8dbba` 把強化檔提高到 1.80，可能讓強化檔整體比其他檔亮。
- **結論**：使用者在遊戲內切到「自然」檔比較，差距和強化檔差不多，所以強化檔的反光不是主要原因。維持現狀，**不改程式**。
- **可選做法**
  - 只調數值（不採用）：改動小，但只能對準一種光線或角色，換場景又會有差。
  - 水痕獨立一層（做法 B，**使用者決定不做**）：身體維持原本的皮膚材質，水痕另外疊一層加亮。可沿用 `EFF_GlowOverlayShell` 的做法。**未確認**：布料 Shader 能不能用加亮方式繪製，要先做測試版在遊戲內看。

### 2026-12-31 15:13 — Ins 面板新增繁體中文

使用者選擇「對照表」做法。**尚未在遊戲內實測。**

- **用法**：設定頁「界面语言」多一個「繁體中文」；標題列的語言按鈕改成「简 → 繁 → EN」輪流切換，按鈕上寫的是下一個語言。點了馬上生效，存進 `eff_ui.ini`（`Language=zh-TW`）。預設仍是簡體。
- **做法**：程式裡的簡體原文不動，把它當成鍵去查 `src/eiem_zh_tw.h`（952 條，台灣用語）。查不到就顯示簡體。
  - 面板文字都經過 `Localized`，只改那一處；性能頁是 `L`。
  - 不經過它們的地方改呼叫 `EiemZhTw::Text`：`eiem_character_mods.h`、`eiem_panel_widgets.h`、`eiem_panel_perf_view.h`、`eiem_perf_types.h`、`eiem_entry_perf_monitor.h`、`eiem_entry_global_attachments.h`、`eiem_entry_stage_spawn.h`。
  - 角色選單的「[在场]」等文字是遊戲主執行緒產生的，切換語言時 `PublishGlobalStageChoices` 會重建一次。
- **不會變成繁體**：Mod 作者寫的名稱與選項、從遊戲讀到的角色名稱、`eff_log.txt`。匯出的效能報告是中英並列，面板選繁體時中文部分就是繁體。
- **驗證**（暫存副本，沒有動到使用者的 `bin`）
  - `build.bat`（DLL 12,835,328 bytes，比上一版多約 64 KB）、正式 DLL 檢查、DLL 載入、作者目錄測試通過。
  - `control_panel_smoke` 五種模式通過，其中 `--zh-tw` 是新增的：每一條都查得到、點設定頁與標題列切換、存檔後重開仍是繁體、微軟雅黑沒有缺漢字（▶、✓ 兩個符號本來就沒有，簡體原文也用了）。
  - `runtime_shape_bridge_smoke` 五種模式、時間軸、遊戲 UI、LOD0、快捷鍵可見度測試通過。
  - 查表時間實測每次約 30 奈秒；一個畫面以 200 段文字計，約 0.006 毫秒。沒選繁體時不查表。
  - 用測試程式擷取 10 個頁面看過，沒有缺字或文字被切掉。性能頁與需要場上角色的內容在測試程式裡沒有資料，要在遊戲內看。
- **確認只改到語言**（使用者要求，同日再查一次，對照 `a1720c1`）
  - 拿掉 `EiemZhTw::Text(...)` 包裝與 include 後，8 個原有檔案裡 6 個和提交前一字不差。
  - 其餘差異只有兩處：`eiem_control_panel_win32.h` 的語言狀態、選項、按鈕、存檔，與測試用函式；`eiem_entry_stage_spawn.h` 在切進或切出繁體時重建角色清單的文字。
  - 沒有程式拿面板文字做比較、當識別碼或存檔。`KnownCharacterZhName` 有兩處用在判斷，但只看有沒有這個角色。
  - 搜尋框比對的是畫面上顯示的文字，所以選繁體時要用繁體字找角色（代號照舊可用）。同日已改成簡繁都能找，見上面的紀錄。
  - 新舊版各擷取 10 頁 × 簡體／英文比對：`eff_ui.ini` 內容相同，畫面只差語言按鈕（旁邊按鈕跟著移位）和設定頁語言選項。另有 610 個零星像素不同，舊版改變先畫的字之後跟自己比也有同樣的差異，是字型貼圖排列造成的。
- **實測步驟**：Ins → 設定 → 選「繁體中文」，看各分頁與性能頁；重開遊戲確認還是繁體；再切回簡體與 English。
- **之後併上游**：跑 `python tools/diagnostics/test_zh_tw.py`，它會列出沒翻的、不再使用的、`%` 欄位不一致的、殘留簡體字的，以及沒走對照表的文字。照著補 `eiem_zh_tw.h`。

### 2026-12-31 14:55 — 「隐藏 UID」下方新增「记住我的选择」

使用者要求。上游的 UID 開關只在這次開遊戲期間有效，每次啟動都會變回隱藏。**尚未在遊戲內實測。**

- **行為**：預設不勾，和上游一樣每次啟動都隱藏。勾選後，UID 開關存進 `eff_ui.ini`（`HideUid=0` 或 `1`），重開遊戲沿用；取消勾選就刪掉那一行。「隐藏全部游戏 UI」和單層隱藏仍不儲存。
- **修改**
  - `eiem_control_panel_win32.h`：`DrawGameUi` 加勾選框（「尚未识别 UID」的提示移到它下面）；`RegisterInsSettings` 讀寫 `HideUid`；`PeekSavedMiniHudEnabled` 改成通用的 `PeekInsSetting`，新增 `ApplySavedStartup`，面板執行緒一啟動就套用，不必先開 Ins。
  - `eiem_game_ui.h` 只改註解。`docs/game-ui-layers.md` 補說明。
  - 只有完全等於 `HideUid=0` 才會顯示 UID；檔案不存在或內容損壞都維持隱藏。
- **驗證**（暫存副本，沒有動到使用者的 `bin`）：`build.bat`（DLL 12,770,304 bytes）、正式 DLL 檢查、DLL 載入、`control_panel_smoke`（完整、`--game-ui`、`--force-lod`、`--shortcut-visibility`）、`test_game_ui`、`test_shortcut_visibility` 通過。新增測試 `RememberUidChecks`，用中英文面板模擬多次重開遊戲。
- **實測步驟**：取消「隐藏 UID」並勾「记住我的选择」，重開遊戲後不開 Ins 就應看得到 UID；取消「记住我的选择」再重開，應恢復隱藏。
- **之後併上游要注意**：`DrawGameUi` 的 UID 區塊和 `Run` 開頭已和上游不同。

### 2026-12-31 14:35 — 併入上游 v2.0.44～v2.0.47（`a75ed45`）

使用者先實測了上一版（水流與腿長正常），再併上游。以 `7a8dbba` 為底，套用上游 `v2.0.43..v2.0.47` 的完整差異（55 檔）。**尚未在遊戲內實測。**

- **上游主要內容**
  - v2.0.44：沒有 Stage 類 Mod 也能顯示角色在地化名稱；技能特效結束後，重新套用 Mod 的材質與透明度；512 KiB 以下的網格快照留在記憶體。
  - v2.0.45：新增「游戏 UI」頁（隱藏 UID、單層或全部遊戲介面）；快捷鍵只對畫面上看得到的角色有效；處理角色預覽偶爾缺眼睛。
  - v2.0.46：加強 UID 遮罩；預先載入物理元件用到的腳本；新增 GPU 自檢。
  - v2.0.47：可鎖定遠處角色或全場景為 LOD0（預設關閉，F11 時一起停用）；Ins 面板優先用系統的 `d3d11.dll`。
- **行為改變**：**UID 每次啟動都預設隱藏**，要顯示得到「游戏 UI」頁取消。這是上游的預設，沒有改。
- **衝突 10 處，6 個檔案**
  - `eiem_entry_renderer_compositor.h`（3 處）：改用上游的共用判斷 `CompatibleGameClone`，並把 EFF-EX 的條件補進去：材質的 Shader 等於第 1 層規則換上的 Shader 時，也算相容。空材質槽改用上游的處理；舊複製品仍照 EFF-EX 的順序，先判斷能不能保留再釋放。
  - `eiem_control_panel_win32.h`（1 處）、`eiem_global_settings.h`（1 處）、`eiem_entry_runtime_shapes.h`（1 處）：兩邊都保留。
  - `README.md`：保留 EFF-EX 自己的內容。
  - `runtime_shape_bridge_smoke.cpp`（3 處）：兩邊的測試都保留。
- **沒有報衝突、另外處理的地方**
  - `FlushRecord` 與 `SetMaterialAnimLayer` 也改用了 `CompatibleGameClone`。少了上面那個條件，水流套在切換角色的臨時材質（`*_VFXInstance`）上之後，下一次更新就會被當成外來特效而停用。新增測試 `StreakVfxCloneRegression`。
  - 面板：`DrawStudioNav`、`StudioWantsFrame` 加上 `showGameUi`，不然從「游戏 UI」頁點 EFF-EX 分頁會沒有反應。
  - 上游的 `MaterialLifecycleRegression` 只更新 `stateRevisions`；EFF-EX 的材質動畫看 `materialStateRevisions`，所以測試改成兩個一起更新。正式程式的一般參數變更本來就會兩個都更新（例外見待辦）。
- 三個子模組上游沒有更新，維持原狀。
- **驗證**（MSVC 2022 x64，全部在暫存副本，沒有動到使用者的 `bin`）
  - `build.bat`、正式 DLL 檢查、DLL 載入測試：通過。DLL 12,769,792 bytes。
  - `runtime_shape_bridge_smoke` 五種模式：通過。拿掉 EFF-EX 條件的對照版只在 `StreakVfxCloneRegression` 失敗；原版 v2.0.47 的 `--material-switch` 也通過。
  - 上游新增或修改的測試（LOD0、遊戲 UI、GPU 自檢、快捷鍵可見度、執行期恢復、面板、原生隨機讀取、作者目錄、Demand 資源）：通過。
  - 材質合成、規則、腿長、時間軸、鏡頭音訊、骨鏈姿勢、DDS、資料夾連結等其餘測試：通過。`story_prefab_read_smoke` 只確認能編譯（執行需要遊戲檔案）。
  - 與上游 v2.0.47 逐檔比對，差異只在 EFF-EX 改過的檔案。
  - 沒有跑：`prepare_local_release.ps1` 整份流程、遊戲實測。
- **實測步驟**
  1. 按 Ins：6 個 EFF-EX 分頁、「游戏 UI」、性能、設定之間都能互相切換。
  2. 開清晰水流，連續切換角色、衝刺、放技能：水流不能中途消失，結束後膚色正常。
  3. 淫紋、臉部與身體疊圖、愛心眼在切換角色和放技能後仍在。
  4. 有按鍵切換的 Mod：角色在畫面上時按鍵有效；掛伊冯玩具但伊冯不在場時，動畫快捷鍵仍有效。
  5. UID 預設隱藏，可取消；F11 隱藏再恢復正常。
  6. （可選）設定頁把 LOD0 鎖定開到「角色」，看遠處角色和幀數，再關掉確認恢復。
- 出問題時：`git revert a1720c1`。使用者把這次合併和下一項 UID「記住我的選擇」放在同一個提交，所以會一起退回。

### 2026-12-31 12:20 — 身體清晰水流：保留角色膚色，拉開三檔差距

回報：清晰水流會改變膚色，三檔看不出差別。使用者同意「做法 A」（在現有做法上調整，不另做一層水痕）。**尚未在遊戲內實測。**

- **原因**
  - 三檔：使用者的 `eff_log.txt`（11:57:53～11:58:02）顯示切檔時三個角色的身體材質重建了五次，所以檔位有生效，是數值太接近。三檔的水痕遮罩都開到最滿，主要只差反光（F0 0.018／0.030／0.042）。
  - 膚色：開啟水流時身體從 `HGRP/CharacterNPR_Skin` 換成 `HGRP/CharacterNPR`，底色、陰影亮度又改用固定值，而且檔位越高越暗。這是由程式推得，log 沒有記錄顏色。
- **修改**（`eiem_entry_controls.h` 內建規則，`examples/EFF-Functions/Material-Control/mod.ini` 同步）

  | 項目 | 自然 | 清晰（預設） | 強化 |
  | --- | --- | --- | --- |
  | `_SilkStockingsColor.a`（水痕遮罩） | 0.12（約 65%） | 0.20（100%） | 0.20（100%） |
  | `_Specular`（反光，括號為 F0） | 0.45（0.018） | 0.75（0.030） | 1.80（0.072） |

  - 清晰檔的水痕設定不變；自然檔變淡，強化檔反光約為原本的 1.7 倍。
  - `_BaseColor` 只寫 `.w`，rgb 沿用角色自己的皮膚材質。
  - `_ShadowColorBrightness` 固定 0.54、`_SilkStockingsMaxAffect` 固定 0.08（取原本自然檔的值），切檔不再改變膚色明暗。
- **連帶處理**：水痕材質是複製品，建立後不會自己跟著原本的皮膚材質變。
  - `eiem_entry_renderer_compositor.h` 新增 `PartialVecClaim`、`CloneInheritsVec`、`RefreshInheritedVec`：材質覆寫改變或還原皮膚顏色時，同步給水痕材質。以前開著水流時，自訂膚色只作用在臉上，現在身體也會跟著。
  - `eiem_entry_material_overrides.h`：沿用來的顏色不再重複套用一次，避免調色加倍。
- **限制**
  - 布料 Shader 不能用皮膚專用的陰影色表（`_SHADOW_LUT_TEX`），暗部可能還是和臉不同。角色本身底色若接近白色，亮部的改變會很小。脖子接縫仍明顯時，再評估做法 B（水痕獨立一層）。
  - 強化檔的高光峰值約 HDR 3.1，是用上游註解裡的數據線性推算，低於當時出現光斑的 4.8，需在遊戲內確認。
- **驗證**（MSVC 2022 x64，全部在暫存副本裡建置，沒有動到使用者的 `bin`）
  - `build.bat` 分割建置、正式 DLL 檢查、DLL 載入測試：通過。
  - `control_program_smoke`：改成檢查三檔的遮罩與反光不同、膚色相關的值三檔相同，兩條規則都查。通過。另外把內建規則抽出來與範例逐項比對，除了內建原本就多的 `_UseEmission` 之外完全一致。
  - `runtime_shape_bridge_smoke` 五種模式：通過。`--material-switch` 新增「沿用膚色、跟隨覆寫、還原」的檢查；故意拿掉同步那一行時，這項檢查會失敗。
  - `renderer_compositor_smoke`、`leg_fit_smoke`：通過。
  - 沒有跑：`prepare_local_release.ps1` 整份流程、遊戲實測。

### 2026-12-31 11:55 — 修復 monolithic 迴歸測試 `runtime_shape_bridge_smoke` 無法編譯

`tools/diagnostics/build_runtime_shape_bridge_smoke.cmd` 在 `f9f5d08` 有 63 個編譯錯誤，發布腳本 `prepare_local_release.ps1` 會停在這一步。這就是 2026-12-22 09:00 檢查第 7 點提到的「monolithic 診斷建置有 60 個以上錯誤」。只調整宣告位置，**執行行為不變**；`build.bat` 的 8 個 TU 原本就不受影響。

- **原因**：這個測試直接 include 整份 `eiem_resource_entry.cpp`（沒有 `EIEM_SPLIT_TU_BUILD`），不會 include `entry_*_api.h`，所以有兩處用到還沒宣告的東西。
  1. `eiem_entry_runtime_shapes.h` 的 `ApplyOutputs` 用到 `FullResourceReload::api.componentGo`，但 `api` 在後面的 `eiem_entry_full_resource_reload.h` 才定義（6 個錯誤）。
  2. `eiem_entry_accessory_autoalign.h`（39 個）與 `eiem_entry_global_attachments.h`（18 個）用到 `AccessoryRigBones`／`AccessoryAlignResult`，但只有 `entry_stage_api.h` 有定義。
- **修正**
  1. 新增 `FullResourceReload::ComponentGameObjectGetter()`，只回傳 `api.componentGo`，定義在 `api` 旁邊。宣告方式和 `PrimaryRendererPart`、`HelperReady` 相同：分割建置在 `entry_demand_api.h`，monolithic 在 `eiem_entry_runtime_shapes.h` 開頭。
  2. 兩個結構原樣移到新檔 `src/eiem_accessory_align_types.h`，由 `entry_stage_api.h` 與 `eiem_entry_accessory_autoalign.h` 共用，只有一份定義；原本的 `EIEM_ACCESSORY_ALIGN_DEFINED` 保護巨集不再需要，已移除。
- **驗證**（MSVC 2022 x64，全部在暫存副本裡建置，沒有動到使用者的 `bin`）
  - 修正前：未修改的 `f9f5d08` 副本重現 63 個錯誤，全部在上述三個檔案。
  - 修正後：測試編譯成功；不帶參數、`--material-switch`、`--global-cloth`、`--bone-pose`、`--face-override` 五次執行都是 exit 0。
  - `build.bat` 分割建置通過（exit 0，含 `verify_demand_loading_probe.py`）。
  - 加跑 `build.bat animation-probe`（同樣走 monolithic 路徑的診斷版 DLL）：通過（exit 0）。
  - 沒有跑：`prepare_local_release.ps1` 整份流程、遊戲實測。
- **另外發現，這次沒改**：`build.bat effects-debug` 找不到 `eiem_offline_resource_package.h`（檔案在 `src/legacy/`，`build.bat` 沒有加這個 include 路徑）。修正前的 `f9f5d08` 也一樣，和這次修改無關。
- 提交 `7179900`（分支 `claude/lucid-elion-a36891`），12:00 併入 `main`；唯一衝突是本檔，兩邊紀錄都保留。

### 2026-12-31 11:49 — 修正調整腿長後角色浮空（[issue 1](https://github.com/asana666/EFF-EX/issues/1)）

回報：調整「雙腿修長」後角色浮空，調得越多浮得越高，在樓梯上最誇張。

- **原因（兩個疊加）**：
  1. 舊版固定把骨盆抬高 `(腿長 − 1) × 整條腿長`，只在設定改變時算一次。但大腿實際只放大 `√腿長`，站直時就已經抬過頭；膝蓋彎曲時腳往下伸的量更少，多出來的全部變成浮空。
  2. 上一幀的腿部縮放留在骨頭上，遊戲的腳部 IK（`BipedIK`）等於拿加長後的腿去貼地，貼好之後我們又再抬一次骨盆。這一點是依程式的執行順序推斷，尚未在遊戲內量測。
- **修正**：
  - 新增 `src/eiem_leg_fit.h`（純數學，不依賴 Unity）：每幀依實際姿勢算出骨盆該抬多少，再重新彎曲兩條腿，讓腳踝回到遊戲原本放的位置，腳掌角度不變。兩腳踩在不同階也能同時貼地。躺下時不抬骨盆也不改腿，翻滾倒立時不往下壓。
  - `eiem_entry_body_sculpt.h`：移除固定抬高，改成 `ApplyLegFit`。這層修正獨立疊在最上面，布料、骨骼姿勢、Magica 執行前先用 `ReleaseLegFit` 拿掉。
  - `SolveIk` 前後加上 `BeforeIk`／`AfterIk`：IK 計算時暫時還原腿部縮放，算完立刻放回，布料看到的腿和以前一樣。
  - 只有腿長不是 1.00 時才會執行。滑桿的腿部比例沒有改。
- **離線驗證**：新增 `tools/diagnostics/build_leg_fit_smoke.cmd`（已加入發布檢查）。腿長 1.25 時舊算法站立浮 64 mm、樓梯兩腳浮 82／139 mm；新算法在站立、樓梯、蹲下、上樓步行循環的腳踝誤差都小於 1 mm。
- **建置**：MSVC x64 建置通過，正式 DLL 檢查與載入測試通過。**尚未在遊戲內實測**。
- **順帶發現（已於 11:55 修好，見上一筆）**：`build_runtime_shape_bridge_smoke.cmd` 在未修改的 `f9f5d08` 就編譯失敗（63 個錯誤，`eiem_entry_runtime_shapes.h` 與配飾自動對齊的宣告順序），發布檢查會卡在這裡。這次只在暫存副本補上宣告後執行，修改前後 5 項回歸都通過。

### 2026-12-29 17:15 — 發布 EFF-EX v1.2 正式版

以 `fa14e68` 為核心功能基準發布 **EFF-EX v1.2**（同步上游 EFF v2.0.43）：

- **發光淫紋與清晰水流／半透衣物共存**（`78db1bb`、`e330329`）：新增 `EFF_GlowOverlayShell`（`HGRP/CharacterNPR_VFX` 加法疊層，`render_queue = 2950`、`_TransparentSortPriority = -50`），在開啟身體清晰水流（`RuleBodyRainFlow`）與半透明衣物（如賽希 `Material_NunBodySheer`）下皆正常呈現發光淫紋；並修復 3D 自動對齊解包 compositor clone。
- **切主控雨水／濕身／清晰水流零延遲與關閉還原**（`fa14e68`）：
  - Hook `EntityRenderHelperMaterialController+RendererInfo::TrySetCharacterPerDrawData(Vector4)` 攔截切主控 1 秒消融期間對 `CustomPerDrawData[2]` 的歸零覆寫，並在寫完 GPU 後還原 `RendererInfo.customPerDrawData0` 為原生值，避免關閉天氣覆寫時殘留濕身。
  - 新增 `AuthorMaterialSlotCount` 依 `Mesh.subMeshCount` / `RendererInfo.subMeshCount` 過濾 `AddedMaterialController` 追加的 1 秒切換 VFX 疊加槽，且在 `HandleSetMaterialsImpl` 槽 0 未換底材時保留既有的 pooled clone，消除切主控時清晰水流與淫紋殼層 1 秒閃斷。
  - 雨水效果關閉（關閉覆寫／取消勾選／流動水流歸零／大雪預設）時同步取消勾選並灰化「身體清晰水流效果」。
- **物理工作室與介面升級**（`78db1bb`、`e330329`）：
  - 物理分頁升級為全域＋逐角色獨立設定，對齊其他分頁的目標下拉選單與套用／重置按鈕；移除 `IsMinorOperator` 角色功能排除；修正李芷妍名稱（`讵` → `诀`）；左上角改顯示 `EFF-EX v1.2`；設定頁新增主面板整體透明度滑桿（25%～100%）。

### 2026-12-28 12:20 — 修正下雨時身體疊圖消失；物理改成預設關閉＋角色名單

使用者 12:07 附上 `eff_log.txt`，確認第 1、3 點要修。以 `951fe50` 為底。**尚未在遊戲裡驗證。**

**第 1 點：下雨時淫紋、牛奶、塗鴉消失**

- 由使用者的 log 證實，而且比原本估計的範圍大：不只發光，身體合成圖也一起被清掉。
  - 12:02:54 開啟雨水後 `UNWRAP-CLONE restored=2`、`CLEAR-GLOW cleared=2`，套用的屬性從 36 掉到 12。
  - 12:04:07 `restored=7`、`cleared=7`，屬性從 96 掉到 12。
- 原因：身體水痕會複製一份皮膚材質，並把 Shader 換成 `HGRP/CharacterNPR`。疊圖規則只認 `HGRP/CharacterNPR_Skin`，所以把複製品當成「不該有疊圖」而清掉；原本的材質也因為沒被顯示而一起還原。
- 修正（`eiem_entry_material_overrides.h`）
  - 角色顯示複製材質時，原本的材質也一起維護。
  - 疊圖規則（`procedural:*` 貼圖與發光淫紋那一組）改看「原本材質的 Shader」，所以會跟著複製品走；一般材質規則不變。
  - 發光動畫同樣套用到複製品。
  - `eiem_entry_renderer_compositor.h`（上游檔案，多 5 行）新增 `shaderCloneRevision`：一產生換過 Shader 的複製品就立刻重新套用，不用等下一次掃描。
  - log 的 `TATTOO-APPLY-GLOW` 多了 `clone=1`，表示發光已寫到水痕材質上。

**第 3 點：胸部與臀部物理**

- 預設改成關閉，並新增角色名單；名單是空的就對任何人都不生效。
- 物理分頁新增「套用角色」：逐角色勾選、「勾選全部在場」、「清空」，並接上共用的「★ 仅看在场角色」。勾選角色會自動打開總開關。
- 預設／果凍／輕柔三個預設只改手感，不會動到總開關與名單。
- 設定存在 `plugin/eff_physics_studio.ini` 的 `[Global] characters=`。**舊設定檔沒有名單，更新後要自己勾選角色才會有物理。**
- 效能：只有名單裡的角色在場、而且這一幀還沒算過走路搖時，才提早完成布料工作；原本是每次布料更新都做，關掉走路搖也照做。每幀的骨骼名稱字串比對也拿掉了。
- log 新增 `[PHYSICS-STUDIO] master=… characters=[…]`。

**未成年角色**

- `EiemCharacterMods::IsMinorOperator`：洛茜（`wulfa`）、小刻（`sweetpie`）、米米諾（`mimino`）、黎風（`lifeng`）。依據是遊戲內檔案把他們描述為小孩或少年，遊戲沒有公布確切年齡。
- 這些角色不套用疊圖工作室（淫紋、牛奶、塗鴉、臉部與頭髮疊圖）與物理，全局設定也一樣。之後新增這類功能時沿用同一個函式。

**驗證**：8 個 TU 交叉編譯 0 錯誤；新增的未解析符號屬於 ImGui 與標準函式庫；非 COMDAT 重複定義 0；物理設定檔的讀寫、舊檔相容、預設不動名單等測試通過；疊圖邏輯測試通過。

**實測步驟**

1. 材質分頁 → 雨雪與水流，開「強制覆蓋」與身體水流，看有淫紋／塗鴉／牛奶的角色：三種都應該還在，水痕也在。
2. 關掉雨水，疊圖應維持不變。
3. 物理分頁勾選一個角色：只有她有物理；取消後恢復。
4. 不管成功與否，附上 log。

### 2026-12-28 10:55 — 每個有角色清單的分頁都加上「★ 仅看在场角色」

使用者要求：像原生 Mod 頁一樣，每個分頁都有這個開關，而且同步開關。**尚未在遊戲裡驗證。**

- 材質、淫紋、身材、表情、掛飾五個分頁，在「編輯目標」那一列最後加上勾選框。它和原生 Mod 頁用同一個變數 `onlyLiveCharacters`，所以在任何一頁切換，其他頁都跟著變。
- 行為和原生一致
  - 在場角色加 ★ 並排在最前面。
  - 目前選中的角色就算不在場也會保留在清單裡；「全局默认」永遠在。
  - 沒有任何在場角色時不過濾，勾選框變灰。
  - 不寫進設定檔，重開遊戲後回到關閉。
- 剛切換上場、還沒掃描過的角色，也會直接出現在清單裡。
- 在場名單改成面板開著時每秒檢查一次，有變才更新（`eiem_entry_controls.h` 的 `PanelCommands`）。上游只在打開面板時更新，面板開著換角色會看到舊名單。原生 Mod 頁也一起受惠。
- 物理分頁沒有角色清單（設定對所有角色生效），所以沒有這個開關。
- 「在場」的定義沿用原生：遊戲已載入的角色，包含小隊與介面模型，不只畫面上看得到的。
- 驗證：8 個 TU 交叉編譯 0 錯誤，沒有新的未解析符號，非 COMDAT 重複定義 0。
- 實測步驟
  1. 在材質分頁勾選，切到身材、表情、掛飾、淫紋和 Mod 頁，都應該是勾選狀態；在 Mod 頁取消，其他頁也取消。
  2. 勾選後打開「編輯目標」，只剩在場角色、目前選中的角色和「全局默认」。
  3. 面板開著時換隊伍，約 1 秒內清單跟著更新。

### 2026-12-28 10:40 — 併入上游 v2.0.38～v2.0.43（`994df12`），還原子模組連結，移除建置紀錄

使用者 10:24 決定：下雨水痕與物理預設值兩點延後，先做合併與清理。以 `671ac98` 為底。**尚未在遊戲裡驗證。**

- **上游主要內容**
  - v2.0.38：延遲載入材質的參數與動畫註冊；INI 面板元件可靠右。
  - v2.0.39：Mod 可用 INI 定義 3D 互動（滑鼠側鍵、鍵盤）；大場景互動與骨骼姿勢加速。
  - v2.0.40：Ins 面板改版；效能監控頁與迷你效能視窗；戰鬥微卡頓修正（技能元件不再建立布料、衝刺殘影快照重複使用）。
  - v2.0.41：修正 v2.0.40 面板在 AMD／錄影疊加層等環境卡死；可選的外部 Mod 資料夾連結（`allow_mod_junctions`，預設關）。
  - v2.0.42：外觀 Mod 的快捷鍵（含 `[Animation*]`）只在角色出現在畫面上時有效。
  - v2.0.43：修正大世界偶爾吃掉跳躍／攻擊輸入；延遲載入與合成穩定性；效能監控修正。
- **衝突 9 處，5 個檔案**
  - `README.md`、`README_EN.md`：保留 EFF-EX 自己的內容。
  - `eiem_control_panel.h`：兩邊的 include 都保留。
  - `eiem_entry_runtime_shapes.h`：變數變動時改用上游的「重新整理所有剩餘形態鍵」；`FrameTick` 保留 EFF-EX 四個呼叫，計入 Animation 的時間。
  - `eiem_control_panel_win32.h`：採用上游新面板。EFF-EX 的 6 個工作室分頁改放在標題列下方（`DrawStudioNav`），設定頁改用上游標題列的按鈕；文字與底色經過 `StudioText`／`StudioFill`，淺色主題也看得清楚。
- **自動合併後另外修的 3 處**
  - 面板改成沒有輸入就休眠後，EFF-EX 分頁的延遲存檔、掃描結果、自動對齊狀態會等到滑鼠移動才更新。新增 `StudioWantsFrame`：有待存檔時或每 400 ms 重畫一次。
  - `eiem_entry_global_cloth.h`：上游 v2.0.40 排除 `att_widget_*` 的條件是「沒有任何全域 Renderer 規則」，但內建的濕潤效果永遠帶有這種規則，等於把修正關掉。新增 `ModHasGlobalRendererRules`，只看真正的 Mod。
  - `eiem_entry_controls.h`／`eiem_entry_accessory_parts.h`：v2.0.42 會讓「借用不在場角色 Mod 動畫的配飾」失去動畫快捷鍵。新增 `AccessoryPackageVisible`，配飾戴著而且看得到時，來源 Mod 的動畫快捷鍵照常有效。
- **清理 `671ac98` 帶進來的問題**
  - 還原三個被刪掉的子模組連結，指向上游 v2.0.43 的版本：`EFF-Mod-Manager` `12de7d4`、`tools/AnimeStudio` `0ea2cfe`、`tools/Blender` `44973f7`。
  - `build_diag_v2.log`、`build_diag_v2.done`、`deploy_auto.log` 不再納入 git，並加入 `.gitignore`。舊提交裡仍看得到（內含本機路徑，沒有密碼）；不改寫歷史。
  - `run_build_and_deploy.ps1`、`run_build_diag_v2.bat` 保留：另一台電腦在用，只適用那台的路徑。
- 驗證
  - 8 個 TU 交叉編譯 0 錯誤；新增的未解析符號都屬於 ImGui、標準函式庫或 Windows API；非 COMDAT 重複定義 0；疊圖邏輯測試通過。
  - 與上游 v2.0.43 逐檔比對，差異只剩 EFF-EX 自己的修改。
  - 沒有跑：MSVC 建置、上游的 smoke 測試、面板外觀、遊戲實測。
- 實測步驟
  1. 建置後按 Ins：6 個分頁、設定、效能頁都能切換；深色與淺色主題的字都看得清楚。
  2. 在任一分頁拉滑桿後不動滑鼠，等幾秒，重開遊戲確認有存檔。
  3. 臉部與身體疊圖、淫紋、愛心眼、配飾照常顯示。
  4. 掛伊冯玩具但伊冯不在場：動畫會動，動畫快捷鍵有效。
  5. 大世界戰鬥與衝刺：沒有新的卡頓，跳躍與攻擊不會漏按。
- 出問題時：`git revert` 合併那個提交即可，清理是另一個提交。

### 2026-12-27 22:47 — 使用者推送 `671ac98`「物理与湿润效果」（補記）

不是 Claude 寫的，這裡依程式碼補記。

- 新增「物理」分頁與 `eiem_physics_studio.h`；內建套件 `__EFF_EX_BuiltIn_Physics`（胸部與臀部物理，預設開）與 `__EFF_EX_BuiltIn_Weather`（下雨的濕潤與身體水痕，預設開）；`SyncBuiltInStudioVars`、`ApplyGluteBounce`、`WeatherConfig`。
- 12-28 檢查：8 個 TU 交叉編譯 0 錯誤。發現的問題：水痕可能蓋掉淫紋發光、物理沒有逐角色選擇（兩點延後，見待辦）；刪掉三個子模組連結、帶入建置紀錄（10:40 已處理）。

### 2026-12-22 15:00 — 併入上游 v2.0.37（`331e17f`）

使用者 14:48 確認臉部疊圖正常，並要求合併。以 `4addd81` 為底，套用上游 `v2.0.36..v2.0.37` 的完整差異（37 檔）。寫入使用者資料夾，未提交、未推送。**尚未在遊戲裡驗證。**

- **上游內容**：以效能為主。讀圖時沒有 Mod 的資源走快速略過；沒有 Mod 的 helper 不再進入每幀追蹤；UI 模型偵測、布料、劇情、音訊、指標互動等輪詢降頻。
- **4 處衝突**
  - `eiem_entry_game_bone_animation.h`（3 處，`UpdateMagicaCloth`／`UpdateCloth`）：採用上游的新快速路徑（只有全域骨骼姿勢時不再走完整流程），保留 EFF-EX 體型雕刻的布料前後掛鉤。兩個函式裡姿勢與雕刻的先後順序和原本的完整流程相同。
  - `eiem_entry_runtime_shapes.h`（1 處）：兩邊都把「檢查被停用的 Renderer」改成每 8 幀一次，採用上游寫法。
- **自動合併但需要補的一處**（`eiem_entry_body_sculpt.h` 新增 `BeforeMagicaCloth`）
  - 上游的 `RunMagicaWithPreviewGuard` 原本每幀都呼叫 `CompleteMasterJob()`，現在只有預覽角色需要時才呼叫。
  - 體型雕刻在布料之後寫骨骼。少了這個等待，布料的非同步結果可能晚到並蓋掉雕刻值（胸、臀等有物理的骨骼）。
  - 現在只要有啟用中的雕刻，就在 Magica 更新前補上這次等待；沒有使用雕刻時照上游的省略。之後併上游時不要拿掉。
- **檢查過、不需修改的地方**
  - `ownerRevision` 現在只在相關 helper 變動時增加。EFF-EX 的 `CharOwnerRevision` 只看部件、UI 模型與複製體，不受影響。
  - `UpdateDissolveTextures` 改為最多每 2 秒一次。發光刺青換圖時另有清理機制，不靠它；停用後最多晚約 2 秒釋放。
  - `HasActiveUIModel` 不再順便填充 `actorRegistry`，EFF-EX 的模組沒有讀取它。
- 版本：`VERSION` 的 upstream 與 `eiem_version.h` 改為 2.0.37，EFF-EX 仍是 v1.0。
- 驗證
  - 8 個 TU 交叉編譯 0 錯誤；沒有新的未解析符號，非 COMDAT 重複定義 0。
  - 與上游 v2.0.37 逐檔比對，差異只剩 EFF-EX 自己的修改。
  - 上游的 `test_runtime_recovery.py`：原始碼斷言通過；它的執行部分需要 MSVC，沒有跑。
- 實測步驟
  1. 建置後進遊戲，切換地圖一次，確認角色 Mod 正常載入。
  2. 角色介面切換幾個角色：臉部疊圖、愛心眼、配飾都要正常。
  3. 有調體型雕刻的角色跑動、跳躍，看胸部或臀部的大小與位置是否會閃動或跳回原樣。

### 2026-12-22 14:30 — 修正臉部疊圖很慢或不出現（12:50 第 1 項造成的退步）

使用者回報：臉部疊圖出現很慢或不出現；配飾衝刺隱藏、自動對齊保留手調值都正常。以 `7dcd649` 為底修改，寫入使用者資料夾，未提交、未推送。**尚未在遊戲裡驗證。**

- **原因**（log 14:09–14:18）：12:50 改成「貼圖只載到低解析度時先等 mip 0，最多 5 秒」，等待期間不顯示疊圖。但在這台電腦上，遊戲原生的角色貼圖一直停在 `loadedMip=2`，要求 mip 0 後 5 秒內沒有任何一張變清晰。結果：
  - 每張都白等滿 5 秒；材質離開畫面超過 3 秒又重新計時。10 個角色的臉部貼圖進入等待，只有 4 個後來有合成紀錄，6 個整段 log 都沒有。
  - 等完的結果不存檔，所以每次都重來。
  - 09:00 檢查把 `loadedMip=2` 當成「烤糊了」的證據，這個判斷過頭了：至少在這台電腦上那是常態，畫面上的原圖本身就是這個解析度。
- **修正**（`eiem_entry_ex_materials.h`）
  - 移除 `AwaitStreamedMip`，不再等待：用目前載入的 mip 直接合成並顯示。
  - 合成結果記錄來源 mip（`srcMip`）。背景要求 mip 0 最多 15 秒，`PollMipUpgrades` 每 250 毫秒檢查；真的載到更清晰的才重新合成一次，沒有就取消要求。
  - 磁碟快取的鍵在 `srcMip>0` 時加上 `|mipN`，低解析度結果也會存檔，但不會蓋掉完整解析度的檔案。讀取時從最清晰的開始找。完整解析度的鍵沒變，所以 `kSuffix` 不用改，現有快取仍可用。
  - `origBaseCache` 同樣記錄 mip，只在至少一樣清晰時沿用。愛心眼用同一套做法。
- **順便處理**（`eiem_entry_material_overrides.h`）
  - 每次掃描只做一張新合成，4096 的身體圖一張約 0.9 秒，臉可能排在後面。現在臉部材質先做。
  - 從快取重新顯示的角色沒有擁有者事件，原本要等 2.5 秒一次的可見度輪詢。新增每 250 毫秒檢查角色根物件是否啟用（每個角色一次呼叫）；Renderer 層級的完整輪詢仍是 2.5 秒。
  - 合成失敗次數（26 次後放棄）在材質消失後清除，避免新材質用到同一個位址時直接被放棄。
- log 變更：`[FACE-BASEMAP-COMPOSITE]`／`[HEART-BASEMAP-COMPOSITE]` 多了 `srcMip=`，臉部那行另加 `tex=`。`*-MIP-WAIT`、`*-MIP-DEGRADED` 已移除。
- 驗證：8 個 TU 交叉編譯 0 錯誤；沒有新的未解析專案符號，非 COMDAT 重複定義 0；邏輯測試（以模擬物件重現「一直停在 mip 2」、重新出現、之後變清晰、角色消失等情況，ASan／UBSan）通過。掃描順序、250 毫秒輪詢、失敗次數清除只經過編譯與閱讀檢查，沒有測試。
- 實測步驟：
  1. 建置後進遊戲，在角色介面快速切換 5～6 個角色，臉部疊圖應在約 1 秒內出現。
  2. 再切一輪同樣的角色，應該更快（從磁碟讀）。
  3. 若仍有角色沒有疊圖，附上 log，並註明角色和大約時間。

### 2026-12-22 12:50 — 修正 09:00 檢查列出的 1～6 項

以 `9b96383` 為底，寫入使用者資料夾，未提交、未推送。**尚未在遊戲裡驗證。**

1. **糊掉的合成結果不再存檔**（`eiem_entry_ex_materials.h`）
   - 新增 `AwaitStreamedMip`：愛心眼、臉、身體、頭髮合成前都會先要求 mip 0 並等待，最多 5 秒。改用時間計算；原本算次數，多個材質共用一張貼圖時不到 1 秒就用完。
   - 5 秒後仍是低解析度：先用臨時結果，不寫入磁碟，也不留在 `origBaseCache`（原本會從這裡流進磁碟）。貼圖載完後，下一次套用材質時會重新合成。
   - `eiem_entry_material_overrides.h`：等待貼圖時會排定重試，且不計入失敗次數。愛心眼原本沒有重試。
2. **磁碟快取**：新檔 `src/eiem_composite_disk_cache.h`（純 C++，可在主機上測試）
   - 由低優先權的背景執行緒寫檔。同一張貼圖的參數停止變動 3 秒後才寫，所以拖拉滑桿只會存最後結果。
   - 總量上限 2 GiB，超過時刪最久沒用到的，直到剩 90%。磁碟剩餘空間不足 1 GiB 時不寫。
   - 檔名改為 `<雜湊>.v2.bc7`。**啟動時會刪除舊版 `.bc7`**，因為裡面可能有糊的，所以第一次進遊戲會重新合成一次。之後只要合成演算法改了輸出，就要改 `kSuffix`。
3. **配飾誤隱藏**（`eiem_entry_accessory_parts.h` 的 `AccessoryOwnerGroup`）：掛上後身體 SMR 從未顯示、衣服卻連續顯示 60 幀，就改看衣服。身體只要顯示過一次就一直以身體為準，李芷妍衝刺時的隱藏行為不變。
4. **自動對齊**：`AccessoryAlignResult` 新增 `fallback`。沒有量到身體特征點、而且使用者已調過數值時，保留原值並顯示「已保留原本的数值」。
5. **雙胸配飾**：掛載時拿不到身體靜止姿勢，就標記 `bustRestPending`；身體顯示後重算，間隔從 30 幀逐步拉長到 960 幀。
6. **顯存**：`faceComposites` 改為 512 MiB 上限（約 24 張 4096），`heartComposites` 96 MiB。正在畫面上的不會被淘汰，因此同時顯示太多時可能暫時超過上限。

- 新 log：`[HEART-MIP-WAIT]`、`[BODY-MIP-DEGRADED]`／`[HEART-MIP-DEGRADED]`、`[COMPOSITE-CACHE] removed=`、`[EFF-EX-ACCESSORY-REST]`、`[GLOBAL-ATTACH-AUTOALIGN-KEEP]`。
- 驗證：8 個 TU 交叉編譯 0 錯誤；沒有新的未解析專案符號，非 COMDAT 重複定義 0；磁碟快取測試通過 ASan／UBSan／TSan；貼圖等待、顯存淘汰、配飾判斷的邏輯測試通過。
- 實測步驟：
  1. 建置後進遊戲，切換幾個角色，看愛心眼和臉部是否清晰（剛出現時可能晚 1～5 秒才套用）。
  2. 拖拉塗鴉或淫紋滑桿幾秒後放開，等 5 秒，`plugin\.eff_composite_cache` 應該只多一到幾個檔案。
  3. 重開遊戲，確認疊圖仍清晰。
  4. 配飾：李芷妍衝刺時隱藏、結束後出現；對沒有身體 Mod 的角色按自動對齊，手調值不能變。

### 2026-12-22 09:00 — 檢查最新版 `9b96383`（只檢查，未改程式）

- 範圍：`e6dcc70..9b96383` 中 EFF-EX 自己的改動，以及 v2.0.36 合併。沒有在遊戲裡跑。
- 正常的部分：8 個 TU 交叉編譯 0 錯誤；v2.0.34～v2.0.36 的合併與上游逐行比對，程式碼沒有漏。
- **待修（依優先順序）**：
  1. **低解析度的合成結果會被永久存進 BC7 磁碟快取**（`eiem_entry_ex_materials.h`）。
     - `CompositeHeartOnBaseMap` 沒有檢查貼圖串流（`loadedMipmapLevel`），臉貼圖還在低解析度時就直接合成，然後 `SaveCompositeDiskCache`。之後每次啟動都會讀到同一張糊的。
     - 佐證：12-18 的 `eff_log` 有 9 個角色（seraph、jsspsi、zhuangfy、sweetpie、liino、endminf、wulfa、camille、chen）的愛心眼是在 `loadedMip=2`（邊長四分之一）前後合成的。
     - `CompositeFaceOverlayOnBaseMap` 有等待機制，但重試 25 次（約 5 秒）後會照樣合成並存檔。
     - 修法：愛心眼補上同樣的等待；降級的合成不寫入磁碟；鍵值 `heart_v1`／`face_v1` 改版號，讓舊快取失效。
  2. **`.eff_composite_cache` 沒有上限，也沒有清理**。4096 一張 21.25 MiB。面板拖拉滑桿時每 80 ms 提交一次，每個中間值都會合成並同步寫檔（主執行緒、`MOVEFILE_WRITE_THROUGH`）。修法：放開滑桿後才存檔、設總容量上限並刪最舊的、寫檔移到背景執行緒。
  3. **配飾可能永久隱藏**（`eiem_entry_accessory_parts.h` 的 `ScanOwner`）：只要有名稱含 `body` 的 SMR 就只看它。若 Mod 對身體欄位用 `handling=skip`、整個身體放在 cloth 欄位，配飾就一直不顯示。修法：該組從未顯示過時，改看下一組。
  4. **自動對齊找不到身體網格時會把手調值歸零並存檔**（`AutoAlignAccessory` 多處回傳 `ok=true, pos=0`）。修法：這種情況保留原值並回報。
  5. **雙胸配飾在身體尚未顯示時掛載，會用當下姿勢計算且不再更新**（`AnalyzeAccessoryMesh` 只在掛載時跑一次）。修法：身體出現後重算一次。
  6. `faceComposites` 上限 24→64 張、`heartComposites` 16→128 張，只看張數不看容量。4096 貼圖最壞約 510→1360 MiB，6 GB 顯卡有風險。修法：改用容量上限。
  7. 小問題：配飾掛載失敗後不重試；沒有骨盆的模型每幀重找骨頭；面板舊錯誤不會清除；monolithic 診斷建置有 60 個以上錯誤（檢查上限 60，實際可能更多；從 `8bd9b82`～`f527e6c` 開始，`build.bat` 不走這條，不影響 DLL）。
- **上游 v2.0.37**（2026-12-21 21:14）尚未併入：地圖載入加速、每幀 CPU 降低約三成。試合併只有 `eiem_entry_game_bone_animation.h`（3 處）和 `eiem_entry_runtime_shapes.h`（1 處）衝突。

### 2026-12-20 — 併入上游 v2.0.34 ~ v2.0.36 (`65f2a31`)

- **方式**：以 `v2.0.33` (`16d3cc6`) 為基準產生 `16d3cc6..65f2a31` 差異補丁（排除 `tools/AnimeStudio`、`tools/Blender`、`README.md`、`README_EN.md`）執行 `git apply --3way`。74 檔乾淨自動合併，僅 2 處 C++ 介面／鉤子衝突。
- **核心上游更新**：
  - `v2.0.34` (`415aed8`)：暫時特效退回原材後還原材質屬性／貼圖、低正向動畫權重下維持自訂骨鏈、分離 Beyond / Magica 姿勢更新、F10 大量檔案熱重載修正。
  - `v2.0.35` (`6379f48`)：`UIModels` 預覽保護 EFF 自訂 `type=physics` 並跑 `Unscaled (2)`、`[ClothProfile]` 支援多節骨鏈與李芷妍胸骨帶飄帶晃動修復、`RuntimeGlobalBonePoses` UAF 防護與 `RendererCompositor` 加固。
  - `v2.0.36` (`65f2a31`)：停止剝離獨立 `type=physics` `FIXED` 根骨寫回旗標、預覽／替身改用 `SetParameterChange()` 原地切換更新模式、提高傳送重置門檻、NPC 覆蓋層逐 SMR 原生識別與 `meshPathHash` 精確路徑匹配（#30）、新增 `phase=auto|pre_cloth|post_cloth|both` 與雙物理後端同步。
- **衝突解決與 EFF-EX 接點保留**：
  - `src/entry_animation_api.h`：同時保留 `extern std::map<void*, UnityApi::Ref> timelineActors;` 與上游新增的 `IsDrivenBone` / `StripFixedRootWriteFlagsForComponent` / `RunMagicaWithPreviewGuard`。
  - `src/eiem_entry_game_bone_animation.h`：保留頂部 `RuntimeBodySculpt` / `RuntimeFaceStudio` 宣告、`FaceUpdated` 鉤子，並以 `RuntimeBodySculpt::BeforeCloth()` / `AfterCloth()` 包住 `UpdateMagicaCloth` 內全部 3 處 `RuntimeGlobalCloth::RunMagicaWithPreviewGuard` 與 `UpdateCloth` 內兩處 `UpdateNative`。
  - 配飾掛載與自動對齊系統（`eiem_entry_accessory_parts.h`、`eiem_entry_accessory_autoalign.h`、`eiem_entry_global_attachments.h`）零衝突完整保留。

### 2026-12-20 15:15 — 自動對齊精修：項圈內圈外包貼合＋乳頭密度極值＋缺骨備援

- **項圈防穿模**：頸部截面改採 5%–95% 分位數幾何中點（消除前後頂點密度不均造成的 `-10mm` 後偏），基準改對齊伊馮實測中點 `d=-0.0030`；縮放改依 `C0_Choker_W0` 內圈淨空比 `max(neckRx/0.0285, neckRy/0.0295)` 動態外包放大（移除舊版 `±18%` 死區壓回 `1.0x` 造成的喉嚨穿模）。
- **乳釘精度提升**：伊馮雙胸基準更新為實測精雕乳頭極點 `(+/-0.0280, +0.0704, +0.0372)`；目標胸部前 `22mm` 球冠改用局部 3D 頂點密度極值（`3.5mm` 鄰域、倍率 `>=2.2x`、`15mm` 半徑防誤平均），平緩球面退回 `maxF` 4mm 平均值。
- **部分素體備援（如 `ardelia`）**：`FindBestBodySmr` 依骨骼數與軀幹／胸骨匹配度加權避免誤選肢體碎片；胯下缺靜止地標時退回即時 `rig.pelvis`/`rig.neck` 比例估算。
- **診斷日誌**：`[GLOBAL-ATTACH-AUTOALIGN-DIAG]` 補印 `nipMode=(dens|maxF)(rL,rR)` 與 `neckR=(rx,ry)`。

### 2026-12-19 10:00 — 自動對齊架構重寫：純 Rest-Pose Bind-Space 對齊（消除待機姿勢誤差）

- **問題診斷（來自 `eff_log.previous.txt` 與 Python Rest-Pose 網格比對）**：
  - 舊版用 `l2w * bindPoses` 在**當前動畫姿勢**下掃描，導致同一角色 `lizhiyan` 數秒內 `nipL`/`nipR` 抖動 2–3cm、`crotchU` 在 `0.000` 與 `-0.195` 間跳變、頸部傾斜切出橢圓導致項圈 `scale=1.15–1.16`。
  - `AnalyzeAccessoryMesh` 在掛載瞬間以世界軸 `U_W={0,1,0}` 重算雙胸綁定姿勢，把待機俯仰角永久鎖進 `basePoses`（造成 1–2cm 固定誤差）。
  - `IsLeftBustBone` / `IsRightBustBone` 漏匹配賽希的 `breast_base_l_a_01_jnt_ctrl` / `breast_base_r_a_01_jnt_ctrl`。
  - 伊馮與李芷妍的胯下在 `|x|<10mm` 均為 0 頂點；改 `|left|<16mm` 後精確命中伊馮基準 `dPel=(0, +0.0080, -0.1504)`。
- **修正**：
  - `src/eiem_entry_accessory_autoalign.h`、`src/entry_stage_api.h`、`src/eiem_entry_global_attachments.h`：全面改用純靜止綁定空間（`verts + 即時 BlendShape` + `inv(bodyBindPose)`）掃描與反算（`boneLocal = bodyBindPose * restLandmark; meshPt = inv(accBasePose) * boneLocal`），完全消除動畫姿勢干擾；雙胸點擊對齊時自動以最新啟用身體網格的 `bodyBindPose` 重建 `basePoses`；項圈固定取 `dz=+0.040m` 靜止圓柱並加 `±18%` 死區防膨脹；補齊 `breast_base_l/r`、`xiong_`、`boob_` 識別。

### 2026-12-18 20:40 — 階段 3 實作：全身解剖地標一鍵自動對齊＋雙胸對稱乳釘模式＋胸骨別名與殘影過濾

- **新檔** `src/eiem_entry_accessory_autoalign.h`（TU8，由 `eiem_entry_accessory_parts.h` 引入）：
  - `ScanTargetBody`：按需（零平時開銷）對目標角色可讀身體 `SkinnedMeshRenderer` 做 2 骨 CPU 蒙皮至當前世界空間，於正交軀幹座標系（`U/L/F`）抽出胯下極點、左右乳頭前突極點與法線、Spine1 後背表面、頸部中心與半徑、四肢截面中心；無可讀身體網格時自動退回純骨架比例對齊。
  - `AutoAlignAccessory`：依部位（自動識別或手動指定：胯下／雙胸乳釘／背部／頸部／頭部／四肢）透過 `inv(basePoses[slot]) * worldToLocal(bone)` 精確反算配件網格空間偏移，零 Y-up/Z-up 軸向假設。
  - `AnalyzeAccessoryMesh` ＋ `UpdateAccessory` 雙胸對稱模式：自動辨識雙胸骨部件（如乳釘／乳環／乳貼），左／右骨各自繞自身乳頭中心做剛體對稱變換（`X` = 對稱胸距擴縮、縮放零拉扯變形）。
- **骨骼別名與殘影過濾**（`src/eiem_entry_global_attachments.h`）：
  - `ResolveRigBone` 新增跨角色語義別名（`breast_L`↔`L_breast`→`bustL`、`breast_R`↔`R_breast`→`bustR` 及大腿／小腿／脊柱／頭頸）。
  - `MountPartSource` 略過 `matched == 0` 且無 `pelvis` 的技能殘影／特效假骨架。
- **UI**（`src/eiem_control_panel_win32.h`、`src/eiem_global_attachments.h`、`src/entry_stage_api.h`）：
  - 新增「全部自动对齐」、每條部件規則的「自动对齐」、對齊區域下拉選單、雙胸對稱提示與設定修訂號自動回步刷新滑桿。

### 2026-12-18 18:25 — 獨立玩具配件包拆出＋掛件頁支援中文部件名稱與搜尋

- **獨立配件包**：從伊馮 Mod 切出獨立 `type=logic`（`script_version=3`）配件包 `EFF_Universal_Toys`（含 19 個玩具／翅膀部件、重簽 11 個網格 CAB 零衝突、10 份材質、19 張貼圖、4 支 `.effanim` 與獨立速度滑桿），部署至遊戲 `plugin\mods\EFF_Universal_Toys`。
- **EFF-EX 中文選單支援**：
  - `src/eiem_runtime_author_manifest.h`：`[Mod]` 與 `[Part*]` 新增可選 `label=` 欄位。
  - `src/eiem_global_attachments.h` / `src/entry_stage_api.h` / `src/eiem_entry_accessory_parts.h` / `src/eiem_entry_global_attachments.h`：`Catalog` 新增 `availablePartLabels`，有中文 `label` 的部件自動排在清單最上方，且開啟面板首次掃描自動載入部件清單。
  - `src/eiem_control_panel_win32.h`：「從 Mod 部件掛載」清單直接顯示中文名、支援中英文混合篩選、滑鼠懸停顯示原始 `part:` ID，按 `+` 加入時自動把中文部件名寫入規則 `label`。

### 2026-12-18 18:05 — 修正：跨角色掛載的玩具動畫只在伊馮在場時才會動

- **原因**：`EiemDemandAuthorResources::Catalog` 對非 `functional` Mod（角色 Mod，如 `yvonne_succubus_remiel`）會幫所有 `.effanim` 掛上 `animationActivity_`（`EiemAnimationSamples::Activity`）。`EiemAnimationSamples::Source::Active()` 要求 `activity->owners != 0`；否則 `EiemShapeAnimation::Player::Advance()`（`eiem_shape_animation_player.h` L1052）會直接跳過步進，並在 `Evaluate()`（L901）清掉 `output` 裡的 `$shape_*` 變數。先前實作以為 `autoplay=1` 會無條件跑，沒持有 `EiemAnimationSamples::Owner`，導致伊馮離場後 `owners` 歸零、其他角色身上的玩具立刻定格。
- **修正**（`src/eiem_entry_accessory_parts.h`）：
  - `AccessoryInstance` 新增 `std::shared_ptr<EiemAnimationSamples::Owner> animationOwner`。
  - `MountAccessory()` 在 `!inst->shapes.empty() && part->disk && part->disk->catalog` 時呼叫 `part->disk->catalog->AcquireAnimationOwner()`，並在 `[EFF-EX-ACCESSORY-MOUNT]` 記下 `animOwner=1`。
  - `DestroyAccessory()` 釋放 `inst.animationOwner.reset()`，確保無任何角色掛載該配件時仍能按需卸載樣本不浪費 CPU。

### 2026-12-18 13:00 — 第一次實測：李芷妍加了玩具規則，但完全沒有掛上

- 使用者 12:40 建置後實測。面板：已生效 0、載入中 0、沒有錯誤；縮放被拉到 9.5x／7.26x（看不到東西）。
- log（`eff_log.txt`，12:44–12:54）：**完全沒有** `[EFF-EX-ACCESSORY-REQUEST]`、`[GLOBAL-ATTACH-MOUNT]`、`[GLOBAL-ATTACH-GAP]`；`[GLOBAL-ATTACH-SCAN]` 一直是 `chars=4 liveMounted=0 pending=0 failed=0`。表示每格更新根本沒有為這些規則建立掛載，連載入都沒開始（不是載入失敗）。
- 讀程式碼能想到的原因：面板最上面「启用跨体型挂饰」總開關沒勾（沒勾時所有規則都不會進入生效清單，log 也不會有任何錯誤）。截圖沒拍到那一格，無法確認。
- 已改（13:00，待使用者重新建置）：
  - 新增 log：`[GLOBAL-ATTACH-RULES]`（總開關、設定的規則數、生效規則數、部件規則數、各角色）、`[GLOBAL-ATTACH-MATCH]`（每條規則有沒有對到場上角色，以及場上 rig 的角色清單）。
  - 面板：總開關沒勾但有規則時，顯示橘色警告。
  - 部件清單改顯示不帶 `_INSTANCE_<雜湊>` 的 Mod id（例如 `part:yvonne_succubus_remiel/PartRemC_Yangju_Blk`），重新安裝 Mod 後規則不會失效；舊的帶 INSTANCE 的規則照樣能用。
  - 載入等超過 8 秒會記 `[GLOBAL-ATTACH-WAIT] stage=...`（卡在網格磁碟、AssetBundle、網格資產或材質哪一步）。
  - 載入或掛載失敗時立刻刷新面板狀態，錯誤會直接顯示在面板上。

### 2026-12-18 12:35 — 階段 1＋2 實作：配飾可掛 Mod 部件（蒙皮＋形態鍵動畫），可依角色微調

和 11:55 計畫不同的地方（讀過程式碼後改的，理由在括號裡）：
- **不另做玩具配飾包，直接引用伊冯 Mod 的 Part**，來源寫成 `part:yvonne_succubus_remiel/PartRemC_Yangju_Blk`。（複製一份網格／材質，載入時會和伊冯 Mod 本身的同名 CAB 撞在一起，Unity 拒絕載入同一個 CAB 兩次。直接引用只有一份資源。）
- **材質直接用 Mod 自己的材質**（MaterialSwitch，跟 Stage `[ActorPrefab]` 的 part 同一條路），不從目標角色複製衣服材質。
- **形態鍵不自己播 `.effanim`**，改成每格讀來源 Mod 的變數（`shape.<通道>=$變數`，乘 100）。伊冯 Mod 的 `[Animation...]` 是 `autoplay=1`，不管有沒有畫面上的伊冯都會一直跑，所以速度也跟著伊冯 Mod 的設定。

做法：
- 新檔 `src/eiem_entry_accessory_parts.h`（TU8 `eff_runtime_stage`，由 `eiem_entry_stage.h` 最後一行 include；monolithic 也走這裡）：
  - `RequestAccessoryPart` / `PollAccessoryPart`：沿用 Stage 的 `AuthorPartMeshLoad` 磁碟工作 → `RequestAuthorMemoryBundle`（記憶體 AssetBundle）→ Mesh；材質用 `requestSwitchMaterial`；形態鍵對應從 `RuntimeControls::controlGraph` 的 Part `shapes` 取得。
  - `MountAccessory`：網格可讀（有形態鍵的 Part 一定可讀）就 `Instantiate` 複製一份並改名 `EFF_Accessory_<Part>`（避開 EFF 的 `__EFF_SHAPE_` 標記，不會被形態鍵系統接管）；在角色根節點下建 GameObject＋SkinnedMeshRenderer，骨頭用**目標角色自己的骨頭**，rootBone／skinningRoot 抄身體 SMR 的；bounds 以 rootBone 為中心、半徑 2.5 m。
  - `UpdateAccessory`：(1) 階段 2 的微調 A = T(中心+位置)·R·S·T(−中心)，寫成 `bindpose_i · A`（多骨頭的自慰器也能一致移動）；(2) 形態鍵權重；(3) 每 10 格跟隨角色圖層／renderingLayerMask，角色身體 SMR 全部沒在畫時自己也隱藏。
- `entry_stage_api.h`：跨 TU 介面（`AccessoryPart`／`AccessoryInstance` 對 TU5 保持不透明）。
- `eiem_entry_stage.h` 的 `Api`：多綁 `Mesh.set_bindposes`、`Matrix4x4`、`SMR.get_rootBone`、`SMR.get_skinningRoot`。
- `eiem_entry_global_attachments.h`（TU5）：`part:` 來源不看規則的骨頭欄位，錨點用角色根節點；網格的每根骨頭依路徑找目標骨頭（完整後綴 → 葉名 → 往上找祖先 → 骨盆）；同一個來源共用一份載入；失敗 10 秒後重試；F10 換世代會重新掛；沒有規則用到的載入會釋放。
- `eiem_global_attachments.h`：`IsValidModPartSource`、`IsValidSource`、`Catalog::availableParts`。
- `eiem_control_program.h`：Mod INI 的 `do=attach` 也接受 `part:`（一條規則只掛一次）。
- `eiem_control_panel_win32.h`：掛件頁新增「从 Mod 部件挂载 (蒙皮配饰)」，可篩選、按 + 加入；部件規則會顯示座標說明。

驗證：8 個 TU＋monolithic 交叉編譯 0 錯誤；符號表與 v2.0.33 基準相比沒有新增未解析符號，非 COMDAT 重複定義為 0；矩陣與來源驗證的單元測試（g++ ASan/UBSan）全過，包含 Unity `Quaternion.Euler` 的 Z→X→Y 順序。

使用方式（實測步驟）：
1. 伊冯 Mod 要裝在遊戲的 Mod 資料夾並處於載入狀態（它只會替換伊冯，不影響別人）。
2. 建置後進遊戲，Ins 面板 → 掛件頁 →「编辑目标」選別禮 → 展開「从 Mod 部件挂载」→ 按「刷新部件」→ 篩選打 `RemC` → 按 `+` 加入 `yvonne_succubus_remiel/PartRemC_Yangju_Blk`（或 `_Wht`、`Gangzhu`、`Ziweiqi_*`）。
3. 用「位置 XYZ」微調（身體空間：X 左右、Y 上下、Z 前後，單位公尺，拖曳一格 1 mm）。旋轉和縮放以部件中心為軸。
4. 目標改成李芷妍，重複 2～3（每個角色各自一份設定）。
5. 回報時附上 `plugin\eff_log.txt` 中這幾行：`[EFF-EX-ACCESSORY-REQUEST]`、`[EFF-EX-ACCESSORY-MOUNT]`、`[GLOBAL-ATTACH-MOUNT] ... matched=`、`[GLOBAL-ATTACH-GAP]`。

已知限制：
- 伊冯本人在場而且也顯示同一個玩具時，同一個網格 CAB 可能已被載入，配飾會失敗，10 秒後重試（log 會寫原因）。
- 沒有接角色的溶解、淡入、天氣濕潤等每次繪製資料，只跟隨圖層與顯示／隱藏。
- 自慰器的 `pregnant` 形態鍵跟著伊冯 Mod 的 `$pregnant`。

### 2026-12-18 11:55 — 評估：把伊冯 Mod 的玩具與動畫拆出來，當配飾對齊到其他角色素體（只分析）

- 來源：`C:\Users\admin\Desktop\伊冯`（Format 3，id `yvonne_succubus_remiel`，由 EFMI 轉換；素體為 sandcat base body）。使用者授權唯讀存取。
- 玩具都是蒙皮網格 part，掛在伊冯的 `S_actor_yvonne_cloth_01_lod0` 替換裡；「動畫」都是**形態鍵動畫**（`.effanim` 驅動變數，變數再驅動 `shape.*`）：

| Part | 網格 | 綁定骨頭 | 形態鍵／動畫 |
| --- | --- | --- | --- |
| `PartRemC_Yangju_*` | `RemC_Yangju_Blk.effres` | 只有 `Bip001_Pelvis` | `yangju_stroke` ← `陽具抽插動畫`（1.6 秒循環） |
| `PartRemC_Gangzhu_*` | `RemC_Gangzhu_Blk.effres` | 只有 `Bip001_Pelvis` | `gangzhu_stroke` ← `肛珠往返動畫`（1.6 秒） |
| `PartRemC_Ziweiqi_{Bare,TightsFlat,TightsHeel}_*` | 3 個網格（裸腿／褲襪平底／褲襪高跟） | Pelvis＋`L_ThighTwist6`＋`L_Calf` | `zwq_vib_a/b` ← `自慰器3D震動`（1 秒），另有 `pregnant` |

- **EFF-EX 現有的配飾（全域骨骼掛件）**只能以剛體方式掛 `mod:<pkg>/<effect>` 特效或 `game:assets/...prefab`，**不支援 Mod 網格、蒙皮、形態鍵動畫**。
- **EFF 同一個網格目標只會有一個 Mod 生效**（`EiemTargetModPrecedence`：依名稱排序取最後一個），所以「另做一個玩具 Mod 疊在別人的身體 Mod 上」，會和替換同一資源的 Mod 互相覆蓋。
- 骨架命名全角色共通，所以玩具跟著骨頭動沒問題。但「完美貼合」要看目標角色是否使用同一套素體幾何；身形不同時，需要依角色微調位置。
- **使用者決定（12:10）**：
  - 採**甲**：擴充框架配飾，讓它能掛 Mod 網格（蒙皮＋形態鍵動畫），每個角色可以微調。
  - 測試角色：**別禮（lastrite）**、**李芷妍（lizhiyan）**，兩者都是 EFF Mod 身體。
  - 順序：階段 1 → 階段 2 → 階段 3。
- 階段：
  1. 配飾能掛 Mod 網格：獨立載入 `.effres` 網格，建立 SkinnedMeshRenderer，依骨頭路徑綁到目標角色骨架；材質用目標角色的衣服材質複製後換上 Mod 貼圖；依 `.effanim` 播放形態鍵。另外把伊冯 Mod 的玩具拆成配飾包。
  2. 每個角色的位置、旋轉、縮放微調，依角色儲存。做法傾向修改綁定姿勢，讓多骨頭蒙皮（自慰器）也能一致位移。
  3. 自動對齊：以伊冯的 sandcat 素體為基準，量胯下中心、臀寬、大腿粗細等位置，算出目標角色要的位移和縮放。只適用 EFF Mod 身體。
### 2026-12-18 11:29 — 使用者把資料夾重設為 GitHub v1.0，衣服疊圖移除

- 使用者回報「已回退到純畫素體」。比對（忽略 CRLF 差異）後確認：資料夾所有檔案都等於 GitHub `e6dcc70`。
- 12-17 15:30–17:30 做的衣服疊圖功能（見下一筆）**不在目前程式碼內**。同時期的維護紀錄也一併退回，本筆把之後的紀錄補回。

### 2026-12-17 15:30–17:30 — 衣服疊圖（已實作，實測後被使用者移除）

- 需求：塗鴉、牛奶、淫紋用一顆開關畫到衣服上。後來改成三段：只畫皮膚／皮膚＋衣服／只畫衣服。
- 做法：
  - 沿用皮膚頂點建立身體座標系，把同一套模板投影到衣服三角形，每張衣服 `_BaseMap` 各烘焙一張。
  - 規則 shader 用特殊值 `@cloth`／`@clothglow`，清單檔是 `.eff-cache/cloth~<char>~<tick>.txt`。
  - 獨立的「只烘焙衣服」請求（auto-align slot 4），不動皮膚設定。
  - 合成時 `&cloth=1` 一律不退回 2D 擺放。
  - 衣服的發光貼圖用 4096（`cv=4096`）。
- 實測結果：
  - **只有 EFF Mod 帶的衣服畫得上**（lastrite 的 `M_actor_lastrite_cloth_04`）。
  - **遊戲原版衣服畫不上**：網格鎖住，無法讀取頂點。GPU 讀回的備用路徑也不可用（`GPU-PROBE vb=0 ib=0`）：程式找的 `Mesh::GetNativeVertexBufferPtr` 被 IL2CPP 剪掉了，真正的名稱是 `...Impl`。而且這條路徑只支援 DX11，又在主執行緒用 immediate context，就算補上名稱也有閃退風險。
  - 使用者選方案 A：把 Mod 網格可讀的條件由 `body` 放寬到 `actor`。原版衣服仍然不支援。
- 最後使用者決定回到只畫素體（見上一筆）。
- 若要重做：
  - 主要改動在 `eiem_global_materials.h`（設定、規則、spec 轉換）、`eiem_entry_material_overrides.h`（收集衣服三角形、烘焙、套用）、`eiem_entry_ex_materials.h`（禁止 2D 退回、`cv` 參數）、`eiem_control_panel_win32.h`（三段單選）、`eiem_demand_native_assembly.h`（可讀條件）。
  - 原版衣服要支援，只能走兩條路：
    - 讀遊戲資源檔（B2）
    - 各圖形 API 在渲染執行緒做 GPU 讀回（B1）

### 2026-12-17 15:15 — 回報：脖子、大腿內側的疊圖斷掉或錯位（只分析，未改程式）

- 3D 烘焙（`Bake3DBodyGraffitiPng`）不是直接畫在角色的 UV 上，而是把「紙娃娃」模板投影到身體上。模板分成正面、背面兩個身體剪影，再加兩條手臂。每個三角形依深度判斷屬於正面還是背面，再用繞軀幹或腿的橢圓角度換算成模板座標。
- 會出問題的地方：
  1. **正面／背面交界**：在身體兩側和每條腿的兩側，包括**大腿內側**。正面模板和背面模板的圖案本來就不連續，所以字或線條會在交界處被切斷。
  2. **超出剪影邊界時被夾在邊緣**：`suMin`／`suMax`／`svMin`／`svMax` 是用 clamp 夾住，不是淡出，所以會重複取模板邊緣那一欄或那一列，拉成條紋狀的殘影。**脖子**和肩膀側邊的黑色碎線很可能就是這個。
  3. **脖子頂端硬切**：`cy > dyTop+0.08*S` 的三角形直接跳過，加上頭部是另一個網格，所以脖子上會有一條硬邊。
  4. **軀幹和手臂交界**：在 `|x| = armStart` 處逐三角形切換到手臂模板，肩膀處的圖案也不連續。
- 結論：用模板投影的做法，接縫處**不可能**完全連續，因為模板本身的正反面圖案就不相接。可行的方向：
  - A. 接縫整理：
    - 交界處淡出，不再切出半個字。
    - 超出剪影邊界改成透明，不再拉出殘影。
    - 脖子頂端和肩膀改成漸淡。
    - 拉伸過度的三角形也淡出。
    - 代價：接縫附近會變成一條沒有圖案的帶狀區域。
  - B. 真正的完美對齊：匯出角色實際的 UV 版型圖，在上面直接畫，再用「自訂」以 UV 座標貼上（不經過投影）。

### 2026-12-17 14:55 — 檢查牛奶與淫紋是否有同樣的鋸齒問題（只檢查，未改程式）

| 效果 | 流程 | 有沒有階梯鋸齒 |
| --- | --- | --- |
| 身體牛奶（3 種濃度）、身體自訂圖 | 與身體塗鴉相同的 3D 烘焙（`Bake3DBodyGraffitiPng`，bKind=1／2）→ 烘焙層合成 | **有，同一個問題**，13:10 的修正一併涵蓋。要重新烘焙才生效（按「一键 3D 网格自动贴合全身牛奶／自订」或切換一次濃度） |
| 臉部塗鴉／牛奶、頭髮牛奶 | 2D 圖層，雙線性取樣貼到臉／頭髮貼圖 | 沒有 |
| 淫紋發光層（`CreateProceduralGlowTattooTexture`） | 直接在 8192（圖案大時 4096）畫布上用 `SampleGlowSourceHQ` 高品質取樣 | 沒有，而且解析度很高 |
| 淫紋皮膚顏色層（`CompositeBodyTattooLayer`，`btat=1`） | 直接在身體 `_BaseMap` 解析度上逐像素用 `SampleGlowSourceHQ` 繪製 | 沒有；但和塗鴉一樣受「身體貼圖解析度」限制 |
| 淫紋 3D 投影表（`Bake3DBellyProjectionMap`） | 1024×1024 的座標對照表，讀取時對座標做雙線性內插（`Sample3DBellyCoord`） | 沒有（存的是座標不是顏色） |

### 2026-12-17 13:10 — 修正身體塗鴉鋸齒（原有問題）

- 使用者放回 4K 圖檔後明顯變清楚，但線條仍有階梯狀鋸齒，不如臉部清晰。這在 v0.61 就有。
- 原因：
  - 3D 烘焙（`Bake3DBodyGraffitiPng`，`eiem_entry_material_overrides.h`）的輸出解析度是寫死的規則：身體 UV 佔圖集 < 38% 用 4096，否則用 2048。
  - 合成時（`CompositeFaceOverlayOnBaseMap`，`eiem_entry_ex_materials.h`）把烘焙層貼到身體 `_BaseMap` 用的是**最近鄰取樣**。
  - 兩者加起來：身體貼圖 4096、烘焙 2048 時，每個烘焙像素變成 2×2 的硬方塊，就是畫面上的階梯。
- 修正：
  1. 烘焙一律輸出 4096（只會被縮小，不會被放大）。
  2. 烘焙層合成改成縮小用方框濾波、放大用雙線性，顏色用 alpha 加權平均（透明像素不會把線條邊緣拉黑）。
  3. log 補資訊：`[GLOW-AUTO-ALIGN-3D-BAKE]` 加上 `bake=`、`src=`、`uvArea=`；`[FACE-BASEMAP-COMPOSITE]` 加上 `bgraf=`、`bmilk=`、`bake3d=`。
- 驗證：
  - TU6＋monolithic 交叉編譯 0 錯誤。
  - 把新取樣程式抽出來跑 AddressSanitizer／UBSan 測試，無越界。
  - 2048→4096 的硬階梯由 7128 個降到 0。
- 寫入本機資料夾：`src/eiem_entry_ex_materials.h`、`src/eiem_entry_material_overrides.h`。
- 生效方式：重新建置後要**重新烘焙**一次（按 3D 自動貼合按鈕或切換款式）。

### 2026-12-17 12:15 — 併入上游 v2.0.33

- 上游新增兩個 commit：
  - `8588060`：VMD 舞蹈轉換教學與 workspace skill
  - `16d3cc6`：v2.0.33 發佈
- v2.0.33 內容：
  - 多 Mod 場景（例：帝江＋大量 4K DDS）載入加速，作者實測 5.14 秒降到 1.56 秒。做法包括：
    - DDS 直接範圍讀取（`LeaseDirectRange`）
    - 跨重啟的 DDS SHA-256 快取 `dds_digest_v1.cache` 與 CAB 提示快取 `cab_hints_v1.cache`，兩者寫在 `snapshotDirectory`
    - 多核心預先計算雜湊（`PrewarmDigestsParallel`）
  - `EiemExpression::Op` 恢復舊數值，讓早期二進位 `controls.effres` 按鍵切換 Mod 恢復相容。
  - 修正 v2.0.28 起的問題：
    - ShapeControl 權重在第一幀後被 Animator 蓋掉
    - 條件部件（LazyMaterial／MaterialSwitch）永久隱形（新增 `deferredInactiveRenderers`、`RendererCompositor::RefreshNativeEnabledFromHardware`）
    - 舊格式 physics 布料在戰鬥中被清零
    - 特效重試 10 次後永久停用（穩定 5 秒後重設 `recoverCount`）
  - Mod 按鍵與 F10／Ins 衝突時，只跳過該 Mod，不再中止啟動（移除 `LoadInitialPackages` 中的 `Require`）。
- 合併結果：
  - 上游改了 20 個程式檔，只有 4 個與 EFF-EX 重疊：`eiem_resource_entry.cpp`、`eiem_entry_runtime_shapes.h`、`eiem_demand_native_assembly.h`、`README.md`。
  - 程式全部自動合併，改到的是同檔案的不同段落。唯一衝突是 `README.md`：保留 EFF-EX 版本，加一行上游 VMD 教學連結。
  - EFF-EX 模組沒有用到上游這次改動的 API（`EiemExpression::Op`、renderer enabled 狀態）。
  - `VERSION` 的上游行改為 2.0.33。
- 驗證（交叉編譯檢查）：
  - 8 個分割編譯單元與 monolithic 診斷版都是 0 錯誤。
  - 符號表比對只多一個 `std::filesystem::resize_file`，這是上游快取程式用到的標準函式庫函式，MSVC 會提供。非 COMDAT 重複定義為 0。
- 寫入本機資料夾的 28 個檔案（寫入前確認 23 個既有檔與上次寫入時完全相同）：
  - 根目錄：`README.md`、`RELEASE_NOTES.md`、`VERSION`、`Mod Tutorial.md`
  - `docs/vmd-dance-conversion-guide.md`（新）
  - `.agents/skills/eff-vmd-dance-conversion/SKILL.md` 與 `references/` 3 個 `.md`（新）
  - `src/`：`eiem_demand_author_resources.h`、`eiem_demand_native_assembly.h`、`eiem_demand_texture_build.h`、`eiem_entry_demand_generation_reload.h`、`eiem_entry_demand_loading_probe.h`、`eiem_entry_demand_material_switch.h`、`eiem_entry_demand_shared_inputs.h`、`eiem_entry_effect_attachments.h`、`eiem_entry_physics_runtime.h`、`eiem_entry_renderer_compositor.h`、`eiem_entry_runtime_shapes.h`、`eiem_expression.h`、`eiem_native_random_access.h`、`eiem_resource_directory.h`、`eiem_resource_entry.cpp`、`eiem_version.h`
  - `tools/diagnostics/`：`addressed_resources_smoke.cpp`、`author_resource_metadata_smoke.cpp`、`runtime_shape_bridge_smoke.cpp`

### 2026-12-17 12:02 — 回報：身體塗鴉三款一樣、偏糊

診斷結果見「已知問題」。使用者表示 v0.61 有這些圖檔，處理方式是從 v0.61 複製圖片資料夾。

### 2026-12-17 10:18 — 使用者推送 `f2e0f2b`

`feat(upstream): sync upstream EFF v2.0.32 and port EFF-EX features`。內容與 v2.0.32 合併版完全相同，另外多了 `cleanup_v0.61_leftovers.bat`。

### 2026-12-16 — 併入上游 v2.0.32，並修正 EFF-EX 問題

- 詳細內容見 [eff-ex-merge-v2.0.32.md](eff-ex-merge-v2.0.32.md)。
- 起點：EFF-EX v0.61（上游 v2.0.27，fork 分歧點 `95500ba`）＋ 上游 v2.0.32（`ae0054d`）。
- 原則（使用者指定）：**上游後來也有的功能以上游為準；最大前提是功能不能壞。**
- 18 個衝突檔全部先採用上游版本，再把 EFF-EX 功能接回去：
  - `eiem_control_program.h`、`eiem_dds_texture.h`、`eiem_demand_author_resources.h`、`eiem_entry_animation_frame.h`、`eiem_entry_character_surface.h`、`eiem_entry_controls.h`
  - `eiem_entry_demand_generation_reload.h`、`eiem_entry_demand_loading_probe.h`、`eiem_entry_effect_attachments.h`、`eiem_entry_full_resource_reload.h`、`eiem_entry_game_bone_animation.h`、`eiem_entry_global_bone_pose.h`
  - `eiem_entry_global_cloth.h`、`eiem_entry_material_animation.h`、`eiem_entry_reload.h`、`eiem_entry_runtime_shapes.h`、`eiem_entry_ui_models.h`、`eiem_resource_entry.cpp`
- 修正項目：
  - noexcept 函式的閃退防護（`[EFF-EX-GUARD]`）
  - EFMI 橋接不再自動建立 `%APPDATA%\XXMI Launcher`
  - 移除寫死的開發者路徑 `C:\Users\asus\...`
- 寫入本機資料夾約 396 個檔案。其中最後 46 個因裝置斷線，隔天補寫完成。另外產生 `cleanup_v0.61_leftovers.bat`，用來刪除上游已搬到 `src/legacy`、`src/probes` 的 65 個舊檔，以及 2 個空範例資料夾。
- 使用者 MSVC `build.bat` 結果：**PASS**
  - `eff.dll` 大小 11,731,456 bytes
  - SHA256 `561815E977C1C39B753FF09FE286B57CD3A61B51BD0E4CD19951C01F76797BB2`
  - `BUILD_EXIT_CODE=0`

## 已知問題

### 身體塗鴉三款一樣、偏糊（2026-12-17）

- **原因（判斷）**：遊戲目錄 `plugin\body_overlays\` 缺少三款 4K 圖檔，三款都退回同一張內建 1024×1024 圖（`EiemFaceOverlayAssets::DecodeBodyGraffitiPng()`）。所以三款看起來一樣，而且貼到全身會糊。
- 這些圖檔**不在 GitHub repo 裡**（v0.61 也沒有）。原作者是靠寫死的 `C:\Users\asus\Desktop\EFF-EX\assets\...` 讀到的。
- 新舊版讀取位置相同：都是 `RuntimeControls::panel.globalMaterials.configPath.parent_path()`，也就是 `遊戲目錄\plugin\`，底下的子資料夾。v2.0.32 合併版只移除了寫死的開發者路徑。
- 載入函式：
  - 2D 合成：`eiem_entry_ex_materials.h` 的 `loadDiskOverlayPng`
  - 3D 烘焙：`eiem_entry_material_overrides.h` 的候選路徑 `pluginDir/body_overlays`
  - 兩者目前都**不寫 log**，看不出讀到哪個檔。
- 次要可能：上游對 Mod 貼圖開啟 mip 串流（EFF-EX v0.61 的 `mod_texture_streaming` 已改回上游行為），合成時用 Blit＋ReadPixels 讀原 `_BaseMap`，可能讀到較低解析度的 mip。
- 處理：使用者已從 v0.61 複製圖片資料夾，明顯改善。
- mip 串流：合成前已有 `[BODY-MIP-WAIT]` 機制（原貼圖還沒載到 mip 0 時會先要求 mip 0 並延後合成），不是主因。
- 剩下的鋸齒：已在 13:10 修正，見時間軸。

### 身體塗鴉不可能完全跟臉一樣清晰（根本限制）

- 合成畫布等於身體 `_BaseMap` 的解析度（`cw=origW`）：
  - 身體最低 2048（`kMinBody`），上限 4096（`kMaxCap`）。
  - LOD 材質固定 1024。
- 臉部貼圖整張只給一張臉用；身體貼圖要分給整個身體，所以胸口分到的像素比臉少很多。同樣的拍攝距離下，身體塗鴉的線條一定比臉粗。
- 可行的改善：
  - 身體貼圖若只有 2048，可以把畫布最低提高到 4096，線條細節加倍。
  - 代價：
    - 每個身體合成貼圖的顯存從約 5.3 MiB 變約 21 MiB（BC7、4 層 mip）。
    - 合成時 BC7 壓縮在主執行緒上，耗時約變 4 倍，切換設定時可能卡頓。
  - 要先看 log 的 `orig=(寬x高)` 確認實際大小再決定。

## 資源占用估算（一個角色效果全開，2026-12-17 依程式碼估算）

計算基準：合成貼圖都是 BC7（每像素 1 byte）、4 層 mip。
- 1024：1.33 MiB
- 2048：5.31 MiB
- 4096：21.25 MiB
- 8192：85 MiB

顯存（額外增加，原貼圖仍在）：

| 項目 | 大小規則 | 身體貼圖 2048 | 身體貼圖 4096 |
| --- | --- | --- | --- |
| 身體 `_BaseMap` 合成（塗鴉、牛奶、淫紋顏色、自訂圖都合在這張） | 等於原圖，最低 2048、上限 4096 | 5.3 | 21.3 |
| 身體濕潤貼圖 `_MetallicGlossMap`（開身體牛奶才有） | 同上 | 5.3 | 21.3 |
| 臉部合成（臉塗鴉／牛奶） | 等於臉部原圖（假設 2048） | 5.3 | 5.3 |
| 頭髮合成（頭髮牛奶） | 等於頭髮原圖（假設 2048） | 5.3 | 5.3 |
| 淫紋發光貼圖 `EFF_GlowTattoo` | 固定 8192（圖案範圍 > 3072² 時降為 4096） | 85 | 85 |
| 愛心眼 | 眼睛原圖，很小 | ≈1 | ≈1 |
| LOD 材質 | 每張固定 1024 | 每張 1.3 | 每張 1.3 |
| **合計（MiB）** | | **≈107** | **≈139** |

主記憶體（RAM）：
- 原圖快取 `origBaseCache`：每個角色約 85／213 MiB（2048／4096），全域上限 256 MiB、16 張，用 LRU 淘汰。
- 共用的來源快取，全域各一份，不隨角色數增加：
  - 3D 烘焙層：塗鴉、牛奶、自訂各 64 MiB（13:10 改成一律 4096 烘焙後，原本用 2048 烘焙的情況會從 16 增加到 64）。
  - 臉／頭髮來源圖：約 48 MiB。
  - 淫紋圖案來源加 mip 金字塔：約 5–21 MiB。
- 暫時尖峰：
  - 合成時：工作畫布 64 MiB＋BC7 緩衝。
  - 3D 烘焙執行緒：約 150 MiB，烘焙完就釋放。
- 合計常駐約 250–450 MiB（多數是全域共用，第二個角色增加得較少）。

可行的節省選項（尚未實作）：
- 淫紋發光改 4096：每個角色省約 64 MiB 顯存，發光線條解析度減半。
- 合成完成後釋放來源與原圖快取：省約 150–300 MiB RAM，代價是之後調整參數時要重新解碼，會比較慢。

13:10 的鋸齒修正**不增加顯存**（合成輸出大小只看身體原圖），只增加上述烘焙層的 RAM 快取。

## 疊圖素材（不在 git 裡，需手動放到遊戲 `plugin\`）

| 資料夾 | 檔案 | 用途 |
| --- | --- | --- |
| `body_overlays` | `body_graffiti_simple_4k.png`（款式 1，舊名 `body_graffiti_1024.png`）、`body_graffiti_preset_4k.png`（款式 2）、`body_graffiti_qos_4k.png`（款式 3） | 身體塗鴉 |
| `body_overlays` | `body_milk_light_4k.png`（舊名 `body_milk_1024.png`）、`body_milk_medium_4k.png`、`body_milk_heavy_4k.png` | 身體乳液三種濃度 |
| `face_overlays` | `face_graffiti_2k.png`（或 `_1024`）、`face_milk_2k.png`（或 `_1024`） | 臉部 |
| `hair_overlays` | `hair_milk_2k.png`（或 `_1024`） | 頭髮 |
| `glow_tattoos` | 發光刺青範本 | 發光刺青 |

缺檔時一律退回 `eiem_face_overlay_assets.h` 內建的低解析度圖。

EFF-EX 設定檔（遊戲 `plugin\`）：
- `eff_global_materials.ini`
- `eff_body_sculpt.ini`
- `eff_face_studio.ini`
- `eff_attachments.ini`

這些檔案在 `StartImpl` 中 `Init`。

## EFF-EX 與上游的接點（下次合併時檢查這些位置）

EFF-EX 模組與所在編譯單元（分割建置）：

| 模組 | 檔案 | TU |
| --- | --- | --- |
| 材質覆寫引擎 | `eiem_entry_material_overrides.h` | TU6 `eff_runtime_surface` |
| 本地 DDS／愛心／發光刺青／疊圖合成／BC7／EFMI 匯出 | `eiem_entry_ex_materials.h`（自己的 `RuntimeMaterials::InstallEx`，**不裝 hook**） | TU6 |
| 表情工坊 | `eiem_entry_face_studio.h` | TU7 `eff_runtime_animation` |
| 身材調整、全域骨骼掛件 | `eiem_entry_body_sculpt.h`、`eiem_entry_global_attachments.h` | TU5 `eff_runtime_demand` |
| 疊圖合成的 BC7 磁碟快取（容量上限、背景寫檔） | `eiem_composite_disk_cache.h`（由 `eiem_entry_ex_materials.h` 使用） | TU6 `eff_runtime_surface` |
| 配飾 Mod 部件（`part:` 來源的載入、蒙皮、綁定姿勢微調） | `eiem_entry_accessory_parts.h`（介面在 `entry_stage_api.h`） | TU8 `eff_runtime_stage` |
| 胸臀物理與濕潤效果（內建套件） | `eiem_physics_studio.h`、`eiem_entry_controls.h`（`SyncBuiltInStudioVars`）、`eiem_entry_global_cloth.h`（`ApplyGluteBounce`）、`eiem_global_materials.h`（`WeatherConfig`） | TU4／5／6 |
| 場上角色掃描器 | `eiem_entry_character_scanner.h`（header-only，inline） | TU5／6／7 共用 |
| Ins 面板頁 | `eiem_control_panel_win32.h` | TU4 |

接到上游檔案的位置：

- `eiem_entry_runtime_shapes.h`
  - `Update()`：在 `RuntimeCharacterSurface::Frame` 之後呼叫 `RefreshMaterialOverrides()` 與 `RuntimeMaterialOverrides::Frame()`。
  - `FrameTick`：在 `RuntimeGlobalCloth::Frame()` 之後依序呼叫 `RefreshBoneRules`、`BodySculpt::Frame`、`FaceStudio::Frame`、`GlobalAttachments::Frame`。
- `eiem_resource_entry.cpp`
  - include 各模組。
  - `NotifyOwnerReleasing` 呼叫 `RuntimeGlobalAttachments::OwnerReleasing(root)`，不受 engaged 限制。
  - `RuntimeMaterials::Install` 之後呼叫 `InstallEx`。
  - `StartImpl` 初始化 4 個 ini。
- `eiem_entry_game_bone_animation.h`
  - `FaceUpdated` 呼叫 `RuntimeFaceStudio::OnFaceUpdated`。
  - 所有布料更新路徑都用 `RuntimeBodySculpt::BeforeCloth`／`AfterCloth` 包住。
- `eiem_entry_material_animation.h`：`DissolveTextureLease::isLocal`，本地或程序遮罩優先走 EFF-EX 路徑。
- `eiem_entry_full_resource_reload.h` 的 `MaterialClonePath` 與 `eiem_entry_prefab_owner_registry.h` 的 `materialOverridePaths`。
- `eiem_entry_controls.h`／`entry_surface_controls_api.h`：`GlobalMaterialRoute`、`BoneSculptRoute`、`BoneAttachRoute`、`RefreshMaterialOverrides`、`RefreshBoneRules`，以及 `DissolveRoute::resolvedProfiles`。
- `eiem_control_program.h`：`globalMaterials`、`globalBoneSculpts`、`globalBoneAttachments`，以及 Transition 本地 `file:*.dds`。
- `eiem_entry_stage.h`：`Api` 多 4 個欄位（`setMeshBindPoses`、`matrixClass`、`getSkinRootBone`、`getSkinningRoot`）與綁定；檔尾 include `eiem_entry_accessory_parts.h`。配飾依賴 Stage 的 `AuthorPartMeshLoad`、`authorPartMeshQueue`、`RequestAuthorMemoryBundle`、`AdvanceAuthorBundles`，上游改這些時要一起檢查。
- `entry_stage_api.h`：檔尾的配飾介面。
- `eiem_entry_controls.h` 的 `PollControls`：`isRendered` 多了 `AccessoryPackageVisible`。
- `eiem_entry_renderer_compositor.h` 的 `CompatibleGameClone`（上游函式，四處共用）：多一個「Shader 等於 `rec.layer1.resolvedShader`」的條件，不要拿掉。`HandleSetMaterialsImpl` 釋放舊複製品的位置比上游晚（`preserveExistingPooledClone`）。
- `eiem_entry_renderer_compositor.h`：`shaderCloneRevision`（宣告一處、累加兩處），以及 `AcquirePooledClone` 後面的 `PartialVecClaim`、`CloneInheritsVec`、`RefreshInheritedVec`。
- `examples/EFF-Functions/Material-Control/mod.ini` 的 `RuleBodyRainFlow`／`RuleBodyAltRainSilk`：12-31 起數值與上游不同（保留膚色、三檔拉開），`control_program_smoke.cpp` 的檢查也跟著改。合併時保留 EFF-EX 的版本。
- `eiem_entry_material_overrides.h`：`IsOverlayRule`、`MatVisit::overlayShader`，收集材質時用 `UnwrappedBaseMaterial` 連原本的材質一起維護。
- `eiem_entry_global_cloth.h`：`StudioPhysicsConfig`、`StudioCharacter`、`SyncTeamsFromMatched` 的名單過濾、`Binding::studioBounce`。
- `eiem_entry_global_cloth.h` 的 `PerformInit`：排除戰鬥元件時用 `ModHasGlobalRendererRules`，不要改回 `hasGlobalRendererRules`。
- `eiem_control_panel_win32.h`：`DrawStudioNav`、`StudioText`／`StudioFill`、`StudioWantsFrame`、`SortStudioTargets`／`DrawStudioLiveToggle`（共用 `onlyLiveCharacters`），以及 `showSettings`／`showPerf`／`showGameUi` 蓋住目前分頁的判斷順序。上游再加新頁面時，`DrawStudioNav` 和 `StudioWantsFrame` 都要一起加。
- 繁體中文：`eiem_control_panel_win32.h` 的 `Localized`、`SetLanguage`、語言按鈕，以及上面「2026-12-31 — Ins 面板新增繁體中文」列出的 `EiemZhTw::Text` 呼叫。合併後跑 `tools/diagnostics/test_zh_tw.py`，把上游新增的文字補進 `eiem_zh_tw.h`。
- 搜尋框：`eiem_control_panel_win32.h` 的 `ContainsInsensitive`、舞台角色／骨骼／形態鍵／部件篩選，與 `eiem_panel_perf_view.h` 的 `ContainsCI` 都改用 `EiemZhSearch::Contains`。
- `eiem_dds_texture.h`：新增 `MipBytesAny`、`ParseAny`、`LimitSizeAny`（只新增，不改上游函式）。
- `eiem_global_settings.h`：接受 `auto_mipmap_single_dds`、`mod_texture_streaming`、`lazy_load_hidden_parts`，但不做任何事。
- `eiem_efmi_bridge.h`：只有 `%APPDATA%\XXMI Launcher\EFMI\Mods` 存在才寫出。

## 實測清單

1. 遊戲能正常啟動，`plugin\eff_log.txt` 沒有 `[EFF-EX-GUARD]` 大量出現。
2. 材質工坊：全域與單角色覆寫、F11 還原後臉不變白。
3. 身體／臉／頭髮疊圖：三款塗鴉、三種乳液濃度看起來不同，而且清楚。
4. 發光刺青、愛心眼。
5. 表情工坊：表情預設、滑桿、眼睛改色。
6. 身材調整：跑動時布料不會蓋掉雕塑。
7. 骨骼掛件：切換角色、F10 後會正確移除並重新掛上。
7b. 配飾 Mod 部件：別禮、李芷妍各掛伊冯玩具，位置跟著骨盆／大腿動，形態鍵動畫在動，微調即時生效，換角色、F10、F11 都會正確移除再掛上。
8. v2.0.33：多 Mod 角色第二次啟動後載入變快；有按鍵切換的舊 Mod 能正常切換；條件部件不會隱形。
9. EFMI 橋接：沒裝 XXMI 的電腦不會多出 `%APPDATA%\XXMI Launcher`。

## 下次同步上游的步驟

1. 抓上游新 tag，先在暫存分支試合併，列出衝突檔與「上游改過、EFF-EX 也改過」的檔案。
2. 衝突時以上游為準，再把上面「接點」逐一接回。上游若新增了 EFF-EX 已有的功能，改用上游版本。
3. 交叉編譯檢查 8 個 TU＋monolithic，比對符號表（未解析符號、非 COMDAT 重複定義）。
4. 寫回本機資料夾前，先確認既有檔與上次寫入時相同（大小／修改時間），避免蓋掉使用者的修改。
5. 使用者跑 `build.bat`，再做遊戲內實測，最後推送 GitHub。
6. 更新本檔的「目前狀態」「待辦」「時間軸」。

## 2026-12-20 效能優化（選角介面卡頓與掉禎修復）

依 `eff_log.txt` `[EFF-FRAME-PERF]` 實測（選角 `surface=30.2–38.3 ms/frame`、`maxMs=2040–2915ms`、`avgFps=10.2–13.2`；大世界 `shapes=3.15–6.92 ms/frame`、`post=1.07–2.01 ms/frame`）完成 4 項無回歸優化：

1. **愛心眼／臉部疊圖 LRU 抖動與單幀預算限流**（`eiem_entry_ex_materials.h`、`eiem_entry_material_overrides.h`）：
   - 新增 `IsHeartOverlayCached`，`procedural:heart_basemap` 套用與臉／身體疊圖相同的 `newCompositesThisFrame >= 1` 單幀上限。
   - `CompositeHeartOnBaseMap` 加入圖案邊界框 early-out 略過無效 SDF／`sqrt`／`atan2`／`pow` 像素運算，並對合成結果與原圖補上 `hideFlags = 32` 防卸載。
   - `heartComposites` 快取上限 `16 -> 128`、`faceComposites` 快取上限 `24 -> 64`。
2. **`autoplay=1` 形態鍵動畫與可見度掃描分離**（`entry_surface_controls_api.h`、`eiem_entry_controls.h`、`eiem_entry_runtime_shapes.h`）：
   - 新增 `shapeOnlyAnimPackages`、`animShapeValueRevision`、`animShapeStateRevisions`、`ChangedShapeAnimation`；純形態鍵動畫（不碰 `visible`／規則／特效等）不再觸發整包 `boundByPackage` 可見度與網格重掃，亦略過 `ObservePartVisibility`。
   - `ApplyOutputs` 對 `deferredInactiveRenderers` 硬體輪詢降頻為每 8 幀一次（託管 `Renderer.set_enabled(true)` 仍即時喚醒），並在 `valChanged` 分支補齊 `animShapeValueRevision` 變動時的 `shapeControlKeys` 更新。
3. **全域掛件 `RefreshLiveRigs` 改為版本閘門**（`eiem_entry_global_attachments.h`）：
   - 由每幀無條件掃描改為依 `CharOwnerRevision` / `materialCloneRevision` / `sceneOwnerRevision` / `performance.size()` / `timelineActors.size()` 變化或 500ms fallback 才執行。
4. **雙乳配飾掛載輕量化**（`eiem_entry_accessory_autoalign.h`）：
   - 新增 `ScanTargetBindFrameOnly`，`AnalyzeAccessoryMesh` 僅讀取 `meshBindPoses` 與 `smrBonesGet`（零頂點／法線／權重複製、零 BlendShape 計算、零 O(N²) 密度掃描）；按需「自動對齊」仍呼叫完整 `ScanTargetBody`。

### 第二波優化（大世界移動卡頓與 VRAM 壓力）

依第二輪 `eff_log.txt`（RTX 3060 Laptop 6GB；`bound=2548` 大世界 `anim=0.55–0.63ms`、`shapes=1.57–1.69ms`、`post=0.10–0.70ms`、`DEMAND-LIFETIME-RECLAIM` 頻繁卸載）再補 5 項無回歸優化：

1. **修復 `RuntimeFaceStudio::OnFaceUpdated` 對大世界 NPC 每幀重掃與 GC 風暴**（`eiem_entry_face_studio.h`）：
   - `ObservedCore` 新增 `isNpcExcluded`、`resolveAttempts`、`nextResolveRetryTick`；`ResolveCharacterForCore` 回傳 `outExcludedNpc`，被排除 NPC 直接略過 `controlNames` 配置與後續每幀解析，未解析目標最多重試 3 次（間隔 2 秒）。
   - 骨骼寫入迴圈改為僅走訪 `entry.compiledOffsets`，僅在 `recompiled` 時還原失效骨骼。
2. **略過隱藏／離場 Renderer 的每幀形態鍵檢查**（`eiem_entry_runtime_shapes.h`）：
   - `Bound` 新增 `rendererGo` 快取與 `nextInactiveShapeProbeFrame`；`!checkVis` 分支略過 `!authorVisible || !nativeEnabled` 以及 `ActiveInHierarchy == false`（每 16 幀復查，`OnNativeEnabledChanged` 即時重置）。
3. **材質動畫 revision 與純形態鍵動畫解耦**（`entry_surface_controls_api.h`、`eiem_entry_controls.h`、`eiem_entry_material_animation.h`）：
   - 新增 `materialStateRevisions`、`shapeOnlyNoMatAnimPackages`、`MaterialStateRevision()`；不影響材質綁定的純形態鍵動畫不再讓 `RuntimeMaterials::Frame()` 每幀重查。
4. **快取 `RuntimeMaterialOverrides::Frame()` 屬性 ID 與關鍵字字串並降頻可見度輪詢**（`eiem_entry_material_overrides.h`）：
   - `baseMapPropId`／`emMapPropId` 單次初始化，`cachedRulePropIds` 隨 `materialOverrideRevision` 更新，`cachedKwStrings` 重用 `Il2CppString*` 句柄；可見度雜湊輪詢由 `1000ms` 放寬為 `2500ms`、`nextDirtyScan` 由 `500ms` 放寬為 `1000ms`。
5. **發光刺青畫布上限 `8192 → 4096`**（`eiem_entry_ex_materials.h`）：
   - 單張由 85.3 MiB 降至 21.3 MiB（與 4K 素體 1:1，5 名啟用角色共省約 320 MiB VRAM，合成快 4×）。

### 第三波優化（疊圖／刺青 BC7 磁碟快取與 `_VFXInstance` 防頓卡）

依 `F11` 對照實測（`modsHidden=1` `38.9 FPS` vs 進場／`F11` 切回 `12.4–16.2 FPS`、`surface=16.7–27.1ms/frame`、`maxMs=1637–2016ms`；戰鬥 `_VFXInstance` `maxMs=498.5ms`）套用 #1 優化（未更動 `eff.ini` 與 `tickGlowAnim`）：

1. **BC7 磁碟快取（`.eff_composite_cache`）**（`eiem_entry_ex_materials.h`）：
   - 新增 `CompositeCacheHeader`（`'EFBC'` v1）、雙 64-bit FNV-1a 雜湊鍵、原子寫入（`.tmp.<pid>` + `MoveFileExW`）、尺寸與 `MipBytes` 完整性校驗。
   - `CreateBc7OrRgbaTexture` 新增選用 `bc7Out` 參數回傳編碼結果。
   - 串接 `CreateProceduralGlowTattooTexture`、`CompositeHeartOnBaseMap`、`CompositeFaceOverlayOnBaseMap`（含臉／髮／身體疊圖與身體刺青，鍵值含貼圖名、原圖尺寸、完整 `spec` 與外部 PNG/模板/3D 貼圖 `size:mtime`）；命中時直接上傳原始 BC7 略過 ReadPixels／繪圖／編碼。
2. **戰鬥 `_VFXInstance` / `_vfx` 材質略過未快取同步合成**（`eiem_entry_material_overrides.h`）：
   - 在 `procedural:heart_basemap` 與 `face/hair/body/body_wetmap` 分支中，未命中快取且材質名含 `vfxinstance` 或 `_vfx` 時直接略過（已與主身體共用快取者仍 0ms 正常套用），避免戰鬥出特效同步重算 BC7 頓卡半秒。

## 2026-12-21 修復配飾在角色隱身衝刺（如訣蝴蝶衝刺）時殘留顯示

1. **問題根因**（`eiem_entry_accessory_parts.h`）：
   - `ScanOwner` 把 `ownerRoot` 底下所有 `SkinnedMeshRenderer`（包含其他 `EFF_Accessory_*` 配飾、VFX 蝴蝶特效、武器）都塞進 `ownerSkins`，導致多個配飾互鎖，`anyBody` 永遠為 `true`。
   - `UpdateAccessory` 每 10 幀（`tick % 10`）才檢查一次可見度，跟不上短暫衝刺隱身窗口。
   - 未檢查 `forceRenderingOff`、`renderingLayerMask == 0`、`shadowCastingMode == 3 (ShadowsOnly)` 與身體動態 `layer` 變化。
2. **修復內容**：
   - 新增 `activeAccessorySmrs`（搭配 `smrRawKey` 於 `DestroyAccessory` 清除）、`IsExcludedOwnerSkinName`（排除 `eff_accessory_`／VFX／蝴蝶／武器／陰影等）、`IsPrimaryBodySkinName`（優先只追蹤 `body`/`face`/`head`/`hair`/`s_actor_`/`cloth`）。
   - `ownerSkins` 改存 `{ren, rgo}` 避免每幀呼叫 `componentGo`。
   - `IsOwnerSkinRendered` 補齊 `ActualEnabled`、`ActiveInHierarchy`、`forceRenderingOff`、`renderingLayerMask != 0`、`shadowCastingMode != 3`。
   - `UpdateAccessory` 改為**每幀即時**檢查並同步 `layer`／`renderMask`／`SetRendered`，每 120 幀或 `ownerLayer` 改變時重掃。

## 2026-12-21 修復切隊後配飾卡 `mesh-asset` 載入失敗＋強化訣蝴蝶衝刺隱身偵測

1. **通用 `AuthorBundle` / `AccessoryPart` 重載死鎖修復**（`eiem_entry_stage.h`, `eiem_entry_accessory_parts.h`，修正庄方宜與所有角色切隊掛不上已掛過配飾之通用 Bug）：
   - 根因：`MountAccessory` 會 clone `srcMesh`，導致原始 `asset.object` 在 Unity 場景零引用；切隊/換場觸發 `Resources.UnloadUnusedAssets()` 後原生 `Mesh` 被回收（`m_CachedPtr=0`），但 IL2CPP 包裝物件仍非空，`AdvanceAuthorBundles` 僅檢查 `!asset.object.Get()` 而未檢查 `!Alive(...)`，使配飾永久卡在 `stage=mesh-asset`。
   - 修正：`AdvanceAuthorBundles` 補齊 `!Alive(load.bundle.Get())` 與 `!Alive(asset.object.Get())` 防護以觸發重新提取；`PollAccessoryPart` 自動重置已卸載/回收的 `r.bundle` 與死亡 `asset.object`、清除使用中 bundle 的 `retireAfterFrame`、並支援材質被回收後單次自動重抓；`DestroyAccessory` 改為僅在 `inst.part.use_count() <= 2` 時排程卸載共享 bundle。
2. **訣蝴蝶衝刺配飾殘留強化**（`eiem_entry_accessory_parts.h`, `eiem_entry_accessory_autoalign.h`）：
   - `IsExcludedOwnerSkinName` 補排除 `_lod1/_lod2/_lod3`、`shadowproxy`、`hairshadow`；`ScanOwner` 改為三層優先（`body` 嚴格優先 > `face/head/hair/s_actor_/cloth` > fallback），避免非主體或 LOD SMR 常駐 `enabled` 掩蓋主身體隱藏。
   - `IsOwnerSkinRendered` 補齊 `UnityApi::IsVisible(ren)`、`Transform.lossyScale` 歸零檢查（`< 1e-3`），以及 `IsMaterialVanished`（偵測空材質陣列、`VFX_CHARACTER_DISSOLVE` 關鍵字與 `_VFXInstance` 的 `_Alpha`/`_DitherAlpha`/`_ActorAlpha`/`_Opacity`/`_Dissolve`/`_DissolveAmount`）。
   - 新增限量 `[EFF-EX-ACCESSORY-VIS]` 診斷日誌，記錄 `dissolve_kw` 與 `_VFXInstance` 切換瞬間之完整渲染/材質屬性值。
