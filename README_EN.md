# EFF-EX v1.3.2

[繁體中文](README.md) · [Latest Release](https://github.com/asana666/EFF-EX/releases/latest) · A custom fork of [ssice-a/EFF](https://github.com/ssice-a/EFF) **v2.0.48** (GNU AGPL-3.0) for *Arknights: Endfield*, extending the framework with Material Studio, Rain/Snow & Body Water Streaks, Luminous Womb Tattoos, Body Sculpt with live leg-grounding, Expression Studio, Skinned Accessory Mounting & Auto-Align, Per-Character Physics Studio, Live Overlays, and EFMI Bridge export.

- Upstream Mod Tutorial: [English](Mod%20Tutorial_EN.md) · [中文](Mod%20Tutorial.md)
- Facial Expression Rig & Blender Control: [docs/facial-expression-rig-and-control.md](docs/facial-expression-rig-and-control.md)
- Maintenance & Upstream Sync Log (Chinese): [docs/eff-ex-maintenance-log.md](docs/eff-ex-maintenance-log.md)

## Core Extensions

### Control Panel, Localization & Upstream v2.0.48 Sync
- **Simplified / Traditional Chinese & English UI + Cross-Script Search**: Full Traditional Chinese support in the `Ins` panel (`简 → 繁 → EN` header cycle, saved in `eff_ui.ini`), plus automatic Simplified/Traditional Chinese cross-script matching across character, mod, animation, attachment, stage, and performance search boxes.
- **Panel Opacity & In-Scene Filter**: Adjustable main panel opacity slider (25%–100%) in Settings and a shared `In-Scene Only` live filter across all Studio tabs.
- **Game UI Layer Controls & Persistent UID Masking**: Hide individual game UI layers or all UI in `Ins > Game UI`, with a **Remember my choice** option under `Hide UID` saved to `eff_ui.ini` and applied automatically on startup.
- **Engine Force LOD0 Lock & Performance Monitor**: Synced upstream Force LOD0 (Characters & NPCs / All Scene), distant cloth/facial options, stutter attribution performance monitor, Mini Perf HUD, and `F11` native comparison.

### Material Studio, Rain/Snow Override & Body Water Streaks
- **Global & Per-Character Material Overrides**: Non-destructive in-place overrides for skin presets (Fair, Tan, Bronze, Blush, Oil Gloss), HSV/tint, smoothness/specular multipliers, outline toggles/colors, hair dye, custom shader properties, and local DDS replacement.
- **Global Rain/Snow & Body Water Streaks**: Built-in Light Rain / Heavy Rain / Heavy Snow presets, rain/wetness/snow sliders, and 3-tier Body Water Streaks (`Natural` / `Clear` / `Strong`) linked to the rain override toggle, synced with custom skin color overrides, and hardened against 1s operator-switch drops and toggle-off residue.
- **Outfit Dissolve Transition**: Built-in toggle for key-switched part dissolve sweeps.

### Luminous Womb Tattoos, Live Overlays & EFMI Bridge
- **Luminous Womb Tattoos & 3D Mesh Projection**: 11 built-in 4K tattoo presets plus custom images, 3D mesh projection with one-click belly auto-align, static/breathing/rainbow glow modes, and independent additive `HGRP/CharacterNPR_VFX` glow overlay shells (`render_queue = 2950`) that coexist with Body Water Streaks and semi-transparent clothing.
- **Independent Body / Face / Hair Overlays**: Separate toggles and transform controls for Milk, Graffiti, and Custom `.png`/`.dds` overlays, backed by a bounded 2 GiB async BC7 disk cache and instant streamed-mip compositing with async mip-0 upgrades.
- **EFMI Bridge Export (`EFF_Overlay_Bridge`)**: Standalone CPU export of `eff_hair_overlay.dds`, `eff_face_overlay.dds`, and `eff_body_overlay.dds` so EFMI character mods can display EFF overlays simultaneously (`F10` reload applies overlay updates).

### Body Sculpt, Expression Studio, Skinned Attachments & Physics Studio
- **Body Sculpt with Live Leg Grounding**: Live bone-tree scaling and axis adjustments with per-frame pose-aware leg fitting (`eiem_leg_fit.h`), keeping ankles planted without floating on flat ground, squats, walking, and stairs when adjusting leg length.
- **Expression Studio**: Combines `SkeletalMorph`, `BlendShape`, and `EmotionMap` for Blush / Gloom / Ahegao presets, Eye Roll / Mouth Open / Tongue Out sliders, 3D eye highlight control, eye tinting, and side-angle-stable Heart-Eye.
- **Skinned Accessory Mounting & Rest-Pose Auto-Align**: Cross-character skinned part mounting (`part:<pkg>/<PartId>`) with shape-key animation retention, dash-vanish visibility tracking, game/custom prefab bone attachments, and one-click Rest-Pose anatomical auto-alignment.
- **Global & Per-Character Physics Studio**: Breast, glute inertia, and walk-sway physics tuning with presets and unified global / per-character target selection.

## Controls & Installation

- **`Ins`**: Toggle the EFF control panel.
- **`F10`**: Reload `plugin/mods/` and overrides.
- **`F11`**: Suspend / restore all mods, overrides, and LOD locks (native comparison).

Close the game and launcher, then extract the release archive into the directory containing `Endfield.exe`:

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
EFMI_Mods/                 # Optional: only needed for EFMI bridge overlays
examples/                  # Reference templates; do NOT place into plugin/mods/
```

## Building

Requires Windows x64 MSVC (Visual Studio C++ Build Tools or portable MSVC) and Python 3:

```bat
build.bat
```

Artifacts are written to `bin\resource-directory-entry-format3\`.

## License

Licensed under **GNU Affero General Public License v3.0 (AGPL-3.0)** — see [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES).
