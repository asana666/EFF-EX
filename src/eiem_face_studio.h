#pragma once
#include "eiem_global_materials.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace EiemFaceStudio {

enum class Preset : int {
  None = 0,
  Blush = 1,
  Smile = 2,
  Squint = 3,
  OpenMouth = 4,
  Wink = 5,
  HeartEye = 6,
  Ahegao = 7,
  Gloom = 8
};

struct Profile {
  bool enabled = false;
  int preset = 0;

  // Shader EmotionMap (HGRP/CharacterNPR_Skin):
  // Verified 100% live from 4 labeled screenshots:
  //   index 1 = Dark Gloom Shadow (黑脸阴影)
  //   index 2 = Pink Cheek Blush (粉红脸红)
  bool emotionMapEnabled = false;
  float emotionIndex = 2.f;
  float emotionBlend = 1.f;

  // Eye highlight, tint & procedural heart matcap override (HGRP/CharacterNPR_Eye)
  bool eyeHighlightOverride = false;
  float eyeHighlightEnable = 1.f; // 0 = 失神 (shrinks 3D highlight bone + dims shader), 1 = native, 2 = enlarged bright
  float eyeHighlightBoost = 1.f;  // multiplies _EyeHighLightColor
  std::array<float, 3> eyeHighlightTint{1.f, 1.f, 1.f};
  // Unified Eye Color (moved from Materials tab: HSV + Tint on HGRP/CharacterNPR_Eye)
  bool eyeTintOverride = false;
  float eyeHue = 0.f; // -0.5 .. +0.5 (turns)
  float eyeSat = 1.f; // 0.0 .. 2.5
  float eyeVal = 1.f; // 0.1 .. 2.5
  std::array<float, 3> eyeTintColor{1.f, 1.f, 1.f};
  // Universal expression sliders (SkeletalMorphCore + native TongueMd01/02Joint)
  float eyeRollAmount = 0.f;   // 0.0 .. 2.0
  float mouthOpenAmount = 0.f; // 0.0 .. 2.0
  float tongueOutAmount = 0.f; // 0.0 .. 2.0
  bool heartMatcapEnabled = false;
  bool heartEyeUseMatcap = false; // false (default) = GPU-composited UV-locked _BaseMap (zero drift!), true = MatCap
  float heartMatcapIntensity = 0.95f; // alpha/opacity in UV _BaseMap mode, or HDR brightness in MatCap mode
  float heartMatcapNormalScale = 0.45f;
  float heartSize = 0.38f;
  bool heartFlipY = false;
  float heartOffsetX = 0.f; // -0.35 .. +0.35 UV horizontal offset
  float heartOffsetY = 0.f; // -0.35 .. +0.35 UV vertical offset
  int heartPattern = 0;     // 0=Heart(Crystal), 1=Star, 2=Swirl, 3=CrossSparkle, 4=DoubleHeart, 5=CustomPNG/DDS, 6=Heart(Opaque)
  std::array<float, 3> heartColor{0.96f, 0.24f, 0.54f};
  std::string heartCustomTex; // Local .png / .dds file path for heartPattern == 5

  // Face _BaseMap real-time overlay (same GPU-blit + alpha-blend pipeline as pupil overlay)
  bool faceOverlayEnabled = false;
  bool faceOverlayGraffiti = false;
  bool faceOverlayMilk = false;
  std::string faceOverlayTex;
  float faceOverlayAlpha = 1.0f;
  float faceOverlayScale = 1.0f;
  float faceOverlayOffsetX = 0.f;
  float faceOverlayOffsetY = 0.f;
  float faceOverlayRotate = 0.f;
  bool faceOverlayFlipY = false;
  std::array<float, 3> faceOverlayColor{1.f, 1.f, 1.f};

  // SkeletalMorphCore facial rig weights (-0.5 .. 2.5)
  std::map<std::string, float> morphWeights;
  // SkinnedMeshRenderer BlendShape weights (0.0 .. 100.0)
  std::map<std::string, float> blendShapes;

  bool HasAnyActive() const {
    if (!enabled) return false;
    if (emotionMapEnabled || eyeHighlightOverride || eyeTintOverride || heartMatcapEnabled || faceOverlayEnabled) return true;
    if (eyeRollAmount > 1e-3f || mouthOpenAmount > 1e-3f || tongueOutAmount > 1e-3f) return true;
    for (const auto& [k, v] : morphWeights) if (std::fabs(v) > 1e-4f) return true;
    for (const auto& [k, v] : blendShapes) if (std::fabs(v) > 1e-3f) return true;
    return false;
  }

  bool HasShaderActive() const {
    return enabled && (emotionMapEnabled || eyeHighlightOverride || eyeTintOverride || heartMatcapEnabled ||
                       (faceOverlayEnabled && (faceOverlayGraffiti || faceOverlayMilk || !faceOverlayTex.empty())));
  }

