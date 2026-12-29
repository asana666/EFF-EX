#pragma once
#include "eiem_character_mods.h"
#include "eiem_efmi_bridge.h"
#include "eiem_control_render_rules.h"
#include "eiem_file_io.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

namespace EiemGlobalMaterials {

struct ShaderProp {
  enum Type { Color = 0, Vector = 1, Float = 2, Range = 3, Texture = 4, Int = 5 };
  std::string name;
  int type = Float;
  float rangeMin = 0.f;
  float rangeMax = 1.f;
  std::array<float, 4> sample{0.f, 0.f, 0.f, 1.f};
  bool hasSample = false;
};

struct ShaderInfo {
  std::string name;
  size_t rendererCount = 0;
  std::vector<ShaderProp> properties;
};

struct ShaderCatalog {
  uint64_t generation = 0;
  size_t totalRenderers = 0;
  bool reflectionAvailable = false;
  std::vector<ShaderInfo> shaders;
  std::vector<std::string> detectedCharacters;
};

struct CustomOverride {
  bool enabled = true;
  bool characterOnly = true;
  std::string shader = "HGRP/CharacterNPR_Skin";
  std::string property = "_BaseColor";
  std::string texturePath;
  EiemControlRenderRules::MaterialOverride::Kind kind = EiemControlRenderRules::MaterialOverride::Color;
  EiemControlRenderRules::MaterialOverride::Op op = EiemControlRenderRules::MaterialOverride::Multiply;
  std::array<float, 4> values{1.f, 1.f, 1.f, 1.f};
};

struct QuickStudio {
  // Skin
  bool skinEnabled = false;
  std::string skinShader = "HGRP/CharacterNPR_Skin";
  std::string skinColorProp;
  std::array<float, 3> skinTint{1.f, 1.f, 1.f};
  float skinHue = 0.f;
  float skinSat = 1.f;
  float skinVal = 1.f;

  bool skinShadowEnabled = false;
  std::string skinShadowProp;
  std::array<float, 3> skinShadowTint{1.f, 1.f, 1.f};

  bool skinGlossEnabled = false;
  std::string skinRoughProp;
  float skinRoughMul = 1.f;
  std::string skinSpecProp;
  float skinSpecMul = 1.f;

  // Body Overlay (_BaseMap live milk / graffiti / custom PNG/DDS — independent per-layer params)
  struct BodyOverlayLayer {
    bool enabled = false;
    float alpha = 1.0f;
    float scale = 1.0f;
    float offsetX = 0.0f;
    float offsetY = 0.0f;
    float rotate = 0.0f;
    bool flipY = false;
    bool tile = false;
    bool autoAligned = false;
    std::string bakedTex;
  };
  BodyOverlayLayer bodyMilk;
  int bodyMilkDensity = 1;
  BodyOverlayLayer bodyGraffiti;
  int bodyGraffitiStyle = 0; // 0=Simple, 1=Preset, 2=QOS
  BodyOverlayLayer bodyCustom;
  std::string bodyCustomTex;

  bool HasActiveBodyOverlay() const noexcept {
    return bodyMilk.enabled || bodyGraffiti.enabled || (bodyCustom.enabled && !bodyCustomTex.empty()) ||
           (glowEnabled && (glowPattern > 0 || !glowCustomTex.empty()));
  }

  // Native Glow Tattoo (_EmissionMap + _EMISSION keyword + HDR Bloom)
  struct GlowTattooSlot {
    float scale = 0.22f;
    float aspect = 1.0f;
    float offsetX = 0.0f;
    float offsetY = 0.0f;
    float rotate = 0.0f;
    bool flipY = false;
    bool useTint = false;
    std::array<float, 3> color{1.0f, 0.25f, 0.78f};
    float brightness = 5.5f;
    int animMode = 0; // 0=Smoothstep Breath, 1=Aurora HSV, 2=Steady
  };
  bool glowEnabled = false;
  bool glowEmit = true;
  int glowPattern = 1; // 1..11 built-in templates, 0=custom file
  std::string glowCustomTex;
  int glowAnimMode = 0; // 0=Smoothstep, 1=Aurora, 2=Steady
  float glowSpeed = 0.15f;
  float glowBrightness = 5.5f;
  float glowMinRatio = 0.08f;
  bool glowUseTint = false;
  std::array<float, 3> glowColor{1.0f, 0.25f, 0.78f};
  float glowScale = 0.22f;
  float glowAspect = 1.0f;
  float glowOffsetX = 0.0f;
  float glowOffsetY = 0.0f;
  float glowRotate = 0.0f;
  bool glowFlipY = false;
  bool glowNeonCore = true;
  bool glowAutoAligned = false;
  bool glowUse3D = true;
  std::string glow3DMap;
  std::map<int, GlowTattooSlot> glowPerPattern;

  void SaveCurrentGlowToSlot() {
    GlowTattooSlot sl;
    sl.scale = glowScale;
    sl.aspect = glowAspect;
    sl.offsetX = glowOffsetX;
    sl.offsetY = glowOffsetY;
    sl.rotate = glowRotate;
    sl.flipY = glowFlipY;
    sl.useTint = glowUseTint;
    sl.color = glowColor;
    sl.brightness = glowBrightness;
    sl.animMode = glowAnimMode;
    glowPerPattern[glowPattern] = sl;
  }

  void SwitchGlowPattern(int newPat) {
    if (newPat == glowPattern) return;
    SaveCurrentGlowToSlot();
    glowPattern = newPat;
    auto it = glowPerPattern.find(newPat);
    if (it != glowPerPattern.end()) {
      const auto& sl = it->second;
      glowScale = sl.scale;
      glowAspect = sl.aspect;
      glowOffsetX = sl.offsetX;
      glowOffsetY = sl.offsetY;
      glowRotate = sl.rotate;
      glowFlipY = sl.flipY;
      glowUseTint = sl.useTint;
      glowColor = sl.color;
      glowBrightness = sl.brightness;
      glowAnimMode = sl.animMode;
    }
  }

  void ApplyGlowTransformToAllSlots() {
    SaveCurrentGlowToSlot();
    const GlowTattooSlot cur = glowPerPattern[glowPattern];
    for (int pid = 0; pid <= 11; ++pid) {
      auto it = glowPerPattern.find(pid);
      GlowTattooSlot sl = (it != glowPerPattern.end()) ? it->second : cur;
      sl.scale = glowScale;
      sl.aspect = glowAspect;
      sl.offsetX = glowOffsetX;
      sl.offsetY = glowOffsetY;
      sl.rotate = glowRotate;
      sl.flipY = glowFlipY;
      glowPerPattern[pid] = sl;
    }
  }

  void ApplyGlowVisualToAllSlots() {
    SaveCurrentGlowToSlot();
    const GlowTattooSlot cur = glowPerPattern[glowPattern];
    for (int pid = 0; pid <= 11; ++pid) {
      auto it = glowPerPattern.find(pid);
      GlowTattooSlot sl = (it != glowPerPattern.end()) ? it->second : cur;
      sl.useTint = glowUseTint;
      sl.color = glowColor;
      sl.brightness = glowBrightness;
      sl.animMode = glowAnimMode;
      glowPerPattern[pid] = sl;
    }
  }

  // Outline
  bool outlineEnabled = false;
  std::string outlineShader = "HGRP/CharacterNPR*";
  bool outlineDisable = false;
  std::string outlineWidthProp;
  float outlineWidthMul = 1.f;
  bool outlineColorEnabled = false;
  std::string outlineColorProp;
  std::array<float, 3> outlineColor{0.1f, 0.1f, 0.1f};

  // Hair
  bool hairEnabled = false;
  std::string hairShader = "HGRP/CharacterNPR_Hair";
  std::string hairColorProp;
  float hairHue = 0.f;
  float hairSat = 1.f;
  float hairVal = 1.f;
  std::array<float, 3> hairTint{1.f, 1.f, 1.f};

  // Hair Overlay (_BaseMap live milk / custom PNG/DDS)
  bool hairOverlayEnabled = false;
  bool hairOverlayMilk = false;
  std::string hairOverlayTex;
  float hairOverlayAlpha = 1.0f;
  float hairOverlayScale = 1.0f;
  float hairOverlayOffsetX = 0.0f;
  float hairOverlayOffsetY = 0.0f;
  float hairOverlayRotate = 0.0f;
  bool hairOverlayFlipY = false;
  bool hairOverlayTile = true;

  // Eyes
  bool eyeEnabled = false;
  std::string eyeShader;
  std::string eyeColorProp;
  float eyeHue = 0.f;
  float eyeSat = 1.f;
  float eyeVal = 1.f;
  std::array<float, 3> eyeTint{1.f, 1.f, 1.f};
};

struct Profile {
  QuickStudio quick;
  std::vector<CustomOverride> custom;

