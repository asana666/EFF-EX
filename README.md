# EFF-EX v1.3.2

[English](README_EN.md) · [最新版本下載（Releases）](https://github.com/asana666/EFF-EX/releases/latest) · 基於 [ssice-a/EFF](https://github.com/ssice-a/EFF) **v2.0.48**（GNU AGPL-3.0）深度擴充的《明日方舟：終末地》資源替換、即時材質與雨雪水流、發光淫紋、身材調整、表情工坊、蒙皮掛飾、附加物理與 EFMI 橋接疊圖框架。

- 上游 Mod 製作教學：[中文](Mod%20Tutorial.md) · [English](Mod%20Tutorial_EN.md)
- 角色表情系統與 Blender 面部操控：[docs/facial-expression-rig-and-control.md](docs/facial-expression-rig-and-control.md)
- MMD VMD 舞蹈動作轉換教學：[docs/vmd-dance-conversion-guide.md](docs/vmd-dance-conversion-guide.md)
- EFF-EX 同步上游與修正維護紀錄：[docs/eff-ex-maintenance-log.md](docs/eff-ex-maintenance-log.md)

## 核心擴充功能

### 面板體驗、多語言與上游 v2.0.48 整合
- **簡體 / 繁體 / English 三語切換與簡繁互通搜尋**：`Ins` 控制面板完整支援繁體中文（標題列 `简 → 繁 → EN` 循環切換，保存於 `eff_ui.ini`）；角色、Mod、動作、掛飾、舞台與效能頁搜尋框全面支援簡繁互通檢索。
- **主面板透明度與在場角色篩選**：設定頁提供主面板整體透明度滑桿（25%～100%）；各 Studio 分頁共用「★ 僅看在場角色」與 1 秒即時刷新。
- **遊戲 UI 圖層管理與 UID 隱藏**：`Ins → 遊戲 UI` 可搜尋並隱藏單一 UI 圖層或全部介面；「隱藏 UID」下方支援「記住我的選擇」，開機自動套用。
- **引擎強制 LOD0 鎖定與效能監控**：支援強制 LOD0（角色與 NPC / 全場景）與遠距離布料／表情更新，內建即時效能與卡頓歸因面板及 Mini Perf HUD（`F11` 一鍵原生對照）。

### 即時材質、雨雪覆寫與身體清晰水流（Material Studio）
- **全域與分角色材質覆寫**：支援全域或針對單一角色無損覆寫皮膚預設（冷白皙、小麥曬黑、古銅黑皮、微醺泛紅、油亮高光）、膚色 HSV/染色、光滑度、高光倍率、描邊覆寫、獨立染髮、自訂 Shader 屬性與本地 DDS 替換。
- **全域雨雪覆寫與身體清晰水流**：提供細雨微濕／暴雨濕身／大雪積雪預設與流動水流／濕潤／積雪滑桿；「身體清晰水流效果」支援三段明顯度（自然／清晰／強化），與雨水覆寫開關連動、同步自訂膚色覆寫，並消除切主控 1 秒延遲與關閉殘留。
- **換裝消融過渡**：內建按鍵切換部件時的流光消融掃屏開關。

### 發光淫紋、即時疊圖與 EFMI 橋接（Womb / Live Overlays）
- **發光淫紋與 3D 網格投影**：內建 11 種高解析淫紋與自訂圖案，支援 3D 網格投影與一鍵自動對準小腹、靜態／呼吸／彩虹動態發光與發光強度微調。
- **清晰水流與半透衣物共存**：透過獨立 `HGRP/CharacterNPR_VFX` 加法疊層（`render_queue = 2950`），開啟身體清晰水流或穿著半透明衣物時發光淫紋依然正常顯示。
- **身體 / 臉部 / 頭髮即時疊圖**：內建牛奶、塗鴉與自訂 `.png`/`.dds` 三層獨立控制，搭配 2 GiB 有界非同步 BC7 磁碟快取與串流貼圖即時合成升級，大幅減少載入與切圖卡頓。
- **EFMI 橋接匯出（`EFF_Overlay_Bridge`）**：純 CPU 路徑輸出 `eff_hair_overlay.dds`、`eff_face_overlay.dds`、`eff_body_overlay.dds`，讓 EFMI 角色 Mod 也能套用疊圖（疊圖變更需 `F10` 重載生效）。

### 身材調整、表情工坊、蒙皮掛飾與物理工作室
- **身材調整（Body Sculpt）**：即時掃描角色骨骼樹微調胸、腰、臀、四肢等比例，並內建**逐幀實時腿長貼地修正**（`eiem_leg_fit.h`），調整「雙腿修長」在平地、深蹲、步行與不同高度階梯皆保持雙腳貼地不浮空。
- **表情工坊（Expression Studio）**：整合 `SkeletalMorph`、`BlendShape` 與 `EmotionMap`，提供泛紅／陰沉／阿黑顏預設、翻白眼／張嘴／吐舌滑桿、3D 眼部高光、眼球改色與零側視漂移愛心眼。
- **全域蒙皮配飾掛載與全身自動對齊（Attachments）**：支援跨角色掛載任意 Format 3 Mod 的蒙皮部件（`part:<pkg>/<PartId>`，保留形態鍵動畫並自動跟隨隱身衝刺隱藏），以及遊戲 / 自訂 Prefab 掛件與 Rest-Pose 全身解剖地標一鍵自動對齊。
- **全域與逐角色物理工作室（Physics Studio）**：提供胸部物理、臀部慣性物理與臀部走路搖參數微調及預設（預設推薦／果凍強搖／輕柔微幅），支援全域與逐角色獨立設定與套用／重置。

## 基本操作與安裝

- **`Ins`**：開啟 / 關閉 EFF 控制面板。
- **`F10`**：重新載入 `plugin/mods/` 與所有設定。
- **`F11`**：暫停 / 恢復所有 Mod、覆寫與 LOD 設定（原生對照）。

關閉遊戲與終末地啟動器後，將發行包解壓覆蓋至 `Endfield.exe` 所在目錄：

```text
d3dcompiler_47.dll
vulkan-1.dll
plugin/
  eff.dll
  eff.ini
  package-protocol.json
  body_overlays/
  face_overlays/
  glow_tattoos/
  hair_overlays/
  mods/
EFMI_Mods/                 # 僅 EFMI 橋接疊圖使用者需要
examples/                  # Mod 製作參考範本，無須放入 plugin/mods/
```

## 本機編譯

需要 Windows x64 MSVC 環境（Visual Studio C++ Build Tools 或可攜式 MSVC）與 Python 3：

```bat
build.bat
```

編譯輸出位於 `bin\resource-directory-entry-format3\`。

## 授權

本專案延續上游授權，採用 **GNU Affero General Public License v3.0 (AGPL-3.0)**，詳見 [LICENSE](LICENSE) 與 [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES)。