  bool operator==(const Profile& o) const {
    return enabled == o.enabled && preset == o.preset &&
           emotionMapEnabled == o.emotionMapEnabled &&
           emotionIndex == o.emotionIndex && emotionBlend == o.emotionBlend &&
           eyeHighlightOverride == o.eyeHighlightOverride &&
           eyeHighlightEnable == o.eyeHighlightEnable &&
           eyeHighlightBoost == o.eyeHighlightBoost &&
           eyeHighlightTint == o.eyeHighlightTint &&
           eyeTintOverride == o.eyeTintOverride &&
           eyeHue == o.eyeHue && eyeSat == o.eyeSat && eyeVal == o.eyeVal &&
           eyeTintColor == o.eyeTintColor &&
           eyeRollAmount == o.eyeRollAmount &&
           mouthOpenAmount == o.mouthOpenAmount &&
           tongueOutAmount == o.tongueOutAmount &&
           heartMatcapEnabled == o.heartMatcapEnabled &&
           heartEyeUseMatcap == o.heartEyeUseMatcap &&
           heartMatcapIntensity == o.heartMatcapIntensity &&
           heartMatcapNormalScale == o.heartMatcapNormalScale &&
           heartSize == o.heartSize &&
           heartFlipY == o.heartFlipY &&
           heartOffsetX == o.heartOffsetX &&
           heartOffsetY == o.heartOffsetY &&
           heartPattern == o.heartPattern &&
           heartColor == o.heartColor &&
           heartCustomTex == o.heartCustomTex &&
           faceOverlayEnabled == o.faceOverlayEnabled &&
           faceOverlayGraffiti == o.faceOverlayGraffiti &&
           faceOverlayMilk == o.faceOverlayMilk &&
           faceOverlayTex == o.faceOverlayTex &&
           faceOverlayAlpha == o.faceOverlayAlpha &&
           faceOverlayScale == o.faceOverlayScale &&
           faceOverlayOffsetX == o.faceOverlayOffsetX &&
           faceOverlayOffsetY == o.faceOverlayOffsetY &&
           faceOverlayRotate == o.faceOverlayRotate &&
           faceOverlayFlipY == o.faceOverlayFlipY &&
           faceOverlayColor == o.faceOverlayColor &&
           morphWeights == o.morphWeights && blendShapes == o.blendShapes;
  }
};

struct Config {
  bool masterEnabled = true;
  Profile global;
  std::map<std::string, Profile> perChar;
};

struct CharacterFaceInfo {
  std::string character;
  bool hasSkeletalMorph = false;
  bool hasEmotionShader = false;
  std::vector<std::string> morphControls;
  std::vector<std::string> blendShapes;
};

struct FaceCatalog {
  uint64_t generation = 0;
  std::vector<std::string> detectedCharacters;
  std::vector<CharacterFaceInfo> characters;
};

inline bool ContainsAny(const std::string& low, const std::vector<const char*>& needles) {
  for (const char* n : needles) {
    if (low.find(n) != std::string::npos) return true;
  }
  return false;
}

inline bool ContainsAll(const std::string& low, const std::vector<const char*>& needles) {
  for (const char* n : needles) {
    if (low.find(n) == std::string::npos) return false;
  }
  return true;
}