  bool HasAnyActive() const {
    if (quick.skinEnabled || quick.skinShadowEnabled || quick.skinGlossEnabled || quick.bodyMilk.enabled || quick.bodyGraffiti.enabled || quick.bodyCustom.enabled || quick.glowEnabled ||
        quick.outlineEnabled || quick.hairEnabled || quick.hairOverlayEnabled || quick.eyeEnabled) {
      return true;
    }
    for (const auto& c : custom) {
      if (c.enabled && !c.shader.empty() && !c.property.empty()) return true;
    }
    return false;
  }
};

struct WeatherConfig {
  bool weatherOverride = false;   // $weather_override
  float rainIntensity = 1.0f;     // [0, 1] $rain_intensity
  float wetnessIntensity = 0.80f; // [0, 1] $wetness_intensity
  float snowIntensity = 0.0f;     // [0, 1] $snow_intensity
  bool bodyWaterStreaks = false;  // $body_water_streaks (requires weatherOverride && rainIntensity > 0)
  int bodyStreakLevel = 1;        // 0=natural, 1=clear(default), 2=strong ($body_streak_level)
  bool includeEnemies = false;    // $include_enemies
  bool dissolveEnabled = true;    // $dissolve_enabled

  bool operator==(const WeatherConfig& o) const {
    return weatherOverride == o.weatherOverride &&
           std::fabs(rainIntensity - o.rainIntensity) < 1e-4f &&
           std::fabs(wetnessIntensity - o.wetnessIntensity) < 1e-4f &&
           std::fabs(snowIntensity - o.snowIntensity) < 1e-4f &&
           bodyWaterStreaks == o.bodyWaterStreaks &&
           bodyStreakLevel == o.bodyStreakLevel &&
           includeEnemies == o.includeEnemies &&
           dissolveEnabled == o.dissolveEnabled;
  }
  bool operator!=(const WeatherConfig& o) const { return !(*this == o); }
};

struct Config {
  bool masterEnabled = true;
  Profile global;
  std::map<std::string, Profile> perChar;
  WeatherConfig weather;
};

inline std::string LowerAscii(std::string s) {
  for (auto& c : s) {
    if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
  }
  return s;
}

// Extract lowercase character code (e.g. "endminf", "yvonne", "chen") from any prefab path,
// GameObject name, or Material name containing "chr_<digits>_<code>...".
inline std::string ExtractCharacterCode(const std::string& text) {
  const auto low = LowerAscii(text);
  size_t pos = 0;
  while ((pos = low.find("chr_", pos)) != std::string::npos) {
    const size_t digits = pos + 4;
    size_t sep = digits;
    while (sep < low.size() && low[sep] >= '0' && low[sep] <= '9') ++sep;
    if (sep > digits && sep < low.size() && low[sep] == '_') {
      const size_t codeStart = sep + 1;
      size_t codeEnd = codeStart;
      while (codeEnd < low.size() &&
             ((low[codeEnd] >= 'a' && low[codeEnd] <= 'z') || (low[codeEnd] >= '0' && low[codeEnd] <= '9'))) {
        ++codeEnd;
      }
      if (codeEnd > codeStart) {
        auto code = low.substr(codeStart, codeEnd - codeStart);
        if (code.rfind("wpn", 0) != 0) return code;
      }
    }
    pos += 4;
  }
  return {};
}

// Fallback stem extractor for any character prefab/GameObject ending with _postmodel / _uimodel
// even if it does not follow the chr_<digits>_<code> naming convention.
inline std::string ExtractModelStemCode(const std::string& text) {
  if (auto ch = ExtractCharacterCode(text); !ch.empty()) return ch;
  auto low = LowerAscii(text);
  if (auto slash = low.find_last_of("/\\"); slash != std::string::npos) low = low.substr(slash + 1);
  for (const char* tag : {"_postmodel", "_uimodel"}) {
    if (auto p = low.find(tag); p != std::string::npos && p > 0) {
      auto stem = low.substr(0, p);
      if (auto u = stem.rfind('_'); u != std::string::npos && u + 1 < stem.size()) stem = stem.substr(u + 1);
      bool ok = !stem.empty() && stem.rfind("wpn", 0) != 0;
      for (char c : stem) {
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))) { ok = false; break; }
      }
      if (ok) return stem;
    }
  }
  return {};
}

inline const char* KnownCharacterZhName(const std::string& code) {
  if (const char* name = EiemCharacterMods::KnownOperatorName(code, false)) return name;
  if (code == "xaihi") return EiemCharacterMods::KnownOperatorName("seraph", false);
  if (code == "ember") return EiemCharacterMods::KnownOperatorName("azrila", false);
  return nullptr;
}

inline std::string FormatCharacterLabel(const std::string& code, bool zh) {
  if (code.empty()) return {};
  if (zh) {
    if (const char* name = KnownCharacterZhName(code)) {
      return std::string(name) + " (" + code + ")";
    }
  }
  return code;
}

inline bool ShaderMatchesPattern(const std::string& pattern, const std::string& shaderName) {
  if (pattern.empty() || pattern == "*") return true;
  if (pattern.back() == '*') {
    return shaderName.rfind(pattern.substr(0, pattern.size() - 1), 0) == 0;
  }
  return pattern == shaderName;
}

inline const ShaderInfo* FindShaderInCatalog(const ShaderCatalog* catalog, const std::string& pattern) {
  if (!catalog) return nullptr;
  for (const auto& s : catalog->shaders) {
    if (s.name == pattern) return &s;
  }
  for (const auto& s : catalog->shaders) {
    if (ShaderMatchesPattern(pattern, s.name)) return &s;
  }
  return nullptr;
}

inline std::string DetectEyeShader(const ShaderCatalog* catalog) {
  if (!catalog) return "HGRP/CharacterNPR_Eye";
  for (const auto& s : catalog->shaders) {
    const auto lower = LowerAscii(s.name);
    if (lower.find("eye") != std::string::npos || lower.find("iris") != std::string::npos) {
      return s.name;
    }
  }
  return "HGRP/CharacterNPR_Eye";
}

inline std::string PickProperty(const ShaderInfo* shader, const std::string& explicitProp,
                                const std::vector<const char*>& exactCandidates,
                                const std::vector<const char*>& substrCandidates,
                                bool wantColor, const char* fallback) {
  if (!explicitProp.empty()) return explicitProp;
  if (shader && !shader->properties.empty()) {
    const auto matchesKind = [&](const ShaderProp& p) {
      if (wantColor) return p.type == ShaderProp::Color || p.type == ShaderProp::Vector;
      return p.type == ShaderProp::Float || p.type == ShaderProp::Range;
    };
    for (const char* cand : exactCandidates) {
      for (const auto& p : shader->properties) {
        if (matchesKind(p) && p.name == cand) return p.name;
      }
    }
    for (const char* sub : substrCandidates) {
      const auto subLower = LowerAscii(sub);
      for (const auto& p : shader->properties) {
        if (matchesKind(p) && LowerAscii(p.name).find(subLower) != std::string::npos) {
          return p.name;
        }
      }
    }
  }
  return fallback;
}

inline bool Nearly(float a, float b) { return std::fabs(a - b) < 1e-4f; }

