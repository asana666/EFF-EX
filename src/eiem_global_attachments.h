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

namespace EiemGlobalAttachments {

inline bool IsValidGamePrefabSource(const std::string& src) {
  if (src.rfind("game:assets/", 0) != 0) return false;
  if (src.size() <= 19) return false; // "game:assets/" (12) + ".prefab" (7)
  const auto lower = EiemGlobalMaterials::LowerAscii(src);
  return lower.size() > 7 && lower.compare(lower.size() - 7, 7, ".prefab") == 0;
}

inline bool IsValidModEffectSource(const std::string& src) {
  if (src.rfind("mod:", 0) != 0) return false;
  const auto slash = src.find('/', 4);
  return slash != src.npos && slash > 4 && slash + 1 < src.size();
}

// EFF-EX: "part:<pkg>/<PartId>" = a Mod's skinned [Part] (Mesh + Material + shape animation),
// bound to the target character's own bones; pos/rot/scale adjust it in body space.
inline bool IsValidModPartSource(const std::string& src) {
  if (src.rfind("part:", 0) != 0) return false;
  const auto slash = src.find('/', 5);
  return slash != src.npos && slash > 5 && src.compare(slash + 1, 4, "Part") == 0 && slash + 5 < src.size();
}

inline bool IsValidSource(const std::string& src) {
  return IsValidModEffectSource(src) || IsValidGamePrefabSource(src) || IsValidModPartSource(src);
}

struct AttachRule {
  bool enabled = true;
  std::string label;
  std::string bonePath = "**/Bip001_Head";
  std::string source; // "mod:<pkg>/<eff>", "game:assets/.../*.prefab" or "part:<pkg>/<PartId>"
  std::array<float, 3> position{0.f, 0.f, 0.f};
  std::array<float, 3> rotation{0.f, 0.f, 0.f}; // Euler degrees XYZ
  std::array<float, 3> scale{1.f, 1.f, 1.f};
  bool uniformScale = true;

