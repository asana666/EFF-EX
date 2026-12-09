> [!CAUTION]
> ### ⚠️ WARNING: This Mod may cause existing Mod corruption (unconfirmed)
> **Do NOT install if you do not know how to repair Mods or are unfamiliar with how to use EFF!**

# EFF-EX (EFF Custom)

[繁體中文](README.md) · A custom fork of [ssice-a/EFF](https://github.com/ssice-a/EFF) (GNU AGPL-3.0) for *Arknights: Endfield*, extending the framework with Tier 1 Material Studio, Tier 2 Body Sculpt / Expression Studio / Bone Attachments, Live Overlays, and EFMI Bridge export.

## Core Extensions

### Tier 1 (T1) — Material Studio
- **Global & Per-Character Overrides**: Non-destructive in-place material overrides globally or per character, cleanly restorable at any time.
- **Skin & Gloss Controls**: One-click presets (Fair, Tan, Bronze, Blush, Oil Gloss) plus live Skin Tint, Hue/Saturation/Brightness, Shadow Tint, `_Smoothness`, and `_Specular` multipliers.
- **Outline Overrides**: One-click outline disable, width multiplier, and custom outline color.
- **Hair & Custom Properties**: Independent Hair Dye (Hue/Saturation/Brightness/Tint), custom shader property overrides, and local DDS texture replacement.
- **Live Character Scanner**: Scene `Animator` scanner that filters out NPCs, props, UI widgets, and enemies, with localized character labels and a top-bar `Scan Chars` trigger.
- **`F11` Safe Restore Fix**: Prevents `RestoreProp` from writing `nullptr` to `_BaseMap` when original texture weak references expire (fixing white-face bugs on `F11`).

### Tier 2 (T2) — Body Sculpt, Expression Studio & Attachments
- **Body Sculpt**: Live bone tree scanning and per-bone scaling/axis adjustments, automatically reapplied after `ClothUpdate` so cloth simulation does not overwrite sculpts.
- **Expression Studio**: Combines `SkeletalMorph`, `BlendShape`, and `EmotionMap`:
  - **Presets**: Blush, Gloom, Ahegao, and `EmotionIndex` controls.
  - **Universal Sliders**: Eye Roll, Mouth Open, Tongue Out (aligned to lip opening), and 3D Eye Highlight control.
  - **Eye Color & Heart-Eye**: Eye tinting plus side-angle-stable Heart-Eye via runtime GPU `_BaseMap` compositing and `_EmissionMap`.
- **Global Bone Attachments**: Manual import of game/custom prefabs attached to skeleton bones, with collider neutralization and an in-UI attachment picker.

### Live Overlays & EFMI Bridge
- **Independent Body Overlay Layers**: Separate enable toggles and independent transform controls (opacity, scale, OX/OY offset, rotation, flip Y, tile repeat) for Built-in Milk, Built-in Graffiti, and Custom `.png`/`.dds` textures (with an in-UI UV alignment notice).
- **Face & Hair Overlays**: Real-time `_BaseMap` compositing for built-in and custom transparent overlays.
- **EFMI Bridge Export (`EFF_Overlay_Bridge`)**: Pure-CPU standalone export of `eff_hair_overlay.dds`, `eff_face_overlay.dds`, and `eff_body_overlay.dds`, decoupled from Unity texture lifetimes so EFMI character mods render EFF overlays simultaneously.

## Controls & Layout

- **`Ins`**: Toggle the EFF control panel.
- **`F10`**: Reload `plugin/mods/` and overrides.
- **`F11`**: Suspend / restore all mods and overrides.

Place build outputs next to `Endfield.exe`:

```text
d3dcompiler_47.dll
vulkan-1.dll
plugin/
  eff.dll
  eff.ini
  package-protocol.json
  mods/
```

## Building

Requires MSVC x64 (Visual Studio C++ Build Tools) and Python 3:

```bat
build.bat
```

Artifacts are written to `bin\resource-directory-entry-format3\`.

## License

Licensed under **GNU Affero General Public License v3.0 (AGPL-3.0)** — see [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES).
