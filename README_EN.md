# EFF Custom

[繁體中文](README.md) · A custom fork of [ssice-a/EFF](https://github.com/ssice-a/EFF) (GNU AGPL-3.0) for *Arknights: Endfield* with live material overrides, independent overlay layers, and EFMI bridge support.

## Fork Highlights

- **Live Overlay System (Body / Face / Hair)**
  - **Independent Body Layers**: Built-in Milk, Graffiti, and Custom `.png`/`.dds` overlays each have an independent toggle and independent transform parameters (opacity, scale, X/Y offset, rotation, flip Y, and tile repeat). *Note: Body UVs vary across characters and mods; manual tuning is required.*
  - **Face & Hair Overlays**: Real-time compositing onto `_BaseMap` for built-in and custom transparent textures.
- **EFMI Bridge Export (`EFF_Overlay_Bridge`)**
  - Decoupled CPU DDS export for `eff_hair_overlay.dds`, `eff_face_overlay.dds`, and `eff_body_overlay.dds`, allowing EFMI character mods to render EFF overlays simultaneously.
- **Skin, Outline & Face Studio**
  - Live skin tone, shadow tint, smoothness/specular multipliers, outline toggle/width/color overrides, Face Studio controls, and body/attachment tools.
- **Stability Fixes**
  - Fixed white-face restoration on `F11` caused by expired original texture weak references writing `nullptr` to `_BaseMap`.

## Controls & Layout

- **`Ins`**: Toggle the EFF control panel.
- **`F10`**: Reload mods in `plugin/mods/` and material overrides.
- **`F11`**: Suspend / restore all mods and material overrides.

Place the built files next to `Endfield.exe`:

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

Build artifacts are output to `bin\resource-directory-entry-format3\`.

## License

Licensed under **GNU Affero General Public License v3.0 (AGPL-3.0)** — see [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES).
