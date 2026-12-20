> [!CAUTION]


# EFF-EX (EFF Custom)

[English](README_EN.md) · 基於 [ssice-a/EFF](https://github.com/ssice-a/EFF)（GNU AGPL-3.0）深度擴充的《明日方舟：終末地》資源替換、即時材質、身材調整、表情工坊、骨骼掛件與 EFMI 橋接疊圖框架。

上游 Mod 製作教學：[中文](Mod%20Tutorial.md) · [English](Mod%20Tutorial_EN.md)；角色表情系統與 Blender 面部操控見 [表情系統與 Blender 面部操控文件](docs/facial-expression-rig-and-control.md)；MMD VMD 舞蹈動作 Mod 請參考上游的 [VMD 舞蹈動作轉換實戰教程與避坑手冊](docs/vmd-dance-conversion-guide.md)。

EFF-EX 同步上游與修正的維護紀錄（目前狀態、待辦、接點）：[docs/eff-ex-maintenance-log.md](docs/eff-ex-maintenance-log.md)。

## 核心擴充功能

### Tier 1（T1）— 即時材質工作坊（Material Studio）
- **全域與分角色覆寫**：支援全域套用或針對單一角色獨立覆寫材質，所有修改皆為無損原地替換，可隨時還原。
- **皮膚調整**：提供冷白皙、小麥曬黑、古銅黑皮、微醺泛紅、油亮高光一鍵預設，以及膚色染色、色相 / 飽和度 / 明度、陰影偏色、光滑度（`_Smoothness`）與高光倍率（`_Specular`）微調。
- **描邊覆寫**：一鍵去除二次元黑邊、調整描邊粗細倍率與自訂描邊顏色。
- **頭髮與自訂屬性**：獨立染髮（色相 / 飽和度 / 明度 / 染色），並支援自訂 Shader 屬性與本地 DDS 貼圖替換。
- **即時角色掃描器**：透過場景 `Animator` 自動辨識場上角色（過濾 NPC、道具、UI 與敵人），支援中文角色名稱與頂部 `Scan Chars` 一鍵重掃。
- **`F11` 安全還原修復**：修復停用 Mod 還原 `_BaseMap` 時，因原貼圖弱引用失效寫入空貼圖導致整臉變白的問題。

### Tier 2（T2）— 身材調整、表情工坊與全域掛件
- **身材調整（Body Sculpt）**：即時掃描角色骨骼樹並對各部位骨骼（胸、腰、臀、四肢等）進行縮放與位置微調，並在遊戲 `ClothUpdate` 後自動重套用，避免被布料解算覆蓋。
- **表情工坊（Expression Studio）**：整合 `SkeletalMorph`、`BlendShape` 與 `EmotionMap`，提供：
  - **表情預設**：泛紅（Blush）、陰沉（Gloom）、阿黑顏（Ahegao）等預設與 `EmotionIndex` 切換。
  - **通用表情滑桿**：翻白眼（Eye Roll）、張嘴（Mouth Open）、吐舌（Tongue Out，自動對齊唇部開合）與 3D 眼部高光控制。
  - **眼球與愛心眼**：支援眼睛改色，以及透過即時 GPU `_BaseMap` 合成與 `_EmissionMap` 實現的零側視角漂移愛心眼（Heart-Eye）。
- **全域骨骼掛件（Global Bone Attachments）**：支援手動匯入外部 / 遊戲 Prefab 掛件至指定骨骼，內建碰撞體中和（Collider Neutralization）與可視化掛件選擇器。

### 即時疊圖與 EFMI 橋接（Live Overlays & EFMI Bridge）
- **身體即時疊圖（三層獨立控制）**：內建「身體牛奶」、「身體塗鴉」與「身體自訂 `.png`/`.dds`」各自獨立勾選啟用，並可分別調整濃淡、縮放、OX/OY 偏移、旋轉角度、上下翻轉與平鋪重複（因各角色 / Mod 身體 UV 差異大，面板內附手動微調提示）。
- **臉部與頭髮即時疊圖**：支援內建牛奶 / 塗鴉及自訂透明貼圖即時合成至 `_BaseMap`。
- **EFMI 橋接匯出（`EFF_Overlay_Bridge`）**：以純 CPU 路徑獨立產生 `eff_hair_overlay.dds`、`eff_face_overlay.dds`、`eff_body_overlay.dds`，不受遊戲原貼圖弱引用生命週期影響，讓 EFMI 角色 Mod 也能同步套用疊圖(疊圖功能需f10才會生效 其他可實時生效)。

## 基本操作與安裝

- **`Ins`**：開啟 / 關閉 EFF 控制面板。
- **`F10`**：重新載入 `plugin/mods/` 與所有設定。
- **`F11`**：暫停 / 恢復所有 Mod 與覆寫效果。

將編譯後的檔案放入遊戲主程式 `Endfield.exe` 所在目錄：

```text
d3dcompiler_47.dll
vulkan-1.dll
plugin/
  eff.dll
  eff.ini
  package-protocol.json
  mods/
```

## 本機編譯

需要 Windows x64 MSVC 環境（Visual Studio C++ Build Tools 或可攜式 MSVC）與 Python 3：

```bat
build.bat
```

編譯輸出位於 `bin\resource-directory-entry-format3\`。

## 授權

本專案延續上游授權，採用 **GNU Affero General Public License v3.0 (AGPL-3.0)**，詳見 [LICENSE](LICENSE) 與 [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES)。