// Auto-maps high-level expression presets onto a character's real discovered
// SkeletalMorphCore controls, BlendShapes, and EmotionMap shader channels.
inline void ApplyPreset(Profile& prof, Preset preset, const CharacterFaceInfo* info) {
  using EiemGlobalMaterials::LowerAscii;
  prof.preset = int(preset);
  prof.morphWeights.clear();
  prof.blendShapes.clear();
  prof.emotionMapEnabled = false;
  prof.emotionIndex = 2.f;
  prof.emotionBlend = 1.f;
  prof.eyeHighlightOverride = false;
  prof.eyeHighlightEnable = 1.f;
  prof.eyeHighlightBoost = 1.f;
  prof.eyeHighlightTint = {1.f, 1.f, 1.f};
  prof.eyeTintOverride = false;
  prof.eyeHue = 0.f;
  prof.eyeSat = 1.f;
  prof.eyeVal = 1.f;
  prof.eyeTintColor = {1.f, 1.f, 1.f};
  prof.eyeRollAmount = 0.f;
  prof.mouthOpenAmount = 0.f;
  prof.tongueOutAmount = 0.f;
  prof.heartMatcapEnabled = false;
  prof.heartEyeUseMatcap = false;
  prof.heartMatcapIntensity = 0.95f;
  prof.heartMatcapNormalScale = 0.45f;
  prof.heartSize = 0.38f;
  prof.heartFlipY = false;
  prof.heartOffsetX = 0.f;
  prof.heartOffsetY = 0.f;
  prof.heartPattern = 0;
  prof.heartColor = {0.96f, 0.24f, 0.54f};
  prof.heartCustomTex.clear();

  if (preset == Preset::None) {
    prof.enabled = false;
    return;
  }
  prof.enabled = true;

  auto matchMorph = [&](const std::vector<const char*>& mustAll,
                        const std::vector<const char*>& anyOf,
                        float weight, size_t maxMatches = 2) {
    if (!info) return false;
    size_t matched = 0;
    for (const auto& name : info->morphControls) {
      const auto low = LowerAscii(name);
      if (!mustAll.empty() && !ContainsAll(low, mustAll)) continue;
      if (!anyOf.empty() && !ContainsAny(low, anyOf)) continue;
      prof.morphWeights[name] = weight;
      if (++matched >= maxMatches) break;
    }
    return matched > 0;
  };
  auto matchShape = [&](const std::vector<const char*>& anyOf, float weight, size_t maxMatches = 2) {
    if (!info) return false;
    size_t matched = 0;
    for (const auto& name : info->blendShapes) {
      const auto low = LowerAscii(name);
      if (!ContainsAny(low, anyOf)) continue;
      prof.blendShapes[name] = weight;
      if (++matched >= maxMatches) break;
    }
    return matched > 0;
  };

  // Exact Endfield SkeletalMorphCore control helper (verified against live eff_face_dump.txt)
  auto setExactMorph = [&](const char* name, float weight) -> bool {
    if (!info) return false;
    for (const auto& c : info->morphControls) {
      if (c == name) { prof.morphWeights[c] = weight; return true; }
    }
    return false;
  };
  auto setExactPair = [&](const char* lName, const char* rName, float weight) -> bool {
    bool a = setExactMorph(lName, weight);
    bool b = setExactMorph(rName, weight);
    return a || b;
  };

  switch (preset) {
    case Preset::Blush:
      // Verified live: _EmotionIndex=2 is PINK CHEEK BLUSH!
      // Keep eyes WIDE OPEN & warm (avoid eye_shy_a / heavy eye_favour_a which close eyelids).
      prof.emotionMapEnabled = true;
      prof.emotionIndex = 2.f;
      prof.emotionBlend = 1.0f;
      if (!setExactPair("eye_happy_s_L_ctrl", "eye_happy_s_R_ctrl", 0.30f))
        matchMorph({"eye_"}, {"happy_s"}, 0.30f, 2);
      if (!setExactPair("brow_shy_a_L_ctrl", "brow_shy_a_R_ctrl", 0.55f))
        matchMorph({"brow_"}, {"shy", "worried"}, 0.55f, 2);
      if (!setExactMorph("mouth_shy_a_ctrl", 0.55f))
        matchMorph({"mouth_"}, {"shy", "happy_s"}, 0.55f, 1);
      matchShape({"blush", "cheek", "shy"}, 100.f, 2);
      break;

    case Preset::Smile:
      if (!setExactMorph("mouth_happy_l_ctrl", 0.95f))
        matchMorph({"mouth_"}, {"happy_l", "happy_m", "smile", "laugh"}, 0.95f, 1);
      if (!setExactPair("eye_happy_m_L_ctrl", "eye_happy_m_R_ctrl", 0.75f))
        matchMorph({"eye_"}, {"happy_m", "happy_s", "smile"}, 0.75f, 2);
      if (!setExactPair("brow_happy_m_L_ctrl", "brow_happy_m_R_ctrl", 0.65f))
        matchMorph({"brow_"}, {"happy_m", "happy_s"}, 0.65f, 2);
      matchShape({"smile", "happy", "joy"}, 85.f, 2);
      break;

    case Preset::Squint:
      if (!setExactPair("eye_happysquint_a_L_ctrl", "eye_happysquint_a_R_ctrl", 1.0f))
        matchMorph({"eye_"}, {"happysquint", "laugh", "happy_l"}, 1.0f, 2);
      if (!setExactMorph("mouth_laugh_a_ctrl", 0.90f))
        matchMorph({"mouth_"}, {"laugh", "happysquint", "happy_l"}, 0.90f, 1);
      if (!setExactPair("brow_happysquint_a_L_ctrl", "brow_happysquint_a_R_ctrl", 0.80f))
        matchMorph({"brow_"}, {"happysquint", "laugh", "happy_l"}, 0.80f, 2);
      matchShape({"smile", "wink", "close", "squint"}, 95.f, 3);
      break;

    case Preset::OpenMouth:
      prof.mouthOpenAmount = 1.0f;
      if (!setExactPair("eye_surprised_l_L_ctrl", "eye_surprised_l_R_ctrl", 0.85f))
        matchMorph({"eye_"}, {"surprised_l", "surprised_s"}, 0.85f, 2);
      if (!setExactPair("brow_surprised_l_L_ctrl", "brow_surprised_l_R_ctrl", 0.90f))
        matchMorph({"brow_"}, {"surprised_l", "surprised_s"}, 0.90f, 2);
      matchShape({"open", "surprise", "ah", "mouth_a"}, 90.f, 2);
      break;

    case Preset::Wink:
      if (!setExactMorph("eye_happysquint_a_L_ctrl", 1.0f))
        if (!setExactMorph("eye_thinkcloseeyes_a_L_ctrl", 1.0f))
          matchMorph({"eye_", "_l_"}, {"squint", "close", "laugh"}, 1.0f, 1);
      setExactMorph("eye_happy_m_R_ctrl", 0.70f);
      if (!setExactMorph("mouth_happy_m_ctrl", 0.80f))
        matchMorph({"mouth_"}, {"happy_m", "favour", "smile"}, 0.80f, 1);
      matchShape({"wink_l", "wink", "blink_l"}, 100.f, 1);
      break;

    case Preset::HeartEye:
      // Upright embedded Heart MatCap inside iris + pink blush (_EmotionIndex=2)
      // Keep 3D highlight subtle white (NOT neon pink!) so only the heart stands out cleanly!
      prof.emotionMapEnabled = true;
      prof.emotionIndex = 2.f;
      prof.emotionBlend = 0.95f;
      prof.eyeHighlightOverride = true;
      prof.eyeHighlightEnable = 0.65f;
      prof.eyeHighlightBoost = 0.85f;
      prof.eyeHighlightTint = {1.0f, 0.92f, 0.96f};
      prof.eyeTintOverride = true;
      prof.eyeTintColor = {1.12f, 0.92f, 1.06f};
      prof.heartMatcapEnabled = true;
      prof.heartEyeUseMatcap = false;
      prof.heartMatcapIntensity = 0.95f;
      prof.heartMatcapNormalScale = 0.45f;
      prof.heartSize = 0.38f;
      prof.heartFlipY = false;
      prof.heartOffsetX = 0.f;
      prof.heartOffsetY = 0.f;
      prof.heartPattern = 0;
      prof.heartColor = {0.96f, 0.24f, 0.54f};
      setExactPair("eye_happy_s_L_ctrl", "eye_happy_s_R_ctrl", 0.25f);
      setExactPair("eye_scale_u_L_ctrl", "eye_scale_u_R_ctrl", 0.75f);
      if (!setExactPair("brow_shy_a_L_ctrl", "brow_shy_a_R_ctrl", 0.55f))
        matchMorph({"brow_"}, {"shy", "favour"}, 0.55f, 2);
      if (!setExactMorph("mouth_favour_a_ctrl", 0.70f))
        matchMorph({"mouth_"}, {"favour", "happy_m", "a_happy"}, 0.70f, 1);
      matchShape({"heart", "star", "blush"}, 100.f, 2);
      break;

    case Preset::Ahegao:
      // Verified live: _EmotionIndex=2 is PINK BLUSH!
      // Drives unified Eye Roll + Mouth Open + Tongue Out sliders so user can fine-tune directly!
      prof.emotionMapEnabled = true;
      prof.emotionIndex = 2.f;
      prof.emotionBlend = 1.0f;
      prof.eyeHighlightOverride = true;
      prof.eyeHighlightEnable = 0.f;
      prof.eyeHighlightBoost = 1.f;
      prof.eyeHighlightTint = {1.f, 1.f, 1.f};
      prof.eyeRollAmount = 1.20f;
      prof.mouthOpenAmount = 1.20f;
      prof.tongueOutAmount = 0.85f;
      setExactPair("eye_despise_a_L_ctrl", "eye_despise_a_R_ctrl", 0.45f);
      if (!setExactPair("brow_worried_a_L_ctrl", "brow_worried_a_R_ctrl", 0.90f))
        matchMorph({"brow_"}, {"worried", "sad_l", "shy"}, 0.90f, 2);
      setExactPair("brow_shy_a_L_ctrl", "brow_shy_a_R_ctrl", 0.40f);
      matchShape({"ahegao", "tongue", "blush", "open", "ah"}, 100.f, 4);
      break;

    case Preset::Gloom:
      // Verified live: _EmotionIndex=1 is Endfield's DARK GLOOM SHADOW!
      prof.emotionMapEnabled = true;
      prof.emotionIndex = 1.f;
      prof.emotionBlend = 1.0f;
      prof.eyeHighlightOverride = true;
      prof.eyeHighlightEnable = 0.f;
      prof.eyeHighlightBoost = 0.06f;
      setExactPair("eye_highlighscale_d_L_ctrl", "eye_highlighscale_d_R_ctrl", 1.0f);
      if (!setExactPair("eye_despise_a_L_ctrl", "eye_despise_a_R_ctrl", 0.65f))
        matchMorph({"eye_"}, {"despise", "disdain", "contempt"}, 0.65f, 2);
      if (!setExactPair("brow_despise_a_L_ctrl", "brow_despise_a_R_ctrl", 0.65f))
        matchMorph({"brow_"}, {"despise", "serious", "sad"}, 0.65f, 2);
      setExactMorph("mouth_despise_a_ctrl", 0.60f);
      break;

    default:
      break;
  }
}