inline void CompileProfile(const Profile& prof, const std::string& character,
                           const ShaderCatalog* catalog,
                           std::vector<EiemControlRenderRules::MaterialOverride>& out) {
  using MO = EiemControlRenderRules::MaterialOverride;
  const auto& q = prof.quick;
  const auto pushHsvAndTint = [&](const std::string& shader, const std::string& prop,
                                  float hue, float sat, float val,
                                  const std::array<float, 3>& tint) {
    if (shader.empty() || prop.empty()) return;
    if (!Nearly(hue, 0.f) || !Nearly(sat, 1.f) || !Nearly(val, 1.f)) {
      MO r;
      r.shader = shader;
      r.property = prop;
      r.character = character;
      r.kind = MO::Color;
      r.op = MO::HsvShift;
      r.values = {hue, sat, val, 1.f};
      r.characterOnly = true;
      out.push_back(std::move(r));
    }
    if (!Nearly(tint[0], 1.f) || !Nearly(tint[1], 1.f) || !Nearly(tint[2], 1.f)) {
      MO r;
      r.shader = shader;
      r.property = prop;
      r.character = character;
      r.kind = MO::Color;
      r.op = MO::Multiply;
      r.values = {tint[0], tint[1], tint[2], 1.f};
      r.characterOnly = true;
      out.push_back(std::move(r));
    }
  };

  // 1. Skin
  const auto* skinInfo = FindShaderInCatalog(catalog, q.skinShader);
  if (q.skinEnabled) {
    const auto prop = PickProperty(
        skinInfo, q.skinColorProp,
        {"_BaseColor", "_MainColor", "_Color", "_SkinColor", "_AlbedoColor"},
        {"basecolor", "maincolor", "skincolor"}, true, "_BaseColor");
    pushHsvAndTint(q.skinShader, prop, q.skinHue, q.skinSat, q.skinVal, q.skinTint);
  }
  if (q.skinShadowEnabled) {
    const auto prop = PickProperty(
        skinInfo, q.skinShadowProp,
        {"_SDFRimColor", "_ShadowColor", "_FirstShadowColor", "_ShadowTint", "_DarkColor", "_SSSColor"},
        {"sdfrimcolor", "shadowcolor", "shadowtint", "ssscolor", "darkcolor"}, true, "_SDFRimColor");
    if (!Nearly(q.skinShadowTint[0], 1.f) || !Nearly(q.skinShadowTint[1], 1.f) || !Nearly(q.skinShadowTint[2], 1.f)) {
      MO r;
      r.shader = q.skinShader;
      r.property = prop;
      r.character = character;
      r.kind = MO::Color;
      r.op = MO::Multiply;
      r.values = {q.skinShadowTint[0], q.skinShadowTint[1], q.skinShadowTint[2], 1.f};
      r.characterOnly = true;
      out.push_back(std::move(r));
    }
  }
  if (q.skinGlossEnabled) {
    const auto smoothProp = PickProperty(
        skinInfo, q.skinRoughProp,
        {"_Smoothness", "_SmoothnessScale", "_RoughnessScale", "_Roughness", "_Glossiness"},
        {"smoothness", "roughness", "gloss"}, false, "_Smoothness");
    if (!Nearly(q.skinRoughMul, 1.f) && !smoothProp.empty()) {
      MO r;
      r.shader = q.skinShader;
      r.property = smoothProp;
      r.character = character;
      r.kind = MO::Float;
      r.op = MO::Multiply;
      r.values = {q.skinRoughMul, 0.f, 0.f, 0.f};
      r.characterOnly = true;
      out.push_back(std::move(r));
    }
    const auto specProp = PickProperty(
        skinInfo, q.skinSpecProp,
        {"_Specular", "_SpecularIntensity", "_SpecIntensity", "_SpecularScale", "_HighLightIntensity"},
        {"specular", "specintensity", "highlight"}, false, "_Specular");
    if (!Nearly(q.skinSpecMul, 1.f) && !specProp.empty()) {
      MO r;
      r.shader = q.skinShader;
      r.property = specProp;
      r.character = character;
      r.kind = MO::Float;
      r.op = MO::Multiply;
      r.values = {q.skinSpecMul, 0.f, 0.f, 0.f};
      r.characterOnly = true;
      out.push_back(std::move(r));
    }
  }

  // 2. Outline
  const auto* outlineInfo = FindShaderInCatalog(catalog, q.outlineShader);
  if (q.outlineEnabled) {
    if (q.outlineDisable) {
      MO dis;
      dis.shader = q.outlineShader;
      dis.property = "_EnableOutline";
      dis.character = character;
      dis.kind = MO::Float;
      dis.op = MO::Set;
      dis.values = {0.f, 0.f, 0.f, 0.f};
      dis.characterOnly = true;
      out.push_back(std::move(dis));
    }
    const auto widthProp = PickProperty(
        outlineInfo, q.outlineWidthProp,
        {"_OutlineWidth", "_OutLineWidth", "_OutlineScale", "_LineWidth", "_OutlineThickness"},
        {"outlinewidth", "outlinescale", "linewidth"}, false, "_OutlineWidth");
    if (!widthProp.empty() && (q.outlineDisable || !Nearly(q.outlineWidthMul, 1.f))) {
      MO r;
      r.shader = q.outlineShader;
      r.property = widthProp;
      r.character = character;
      r.kind = MO::Float;
      if (q.outlineDisable) {
        r.op = MO::Set;
        r.values = {0.f, 0.f, 0.f, 0.f};
      } else {
        r.op = MO::Add;
        r.values = {(q.outlineWidthMul - 1.f), 0.f, 0.f, 0.f};
      }
      r.characterOnly = true;
      out.push_back(std::move(r));
    }
    if (q.outlineColorEnabled) {
      MO enTint;
      enTint.shader = q.outlineShader;
      enTint.property = "_OutlineTintEnable";
      enTint.character = character;
      enTint.kind = MO::Float;
      enTint.op = MO::Set;
      enTint.values = {1.f, 0.f, 0.f, 0.f};
      enTint.characterOnly = true;
      out.push_back(std::move(enTint));

      const auto colProp = PickProperty(
          outlineInfo, q.outlineColorProp,
          {"_OutlineTintColor", "_OutlineColor", "_OutLineColor", "_LineColor"},
          {"outlinetintcolor", "outlinecolor", "linecolor"}, true, "_OutlineTintColor");
      if (!colProp.empty()) {
        MO r;
        r.shader = q.outlineShader;
        r.property = colProp;
        r.character = character;
        r.kind = MO::Color;
        r.op = MO::Set;
        r.values = {q.outlineColor[0], q.outlineColor[1], q.outlineColor[2], 1.f};
        r.characterOnly = true;
        out.push_back(std::move(r));
      }
    }
  }

  if (q.HasActiveBodyOverlay()) {
    MO r;
    r.shader = q.skinShader.empty() ? "HGRP/CharacterNPR_Skin" : q.skinShader;
    r.property = "_BaseMap";
    r.character = character;
    r.characterOnly = true;
    r.kind = MO::Texture;
    std::ostringstream os;
    os.imbue(std::locale::classic());
    os << std::fixed << std::setprecision(3) << "procedural:body_basemap?v=2";
    auto appendLayer = [&](const char* pfx, const QuickStudio::BodyOverlayLayer& ly) {
      os << "&" << pfx << "_a=" << std::clamp(ly.alpha, 0.05f, 1.5f)
         << "&" << pfx << "_s=" << std::clamp(ly.scale, 0.05f, 2.0f)
         << "&" << pfx << "_ox=" << std::clamp(ly.offsetX, -0.50f, 0.50f)
         << "&" << pfx << "_oy=" << std::clamp(ly.offsetY, -0.50f, 0.50f)
         << "&" << pfx << "_r=" << std::clamp(ly.rotate, -180.f, 180.f)
         << "&" << pfx << "_f=" << (ly.flipY ? 1 : 0)
         << "&" << pfx << "_t=" << (ly.tile ? 1 : 0);
    };
    if (q.bodyGraffiti.enabled) {
      os << "&bgraf=1&bg_sty=" << std::clamp(q.bodyGraffitiStyle, 0, 2);
      appendLayer("bg", q.bodyGraffiti);
      if (!q.bodyGraffiti.bakedTex.empty()) os << "&bg_tex=" << q.bodyGraffiti.bakedTex;
    }
    if (q.bodyMilk.enabled) {
      os << "&bmilk=1&bm_den=" << std::clamp(q.bodyMilkDensity, 0, 2);
      appendLayer("bm", q.bodyMilk);
      if (!q.bodyMilk.bakedTex.empty()) os << "&bm_tex=" << q.bodyMilk.bakedTex;
    }
    if (q.bodyCustom.enabled && !q.bodyCustomTex.empty()) {
      os << "&bcust=1";
      appendLayer("bc", q.bodyCustom);
      os << "&tex=" << q.bodyCustomTex;
      if (!q.bodyCustom.bakedTex.empty()) os << "&bc_tex=" << q.bodyCustom.bakedTex;
    }
    if (q.glowEnabled && (q.glowPattern > 0 || !q.glowCustomTex.empty())) {
      os << "&btat=1&bt_em=" << (q.glowEmit ? 1 : 0)
         << "&bt_pat=" << std::clamp(q.glowPattern, 0, 11)
         << "&bt_s=" << std::clamp(q.glowScale, 0.03f, 2.5f)
         << "&bt_asp=" << std::clamp(q.glowAspect, 0.35f, 2.5f)
         << "&bt_ox=" << std::clamp(q.glowOffsetX, -0.50f, 0.50f)
         << "&bt_oy=" << std::clamp(q.glowOffsetY, -0.50f, 0.50f)
         << "&bt_r=" << std::clamp(q.glowRotate, -180.f, 180.f)
         << "&bt_f=" << (q.glowFlipY ? 1 : 0)
         << "&bt_ut=" << (q.glowUseTint ? 1 : 0)
         << "&bt_cr=" << std::clamp(q.glowColor[0], 0.f, 1.f)
         << "&bt_cg=" << std::clamp(q.glowColor[1], 0.f, 1.f)
         << "&bt_cb=" << std::clamp(q.glowColor[2], 0.f, 1.f);
      if (q.glowUse3D && !q.glow3DMap.empty()) {
        os << "&bt_3d=" << q.glow3DMap;
      }
      if (q.glowPattern == 0 && !q.glowCustomTex.empty()) {
        os << "&bttex=" << q.glowCustomTex;
      }
    }
    r.texturePath = os.str();
    out.push_back(std::move(r));

    const bool customIsMilk = (q.bodyCustom.enabled && !q.bodyCustomTex.empty() &&
                               LowerAscii(q.bodyCustomTex).find("milk") != std::string::npos);
    if (q.bodyMilk.enabled || customIsMilk) {
      MO wm;
      wm.shader = q.skinShader.empty() ? "HGRP/CharacterNPR_Skin" : q.skinShader;
      wm.property = "_MetallicGlossMap";
      wm.character = character;
      wm.characterOnly = true;
      wm.excludeFace = true;
      wm.kind = MO::Texture;
      std::ostringstream wos;
      wos.imbue(std::locale::classic());
      wos << std::fixed << std::setprecision(3) << "procedural:body_wetmap?v=1";
      auto appendWetLayer = [&](const char* pfx, const QuickStudio::BodyOverlayLayer& ly) {
        wos << "&" << pfx << "_a=" << std::clamp(ly.alpha, 0.05f, 1.5f)
            << "&" << pfx << "_s=" << std::clamp(ly.scale, 0.05f, 2.0f)
            << "&" << pfx << "_ox=" << std::clamp(ly.offsetX, -0.50f, 0.50f)
            << "&" << pfx << "_oy=" << std::clamp(ly.offsetY, -0.50f, 0.50f)
            << "&" << pfx << "_r=" << std::clamp(ly.rotate, -180.f, 180.f)
            << "&" << pfx << "_f=" << (ly.flipY ? 1 : 0)
            << "&" << pfx << "_t=" << (ly.tile ? 1 : 0);
      };
      if (q.bodyMilk.enabled) {
        wos << "&bmilk=1&bm_den=" << std::clamp(q.bodyMilkDensity, 0, 2);
        appendWetLayer("bm", q.bodyMilk);
        if (!q.bodyMilk.bakedTex.empty()) wos << "&bm_tex=" << q.bodyMilk.bakedTex;
      }
      if (customIsMilk) {
        wos << "&bcust=1";
        appendWetLayer("bc", q.bodyCustom);
        wos << "&tex=" << q.bodyCustomTex;
        if (!q.bodyCustom.bakedTex.empty()) wos << "&bc_tex=" << q.bodyCustom.bakedTex;
      }
      wm.texturePath = wos.str();
      out.push_back(std::move(wm));
    }
  }

  if (q.glowEnabled && q.glowEmit && (q.glowPattern > 0 || !q.glowCustomTex.empty())) {
    const std::string sh = q.skinShader.empty() ? "HGRP/CharacterNPR_Skin" : q.skinShader;
    auto pushGlow = [&](const std::string& prop, MO::Kind kind, std::array<float, 4> val, const std::string& tex = {}) {
      MO r;
      r.shader = sh;
      r.property = prop;
      r.character = character;
      r.characterOnly = true;
      r.excludeFace = true;
      r.kind = kind;
      r.op = MO::Set;
      r.values = val;
      r.texturePath = tex;
      out.push_back(std::move(r));
    };
    std::ostringstream gs;
    gs.imbue(std::locale::classic());
    gs << std::fixed << std::setprecision(4)
       << "procedural:glow_tattoo?pat=" << std::clamp(q.glowPattern, 0, 11)
       << "&s=" << std::clamp(q.glowScale, 0.03f, 2.5f)
       << "&asp=" << std::clamp(q.glowAspect, 0.35f, 2.5f)
       << "&ox=" << std::clamp(q.glowOffsetX, -0.50f, 0.50f)
       << "&oy=" << std::clamp(q.glowOffsetY, -0.50f, 0.50f)
       << "&r=" << std::clamp(q.glowRotate, -180.f, 180.f)
       << "&f=" << (q.glowFlipY ? 1 : 0)
       << "&nc=" << (q.glowNeonCore ? 1 : 0);
    if (q.glowUse3D && !q.glow3DMap.empty()) {
      gs << "&m3d=" << q.glow3DMap;
    }
    if (q.glowPattern == 0 && !q.glowCustomTex.empty()) {
      gs << "&tex=" << q.glowCustomTex;
    }
    const float br = std::clamp(q.glowBrightness, 0.2f, 12.0f);
    const std::array<float, 4> col = q.glowUseTint
        ? std::array<float, 4>{q.glowColor[0], q.glowColor[1], q.glowColor[2], 1.f}
        : std::array<float, 4>{1.f, 1.f, 1.f, 1.f};
    pushGlow("_UseEmission", MO::Float, {1.f, 0.f, 0.f, 0.f});
    pushGlow("_EMISSION", MO::Keyword, {1.f, 0.f, 0.f, 0.f});
    pushGlow("_USE_EMISSION", MO::Keyword, {1.f, 0.f, 0.f, 0.f});
    pushGlow("_EMISSION_ON", MO::Keyword, {1.f, 0.f, 0.f, 0.f});
    pushGlow("_USEEMISSION_ON", MO::Keyword, {1.f, 0.f, 0.f, 0.f});
    pushGlow("_EnableCharacterVFX", MO::Float, {0.f, 0.f, 0.f, 0.f});
    pushGlow("_EmissionAlphaBrightBreath", MO::Float, {0.f, 0.f, 0.f, 0.f});
    pushGlow("_EmissionMapUVSpeed", MO::Vector, {0.f, 0.f, 0.f, 0.f});
    pushGlow("_EmissionColor", MO::Color, col);
    pushGlow("_EmissionBrightness", MO::Float, {br, 0.f, 0.f, 0.f});
    pushGlow("_EmissionMap", MO::Texture, {0.f, 0.f, 0.f, 0.f}, gs.str());
  }

  // 3. Hair
  const auto* hairInfo = FindShaderInCatalog(catalog, q.hairShader);
  if (q.hairEnabled) {
    const auto prop = PickProperty(
        hairInfo, q.hairColorProp,
        {"_BaseColor", "_MainColor", "_Color", "_HairColor"},
        {"basecolor", "maincolor", "haircolor"}, true, "_BaseColor");
    pushHsvAndTint(q.hairShader, prop, q.hairHue, q.hairSat, q.hairVal, q.hairTint);
  }
  if (q.hairOverlayEnabled && (q.hairOverlayMilk || !q.hairOverlayTex.empty())) {
    MO r;
    r.shader = q.hairShader.empty() ? "HGRP/CharacterNPR_Hair" : q.hairShader;
    r.property = "_BaseMap";
    r.character = character;
    r.characterOnly = true;
    r.kind = MO::Texture;
    std::ostringstream os;
    os.imbue(std::locale::classic());
    os << std::fixed << std::setprecision(3)
       << "procedural:hair_basemap?size=" << std::clamp(q.hairOverlayScale, 0.05f, 2.0f)
       << "&alpha=" << std::clamp(q.hairOverlayAlpha, 0.05f, 1.5f)
       << "&flip=" << (q.hairOverlayFlipY ? 1 : 0)
       << "&ox=" << std::clamp(q.hairOverlayOffsetX, -0.50f, 0.50f)
       << "&oy=" << std::clamp(q.hairOverlayOffsetY, -0.50f, 0.50f)
       << "&rot=" << std::clamp(q.hairOverlayRotate, -180.f, 180.f)
       << "&tile=" << (q.hairOverlayTile ? 1 : 0)
       << "&hmilk=" << (q.hairOverlayMilk ? 1 : 0);
    if (!q.hairOverlayTex.empty()) {
      os << "&tex=" << q.hairOverlayTex;
    }
    r.texturePath = os.str();
    out.push_back(std::move(r));
  }

  // 4. Eyes (moved to Face Studio tab to unify Eye Color / Highlight / Heart-Eye)

  // 5. Custom inspector overrides
  for (const auto& c : prof.custom) {
    if (!c.enabled || c.shader.empty() || c.property.empty()) continue;
    MO r;
    r.shader = c.shader;
    r.property = c.property;
    r.texturePath = c.texturePath;
    r.character = character;
    r.kind = c.kind;
    r.op = c.op;
    r.values = c.values;
    r.characterOnly = c.characterOnly;
    out.push_back(std::move(r));
  }
}