  bool Valid() const {
    return enabled && (!bonePath.empty() || IsValidModPartSource(source)) && IsValidSource(source);
  }
  bool operator==(const AttachRule& o) const {
    return enabled == o.enabled && label == o.label && bonePath == o.bonePath &&
           source == o.source && position == o.position && rotation == o.rotation &&
           scale == o.scale && uniformScale == o.uniformScale;
  }
};

struct Profile {
  std::vector<AttachRule> rules;
  bool HasAnyActive() const {
    for (const auto& r : rules) if (r.Valid()) return true;
    return false;
  }
  bool operator==(const Profile& o) const { return rules == o.rules; }
};

struct Config {
  bool masterEnabled = true;
  Profile global;
  std::map<std::string, Profile> perChar;
};

struct IniAttachRule {
  std::string id;
  std::string character;
  std::vector<std::string> bonePaths;
  std::string source;
  std::array<float, 3> position{0.f, 0.f, 0.f};
  std::array<float, 3> rotation{0.f, 0.f, 0.f};
  std::array<float, 3> scale{1.f, 1.f, 1.f};
  bool operator==(const IniAttachRule& o) const {
    return id == o.id && character == o.character && bonePaths == o.bonePaths &&
           source == o.source && position == o.position && rotation == o.rotation && scale == o.scale;
  }
};

struct Catalog {
  uint64_t generation = 0;
  std::vector<std::string> detectedCharacters;
  size_t activeMounted = 0;
  size_t pendingCount = 0;
  size_t failedCount = 0;
  std::string lastError;
  std::vector<std::string> availableParts;  // "part:<pkg>/<PartId>" of installed Format 3 Mods
  std::map<std::string, std::string> availablePartLabels;  // optional display name (e.g. Chinese Mod/Part label)
  std::set<std::string> dualBreastParts;    // live mounted parts detected as symmetric dual-breast (nipple piercings)
  std::string lastAlignMessage;             // latest Phase 3 auto-align status message
  uint64_t alignSeq = 0;
};

inline Config LoadConfigFile(const std::filesystem::path& path) {
  using EiemGlobalMaterials::LowerAscii;
  using EiemGlobalMaterials::ParseBool;
  using EiemGlobalMaterials::ParseVec3;
  using EiemGlobalMaterials::TrimLine;
  Config cfg;
  std::ifstream in(path, std::ios::binary);
  if (!in) return cfg;
  std::string line, section;
  AttachRule* cur = nullptr;
  while (std::getline(in, line)) {
    line = TrimLine(line);
    if (line.empty() || line[0] == ';' || line[0] == '#') continue;
    if (line.front() == '[' && line.back() == ']') {
      section = TrimLine(line.substr(1, line.size() - 2));
      cur = nullptr;
      if (section == "Global") continue;
      if (section.rfind("Char.", 0) == 0) {
        auto dot2 = section.find('.', 5);
        if (dot2 != section.npos && dot2 > 5) {
          auto charId = LowerAscii(section.substr(5, dot2 - 5));
          auto sub = section.substr(dot2 + 1);
          if (sub.rfind("Attach.", 0) == 0) {
            cfg.perChar[charId].rules.emplace_back();
            cur = &cfg.perChar[charId].rules.back();
          }
        }
      } else if (section.rfind("Attach.", 0) == 0) {
        cfg.global.rules.emplace_back();
        cur = &cfg.global.rules.back();
      }
      continue;
    }
    auto eq = line.find('=');
    if (eq == line.npos) continue;
    const auto key = TrimLine(line.substr(0, eq));
    const auto val = TrimLine(line.substr(eq + 1));
    if (section == "Global") {
      if (key == "enabled") cfg.masterEnabled = ParseBool(val, cfg.masterEnabled);
    } else if (cur) {
      if (key == "enabled") cur->enabled = ParseBool(val, true);
      else if (key == "label") cur->label = val;
      else if (key == "bone") cur->bonePath = val;
      else if (key == "source") cur->source = val;
      else if (key == "pos") cur->position = ParseVec3(val, cur->position);
      else if (key == "rot") cur->rotation = ParseVec3(val, cur->rotation);
      else if (key == "scale") cur->scale = ParseVec3(val, cur->scale);
      else if (key == "uniform_scale") cur->uniformScale = ParseBool(val, true);
    }
  }
  return cfg;
}

inline void WriteProfileIni(std::ostringstream& ss, const std::string& prefix, const Profile& prof) {
  for (size_t i = 0; i < prof.rules.size(); ++i) {
    const auto& r = prof.rules[i];
    if (r.bonePath.empty() && r.source.empty()) continue;
    ss << "[" << prefix << "Attach." << i << "]\n";
    ss << "enabled=" << (r.enabled ? "true" : "false") << "\n";
    if (!r.label.empty()) ss << "label=" << r.label << "\n";
    ss << "bone=" << r.bonePath << "\n";
    ss << "source=" << r.source << "\n";
    ss << "pos=" << r.position[0] << "," << r.position[1] << "," << r.position[2] << "\n";
    ss << "rot=" << r.rotation[0] << "," << r.rotation[1] << "," << r.rotation[2] << "\n";
    ss << "scale=" << r.scale[0] << "," << r.scale[1] << "," << r.scale[2] << "\n";
    ss << "uniform_scale=" << (r.uniformScale ? "true" : "false") << "\n\n";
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
    if (cid.empty() || prof.rules.empty()) continue;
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

inline std::string ExportIniRules(const Config& cfg) {
  std::ostringstream ss;
  ss << std::fixed << std::setprecision(4);
  ss << "; Generated by EFF Tier 2 Global Bone Attachments\n";
  ss << "; Paste into a type=logic mod.ini (e.g. EFF-Functions/mod.ini)\n\n";
  size_t idx = 0;
  auto emitProf = [&](const std::string& charId, const Profile& prof) {
    for (const auto& r : prof.rules) {
      if (!r.Valid()) continue;
      ss << "[RuleGlobalAttach_" << (++idx) << "]\n";
      ss << "scope=global\n";
      ss << "target=game.character.bones\n";
      if (!charId.empty()) ss << "character=" << charId << "\n";
      ss << "match=" << r.bonePath << "\n";
      ss << "do=attach " << r.source
         << " pos=" << r.position[0] << "," << r.position[1] << "," << r.position[2]
         << " rot=" << r.rotation[0] << "," << r.rotation[1] << "," << r.rotation[2]
         << " scale=" << r.scale[0] << "," << r.scale[1] << "," << r.scale[2] << "\n\n";
    }
  };
  emitProf("", cfg.global);
  for (const auto& [cid, prof] : cfg.perChar) {
    if (!cid.empty()) emitProf(cid, prof);
  }
  return ss.str();
}

struct AutoAlignRequest {
  std::string character;  // empty = global profile
  int ruleIndex = -1;     // -1 = align all part: rules in this profile
  int zoneOverride = 0;   // 0=auto, 1=crotch, 2=breast, 3=back, 4=neck, 5=head, 6=limb
};

class Store {
  mutable std::mutex mutex;
  Config config;
  std::shared_ptr<const Catalog> catalog;
  std::vector<AutoAlignRequest> alignRequests;
public:
  std::filesystem::path configPath;
  std::atomic<uint64_t> revision{1};
  std::atomic<bool> scanRequested{false};
  std::atomic<bool> hasAlignRequest{false};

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
  void PublishCatalog(std::shared_ptr<const Catalog> next) noexcept {
    std::atomic_store(&catalog, std::move(next));
  }
  std::shared_ptr<const Catalog> ReadCatalog() const noexcept {
    return std::atomic_load(&catalog);
  }
  void RequestScan() noexcept {
    scanRequested.store(true, std::memory_order_release);
  }
  void RequestAutoAlign(const std::string& character, int ruleIndex = -1, int zoneOverride = 0) {
    {
      std::lock_guard<std::mutex> lock(mutex);
      alignRequests.push_back({character, ruleIndex, zoneOverride});
    }
    hasAlignRequest.store(true, std::memory_order_release);
  }
  std::vector<AutoAlignRequest> TakeAutoAlignRequests() {
    std::vector<AutoAlignRequest> out;
    if (!hasAlignRequest.exchange(false, std::memory_order_acq_rel)) return out;
    std::lock_guard<std::mutex> lock(mutex);
    out.swap(alignRequests);
    return out;
  }
};

} // namespace EiemGlobalAttachments
