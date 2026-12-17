# EFF-EX 同步上游 v2.0.32 紀錄

> 這份是 v2.0.32 合併當時的紀錄。之後的狀態（MSVC 建置已通過、已併入 v2.0.33、待辦事項）請看 [eff-ex-maintenance-log.md](eff-ex-maintenance-log.md)。

- 基準：EFF-EX v0.61（上游 v2.0.27）＋ 上游 ssice-a/EFF `ae0054d`（v2.0.32）
- 原則：上游後來也有的功能以上游為準；最優先的是功能不能壞。

## 衝突處理

18 個衝突檔全部採用上游版本，再把 EFF-EX 功能接到 v2.0.28 起的新架構上。新架構包括：

- 8 個編譯單元的分割建置（`EIEM_SPLIT_TU_BUILD`）
- `RendererCompositor` 統一管理 Renderer 的材質與 PropertyBlock hook
- `Entry::NotifyOwnerReleasing` 統一處理 owner 釋放

## 保留並移植的 EFF-EX 功能

| 功能 | 位置（分割建置） |
| --- | --- |
| Ins 頁面：材質／淫紋／身材／表情／挂飾、`Scan Chars` | `eiem_control_panel_win32.h`（TU4） |
| INI 規則：`game.character.material_slots`、骨骼雕塑（`target.scale/position/rotation`）、骨骼掛件（`attach`）、Transition 本地 `file:*.dds` 遮罩 | `eiem_control_program.h`、`eiem_entry_controls.h` |
| 材質覆寫引擎（原地修改、可還原） | `eiem_entry_material_overrides.h`（TU6） |
| 本地 DDS、程序愛心／發光紋身貼圖、臉／身體疊圖合成、BC7 重編碼、EFMI 橋接 | `eiem_entry_ex_materials.h`（TU6，新檔） |
| 表情工坊 | `eiem_entry_face_studio.h`（TU7） |
| 身材調整、全域骨骼掛件 | `eiem_entry_body_sculpt.h`、`eiem_entry_global_attachments.h`（TU5） |
| 場上角色掃描器 | `eiem_entry_character_scanner.h`（新檔，header-only，TU5/6/7 共用） |

### 移植時改變的做法

- `eiem_entry_ex_materials.h` 自己解析 Unity 綁定（`RuntimeMaterials::InstallEx`），**不安裝任何 hook**。原本 v0.61 在 `RuntimeMaterials` 的 PropertyBlock／SetMaterial hook，上游已改由 `RendererCompositor` 安裝，重複安裝會互相衝突。
- `charOwnerRevision` 不再在上游各處手動 +1，改成由 `RuntimeCharacterScanner::CharOwnerRevision()` 推導：只有「存活的可玩角色 root 集合」真的變動時才前進。這樣大世界串流不會觸發全量重掃，也不會漏掉上游新增的 owner 事件。
- 掛件的 owner 釋放改在 `NotifyOwnerReleasing` 中呼叫，而且不受 `engaged` 限制，因為掛件可以掛在未裝 Mod 的角色上。
- Body sculpt 的 `BeforeCloth`／`AfterCloth` 包住上游所有布料更新路徑，包含 v2.0.28 新增的提早返回路徑。

## 改用上游版本（移除的 EFF-EX 改寫）

以下 EFF-EX 改寫的是上游自己的載入／更新管線，上游在 v2.0.28 之後已重寫，因此改用上游版本：

- 延遲載入靜態隱藏部件（`lazy_load_hidden_parts`）
- 單 mip Mod DDS 自動補 mip 並快取到磁碟（`auto_mipmap_single_dds`）
- Mod 貼圖串流開關（`mod_texture_streaming`）
- 常駐的 `EffDiag` 每幀計時，以及每 3 秒一次的 `[EFF-DIAG-*]` 日誌
- `ApplyOutputs` 的 BlendShape 槽位快取與可見性 revision 拆分

舊 `eff.ini` 裡的這三個鍵仍可讀取（不會讓設定檔解析失敗），但已不再有作用。

## 修正的問題

1. **noexcept 函式中的 IL2CPP 例外會讓遊戲閃退**：`Call()`／`Scalar()` 在 managed 例外時會丟出例外，從 `noexcept` 函式丟出就是 `std::terminate`。以下函式已加上記錄並限流的防護（`[EFF-EX-GUARD]`，前 8 次加上每 600 次記錄一次）：材質工坊 `Frame`、掛件 `Frame`、兩個 BaseMap 合成函式、角色掃描器。
2. **EFMI 橋接會在每台電腦的 `%APPDATA%` 建立 `XXMI Launcher\...` 資料夾**：現在只有在 `%APPDATA%\XXMI Launcher\EFMI\Mods` 已存在時才寫出，檢查結果快取 10 秒。原本寫入失敗時，每次呼叫都會重試檔案 I/O。
3. **程式碼寫死開發者電腦路徑**（`C:\Users\asus\Desktop\EFF-EX\...`、`C:\Users\asus\.gemini\...`）：已移除，只從 `plugin/glow_tattoos`、`plugin/body_overlays` 讀取。
4. `eiem_entry_material_animation.h` 的 `#include` 寫在 `#pragma once` 之前：搬到新檔後已不存在這個問題。
5. 材質工坊的 Unity 綁定解析失敗時，現在會乾淨地停用，不再每幀丟例外。

## 驗證範圍

已在 Linux 上以 clang 18 + mingw-w64／libc++ 標頭，針對 Windows x64 做編譯檢查：

- 8 個分割編譯單元與 monolithic 診斷版（`eiem_resource_entry.cpp`）都沒有編譯錯誤。
- 編譯出 object 檔後比對符號表，結果如下：
  - 沒有 EFF 命名空間的未解析符號（新增的未解析符號只有 ImGui、CRT、Win32、WIC，正式連結時由對應的 lib 提供）。
  - 沒有非 COMDAT 的重複定義。

**尚未驗證**：MSVC 實際建置（`build.bat`）與遊戲內實測。這次移植跨越上游的大型重構（RendererCompositor、事件驅動 runtime），以下項目請優先實測：

- 材質覆寫與 F11 還原
- 臉／身體疊圖、發光紋身
- 表情工坊、身材調整（跑動時布料不會蓋掉雕塑）
- 骨骼掛件：切換角色、F10 後掛件會正確移除並重掛