inline std::vector<EiemControlRenderRules::MaterialOverride> CompileOverrides(
    const Config& cfg, const ShaderCatalog* catalog) {
  std::vector<EiemControlRenderRules::MaterialOverride> out;
  if (!cfg.masterEnabled) return out;
  CompileProfile(cfg.global, "", catalog, out);
  for (const auto& [charId, prof] : cfg.perChar) {
    if (charId.empty()) continue;
    CompileProfile(prof, charId, catalog, out);
  }
  return out;
}

inline std::string ExportIniRules(const Config& cfg, const ShaderCatalog* catalog) {
  using MO = EiemControlRenderRules::MaterialOverride;
  const auto rules = CompileOverrides(cfg, catalog);
  std::ostringstream ss;
  ss << std::fixed << std::setprecision(4);
  ss << "; Generated by EFF Tier 1 Material Studio\n";
  ss << "; Paste into a type=logic mod.ini (e.g. EFF-Functions/mod.ini)\n\n";
  size_t idx = 0;
  for (const auto& r : rules) {
    ss << "[RuleGlobalMat_" << (++idx) << "]\n";
    ss << "scope=global\n";
    ss << "target=" << (r.characterOnly ? "game.character.material_slots" : "game.material_slots") << "\n";
    ss << "shaders=" << r.shader << "\n";
    if (!r.character.empty()) ss << "character=" << r.character << "\n";
    const char* opStr = r.op == MO::Multiply ? "*=" : r.op == MO::Add ? "+=" : "=";
    if (r.kind == MO::Float) {
      ss << "do=target.float." << r.property << " " << opStr << " " << r.values[0] << "\n\n";
    } else if (r.kind == MO::Color && r.op == MO::HsvShift) {
      ss << "do=target.color." << r.property << ".hsv = "
         << r.values[0] << ", " << r.values[1] << ", " << r.values[2] << ", " << r.values[3] << "\n\n";
    } else if (r.kind == MO::Color) {
      ss << "do=target.color." << r.property << " " << opStr << " "
         << r.values[0] << ", " << r.values[1] << ", " << r.values[2] << ", " << r.values[3] << "\n\n";
    } else if (r.kind == MO::Vector) {
      ss << "do=target.vector." << r.property << " " << opStr << " "
         << r.values[0] << ", " << r.values[1] << ", " << r.values[2] << ", " << r.values[3] << "\n\n";
    } else if (r.kind == MO::Texture) {
      ss << "do=target.texture." << r.property << " = " << r.texturePath << "\n\n";
    }
  }
  return ss.str();
}

