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

namespace EiemBodySculpt {

struct CustomBoneRule {
  bool enabled = true;
  std::string bonePath; // Exact relative path or "**/BoneName" or "**/Parent/BoneName"
  std::array<float, 3> scale{1.f, 1.f, 1.f};
  std::array<float, 3> posOffset{0.f, 0.f, 0.f};
  std::array<float, 3> rotEuler{0.f, 0.f, 0.f}; // Degrees (XYZ)
  bool uniformScale = true;
  bool counterScaleChildren = false;

  bool IsNeutral() const {
    using EiemGlobalMaterials::Nearly;
    return Nearly(scale[0], 1.f) && Nearly(scale[1], 1.f) && Nearly(scale[2], 1.f) &&
           Nearly(posOffset[0], 0.f) && Nearly(posOffset[1], 0.f) && Nearly(posOffset[2], 0.f) &&
           Nearly(rotEuler[0], 0.f) && Nearly(rotEuler[1], 0.f) && Nearly(rotEuler[2], 0.f);
  }
  bool operator==(const CustomBoneRule& o) const {
    return enabled == o.enabled && bonePath == o.bonePath && scale == o.scale &&
           posOffset == o.posOffset && rotEuler == o.rotEuler &&
           uniformScale == o.uniformScale && counterScaleChildren == o.counterScaleChildren;
  }
};

struct QuickBody {
  bool enabled = false;
  bool counterScaleChildren = true;

  // Overall / Head
  float heightScale = 1.f;   // 0.70 .. 1.30 (uniform on skeleton root)
  float headScale = 1.f;     // 0.65 .. 1.40 (uniform on Bip001_Head)
  float shoulderWidth = 1.f; // 0.75 .. 1.30 (offset / scale on clavicles)

  // Chest / Bust
  float bustScale = 1.f;     // 0.50 .. 2.20 (uniform scale on breast bones)
  float bustDepth = 0.f;     // -0.05 .. +0.08 (root +Z forward offset)
  float bustSpacing = 0.f;   // -0.05 .. +0.05 (root +/-X outward offset)
  float bustHeight = 0.f;    // -0.05 .. +0.05 (root +Y upward offset)

  // Torso / Waist
  float waistScale = 1.f;    // 0.60 .. 1.40 (cross-section scale on Spine/Spine1)

  // Glute / Hips
  float gluteScale = 1.f;    // 0.50 .. 2.20 (uniform scale on glute/hip-minus bones)
  float gluteDepth = 0.f;    // -0.05 .. +0.08 (root -Z backward offset)
  float hipWidth = 1.f;      // 0.75 .. 1.35 (cross-section scale on Pelvis)

  // Legs
  float thighGirth = 1.f;    // 0.65 .. 1.50 (cross-section scale on Thigh)
  float calfGirth = 1.f;     // 0.65 .. 1.50 (cross-section scale on Calf)
  float legLength = 1.f;     // 0.85 .. 1.25 (longitudinal scale on Thigh + Calf)

  bool HasAnyActive() const {
    if (!enabled) return false;
    using EiemGlobalMaterials::Nearly;
    return !Nearly(heightScale, 1.f) || !Nearly(headScale, 1.f) || !Nearly(shoulderWidth, 1.f) ||
           !Nearly(bustScale, 1.f) || !Nearly(bustDepth, 0.f) || !Nearly(bustSpacing, 0.f) ||
           !Nearly(bustHeight, 0.f) || !Nearly(waistScale, 1.f) || !Nearly(gluteScale, 1.f) ||
           !Nearly(gluteDepth, 0.f) || !Nearly(hipWidth, 1.f) || !Nearly(thighGirth, 1.f) ||
           !Nearly(calfGirth, 1.f) || !Nearly(legLength, 1.f);
  }
  bool operator==(const QuickBody& o) const {
    return enabled == o.enabled && counterScaleChildren == o.counterScaleChildren &&
           heightScale == o.heightScale && headScale == o.headScale && shoulderWidth == o.shoulderWidth &&
           bustScale == o.bustScale && bustDepth == o.bustDepth && bustSpacing == o.bustSpacing &&
           bustHeight == o.bustHeight && waistScale == o.waistScale && gluteScale == o.gluteScale &&
           gluteDepth == o.gluteDepth && hipWidth == o.hipWidth && thighGirth == o.thighGirth &&
           calfGirth == o.calfGirth && legLength == o.legLength;
  }
};

struct Profile {
  QuickBody quick;
  std::vector<CustomBoneRule> custom;