// Compile shader-level facial overrides into T1's lossless MaterialOverride pipeline
inline void CompileMaterialOverrides(const Config& cfg,
                                     std::vector<EiemControlRenderRules::MaterialOverride>& out) {
  using MO = EiemControlRenderRules::MaterialOverride;
  if (!cfg.masterEnabled) return;
  auto emitProfile = [&](const std::string& charId, const Profile& prof) {
    if (!prof.HasShaderActive()) return;
    if (prof.emotionMapEnabled) {
      MO use;
      use.shader = "HGRP/CharacterNPR_Skin";
      use.property = "_UseEmotionMap";
      use.character = charId;
      use.kind = MO::Float;
      use.op = MO::Set;
      use.values = {1.f, 0.f, 0.f, 0.f};
      use.characterOnly = true;
      out.push_back(std::move(use));

      MO idx;
      idx.shader = "HGRP/CharacterNPR_Skin";
      idx.property = "_EmotionIndex";
      idx.character = charId;
      idx.kind = MO::Float;
      idx.op = MO::Set;
      idx.values = {prof.emotionIndex, 0.f, 0.f, 0.f};
      idx.characterOnly = true;
      out.push_back(std::move(idx));

      MO blend;
      blend.shader = "HGRP/CharacterNPR_Skin";
      blend.property = "_EmotionBlend";
      blend.character = charId;
      blend.kind = MO::Float;
      blend.op = MO::Set;
      blend.values = {std::clamp(prof.emotionBlend, 0.f, 1.f), 0.f, 0.f, 0.f};
      blend.characterOnly = true;
      out.push_back(std::move(blend));
    }
    if (prof.eyeHighlightOverride) {
      MO en;
      en.shader = "HGRP/CharacterNPR_Eye";
      en.property = "_EyeHighLight";
      en.character = charId;
      en.kind = MO::Float;
      en.op = MO::Set;
      en.values = {prof.eyeHighlightEnable > 0.05f ? 1.f : 0.f, 0.f, 0.f, 0.f};
      en.characterOnly = true;
      out.push_back(std::move(en));

      // Never multiply _EyeHighLightColor RGB below 1.0: Endfield 3D highlight meshes are opaque/cutout,
      // so scaling color to 0 turns them into solid black dots; dimming/hiding is handled by 3D bone scale!
      const float boostScale = std::max(1.f, std::clamp(prof.eyeHighlightEnable, 0.f, 2.f));
      const float mr = boostScale * prof.eyeHighlightTint[0];
      const float mg = boostScale * prof.eyeHighlightTint[1];
      const float mb = boostScale * prof.eyeHighlightTint[2];
      if (!EiemGlobalMaterials::Nearly(mr, 1.f) || !EiemGlobalMaterials::Nearly(mg, 1.f) || !EiemGlobalMaterials::Nearly(mb, 1.f)) {
        MO col;
        col.shader = "HGRP/CharacterNPR_Eye";
        col.property = "_EyeHighLightColor";
        col.character = charId;
        col.kind = MO::Color;
        col.op = MO::Multiply;
        col.values = {mr, mg, mb, 1.f};
        col.characterOnly = true;
        out.push_back(std::move(col));
      }
    }
    if (prof.eyeTintOverride) {
      if (!EiemGlobalMaterials::Nearly(prof.eyeHue, 0.f) ||
          !EiemGlobalMaterials::Nearly(prof.eyeSat, 1.f) ||
          !EiemGlobalMaterials::Nearly(prof.eyeVal, 1.f)) {
        MO hsv;
        hsv.shader = "HGRP/CharacterNPR_Eye";
        hsv.property = "_BaseColor";
        hsv.character = charId;
        hsv.kind = MO::Color;
        hsv.op = MO::HsvShift;
        hsv.values = {prof.eyeHue, prof.eyeSat, prof.eyeVal, 1.f};
        hsv.characterOnly = true;
        out.push_back(std::move(hsv));
      }
      if (!EiemGlobalMaterials::Nearly(prof.eyeTintColor[0], 1.f) ||
          !EiemGlobalMaterials::Nearly(prof.eyeTintColor[1], 1.f) ||
          !EiemGlobalMaterials::Nearly(prof.eyeTintColor[2], 1.f)) {
        MO bm;
        bm.shader = "HGRP/CharacterNPR_Eye";
        bm.property = "_BaseColor";
        bm.character = charId;
        bm.kind = MO::Color;
        bm.op = MO::Multiply;
        bm.values = {prof.eyeTintColor[0], prof.eyeTintColor[1], prof.eyeTintColor[2], 1.f};
        bm.characterOnly = true;
        out.push_back(std::move(bm));

        MO tint;
        tint.shader = "HGRP/CharacterNPR_Eye";
        tint.property = "_EyeTintColor";
        tint.character = charId;
        tint.kind = MO::Color;
        tint.op = MO::Multiply;
        tint.values = {prof.eyeTintColor[0], prof.eyeTintColor[1], prof.eyeTintColor[2], 1.f};
        tint.characterOnly = true;
        out.push_back(std::move(tint));
      }
    }
    if (prof.heartMatcapEnabled) {
      const float hi = std::clamp(prof.heartMatcapIntensity, 0.1f, 4.f);
      if (!prof.heartEyeUseMatcap) {
        // Default: Runtime GPU-composited Heart directly onto each character's own _BaseMap at universal (0.50, 0.50) iris UV!
        // Preserves original iris art + 100% UV-locked with ZERO side-angle drift + ZERO shader keyword dependency!
        std::ostringstream spec;
        spec << std::fixed << std::setprecision(3)
             << "procedural:heart_basemap?size=" << std::clamp(prof.heartSize, 0.15f, 0.65f)
             << "&alpha=" << std::clamp(hi, 0.1f, 2.f)
             << "&flip=" << (prof.heartFlipY ? 1 : 0)
             << "&ox=" << std::clamp(prof.heartOffsetX, -0.35f, 0.35f)
             << "&oy=" << std::clamp(prof.heartOffsetY, -0.35f, 0.35f)
             << "&pat=" << std::clamp(prof.heartPattern, 0, 6)
             << "&cr=" << std::clamp(prof.heartColor[0], 0.f, 1.f)
             << "&cg=" << std::clamp(prof.heartColor[1], 0.f, 1.f)
             << "&cb=" << std::clamp(prof.heartColor[2], 0.f, 1.f);
        if (prof.heartPattern == 5 && !prof.heartCustomTex.empty()) {
          spec << "&tex=" << prof.heartCustomTex;
        }
        MO bm;
        bm.shader = "HGRP/CharacterNPR_Eye";
        bm.property = "_BaseMap";
        bm.character = charId;
        bm.kind = MO::Texture;
        bm.op = MO::Set;
        bm.texturePath = spec.str();
        bm.characterOnly = true;
        out.push_back(std::move(bm));
      } else {
        MO um;
        um.shader = "HGRP/CharacterNPR_Eye";
        um.property = "_UseMatcap";
        um.character = charId;
        um.kind = MO::Float;
        um.op = MO::Set;
        um.values = {1.f, 0.f, 0.f, 0.f};
        um.characterOnly = true;
        out.push_back(std::move(um));

        MO ns;
        ns.shader = "HGRP/CharacterNPR_Eye";
        ns.property = "_MatcapNormalScale";
        ns.character = charId;
        ns.kind = MO::Float;
        ns.op = MO::Set;
        ns.values = {std::clamp(prof.heartMatcapNormalScale, 0.f, 2.f), 0.f, 0.f, 0.f};
        ns.characterOnly = true;
        out.push_back(std::move(ns));

        MO mc;
        mc.shader = "HGRP/CharacterNPR_Eye";
        mc.property = "_MatcapColor";
        mc.character = charId;
        mc.kind = MO::Color;
        mc.op = MO::Set;
        mc.values = {1.00f * hi, 0.24f * hi, 0.62f * hi, 1.f};
        mc.characterOnly = true;
        out.push_back(std::move(mc));

        MO mt;
        mt.shader = "HGRP/CharacterNPR_Eye";
        mt.property = "_MatcapTex";
        mt.character = charId;
        mt.kind = MO::Texture;
        mt.op = MO::Set;
        mt.texturePath = "procedural:heart_matcap";
        mt.characterOnly = true;
        out.push_back(std::move(mt));
      }
    }
    if (prof.faceOverlayEnabled && (prof.faceOverlayGraffiti || prof.faceOverlayMilk || !prof.faceOverlayTex.empty())) {
      std::ostringstream spec;
      spec << std::fixed << std::setprecision(3)
           << "procedural:face_basemap?size=" << std::clamp(prof.faceOverlayScale, 0.05f, 2.0f)
           << "&alpha=" << std::clamp(prof.faceOverlayAlpha, 0.05f, 1.5f)
           << "&flip=" << (prof.faceOverlayFlipY ? 1 : 0)
           << "&ox=" << std::clamp(prof.faceOverlayOffsetX, -0.50f, 0.50f)
           << "&oy=" << std::clamp(prof.faceOverlayOffsetY, -0.50f, 0.50f)
           << "&rot=" << std::clamp(prof.faceOverlayRotate, -180.f, 180.f)
           << "&graf=" << (prof.faceOverlayGraffiti ? 1 : 0)
           << "&milk=" << (prof.faceOverlayMilk ? 1 : 0);
      if (!prof.faceOverlayTex.empty()) spec << "&tex=" << prof.faceOverlayTex;
      MO bm;
      bm.shader = "HGRP/CharacterNPR_Skin";
      bm.property = "_BaseMap";
      bm.character = charId;
      bm.kind = MO::Texture;
      bm.op = MO::Set;
      bm.texturePath = spec.str();
      bm.characterOnly = true;
      out.push_back(std::move(bm));
    }
  };
  emitProfile("", cfg.global);
  for (const auto& [cid, prof] : cfg.perChar) {
    if (!cid.empty()) emitProfile(cid, prof);
  }
}