inline std::string TrimLine(std::string s) {
  auto a = s.find_first_not_of(" \t\r\n");
  return a == s.npos ? std::string{} : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

inline bool ParseBool(const std::string& v, bool fallback) {
  if (v == "1" || v == "true") return true;
  if (v == "0" || v == "false") return false;
  return fallback;
}

inline float ParseFloat(const std::string& v, float fallback) {
  try {
    float r = std::stof(v);
    return std::isfinite(r) ? r : fallback;
  } catch (...) {
    return fallback;
  }
}

inline std::array<float, 3> ParseVec3(const std::string& v, std::array<float, 3> fallback) {
  std::array<float, 3> out = fallback;
  std::istringstream ss(v);
  std::string item;
  for (size_t i = 0; i < 3 && std::getline(ss, item, ','); ++i) {
    out[i] = ParseFloat(TrimLine(item), fallback[i]);
  }
  return out;
}

inline std::array<float, 4> ParseVec4(const std::string& v, std::array<float, 4> fallback) {
  std::array<float, 4> out = fallback;
  std::istringstream ss(v);
  std::string item;
  for (size_t i = 0; i < 4 && std::getline(ss, item, ','); ++i) {
    out[i] = ParseFloat(TrimLine(item), fallback[i]);
  }
  return out;
}

inline void ParseProfileField(Profile& prof, const std::string& sub, CustomOverride* curCustom,
                              const std::string& key, const std::string& val) {
  auto& q = prof.quick;
  if (sub == "Skin") {
    if (key == "enabled") q.skinEnabled = ParseBool(val, q.skinEnabled);
    else if (key == "shader") q.skinShader = val;
    else if (key == "color_prop") q.skinColorProp = val;
    else if (key == "tint") q.skinTint = ParseVec3(val, q.skinTint);
    else if (key == "hue") q.skinHue = ParseFloat(val, q.skinHue);
    else if (key == "sat") q.skinSat = ParseFloat(val, q.skinSat);
    else if (key == "val") q.skinVal = ParseFloat(val, q.skinVal);
    else if (key == "shadow_enabled") q.skinShadowEnabled = ParseBool(val, q.skinShadowEnabled);
    else if (key == "shadow_prop") q.skinShadowProp = val;
    else if (key == "shadow_tint") q.skinShadowTint = ParseVec3(val, q.skinShadowTint);
    else if (key == "gloss_enabled") q.skinGlossEnabled = ParseBool(val, q.skinGlossEnabled);
    else if (key == "rough_prop") q.skinRoughProp = val;
    else if (key == "rough_mul") q.skinRoughMul = ParseFloat(val, q.skinRoughMul);
    else if (key == "spec_prop") q.skinSpecProp = val;
    else if (key == "spec_mul") q.skinSpecMul = ParseFloat(val, q.skinSpecMul);
    else if (key == "body_milk_enabled") q.bodyMilk.enabled = ParseBool(val, q.bodyMilk.enabled);
    else if (key == "body_milk_alpha") q.bodyMilk.alpha = std::clamp(ParseFloat(val, q.bodyMilk.alpha), 0.05f, 1.5f);
    else if (key == "body_milk_scale") q.bodyMilk.scale = std::clamp(ParseFloat(val, q.bodyMilk.scale), 0.05f, 2.0f);
    else if (key == "body_milk_ox") q.bodyMilk.offsetX = std::clamp(ParseFloat(val, q.bodyMilk.offsetX), -0.50f, 0.50f);
    else if (key == "body_milk_oy") q.bodyMilk.offsetY = std::clamp(ParseFloat(val, q.bodyMilk.offsetY), -0.50f, 0.50f);
    else if (key == "body_milk_rot") q.bodyMilk.rotate = std::clamp(ParseFloat(val, q.bodyMilk.rotate), -180.f, 180.f);
    else if (key == "body_milk_flip") q.bodyMilk.flipY = ParseBool(val, q.bodyMilk.flipY);
    else if (key == "body_milk_tile") q.bodyMilk.tile = ParseBool(val, q.bodyMilk.tile);
    else if (key == "body_milk_auto_aligned") q.bodyMilk.autoAligned = ParseBool(val, q.bodyMilk.autoAligned);
    else if (key == "body_milk_density") q.bodyMilkDensity = std::clamp(int(ParseFloat(val, float(q.bodyMilkDensity)) + 0.5f), 0, 2);
    else if (key == "body_graf_enabled") q.bodyGraffiti.enabled = ParseBool(val, q.bodyGraffiti.enabled);
    else if (key == "body_graf_alpha") q.bodyGraffiti.alpha = std::clamp(ParseFloat(val, q.bodyGraffiti.alpha), 0.05f, 1.5f);
    else if (key == "body_graf_scale") q.bodyGraffiti.scale = std::clamp(ParseFloat(val, q.bodyGraffiti.scale), 0.05f, 2.0f);
    else if (key == "body_graf_ox") q.bodyGraffiti.offsetX = std::clamp(ParseFloat(val, q.bodyGraffiti.offsetX), -0.50f, 0.50f);
    else if (key == "body_graf_oy") q.bodyGraffiti.offsetY = std::clamp(ParseFloat(val, q.bodyGraffiti.offsetY), -0.50f, 0.50f);
    else if (key == "body_graf_rot") q.bodyGraffiti.rotate = std::clamp(ParseFloat(val, q.bodyGraffiti.rotate), -180.f, 180.f);
    else if (key == "body_graf_flip") q.bodyGraffiti.flipY = ParseBool(val, q.bodyGraffiti.flipY);
    else if (key == "body_graf_tile") q.bodyGraffiti.tile = ParseBool(val, q.bodyGraffiti.tile);
    else if (key == "body_graf_auto_aligned") q.bodyGraffiti.autoAligned = ParseBool(val, q.bodyGraffiti.autoAligned);
    else if (key == "body_graf_baked") q.bodyGraffiti.bakedTex = val;
    else if (key == "body_graf_style") q.bodyGraffitiStyle = std::clamp(int(ParseFloat(val, float(q.bodyGraffitiStyle)) + 0.5f), 0, 2);
    else if (key == "body_milk_baked") q.bodyMilk.bakedTex = val;
    else if (key == "body_custom_baked") q.bodyCustom.bakedTex = val;
    else if (key == "body_custom_enabled") q.bodyCustom.enabled = ParseBool(val, q.bodyCustom.enabled);
    else if (key == "body_custom_auto_aligned") q.bodyCustom.autoAligned = ParseBool(val, q.bodyCustom.autoAligned);
    else if (key == "body_custom_tex" || key == "body_overlay_tex") q.bodyCustomTex = val;
    else if (key == "glow_enabled") q.glowEnabled = ParseBool(val, q.glowEnabled);
      else if (key == "glow_emit") q.glowEmit = ParseBool(val, q.glowEmit);
    else if (key == "glow_pattern") q.glowPattern = std::clamp(int(std::lround(ParseFloat(val, float(q.glowPattern)))), 0, 11);
    else if (key == "glow_custom_tex") q.glowCustomTex = val;
    else if (key == "glow_anim_mode") q.glowAnimMode = std::clamp(int(std::lround(ParseFloat(val, float(q.glowAnimMode)))), 0, 2);
    else if (key == "glow_speed") q.glowSpeed = ParseFloat(val, q.glowSpeed);
    else if (key == "glow_brightness") q.glowBrightness = ParseFloat(val, q.glowBrightness);
    else if (key == "glow_min_ratio") q.glowMinRatio = ParseFloat(val, q.glowMinRatio);
    else if (key == "glow_use_tint") q.glowUseTint = ParseBool(val, q.glowUseTint);
    else if (key == "glow_color") q.glowColor = ParseVec3(val, q.glowColor);
    else if (key == "glow_scale") q.glowScale = ParseFloat(val, q.glowScale);
    else if (key == "glow_aspect") q.glowAspect = ParseFloat(val, q.glowAspect);
    else if (key == "glow_ox") q.glowOffsetX = ParseFloat(val, q.glowOffsetX);
    else if (key == "glow_oy") q.glowOffsetY = ParseFloat(val, q.glowOffsetY);
    else if (key == "glow_rot") q.glowRotate = ParseFloat(val, q.glowRotate);
    else if (key == "glow_flip") q.glowFlipY = ParseBool(val, q.glowFlipY);
    else if (key == "glow_neon_core") q.glowNeonCore = ParseBool(val, q.glowNeonCore);
    else if (key == "glow_auto_aligned") q.glowAutoAligned = ParseBool(val, q.glowAutoAligned);
    else if (key == "glow_use_3d") q.glowUse3D = ParseBool(val, q.glowUse3D);
    else if (key == "glow_3d_map") q.glow3DMap = val;
    else if (key.rfind("glow_slot_", 0) == 0) {
      int pid = int(std::lround(ParseFloat(key.substr(10), -1.f)));
      if (pid >= 0 && pid <= 11) {
        std::istringstream ss(val);
        std::string it;
        std::vector<std::string> parts;
        while (std::getline(ss, it, ',')) parts.push_back(TrimLine(it));
        if (parts.size() >= 12) {
          QuickStudio::GlowTattooSlot sl;
          sl.scale = ParseFloat(parts[0], sl.scale);
          sl.aspect = ParseFloat(parts[1], sl.aspect);
          sl.offsetX = ParseFloat(parts[2], sl.offsetX);
          sl.offsetY = ParseFloat(parts[3], sl.offsetY);
          sl.rotate = ParseFloat(parts[4], sl.rotate);
          sl.flipY = ParseBool(parts[5], sl.flipY);
          sl.useTint = ParseBool(parts[6], sl.useTint);
          sl.color = {ParseFloat(parts[7], 1.f), ParseFloat(parts[8], 0.25f), ParseFloat(parts[9], 0.78f)};
          sl.brightness = ParseFloat(parts[10], sl.brightness);
          sl.animMode = std::clamp(int(std::lround(ParseFloat(parts[11], 0.f))), 0, 2);
          q.glowPerPattern[pid] = sl;
        }
      }
    }
    else if (key == "body_custom_alpha") q.bodyCustom.alpha = std::clamp(ParseFloat(val, q.bodyCustom.alpha), 0.05f, 1.5f);
    else if (key == "body_custom_scale") q.bodyCustom.scale = std::clamp(ParseFloat(val, q.bodyCustom.scale), 0.05f, 2.0f);
    else if (key == "body_custom_ox") q.bodyCustom.offsetX = std::clamp(ParseFloat(val, q.bodyCustom.offsetX), -0.50f, 0.50f);
    else if (key == "body_custom_oy") q.bodyCustom.offsetY = std::clamp(ParseFloat(val, q.bodyCustom.offsetY), -0.50f, 0.50f);
    else if (key == "body_custom_rot") q.bodyCustom.rotate = std::clamp(ParseFloat(val, q.bodyCustom.rotate), -180.f, 180.f);
    else if (key == "body_custom_flip") q.bodyCustom.flipY = ParseBool(val, q.bodyCustom.flipY);
    else if (key == "body_custom_tile") q.bodyCustom.tile = ParseBool(val, q.bodyCustom.tile);
  } else if (sub == "Outline") {
    if (key == "enabled") q.outlineEnabled = ParseBool(val, q.outlineEnabled);
    else if (key == "shader") q.outlineShader = val;
    else if (key == "disable") q.outlineDisable = ParseBool(val, q.outlineDisable);
    else if (key == "width_prop") q.outlineWidthProp = val;
    else if (key == "width_mul") q.outlineWidthMul = ParseFloat(val, q.outlineWidthMul);
    else if (key == "color_enabled") q.outlineColorEnabled = ParseBool(val, q.outlineColorEnabled);
    else if (key == "color_prop") q.outlineColorProp = val;
    else if (key == "color") q.outlineColor = ParseVec3(val, q.outlineColor);
  } else if (sub == "Hair") {
    if (key == "enabled") q.hairEnabled = ParseBool(val, q.hairEnabled);
    else if (key == "shader") q.hairShader = val;
    else if (key == "color_prop") q.hairColorProp = val;
    else if (key == "hue") q.hairHue = ParseFloat(val, q.hairHue);
    else if (key == "sat") q.hairSat = ParseFloat(val, q.hairSat);
    else if (key == "val") q.hairVal = ParseFloat(val, q.hairVal);
    else if (key == "tint") q.hairTint = ParseVec3(val, q.hairTint);
    else if (key == "overlay_enabled") q.hairOverlayEnabled = ParseBool(val, q.hairOverlayEnabled);
    else if (key == "overlay_milk") q.hairOverlayMilk = ParseBool(val, q.hairOverlayMilk);
    else if (key == "overlay_tex") q.hairOverlayTex = val;
    else if (key == "overlay_alpha") q.hairOverlayAlpha = std::clamp(ParseFloat(val, q.hairOverlayAlpha), 0.05f, 1.5f);
    else if (key == "overlay_scale") q.hairOverlayScale = std::clamp(ParseFloat(val, q.hairOverlayScale), 0.05f, 2.0f);
    else if (key == "overlay_ox") q.hairOverlayOffsetX = std::clamp(ParseFloat(val, q.hairOverlayOffsetX), -0.50f, 0.50f);
    else if (key == "overlay_oy") q.hairOverlayOffsetY = std::clamp(ParseFloat(val, q.hairOverlayOffsetY), -0.50f, 0.50f);
    else if (key == "overlay_rot") q.hairOverlayRotate = std::clamp(ParseFloat(val, q.hairOverlayRotate), -180.f, 180.f);
    else if (key == "overlay_flip") q.hairOverlayFlipY = ParseBool(val, q.hairOverlayFlipY);
    else if (key == "overlay_tile") q.hairOverlayTile = ParseBool(val, q.hairOverlayTile);
  } else if (sub == "Eye") {
    if (key == "enabled") q.eyeEnabled = ParseBool(val, q.eyeEnabled);
    else if (key == "shader") q.eyeShader = val;
    else if (key == "color_prop") q.eyeColorProp = val;
    else if (key == "hue") q.eyeHue = ParseFloat(val, q.eyeHue);
    else if (key == "sat") q.eyeSat = ParseFloat(val, q.eyeSat);
    else if (key == "val") q.eyeVal = ParseFloat(val, q.eyeVal);
    else if (key == "tint") q.eyeTint = ParseVec3(val, q.eyeTint);
  } else if (curCustom) {
    using MO = EiemControlRenderRules::MaterialOverride;
    if (key == "enabled") curCustom->enabled = ParseBool(val, true);
    else if (key == "character_only") curCustom->characterOnly = ParseBool(val, true);
    else if (key == "shader") curCustom->shader = val;
    else if (key == "property") curCustom->property = val;
    else if (key == "texture") curCustom->texturePath = val;
    else if (key == "kind") {
      if (val == "float") curCustom->kind = MO::Float;
      else if (val == "color") curCustom->kind = MO::Color;
      else if (val == "vector") curCustom->kind = MO::Vector;
      else if (val == "texture") curCustom->kind = MO::Texture;
    } else if (key == "op") {
      if (val == "set") curCustom->op = MO::Set;
      else if (val == "mul") curCustom->op = MO::Multiply;
      else if (val == "add") curCustom->op = MO::Add;
      else if (val == "hsv") curCustom->op = MO::HsvShift;
    } else if (key == "values") curCustom->values = ParseVec4(val, curCustom->values);
  }
}

inline Config LoadConfigFile(const std::filesystem::path& path) {
  Config cfg;
  std::ifstream in(path, std::ios::binary);
  if (!in) return cfg;
  std::string line, section, sub;
  Profile* curProf = nullptr;
  CustomOverride* curCustom = nullptr;
  while (std::getline(in, line)) {
    line = TrimLine(line);
    if (line.empty() || line[0] == ';' || line[0] == '#') continue;
    if (line.front() == '[' && line.back() == ']') {
      section = TrimLine(line.substr(1, line.size() - 2));
      curProf = nullptr;
      curCustom = nullptr;
      sub.clear();
      if (section == "Global" || section == "Weather") continue;
      if (section.rfind("Char.", 0) == 0) {
        auto dot2 = section.find('.', 5);
        if (dot2 != section.npos && dot2 > 5) {
          auto charId = LowerAscii(section.substr(5, dot2 - 5));
          sub = section.substr(dot2 + 1);
          curProf = &cfg.perChar[charId];
          if (sub.rfind("Custom.", 0) == 0) {
            curProf->custom.emplace_back();
            curCustom = &curProf->custom.back();
          }
        }
      } else {
        sub = section;
        curProf = &cfg.global;
        if (sub.rfind("Custom.", 0) == 0) {
          curProf->custom.emplace_back();
          curCustom = &curProf->custom.back();
        }
      }
      continue;
    }
    auto eq = line.find('=');
    if (eq == line.npos) continue;
    const auto key = TrimLine(line.substr(0, eq));
    const auto val = TrimLine(line.substr(eq + 1));
    if (section == "Global") {
      if (key == "enabled") cfg.masterEnabled = ParseBool(val, cfg.masterEnabled);
    } else if (section == "Weather") {
      auto& w = cfg.weather;
      if (key == "weather_override") w.weatherOverride = ParseBool(val, w.weatherOverride);
      else if (key == "rain_intensity") w.rainIntensity = std::clamp(ParseFloat(val, w.rainIntensity), 0.f, 1.f);
      else if (key == "wetness_intensity") w.wetnessIntensity = std::clamp(ParseFloat(val, w.wetnessIntensity), 0.f, 1.f);
      else if (key == "snow_intensity") w.snowIntensity = std::clamp(ParseFloat(val, w.snowIntensity), 0.f, 1.f);
      else if (key == "body_water_streaks") w.bodyWaterStreaks = ParseBool(val, w.bodyWaterStreaks);
      else if (key == "body_streak_level") w.bodyStreakLevel = std::clamp(int(std::lround(ParseFloat(val, float(w.bodyStreakLevel)))), 0, 2);
      else if (key == "include_enemies") w.includeEnemies = ParseBool(val, w.includeEnemies);
      else if (key == "dissolve_enabled") w.dissolveEnabled = ParseBool(val, w.dissolveEnabled);
    } else if (curProf) {
      ParseProfileField(*curProf, sub, curCustom, key, val);
    }
  }
  if (!cfg.weather.weatherOverride || cfg.weather.rainIntensity <= 1e-4f) {
    cfg.weather.bodyWaterStreaks = false;
  }
  return cfg;
}

inline void WriteProfileIni(std::ostringstream& ss, const std::string& prefix, const Profile& prof) {
  const auto& q = prof.quick;
  ss << "[" << prefix << "Skin]\n";
  ss << "enabled=" << (q.skinEnabled ? "true" : "false") << "\n";
  ss << "shader=" << q.skinShader << "\n";
  ss << "color_prop=" << q.skinColorProp << "\n";
  ss << "tint=" << q.skinTint[0] << "," << q.skinTint[1] << "," << q.skinTint[2] << "\n";
  ss << "hue=" << q.skinHue << "\n";
  ss << "sat=" << q.skinSat << "\n";
  ss << "val=" << q.skinVal << "\n";
  ss << "shadow_enabled=" << (q.skinShadowEnabled ? "true" : "false") << "\n";
  ss << "shadow_prop=" << q.skinShadowProp << "\n";
  ss << "shadow_tint=" << q.skinShadowTint[0] << "," << q.skinShadowTint[1] << "," << q.skinShadowTint[2] << "\n";
  ss << "gloss_enabled=" << (q.skinGlossEnabled ? "true" : "false") << "\n";
  ss << "rough_prop=" << q.skinRoughProp << "\n";
  ss << "rough_mul=" << q.skinRoughMul << "\n";
  ss << "spec_prop=" << q.skinSpecProp << "\n";
  ss << "spec_mul=" << q.skinSpecMul << "\n";
  auto writeBodyLayer = [&](const char* pfx, const QuickStudio::BodyOverlayLayer& ly) {
    ss << pfx << "_enabled=" << (ly.enabled ? "true" : "false") << "\n";
    ss << pfx << "_alpha=" << ly.alpha << "\n";
    ss << pfx << "_scale=" << ly.scale << "\n";
    ss << pfx << "_ox=" << ly.offsetX << "\n";
    ss << pfx << "_oy=" << ly.offsetY << "\n";
    ss << pfx << "_rot=" << ly.rotate << "\n";
    ss << pfx << "_flip=" << (ly.flipY ? "true" : "false") << "\n";
    ss << pfx << "_tile=" << (ly.tile ? "true" : "false") << "\n";
    ss << pfx << "_auto_aligned=" << (ly.autoAligned ? "true" : "false") << "\n";
    if (!ly.bakedTex.empty()) ss << pfx << "_baked=" << ly.bakedTex << "\n";
  };
  writeBodyLayer("body_milk", q.bodyMilk);
  ss << "body_milk_density=" << std::clamp(q.bodyMilkDensity, 0, 2) << "\n";
  writeBodyLayer("body_graf", q.bodyGraffiti);
  ss << "body_graf_style=" << std::clamp(q.bodyGraffitiStyle, 0, 2) << "\n";
  writeBodyLayer("body_custom", q.bodyCustom);
  ss << "body_custom_tex=" << q.bodyCustomTex << "\n";
  ss << "glow_enabled=" << (q.glowEnabled ? "true" : "false") << "\n";
    ss << "glow_emit=" << (q.glowEmit ? "true" : "false") << "\n";
  ss << "glow_pattern=" << q.glowPattern << "\n";
  ss << "glow_custom_tex=" << q.glowCustomTex << "\n";
  ss << "glow_anim_mode=" << q.glowAnimMode << "\n";
  ss << "glow_speed=" << q.glowSpeed << "\n";
  ss << "glow_brightness=" << q.glowBrightness << "\n";
  ss << "glow_min_ratio=" << q.glowMinRatio << "\n";
  ss << "glow_use_tint=" << (q.glowUseTint ? "true" : "false") << "\n";
  ss << "glow_color=" << q.glowColor[0] << "," << q.glowColor[1] << "," << q.glowColor[2] << "\n";
  ss << "glow_scale=" << q.glowScale << "\n";
  ss << "glow_aspect=" << q.glowAspect << "\n";
  ss << "glow_ox=" << q.glowOffsetX << "\n";
  ss << "glow_oy=" << q.glowOffsetY << "\n";
  ss << "glow_rot=" << q.glowRotate << "\n";
  ss << "glow_flip=" << (q.glowFlipY ? "true" : "false") << "\n";
  ss << "glow_neon_core=" << (q.glowNeonCore ? "true" : "false") << "\n";
  ss << "glow_auto_aligned=" << (q.glowAutoAligned ? "true" : "false") << "\n";
  ss << "glow_use_3d=" << (q.glowUse3D ? "true" : "false") << "\n";
  if (!q.glow3DMap.empty()) ss << "glow_3d_map=" << q.glow3DMap << "\n";
  for (const auto& [pid, sl] : q.glowPerPattern) {
    ss << "glow_slot_" << pid << "="
       << sl.scale << "," << sl.aspect << "," << sl.offsetX << "," << sl.offsetY << ","
       << sl.rotate << "," << (sl.flipY ? 1 : 0) << "," << (sl.useTint ? 1 : 0) << ","
       << sl.color[0] << "," << sl.color[1] << "," << sl.color[2] << ","
       << sl.brightness << "," << sl.animMode << "\n";
  }
  ss << "\n";

  ss << "[" << prefix << "Outline]\n";
  ss << "enabled=" << (q.outlineEnabled ? "true" : "false") << "\n";
  ss << "shader=" << q.outlineShader << "\n";
  ss << "disable=" << (q.outlineDisable ? "true" : "false") << "\n";
  ss << "width_prop=" << q.outlineWidthProp << "\n";
  ss << "width_mul=" << q.outlineWidthMul << "\n";
  ss << "color_enabled=" << (q.outlineColorEnabled ? "true" : "false") << "\n";
  ss << "color_prop=" << q.outlineColorProp << "\n";
  ss << "color=" << q.outlineColor[0] << "," << q.outlineColor[1] << "," << q.outlineColor[2] << "\n\n";

  ss << "[" << prefix << "Hair]\n";
  ss << "enabled=" << (q.hairEnabled ? "true" : "false") << "\n";
  ss << "shader=" << q.hairShader << "\n";
  ss << "color_prop=" << q.hairColorProp << "\n";
  ss << "hue=" << q.hairHue << "\n";
  ss << "sat=" << q.hairSat << "\n";
  ss << "val=" << q.hairVal << "\n";
  ss << "tint=" << q.hairTint[0] << "," << q.hairTint[1] << "," << q.hairTint[2] << "\n";
  ss << "overlay_enabled=" << (q.hairOverlayEnabled ? "true" : "false") << "\n";
  ss << "overlay_milk=" << (q.hairOverlayMilk ? "true" : "false") << "\n";
  ss << "overlay_tex=" << q.hairOverlayTex << "\n";
  ss << "overlay_alpha=" << q.hairOverlayAlpha << "\n";
  ss << "overlay_scale=" << q.hairOverlayScale << "\n";
  ss << "overlay_ox=" << q.hairOverlayOffsetX << "\n";
  ss << "overlay_oy=" << q.hairOverlayOffsetY << "\n";
  ss << "overlay_rot=" << q.hairOverlayRotate << "\n";
  ss << "overlay_flip=" << (q.hairOverlayFlipY ? "true" : "false") << "\n";
  ss << "overlay_tile=" << (q.hairOverlayTile ? "true" : "false") << "\n\n";

  ss << "[" << prefix << "Eye]\n";
  ss << "enabled=" << (q.eyeEnabled ? "true" : "false") << "\n";
  ss << "shader=" << q.eyeShader << "\n";
  ss << "color_prop=" << q.eyeColorProp << "\n";
  ss << "hue=" << q.eyeHue << "\n";
  ss << "sat=" << q.eyeSat << "\n";
  ss << "val=" << q.eyeVal << "\n";
  ss << "tint=" << q.eyeTint[0] << "," << q.eyeTint[1] << "," << q.eyeTint[2] << "\n\n";

  using MO = EiemControlRenderRules::MaterialOverride;
  for (size_t i = 0; i < prof.custom.size(); ++i) {
    const auto& c = prof.custom[i];
    ss << "[" << prefix << "Custom." << i << "]\n";
    ss << "enabled=" << (c.enabled ? "true" : "false") << "\n";
    ss << "character_only=" << (c.characterOnly ? "true" : "false") << "\n";
    ss << "shader=" << c.shader << "\n";
    ss << "property=" << c.property << "\n";
    if (!c.texturePath.empty()) ss << "texture=" << c.texturePath << "\n";
    const char* kindStr = c.kind == MO::Float ? "float" : c.kind == MO::Color ? "color" : c.kind == MO::Vector ? "vector" : "texture";
    const char* opStr = c.op == MO::Multiply ? "mul" : c.op == MO::Add ? "add" : c.op == MO::HsvShift ? "hsv" : "set";
    ss << "kind=" << kindStr << "\n";
    ss << "op=" << opStr << "\n";
    ss << "values=" << c.values[0] << "," << c.values[1] << "," << c.values[2] << "," << c.values[3] << "\n\n";
  }
}

inline bool SaveConfigFile(const std::filesystem::path& path, const Config& cfg) {
  if (path.empty()) return false;
  std::ostringstream ss;
  ss << std::fixed << std::setprecision(4);
  ss << "[Global]\n";
  ss << "enabled=" << (cfg.masterEnabled ? "true" : "false") << "\n\n";
  ss << "[Weather]\n";
  ss << "weather_override=" << (cfg.weather.weatherOverride ? "true" : "false") << "\n";
  ss << "rain_intensity=" << std::clamp(cfg.weather.rainIntensity, 0.f, 1.f) << "\n";
  ss << "wetness_intensity=" << std::clamp(cfg.weather.wetnessIntensity, 0.f, 1.f) << "\n";
  ss << "snow_intensity=" << std::clamp(cfg.weather.snowIntensity, 0.f, 1.f) << "\n";
  ss << "body_water_streaks=" << (cfg.weather.bodyWaterStreaks ? "true" : "false") << "\n";
  ss << "body_streak_level=" << std::clamp(cfg.weather.bodyStreakLevel, 0, 2) << "\n";
  ss << "include_enemies=" << (cfg.weather.includeEnemies ? "true" : "false") << "\n";
  ss << "dissolve_enabled=" << (cfg.weather.dissolveEnabled ? "true" : "false") << "\n\n";
  WriteProfileIni(ss, "", cfg.global);
  for (const auto& [charId, prof] : cfg.perChar) {
    if (charId.empty() || !prof.HasAnyActive() && prof.custom.empty()) continue;
    WriteProfileIni(ss, "Char." + charId + ".", prof);
  }

  const auto text = ss.str();
  auto tmp = path;
  tmp += ".tmp";
  {
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out.write(text.data(), std::streamsize(text.size()));
    if (!out) return false;
  }
  std::error_code ec;
  std::filesystem::rename(tmp, path, ec);
  if (ec) {
    std::filesystem::remove(path, ec);
    ec.clear();
    std::filesystem::rename(tmp, path, ec);
  }
  return !ec;
}

class Store {
  mutable std::mutex mutex;
  Config config;
  std::shared_ptr<const ShaderCatalog> catalog;
public:
  std::filesystem::path configPath;
  std::atomic<uint64_t> revision{1};
  std::atomic<bool> scanRequested{false};

  void Init(const std::filesystem::path& path) {
    std::lock_guard<std::mutex> lock(mutex);
    configPath = path;
    config = LoadConfigFile(path);
    revision.fetch_add(1, std::memory_order_release);
  }
  Config ReadConfig() const {
    std::lock_guard<std::mutex> lock(mutex);
    return config;
  }
  void WriteConfig(Config next) {
    {
      std::lock_guard<std::mutex> lock(mutex);
      config = std::move(next);
    }
    revision.fetch_add(1, std::memory_order_release);
  }
  bool SaveNow() const {
    Config snap;
    std::filesystem::path path;
    {
      std::lock_guard<std::mutex> lock(mutex);
      snap = config;
      path = configPath;
    }
    bool anyHairOv = snap.masterEnabled && (snap.global.quick.hairOverlayEnabled && (snap.global.quick.hairOverlayMilk || !snap.global.quick.hairOverlayTex.empty()));
    if (!anyHairOv) EiemEfmiBridge::ClearHairOverlay();
    bool anyBodyOv = snap.masterEnabled && snap.global.quick.HasActiveBodyOverlay();
    if (!anyBodyOv) EiemEfmiBridge::ClearBodyOverlay();
    return SaveConfigFile(path, snap);
  }
  void PublishCatalog(std::shared_ptr<const ShaderCatalog> next) noexcept {
    std::atomic_store(&catalog, std::move(next));
  }
  std::shared_ptr<const ShaderCatalog> ReadCatalog() const noexcept {
    return std::atomic_load(&catalog);
  }
  void RequestScan() noexcept {
    scanRequested.store(true, std::memory_order_release);
  }

  // Step 3: 3D SkinnedMeshRenderer belly/navel UV auto-alignment request
  // targetSlot: 0=glow tattoo, 1=bodyMilk, 2=bodyGraffiti, 3=bodyCustom
  std::atomic<bool> autoAlignRequested{false};
  std::string autoAlignTargetChar;
  int autoAlignTargetSlot = 0;
  std::string autoAlignStatus;
  int autoAlignStatusSlot = 0;
  uint64_t autoAlignStatusSeq = 0;

  void RequestAutoAlignBelly(const std::string& charId, int slot = 0) {
    {
      std::lock_guard<std::mutex> lock(mutex);
      autoAlignTargetChar = charId;
      autoAlignTargetSlot = slot;
    }
    autoAlignRequested.store(true, std::memory_order_release);
  }
  std::pair<std::string, int> TakeAutoAlignRequest() {
    std::lock_guard<std::mutex> lock(mutex);
    return {autoAlignTargetChar, autoAlignTargetSlot};
  }
  std::string TakeAutoAlignTarget() {
    std::lock_guard<std::mutex> lock(mutex);
    return autoAlignTargetChar;
  }
  void SetAutoAlignStatus(std::string msg, int slot = 0) {
    std::lock_guard<std::mutex> lock(mutex);
    autoAlignStatus = std::move(msg);
    autoAlignStatusSlot = slot;
    ++autoAlignStatusSeq;
  }
  std::pair<uint64_t, std::string> ReadAutoAlignStatus() const {
    std::lock_guard<std::mutex> lock(mutex);
    return {autoAlignStatusSeq, autoAlignStatus};
  }
  int ReadAutoAlignStatusSlot() const {
    std::lock_guard<std::mutex> lock(mutex);
    return autoAlignStatusSlot;
  }
};

} // namespace EiemGlobalMaterials
