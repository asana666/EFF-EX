# EFF-EX 維護紀錄（上游同步與修正）

> **用途**：記錄 EFF-EX 每次同步上游與修正時做了什麼、目前狀態、還沒做完的事。之後接手時（不論人或 AI）先讀這份，不需要重新翻對話。
> 每次有新動作就更新「目前狀態」和「待辦」，並在「時間軸」最上面加一筆。
> 最後更新：2026-12-17 13:10（台北時間）

## 目前狀態（2026-12-17）

| 項目 | 狀態 |
| --- | --- |
| 上游基準 | ssice-a/EFF **v2.0.33**（`16d3cc6`） |
| EFF-EX 版本號 | 仍為 **0.61**（`VERSION` 第一行，尚未決定新版號） |
| 本機原始碼 | `C:\Users\admin\Desktop\EFF-EX-main`，已含 v2.0.33 合併（12:15 寫入）＋身體塗鴉鋸齒修正（13:10 寫入） |
| GitHub `asana666/EFF-EX` main | `f2e0f2b`（2026-12-17 10:18，帳號 gwu9091 推送）= v2.0.32 合併＋`cleanup_v0.61_leftovers.bat`。**12:15 之後的變更都還沒推送**（v2.0.33 的 28 個檔＋維護紀錄 3 個文件檔＋13:10 修正的 2 個 src 檔） |
| MSVC 建置 | v2.0.32 合併版：`build.bat` 通過（2026-12-16）。v2.0.33＋塗鴉修正：**尚未建置** |
| 遊戲內實測 | **尚未完成**（見下方「實測清單」） |
| 已知問題 | 身體塗鴉：缺 4K 圖檔的問題已由使用者補上（明顯變清楚）；剩下的鋸齒已在 13:10 修正，待建置實測。另有「身體貼圖解析度上限」的根本限制，見「已知問題」 |

## 待辦

- [ ] 用 v2.0.33 合併版重新執行 `build.bat`，把 `bin\resource-directory-entry-format3\eff.dll` 換進遊戲 `plugin\`。
- [x] 從 v0.61 把圖片資料夾複製到遊戲 `plugin\`（使用者已完成，2026-12-17 12:55 回報明顯變清楚）。
- [ ] 建置新版後，在 Ins 面板按「一键 3D 网格自动贴合全身涂鸦」（或切換一次塗鴉款式）重新烘焙，讓 4096 烘焙生效；舊的 2048 烘焙檔不會自動重做。
- [ ] 把 `plugin\eff_log.txt` 裡最新的 `[GLOW-AUTO-ALIGN-3D-BAKE]` 與 `[FACE-BASEMAP-COMPOSITE]`（`bgraf=1` 那行）回報，確認身體貼圖實際解析度，決定要不要把身體合成畫布提高到 4096（見「已知問題」）。
- [ ] 確認建置通過後，提交並推送 12:15 之後的所有變更（v2.0.33 的 28 個檔案、3 個文件檔、13:10 的 2 個 src 檔）。建議 commit 訊息：
      `feat(upstream): sync upstream EFF v2.0.33 (fast 4K DDS loading, controls.effres compat, v2.0.28 regression fixes)`
- [ ] 遊戲內實測（見「實測清單」），結果回報後更新本檔。
- [ ] （可選）若身體貼圖本身只有 2048，考慮把身體合成畫布最低提高到 4096（`kMinBody`），代價見「已知問題」。
- [ ] 決定 EFF-EX 新版號（目前仍 0.61）。

## 時間軸（新的在上）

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
8. v2.0.33：多 Mod 角色第二次啟動後載入變快；有按鍵切換的舊 Mod 能正常切換；條件部件不會隱形。
9. EFMI 橋接：沒裝 XXMI 的電腦不會多出 `%APPDATA%\XXMI Launcher`。

## 下次同步上游的步驟

1. 抓上游新 tag，先在暫存分支試合併，列出衝突檔與「上游改過、EFF-EX 也改過」的檔案。
2. 衝突時以上游為準，再把上面「接點」逐一接回。上游若新增了 EFF-EX 已有的功能，改用上游版本。
3. 交叉編譯檢查 8 個 TU＋monolithic，比對符號表（未解析符號、非 COMDAT 重複定義）。
4. 寫回本機資料夾前，先確認既有檔與上次寫入時相同（大小／修改時間），避免蓋掉使用者的修改。
5. 使用者跑 `build.bat`，再做遊戲內實測，最後推送 GitHub。
6. 更新本檔的「目前狀態」「待辦」「時間軸」。