  bool HasAnyActive() const {
    if (quick.HasAnyActive()) return true;
    for (const auto& c : custom) {
      if (c.enabled && !c.bonePath.empty() && !c.IsNeutral()) return true;
    }
    return false;
  }
  bool operator==(const Profile& o) const {
    return quick == o.quick && custom == o.custom;
  }
};

struct Config {
  bool masterEnabled = true;
  Profile global;
  std::map<std::string, Profile> perChar;
};

// Runtime bone probe snapshot published from game thread -> UI thread
struct ProbedBone {
  std::string name;
  std::string relPath;
  std::string parentName;
  std::string semanticTag; // e.g. "bust_L", "glute_R", "waist", "head", "thigh_L", ""
  bool skinned = false;
  std::array<float, 3> localPos{0.f, 0.f, 0.f};
  std::array<float, 3> localScale{1.f, 1.f, 1.f};
};

struct CharacterBones {
  std::string character;
  std::string rootName;
  bool isPreview = false;
  bool isVisible = false;
  size_t totalBones = 0;
  size_t bustBones = 0;
  size_t gluteBones = 0;
  bool hasWaist = false;
  bool hasLegs = false;
  int spineAxis = 0, thighAxis = 0, calfAxis = 0;
  std::vector<ProbedBone> bones;
};

struct BoneCatalog {
  uint64_t generation = 0;
  std::vector<std::string> detectedCharacters;
  std::vector<CharacterBones> characters;
};

// Compiled INI rule from type=logic mod.ini (scope=global, target=game.character.bones)
struct IniBoneRule {
  std::string id;
  std::string character; // "" = all characters
  std::vector<std::string> paths;
  std::array<float, 3> scale{1.f, 1.f, 1.f};
  std::array<float, 3> posOffset{0.f, 0.f, 0.f};
  std::array<float, 3> rotEuler{0.f, 0.f, 0.f};
  bool counterScaleChildren = false;
  bool operator==(const IniBoneRule& o) const {
    return id == o.id && character == o.character && paths == o.paths &&
           scale == o.scale && posOffset == o.posOffset && rotEuler == o.rotEuler &&
           counterScaleChildren == o.counterScaleChildren;
  }
};

inline void ParseProfileField(Profile& prof, const std::string& sub, CustomBoneRule* curCustom,
                              const std::string& key, const std::string& val) {
  using EiemGlobalMaterials::ParseBool;
  using EiemGlobalMaterials::ParseFloat;
  using EiemGlobalMaterials::ParseVec3;
  auto& q = prof.quick;
  if (sub == "Quick") {
    if (key == "enabled") q.enabled = ParseBool(val, q.enabled);
    else if (key == "counter_scale_children") q.counterScaleChildren = ParseBool(val, q.counterScaleChildren);
    else if (key == "height") q.heightScale = ParseFloat(val, q.heightScale);
    else if (key == "head") q.headScale = ParseFloat(val, q.headScale);
    else if (key == "shoulder") q.shoulderWidth = ParseFloat(val, q.shoulderWidth);
    else if (key == "bust_scale") q.bustScale = ParseFloat(val, q.bustScale);
    else if (key == "bust_depth") q.bustDepth = ParseFloat(val, q.bustDepth);
    else if (key == "bust_spacing") q.bustSpacing = ParseFloat(val, q.bustSpacing);
    else if (key == "bust_height") q.bustHeight = ParseFloat(val, q.bustHeight);
    else if (key == "waist") q.waistScale = ParseFloat(val, q.waistScale);
    else if (key == "glute_scale") q.gluteScale = ParseFloat(val, q.gluteScale);
    else if (key == "glute_depth") q.gluteDepth = ParseFloat(val, q.gluteDepth);
    else if (key == "hip_width") q.hipWidth = ParseFloat(val, q.hipWidth);
    else if (key == "thigh_girth") q.thighGirth = ParseFloat(val, q.thighGirth);
    else if (key == "calf_girth") q.calfGirth = ParseFloat(val, q.calfGirth);
    else if (key == "leg_length") q.legLength = ParseFloat(val, q.legLength);
  } else if (curCustom) {
    if (key == "enabled") curCustom->enabled = ParseBool(val, true);
    else if (key == "bone") curCustom->bonePath = val;
    else if (key == "scale") curCustom->scale = ParseVec3(val, curCustom->scale);
    else if (key == "pos") curCustom->posOffset = ParseVec3(val, curCustom->posOffset);
    else if (key == "rot") curCustom->rotEuler = ParseVec3(val, curCustom->rotEuler);
    else if (key == "uniform_scale") curCustom->uniformScale = ParseBool(val, true);
    else if (key == "counter_scale_children") curCustom->counterScaleChildren = ParseBool(val, false);
  }
}

inline Config LoadConfigFile(const std::filesystem::path& path) {
  using EiemGlobalMaterials::LowerAscii;
  using EiemGlobalMaterials::ParseBool;
  using EiemGlobalMaterials::TrimLine;
  Config cfg;
  std::ifstream in(path, std::ios::binary);
  if (!in) return cfg;
  std::string line, section, sub;
  Profile* curProf = nullptr;
  CustomBoneRule* curCustom = nullptr;
  while (std::getline(in, line)) {
    line = TrimLine(line);
    if (line.empty() || line[0] == ';' || line[0] == '#') continue;
    if (line.front() == '[' && line.back() == ']') {
      section = TrimLine(line.substr(1, line.size() - 2));
      curProf = nullptr;
      curCustom = nullptr;
      sub.clear();
      if (section == "Global") continue;
      if (section.rfind("Char.", 0) == 0) {
        auto dot2 = section.find('.', 5);
        if (dot2 != section.npos && dot2 > 5) {
          auto charId = LowerAscii(section.substr(5, dot2 - 5));
          sub = section.substr(dot2 + 1);
          curProf = &cfg.perChar[charId];
          if (sub.rfind("Bone.", 0) == 0) {
            curProf->custom.emplace_back();
            curCustom = &curProf->custom.back();
          }
        }
      } else {
        sub = section;
        curProf = &cfg.global;
        if (sub.rfind("Bone.", 0) == 0) {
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
    } else if (curProf) {
      ParseProfileField(*curProf, sub, curCustom, key, val);
    }
  }
  return cfg;
}

inline void WriteProfileIni(std::ostringstream& ss, const std::string& prefix, const Profile& prof) {
  const auto& q = prof.quick;
  ss << "[" << prefix << "Quick]\n";
  ss << "enabled=" << (q.enabled ? "true" : "false") << "\n";
  ss << "counter_scale_children=" << (q.counterScaleChildren ? "true" : "false") << "\n";
  ss << "height=" << q.heightScale << "\n";
  ss << "head=" << q.headScale << "\n";
  ss << "shoulder=" << q.shoulderWidth << "\n";
  ss << "bust_scale=" << q.bustScale << "\n";
  ss << "bust_depth=" << q.bustDepth << "\n";
  ss << "bust_spacing=" << q.bustSpacing << "\n";
  ss << "bust_height=" << q.bustHeight << "\n";
  ss << "waist=" << q.waistScale << "\n";
  ss << "glute_scale=" << q.gluteScale << "\n";
  ss << "glute_depth=" << q.gluteDepth << "\n";
  ss << "hip_width=" << q.hipWidth << "\n";
  ss << "thigh_girth=" << q.thighGirth << "\n";
  ss << "calf_girth=" << q.calfGirth << "\n";
  ss << "leg_length=" << q.legLength << "\n\n";

  for (size_t i = 0; i < prof.custom.size(); ++i) {
    const auto& c = prof.custom[i];
    if (c.bonePath.empty()) continue;
    ss << "[" << prefix << "Bone." << i << "]\n";
    ss << "enabled=" << (c.enabled ? "true" : "false") << "\n";
    ss << "bone=" << c.bonePath << "\n";
    ss << "scale=" << c.scale[0] << "," << c.scale[1] << "," << c.scale[2] << "\n";
    ss << "pos=" << c.posOffset[0] << "," << c.posOffset[1] << "," << c.posOffset[2] << "\n";
    ss << "rot=" << c.rotEuler[0] << "," << c.rotEuler[1] << "," << c.rotEuler[2] << "\n";
    ss << "uniform_scale=" << (c.uniformScale ? "true" : "false") << "\n";
    ss << "counter_scale_children=" << (c.counterScaleChildren ? "true" : "false") << "\n\n";
  }
}

inline bool SaveConfigFile(const std::filesystem::path& path, const Config& cfg) {
  if (path.empty()) return false;
  std::ostringstream ss;
  ss << std::fixed << std::setprecision(4);
  ss << "[Global]\n";
  ss << "enabled=" << (cfg.masterEnabled ? "true" : "false") << "\n\n";
  WriteProfileIni(ss, "", cfg.global);
  for (const auto& [charId, prof] : cfg.perChar) {
    if (charId.empty() || (!prof.HasAnyActive() && prof.custom.empty())) continue;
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

inline std::string ExportIniRules(const Config& cfg) {
  using EiemGlobalMaterials::Nearly;
  std::ostringstream ss;
  ss << std::fixed << std::setprecision(4);
  ss << "; Generated by EFF Tier 2 Body Sculpt Studio\n";
  ss << "; Paste into a type=logic mod.ini (e.g. EFF-Functions/mod.ini)\n\n";
  size_t idx = 0;
  const auto emitProfile = [&](const std::string& charId, const Profile& prof) {
    const auto emit = [&](const std::string& match, std::array<float, 3> sc,
                          std::array<float, 3> pos, std::array<float, 3> rot) {
      ss << "[RuleBodySculpt_" << (++idx) << "]\n";
      ss << "scope=global\n";
      ss << "target=game.character.bones\n";
      if (!charId.empty()) ss << "character=" << charId << "\n";
      ss << "match=" << match << "\n";
      ss << "do=\n";
      if (!Nearly(sc[0], 1.f) || !Nearly(sc[1], 1.f) || !Nearly(sc[2], 1.f))
        ss << "    target.scale *= " << sc[0] << ", " << sc[1] << ", " << sc[2] << "\n";
      if (!Nearly(pos[0], 0.f) || !Nearly(pos[1], 0.f) || !Nearly(pos[2], 0.f))
        ss << "    target.position += " << pos[0] << ", " << pos[1] << ", " << pos[2] << "\n";
      if (!Nearly(rot[0], 0.f) || !Nearly(rot[1], 0.f) || !Nearly(rot[2], 0.f))
        ss << "    target.rotation += " << rot[0] << ", " << rot[1] << ", " << rot[2] << "\n";
      ss << "\n";
    };
    const auto& q = prof.quick;
    if (q.enabled) {
      if (!Nearly(q.headScale, 1.f))
        emit("**/Bip001_Neck/Bip001_Head", {q.headScale, q.headScale, q.headScale}, {0, 0, 0}, {0, 0, 0});
      if (!Nearly(q.bustScale, 1.f))
        emit("**/Bip001_Spine2/xiong_L_0_skin_jnt, **/Bip001_Spine2/xiong_R_0_skin_jnt, "
             "**/Bip001_Spine2/L_breast_01_jnt, **/Bip001_Spine2/R_breast_01_jnt, "
             "**/Bip001_Spine2/breast_L_01_jnt, **/Bip001_Spine2/breast_R_01_jnt, "
             "**/Bip001_Spine2/breast_base_L_a_01_jnt, **/Bip001_Spine2/breast_base_R_a_01_jnt",
             {q.bustScale, q.bustScale, q.bustScale}, {0, 0, 0}, {0, 0, 0});
      if (!Nearly(q.gluteScale, 1.f))
        emit("**/Bip001_L_Thigh/Bip001_L_Thigh_ty_minus, **/Bip001_R_Thigh/Bip001_R_Thigh_ty_minus, "
             "**/Bip001_L_Thigh/Bip_L_Thigh_ty_minus, **/Bip001_R_Thigh/Bip_R_Thigh_ty_minus, "
             "**/Bip001_LThighTwist/corrective_Hip_L_ty_minus, **/Bip001_RThighTwist/corrective_Hip_R_ty_minus",
             {q.gluteScale, q.gluteScale, q.gluteScale}, {0, 0, 0}, {0, 0, 0});
    }
    for (const auto& c : prof.custom) {
      if (!c.enabled || c.bonePath.empty() || c.IsNeutral()) continue;
      emit(c.bonePath, c.scale, c.posOffset, c.rotEuler);
    }
  };
  emitProfile("", cfg.global);
  for (const auto& [cid, prof] : cfg.perChar) {
    if (!cid.empty()) emitProfile(cid, prof);
  }
  return ss.str();
}

class Store {
  mutable std::mutex mutex;
  Config config;
  std::shared_ptr<const BoneCatalog> catalog;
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
    return SaveConfigFile(path, snap);
  }
  void PublishCatalog(std::shared_ptr<const BoneCatalog> next) noexcept {
    std::atomic_store(&catalog, std::move(next));
  }
  std::shared_ptr<const BoneCatalog> ReadCatalog() const noexcept {
    return std::atomic_load(&catalog);
  }
  void RequestScan() noexcept {
    scanRequested.store(true, std::memory_order_release);
  }
};

} // namespace EiemBodySculpt