inline Config LoadConfigFile(const std::filesystem::path& path) {
  using EiemGlobalMaterials::LowerAscii;
  using EiemGlobalMaterials::ParseBool;
  using EiemGlobalMaterials::ParseFloat;
  using EiemGlobalMaterials::TrimLine;
  Config cfg;
  std::ifstream in(path, std::ios::binary);
  if (!in) return cfg;
  std::string line, section, sub;
  Profile* curProf = nullptr;
  while (std::getline(in, line)) {
    line = TrimLine(line);
    if (line.empty() || line[0] == ';' || line[0] == '#') continue;
    if (line.front() == '[' && line.back() == ']') {
      section = TrimLine(line.substr(1, line.size() - 2));
      curProf = nullptr;
      sub.clear();
      if (section == "Global") continue;
      if (section.rfind("Char.", 0) == 0) {
        auto dot2 = section.find('.', 5);
        if (dot2 != section.npos && dot2 > 5) {
          auto charId = LowerAscii(section.substr(5, dot2 - 5));
          sub = section.substr(dot2 + 1);
          curProf = &cfg.perChar[charId];
        }
      } else {
        sub = section;
        curProf = &cfg.global;
      }
      continue;
    }
    auto eq = line.find('=');
    if (eq == line.npos) continue;
    const auto key = TrimLine(line.substr(0, eq));
    const auto val = TrimLine(line.substr(eq + 1));
    if (section == "Global") {
      if (key == "enabled") cfg.masterEnabled = ParseBool(val, cfg.masterEnabled);
    } else if (curProf) {
      if (sub == "Face") {
        if (key == "enabled") curProf->enabled = ParseBool(val, curProf->enabled);
        else if (key == "preset") curProf->preset = int(ParseFloat(val, float(curProf->preset)));
        else if (key == "emotion_enabled") curProf->emotionMapEnabled = ParseBool(val, curProf->emotionMapEnabled);
        else if (key == "emotion_index") curProf->emotionIndex = ParseFloat(val, curProf->emotionIndex);
        else if (key == "emotion_blend") curProf->emotionBlend = ParseFloat(val, curProf->emotionBlend);
        else if (key == "eye_highlight_override") curProf->eyeHighlightOverride = ParseBool(val, curProf->eyeHighlightOverride);
        else if (key == "eye_highlight_enable") curProf->eyeHighlightEnable = ParseFloat(val, curProf->eyeHighlightEnable);
        else if (key == "eye_highlight_boost") curProf->eyeHighlightBoost = ParseFloat(val, curProf->eyeHighlightBoost);
        else if (key == "eye_highlight_tint") curProf->eyeHighlightTint = EiemGlobalMaterials::ParseVec3(val, curProf->eyeHighlightTint);
        else if (key == "eye_tint_override") curProf->eyeTintOverride = ParseBool(val, curProf->eyeTintOverride);
        else if (key == "eye_hue") curProf->eyeHue = ParseFloat(val, curProf->eyeHue);
        else if (key == "eye_sat") curProf->eyeSat = ParseFloat(val, curProf->eyeSat);
        else if (key == "eye_val") curProf->eyeVal = ParseFloat(val, curProf->eyeVal);
        else if (key == "eye_tint_color") curProf->eyeTintColor = EiemGlobalMaterials::ParseVec3(val, curProf->eyeTintColor);
        else if (key == "eye_roll") curProf->eyeRollAmount = ParseFloat(val, curProf->eyeRollAmount);
        else if (key == "mouth_open") curProf->mouthOpenAmount = ParseFloat(val, curProf->mouthOpenAmount);
        else if (key == "tongue_out") curProf->tongueOutAmount = ParseFloat(val, curProf->tongueOutAmount);
        else if (key == "heart_matcap") curProf->heartMatcapEnabled = ParseBool(val, curProf->heartMatcapEnabled);
        else if (key == "heart_use_matcap") curProf->heartEyeUseMatcap = ParseBool(val, curProf->heartEyeUseMatcap);
        else if (key == "heart_matcap_intensity") curProf->heartMatcapIntensity = ParseFloat(val, curProf->heartMatcapIntensity);
        else if (key == "heart_matcap_normal_scale") curProf->heartMatcapNormalScale = ParseFloat(val, curProf->heartMatcapNormalScale);
        else if (key == "heart_size") curProf->heartSize = ParseFloat(val, curProf->heartSize);
        else if (key == "heart_flip_y") curProf->heartFlipY = ParseBool(val, curProf->heartFlipY);
        else if (key == "heart_offset_x") curProf->heartOffsetX = ParseFloat(val, curProf->heartOffsetX);
        else if (key == "heart_offset_y") curProf->heartOffsetY = ParseFloat(val, curProf->heartOffsetY);
        else if (key == "heart_pattern") curProf->heartPattern = std::clamp(int(std::lround(ParseFloat(val, float(curProf->heartPattern)))), 0, 6);
        else if (key == "heart_color") curProf->heartColor = EiemGlobalMaterials::ParseVec3(val, curProf->heartColor);
        else if (key == "heart_custom_tex") curProf->heartCustomTex = val;
        else if (key == "face_overlay_enabled") curProf->faceOverlayEnabled = ParseBool(val, curProf->faceOverlayEnabled);
        else if (key == "face_overlay_graffiti") curProf->faceOverlayGraffiti = ParseBool(val, curProf->faceOverlayGraffiti);
        else if (key == "face_overlay_milk") curProf->faceOverlayMilk = ParseBool(val, curProf->faceOverlayMilk);
        else if (key == "face_overlay_tex") curProf->faceOverlayTex = val;
        else if (key == "face_overlay_alpha") curProf->faceOverlayAlpha = ParseFloat(val, curProf->faceOverlayAlpha);
        else if (key == "face_overlay_scale") curProf->faceOverlayScale = ParseFloat(val, curProf->faceOverlayScale);
        else if (key == "face_overlay_offset_x") curProf->faceOverlayOffsetX = ParseFloat(val, curProf->faceOverlayOffsetX);
        else if (key == "face_overlay_offset_y") curProf->faceOverlayOffsetY = ParseFloat(val, curProf->faceOverlayOffsetY);
        else if (key == "face_overlay_rotate") curProf->faceOverlayRotate = ParseFloat(val, curProf->faceOverlayRotate);
        else if (key == "face_overlay_flip_y") curProf->faceOverlayFlipY = ParseBool(val, curProf->faceOverlayFlipY);
        else if (key == "face_overlay_color") curProf->faceOverlayColor = EiemGlobalMaterials::ParseVec3(val, curProf->faceOverlayColor);
      } else if (sub == "Morphs") {
        const float w = ParseFloat(val, 0.f);
        if (std::fabs(w) > 1e-4f) curProf->morphWeights[key] = w;
      } else if (sub == "BlendShapes") {
        const float w = ParseFloat(val, 0.f);
        if (std::fabs(w) > 1e-3f) curProf->blendShapes[key] = w;
      }
    }
  }
  return cfg;
}

