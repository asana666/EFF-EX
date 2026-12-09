# EFF Custom

[English](README_EN.md) · 基於 [ssice-a/EFF](https://github.com/ssice-a/EFF)（GNU AGPL-3.0）修改的《明日方舟：終末地》資源替換與即時材質 / 疊圖擴充分支。

## 分支主要功能

- **即時疊圖系統（身體 / 臉部 / 頭髮）**
  - **身體疊圖獨立分層**：內建牛奶、塗鴉與自訂 `.png` / `.dds` 各自獨立勾選啟用，並可分別調整濃淡、縮放、OX/OY 偏移、旋轉角度、上下翻轉與平鋪重複（不同角色 / Mod 的身體 UV 差異較大，需手動微調）。
  - **臉部與頭髮疊圖**：支援內建牛奶 / 塗鴉與外部透明貼圖即時合成至 `_BaseMap`。
- **EFMI 橋接匯出（`EFF_Overlay_Bridge`）**
  - 獨立於遊戲原圖層生命週期，自動匯出 `eff_hair_overlay.dds`、`eff_face_overlay.dds`、`eff_body_overlay.dds`，讓 EFMI 角色 Mod 也能同步套用疊圖。
- **皮膚、描邊與 Face Studio**
  - 即時調整膚色、陰影偏色、光滑度 / 高光倍率，一鍵去除二次元黑邊或自訂描邊顏色。
  - 支援 Face Studio 眼球 / 表情控制、身材調整與配件掛載。
- **穩定性修復**
  - 修復按 `F11` 暫停 Mod 還原材質時，因原貼圖弱引用失效寫入空貼圖導致整臉變白的問題。

## 基本使用與熱鍵

- **`Ins`**：開啟 / 關閉 EFF 控制面板。
- **`F10`**：重新載入 `plugin/mods/` 與材質設定。
- **`F11`**：暫停 / 恢復所有 Mod 與覆寫效果。

將編譯產物放入遊戲主程式 `Endfield.exe` 所在目錄：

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