inline void WriteProfileIni(std::ostringstream& ss, const std::string& prefix, const Profile& prof) {
  ss << "[" << prefix << "Face]\n";
  ss << "enabled=" << (prof.enabled ? "true" : "false") << "\n";
  ss << "preset=" << prof.preset << "\n";
  ss << "emotion_enabled=" << (prof.emotionMapEnabled ? "true" : "false") << "\n";
  ss << "emotion_index=" << prof.emotionIndex << "\n";
  ss << "emotion_blend=" << prof.emotionBlend << "\n";
  ss << "eye_highlight_override=" << (prof.eyeHighlightOverride ? "true" : "false") << "\n";
  ss << "eye_highlight_enable=" << prof.eyeHighlightEnable << "\n";
  ss << "eye_highlight_boost=" << prof.eyeHighlightBoost << "\n";
  ss << "eye_highlight_tint=" << prof.eyeHighlightTint[0] << "," << prof.eyeHighlightTint[1] << "," << prof.eyeHighlightTint[2] << "\n";
  ss << "eye_tint_override=" << (prof.eyeTintOverride ? "true" : "false") << "\n";
  ss << "eye_hue=" << prof.eyeHue << "\n";
  ss << "eye_sat=" << prof.eyeSat << "\n";
  ss << "eye_val=" << prof.eyeVal << "\n";
  ss << "eye_tint_color=" << prof.eyeTintColor[0] << "," << prof.eyeTintColor[1] << "," << prof.eyeTintColor[2] << "\n";
  ss << "eye_roll=" << prof.eyeRollAmount << "\n";
  ss << "mouth_open=" << prof.mouthOpenAmount << "\n";
  ss << "tongue_out=" << prof.tongueOutAmount << "\n";
  ss << "heart_matcap=" << (prof.heartMatcapEnabled ? "true" : "false") << "\n";
  ss << "heart_use_matcap=" << (prof.heartEyeUseMatcap ? "true" : "false") << "\n";
  ss << "heart_matcap_intensity=" << prof.heartMatcapIntensity << "\n";
  ss << "heart_matcap_normal_scale=" << prof.heartMatcapNormalScale << "\n";
  ss << "heart_size=" << prof.heartSize << "\n";
  ss << "heart_flip_y=" << (prof.heartFlipY ? "true" : "false") << "\n";
  ss << "heart_offset_x=" << prof.heartOffsetX << "\n";
  ss << "heart_offset_y=" << prof.heartOffsetY << "\n";
  ss << "heart_pattern=" << prof.heartPattern << "\n";
  ss << "heart_color=" << prof.heartColor[0] << "," << prof.heartColor[1] << "," << prof.heartColor[2] << "\n";
  if (!prof.heartCustomTex.empty()) ss << "heart_custom_tex=" << prof.heartCustomTex << "\n";
  ss << "face_overlay_enabled=" << (prof.faceOverlayEnabled ? "true" : "false") << "\n";
  ss << "face_overlay_graffiti=" << (prof.faceOverlayGraffiti ? "true" : "false") << "\n";
  ss << "face_overlay_milk=" << (prof.faceOverlayMilk ? "true" : "false") << "\n";
  if (!prof.faceOverlayTex.empty()) ss << "face_overlay_tex=" << prof.faceOverlayTex << "\n";
  ss << "face_overlay_alpha=" << prof.faceOverlayAlpha << "\n";
  ss << "face_overlay_scale=" << prof.faceOverlayScale << "\n";
  ss << "face_overlay_offset_x=" << prof.faceOverlayOffsetX << "\n";
  ss << "face_overlay_offset_y=" << prof.faceOverlayOffsetY << "\n";
  ss << "face_overlay_rotate=" << prof.faceOverlayRotate << "\n";
  ss << "face_overlay_flip_y=" << (prof.faceOverlayFlipY ? "true" : "false") << "\n";
  ss << "face_overlay_color=" << prof.faceOverlayColor[0] << "," << prof.faceOverlayColor[1] << "," << prof.faceOverlayColor[2] << "\n";
  ss << "\n";
  if (!prof.morphWeights.empty()) {
    ss << "[" << prefix << "Morphs]\n";
    for (const auto& [k, v] : prof.morphWeights) {
      if (std::fabs(v) > 1e-4f) ss << k << "=" << v << "\n";
    }
    ss << "\n";
  }
  if (!prof.blendShapes.empty()) {
    ss << "[" << prefix << "BlendShapes]\n";
    for (const auto& [k, v] : prof.blendShapes) {
      if (std::fabs(v) > 1e-3f) ss << k << "=" << v << "\n";
    }
    ss << "\n";
  }
}

inline bool SaveConfigFile(const std::filesystem::path& path, const Config& cfg) {
  if (path.empty()) return false;
  std::ostringstream ss;
  ss << std::fixed << std::setprecision(4);
  ss << "[Global]\n";
  ss << "enabled=" << (cfg.masterEnabled ? "true" : "false") << "\n\n";
  WriteProfileIni(ss, "", cfg.global);
  for (const auto& [cid, prof] : cfg.perChar) {
    if (cid.empty() || !prof.HasAnyActive()) continue;
    WriteProfileIni(ss, "Char." + cid + ".", prof);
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
  std::shared_ptr<const FaceCatalog> catalog;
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
    bool anyFaceOv = snap.masterEnabled && (snap.global.enabled && snap.global.faceOverlayEnabled && (snap.global.faceOverlayGraffiti || snap.global.faceOverlayMilk || !snap.global.faceOverlayTex.empty()));
    bool anyEyeOv = snap.masterEnabled && (snap.global.enabled && snap.global.heartMatcapEnabled && !snap.global.heartEyeUseMatcap);
    if (snap.masterEnabled) {
      for (const auto& kv : snap.perChar) {
        if (kv.second.enabled && kv.second.faceOverlayEnabled && (kv.second.faceOverlayGraffiti || kv.second.faceOverlayMilk || !kv.second.faceOverlayTex.empty())) anyFaceOv = true;
        if (kv.second.enabled && kv.second.heartMatcapEnabled && !kv.second.heartEyeUseMatcap) anyEyeOv = true;
      }
    }
    if (!anyFaceOv) EiemEfmiBridge::ClearFaceOverlay();
    if (!anyEyeOv) EiemEfmiBridge::ClearEyeOverlay();
    return SaveConfigFile(path, snap);
  }
  void PublishCatalog(std::shared_ptr<const FaceCatalog> next) noexcept {
    std::atomic_store(&catalog, std::move(next));
  }
  std::shared_ptr<const FaceCatalog> ReadCatalog() const noexcept {
    return std::atomic_load(&catalog);
  }
  void RequestScan() noexcept {
    scanRequested.store(true, std::memory_order_release);
  }
};

} // namespace EiemFaceStudio
