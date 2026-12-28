#pragma once
#include "eiem_global_materials.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <string>

namespace EiemPhysicsStudio {

struct ChestPhysics {
  bool enabled = true;                 // Master secondary physics switch ($motion_enabled)
  float blend = 0.82f;                 // [0, 1]
  float worldInertia = 0.0f;           // [0, 1]
  float previewWorldInertia = 0.40f;   // [0, 1]
  float localInertia = 0.90f;          // [0, 1]
  float worldInertiaSmoothing = 0.72f; // [0, 1]
  float damping = 0.18f;               // [0, 1]
  float restoration = 0.24f;           // [0, 1]
  float maxAngle = 12.0f;              // [0, 180] deg
  float maxDistance = 5.0f;            // [0.01, 5.0] m
  float previewMaxDistance = 5.0f;     // [0.01, 5.0] m
  float gravity = 0.0f;                // [0, 10]

  bool operator==(const ChestPhysics& o) const {
    using EiemGlobalMaterials::Nearly;
    return enabled == o.enabled && Nearly(blend, o.blend) && Nearly(worldInertia, o.worldInertia) &&
           Nearly(previewWorldInertia, o.previewWorldInertia) && Nearly(localInertia, o.localInertia) &&
           Nearly(worldInertiaSmoothing, o.worldInertiaSmoothing) && Nearly(damping, o.damping) &&
           Nearly(restoration, o.restoration) && Nearly(maxAngle, o.maxAngle) &&
           Nearly(maxDistance, o.maxDistance) && Nearly(previewMaxDistance, o.previewMaxDistance) &&
           Nearly(gravity, o.gravity);
  }
  bool operator!=(const ChestPhysics& o) const { return !(*this == o); }
};

struct GlutePhysics {
  bool enabled = true;                 // ($glute_enabled)
  float blend = 1.0f;                  // [0, 1]
  float gravity = 1.0f;                // [0, 10]
  float worldInertia = 0.95f;          // [0, 1]
  float previewWorldInertia = 0.85f;   // [0, 1]
  float localInertia = 1.0f;           // [0, 1]
  float worldInertiaSmoothing = 0.25f; // [0, 1]
  float damping = 0.03f;               // [0, 1]
  float restoration = 0.04f;           // [0, 1]
  float maxAngle = 90.0f;              // [0, 180] deg
  float poseRatio = 0.75f;             // [0, 1]
  float maxDistance = 5.0f;            // [0.01, 5.0] m
  float previewMaxDistance = 5.0f;     // [0.01, 5.0] m

  bool operator==(const GlutePhysics& o) const {
    using EiemGlobalMaterials::Nearly;
    return enabled == o.enabled && Nearly(blend, o.blend) && Nearly(gravity, o.gravity) &&
           Nearly(worldInertia, o.worldInertia) && Nearly(previewWorldInertia, o.previewWorldInertia) &&
           Nearly(localInertia, o.localInertia) && Nearly(worldInertiaSmoothing, o.worldInertiaSmoothing) &&
           Nearly(damping, o.damping) && Nearly(restoration, o.restoration) &&
           Nearly(maxAngle, o.maxAngle) && Nearly(poseRatio, o.poseRatio) &&
           Nearly(maxDistance, o.maxDistance) && Nearly(previewMaxDistance, o.previewMaxDistance);
  }
  bool operator!=(const GlutePhysics& o) const { return !(*this == o); }
};

struct BounceGait {
  float freq = 2.8f;        // [1.0, 8.0] Hz
  float damping = 4.5f;     // [0.0, 20.0]
  float impulse = 0.85f;    // [0.1, 2.5]
  float maxOffsetCm = 6.0f; // [0.0, 20.0] cm
  float stepHz = 1.5f;      // [0.6, 5.0] Hz

  bool operator==(const BounceGait& o) const {
    using EiemGlobalMaterials::Nearly;
    return Nearly(freq, o.freq) && Nearly(damping, o.damping) && Nearly(impulse, o.impulse) &&
           Nearly(maxOffsetCm, o.maxOffsetCm) && Nearly(stepHz, o.stepHz);
  }
  bool operator!=(const BounceGait& o) const { return !(*this == o); }
};

struct GluteBounce {
  bool enabled = true;
  float idleDecay = 10.0f;      // [1.0, 30.0]
  float runThreshold = 2.6f;    // [1.0, 5.0] m/s
  float sprintThreshold = 4.4f; // [2.0, 8.0] m/s
  BounceGait walk{2.8f, 4.5f, 0.85f, 6.0f, 1.5f};
  BounceGait run{3.2f, 3.5f, 1.25f, 8.0f, 1.6f};
  BounceGait sprint{3.6f, 4.0f, 1.50f, 10.0f, 1.8f};

  bool operator==(const GluteBounce& o) const {
    using EiemGlobalMaterials::Nearly;
    return enabled == o.enabled && Nearly(idleDecay, o.idleDecay) &&
           Nearly(runThreshold, o.runThreshold) && Nearly(sprintThreshold, o.sprintThreshold) &&
           walk == o.walk && run == o.run && sprint == o.sprint;
  }
  bool operator!=(const GluteBounce& o) const { return !(*this == o); }
};

struct Profile {
  bool enabled = false;
  ChestPhysics chest;
  GlutePhysics glute;
  GluteBounce bounce;

  bool HasAnyActive() const noexcept { return enabled && (chest.enabled || glute.enabled); }
  bool IsDefault() const { return *this == Profile{}; }
  void ApplyPreset(const Profile& preset) {
    const bool keepEnabled = enabled;
    *this = preset;
    enabled = keepEnabled;
  }
  bool operator==(const Profile& o) const {
    return enabled == o.enabled && chest == o.chest && glute == o.glute && bounce == o.bounce;
  }
  bool operator!=(const Profile& o) const { return !(*this == o); }
};

struct Config {
  bool masterEnabled = false;
  Profile global;
  std::map<std::string, Profile> perChar;

  const Profile* ResolveFor(const std::string& code) const noexcept {
    if (!masterEnabled) return nullptr;
    if (!code.empty()) {
      if (auto it = perChar.find(code); it != perChar.end()) {
        return it->second.HasAnyActive() ? &it->second : nullptr;
      }
    }
    return global.HasAnyActive() ? &global : nullptr;
  }
  bool AnyChestActive() const noexcept {
    if (!masterEnabled) return false;
    if (global.enabled && global.chest.enabled) return true;
    for (const auto& [cid, p] : perChar) {
      if (p.enabled && p.chest.enabled) return true;
    }
    return false;
  }
  bool AnyGluteActive() const noexcept {
    if (!masterEnabled) return false;
    if (global.enabled && global.glute.enabled) return true;
    for (const auto& [cid, p] : perChar) {
      if (p.enabled && p.glute.enabled) return true;
    }
    return false;
  }
  bool Active() const noexcept { return AnyChestActive() || AnyGluteActive(); }
  bool Allows(const std::string& code) const noexcept { return ResolveFor(code) != nullptr; }
  bool operator==(const Config& o) const {
    return masterEnabled == o.masterEnabled && global == o.global && perChar == o.perChar;
  }
  bool operator!=(const Config& o) const { return !(*this == o); }
};

inline Profile PresetDefault() { return Profile{}; }

inline Profile PresetJelly() {
  Profile p;
  p.chest.enabled = true;
  p.chest.blend = 0.95f;
  p.chest.worldInertia = 0.45f;
  p.chest.previewWorldInertia = 0.70f;
  p.chest.localInertia = 0.90f;
  p.chest.worldInertiaSmoothing = 0.72f;
  p.chest.damping = 0.18f;
  p.chest.restoration = 0.24f;
  p.chest.maxAngle = 21.0f;
  p.chest.maxDistance = 5.0f;
  p.chest.previewMaxDistance = 5.0f;
  p.glute.enabled = true;
  p.glute.blend = 1.0f;
  p.glute.gravity = 1.02f;
  p.glute.worldInertia = 1.0f;
  p.glute.previewWorldInertia = 0.85f;
  p.glute.localInertia = 1.0f;
  p.glute.worldInertiaSmoothing = 0.01f;
  p.glute.damping = 0.017f;
  p.glute.restoration = 0.077f;
  p.glute.maxAngle = 50.0f;
  p.glute.poseRatio = 0.022f;
  p.glute.maxDistance = 5.0f;
  p.glute.previewMaxDistance = 5.0f;
  p.bounce.enabled = true;
  p.bounce.idleDecay = 5.61f;
  p.bounce.runThreshold = 2.6f;
  p.bounce.sprintThreshold = 4.4f;
  p.bounce.walk = {3.0f, 3.91f, 1.0f, 6.0f, 1.5f};
  p.bounce.run = {3.2f, 3.5f, 1.25f, 8.0f, 1.6f};
  p.bounce.sprint = {3.6f, 4.0f, 1.50f, 10.0f, 1.8f};
  return p;
}

inline Profile PresetSubtle() {
  Profile p;
  p.chest.enabled = true;
  p.chest.blend = 0.70f;
  p.chest.worldInertia = 0.10f;
  p.chest.previewWorldInertia = 0.35f;
  p.chest.maxAngle = 10.0f;
  p.chest.damping = 0.24f;
  p.chest.restoration = 0.32f;
  p.glute.enabled = true;
  p.glute.blend = 0.80f;
  p.glute.gravity = 0.6f;
  p.glute.worldInertia = 0.75f;
  p.glute.damping = 0.10f;
  p.glute.restoration = 0.12f;
  p.glute.maxAngle = 35.0f;
  p.glute.poseRatio = 0.82f;
  p.bounce.enabled = true;
  p.bounce.idleDecay = 12.0f;
  p.bounce.walk = {2.6f, 5.5f, 0.50f, 3.5f, 1.5f};
  p.bounce.run = {3.0f, 4.5f, 0.75f, 5.0f, 1.6f};
  p.bounce.sprint = {3.4f, 5.0f, 0.95f, 6.5f, 1.8f};
  return p;
}

inline void ClampProfile(Profile& prof) {
  auto& ch = prof.chest;
  ch.blend = std::clamp(ch.blend, 0.f, 1.f);
  ch.worldInertia = std::clamp(ch.worldInertia, 0.f, 1.f);
  ch.previewWorldInertia = std::clamp(ch.previewWorldInertia, 0.f, 1.f);
  ch.localInertia = std::clamp(ch.localInertia, 0.f, 1.f);
  ch.worldInertiaSmoothing = std::clamp(ch.worldInertiaSmoothing, 0.f, 1.f);
  ch.damping = std::clamp(ch.damping, 0.f, 1.f);
  ch.restoration = std::clamp(ch.restoration, 0.f, 1.f);
  ch.maxAngle = std::clamp(ch.maxAngle, 0.f, 180.f);
  ch.maxDistance = std::clamp(ch.maxDistance, 0.01f, 5.0f);
  ch.previewMaxDistance = std::clamp(ch.previewMaxDistance, 0.01f, 5.0f);
  ch.gravity = std::clamp(ch.gravity, 0.f, 10.f);

  auto& gl = prof.glute;
  gl.blend = std::clamp(gl.blend, 0.f, 1.f);
  gl.gravity = std::clamp(gl.gravity, 0.f, 10.f);
  gl.worldInertia = std::clamp(gl.worldInertia, 0.f, 1.f);
  gl.previewWorldInertia = std::clamp(gl.previewWorldInertia, 0.f, 1.f);
  gl.localInertia = std::clamp(gl.localInertia, 0.f, 1.f);
  gl.worldInertiaSmoothing = std::clamp(gl.worldInertiaSmoothing, 0.f, 1.f);
  gl.damping = std::clamp(gl.damping, 0.f, 1.f);
  gl.restoration = std::clamp(gl.restoration, 0.f, 1.f);
  gl.maxAngle = std::clamp(gl.maxAngle, 0.f, 180.f);
  gl.poseRatio = std::clamp(gl.poseRatio, 0.f, 1.f);
  gl.maxDistance = std::clamp(gl.maxDistance, 0.01f, 5.0f);
  gl.previewMaxDistance = std::clamp(gl.previewMaxDistance, 0.01f, 5.0f);

  auto& bn = prof.bounce;
  bn.idleDecay = std::clamp(bn.idleDecay, 1.f, 30.f);
  bn.runThreshold = std::clamp(bn.runThreshold, 1.f, 5.f);
  bn.sprintThreshold = std::clamp(bn.sprintThreshold, 2.f, 8.f);
  if (bn.sprintThreshold < bn.runThreshold + 0.2f) bn.sprintThreshold = std::min(8.f, bn.runThreshold + 0.2f);
  auto clampGait = [](BounceGait& g) {
    g.freq = std::clamp(g.freq, 1.f, 8.f);
    g.damping = std::clamp(g.damping, 0.f, 20.f);
    g.impulse = std::clamp(g.impulse, 0.1f, 2.5f);
    g.maxOffsetCm = std::clamp(g.maxOffsetCm, 0.f, 20.f);
    g.stepHz = std::clamp(g.stepHz, 0.6f, 5.f);
  };
  clampGait(bn.walk);
  clampGait(bn.run);
  clampGait(bn.sprint);
}

inline void ClampConfig(Config& cfg) {
  ClampProfile(cfg.global);
  for (auto it = cfg.perChar.begin(); it != cfg.perChar.end();) {
    if (it->first.empty()) it = cfg.perChar.erase(it);
    else { ClampProfile(it->second); ++it; }
  }
}

inline Config LoadConfigFile(const std::filesystem::path& path) {
  using EiemGlobalMaterials::ParseBool;
  using EiemGlobalMaterials::ParseFloat;
  using EiemGlobalMaterials::TrimLine;
  Config cfg;
  std::ifstream in(path, std::ios::binary);
  if (!in) return cfg;
  std::string line, section;
  std::set<std::string> legacyChars;
  auto parseGait = [](BounceGait& g, const std::string& key, const std::string& val) {
    if (key == "freq") g.freq = ParseFloat(val, g.freq);
    else if (key == "damping") g.damping = ParseFloat(val, g.damping);
    else if (key == "impulse") g.impulse = ParseFloat(val, g.impulse);
    else if (key == "max_offset_cm") g.maxOffsetCm = ParseFloat(val, g.maxOffsetCm);
    else if (key == "step_hz") g.stepHz = ParseFloat(val, g.stepHz);
  };
  auto parseProfileSection = [&](Profile& prof, const std::string& sub, const std::string& key, const std::string& val) {
    if (sub.empty()) {
      if (key == "enabled") prof.enabled = ParseBool(val, prof.enabled);
    } else if (sub == "Chest") {
      auto& ch = prof.chest;
      if (key == "enabled") ch.enabled = ParseBool(val, ch.enabled);
      else if (key == "blend") ch.blend = ParseFloat(val, ch.blend);
      else if (key == "world_inertia") ch.worldInertia = ParseFloat(val, ch.worldInertia);
      else if (key == "preview_world_inertia") ch.previewWorldInertia = ParseFloat(val, ch.previewWorldInertia);
      else if (key == "local_inertia") ch.localInertia = ParseFloat(val, ch.localInertia);
      else if (key == "world_inertia_smoothing") ch.worldInertiaSmoothing = ParseFloat(val, ch.worldInertiaSmoothing);
      else if (key == "damping") ch.damping = ParseFloat(val, ch.damping);
      else if (key == "restoration") ch.restoration = ParseFloat(val, ch.restoration);
      else if (key == "max_angle") ch.maxAngle = ParseFloat(val, ch.maxAngle);
      else if (key == "max_distance") ch.maxDistance = ParseFloat(val, ch.maxDistance);
      else if (key == "preview_max_distance") ch.previewMaxDistance = ParseFloat(val, ch.previewMaxDistance);
      else if (key == "gravity") ch.gravity = ParseFloat(val, ch.gravity);
    } else if (sub == "Glute") {
      auto& gl = prof.glute;
      if (key == "enabled") gl.enabled = ParseBool(val, gl.enabled);
      else if (key == "blend") gl.blend = ParseFloat(val, gl.blend);
      else if (key == "gravity") gl.gravity = ParseFloat(val, gl.gravity);
      else if (key == "world_inertia") gl.worldInertia = ParseFloat(val, gl.worldInertia);
      else if (key == "preview_world_inertia") gl.previewWorldInertia = ParseFloat(val, gl.previewWorldInertia);
      else if (key == "local_inertia") gl.localInertia = ParseFloat(val, gl.localInertia);
      else if (key == "world_inertia_smoothing") gl.worldInertiaSmoothing = ParseFloat(val, gl.worldInertiaSmoothing);
      else if (key == "damping") gl.damping = ParseFloat(val, gl.damping);
      else if (key == "restoration") gl.restoration = ParseFloat(val, gl.restoration);
      else if (key == "max_angle") gl.maxAngle = ParseFloat(val, gl.maxAngle);
      else if (key == "pose_ratio") gl.poseRatio = ParseFloat(val, gl.poseRatio);
      else if (key == "max_distance") gl.maxDistance = ParseFloat(val, gl.maxDistance);
      else if (key == "preview_max_distance") gl.previewMaxDistance = ParseFloat(val, gl.previewMaxDistance);
    } else if (sub == "Bounce") {
      auto& bn = prof.bounce;
      if (key == "enabled") bn.enabled = ParseBool(val, bn.enabled);
      else if (key == "idle_decay") bn.idleDecay = ParseFloat(val, bn.idleDecay);
      else if (key == "run_threshold") bn.runThreshold = ParseFloat(val, bn.runThreshold);
      else if (key == "sprint_threshold") bn.sprintThreshold = ParseFloat(val, bn.sprintThreshold);
    } else if (sub == "Bounce.Walk") {
      parseGait(prof.bounce.walk, key, val);
    } else if (sub == "Bounce.Run") {
      parseGait(prof.bounce.run, key, val);
    } else if (sub == "Bounce.Sprint") {
      parseGait(prof.bounce.sprint, key, val);
    }
  };
  while (std::getline(in, line)) {
    line = TrimLine(line);
    if (line.empty() || line[0] == ';' || line[0] == '#') continue;
    if (line.front() == '[' && line.back() == ']') {
      section = TrimLine(line.substr(1, line.size() - 2));
      continue;
    }
    auto eq = line.find('=');
    if (eq == line.npos) continue;
    const auto key = TrimLine(line.substr(0, eq));
    const auto val = TrimLine(line.substr(eq + 1));
    if (section == "Global") {
      if (key == "enabled") cfg.masterEnabled = ParseBool(val, cfg.masterEnabled);
      else if (key == "global_enabled") cfg.global.enabled = ParseBool(val, cfg.global.enabled);
      else if (key == "characters") {
        legacyChars.clear();
        std::stringstream list(val);
        for (std::string id; std::getline(list, id, ',');) {
          id = EiemCharacterMods::ShortCharacterCode(TrimLine(id));
          if (!id.empty()) legacyChars.insert(id);
        }
      }
    } else if (section.rfind("Char.", 0) == 0) {
      const auto rest = section.substr(5);
      const auto dot = rest.find('.');
      const auto rawId = (dot == std::string::npos) ? rest : rest.substr(0, dot);
      const auto sub = (dot == std::string::npos) ? std::string() : rest.substr(dot + 1);
      const auto cid = EiemCharacterMods::ShortCharacterCode(rawId);
      if (!cid.empty()) parseProfileSection(cfg.perChar[cid], sub, key, val);
    } else {
      parseProfileSection(cfg.global, section, key, val);
    }
  }
  if (!legacyChars.empty() && cfg.perChar.empty()) {
    for (const auto& cid : legacyChars) {
      Profile p = cfg.global;
      p.enabled = true;
      cfg.perChar.emplace(cid, std::move(p));
    }
  }
  ClampConfig(cfg);
  return cfg;
}

inline bool SaveConfigFile(const std::filesystem::path& path, const Config& input) {
  if (path.empty()) return false;
  Config cfg = input;
  ClampConfig(cfg);
  std::ostringstream ss;
  ss << std::fixed << std::setprecision(4);

  ss << "[Global]\n";
  ss << "enabled=" << (cfg.masterEnabled ? "true" : "false") << "\n";
  ss << "global_enabled=" << (cfg.global.enabled ? "true" : "false") << "\n\n";

  auto writeProfile = [&](const std::string& pfx, const Profile& prof, bool writeHeaderEnabled) {
    if (writeHeaderEnabled) {
      ss << "[" << pfx.substr(0, pfx.size() - 1) << "]\n";
      ss << "enabled=" << (prof.enabled ? "true" : "false") << "\n\n";
    }
    ss << "[" << pfx << "Chest]\n";
    ss << "enabled=" << (prof.chest.enabled ? "true" : "false") << "\n";
    ss << "blend=" << prof.chest.blend << "\n";
    ss << "world_inertia=" << prof.chest.worldInertia << "\n";
    ss << "preview_world_inertia=" << prof.chest.previewWorldInertia << "\n";
    ss << "local_inertia=" << prof.chest.localInertia << "\n";
    ss << "world_inertia_smoothing=" << prof.chest.worldInertiaSmoothing << "\n";
    ss << "damping=" << prof.chest.damping << "\n";
    ss << "restoration=" << prof.chest.restoration << "\n";
    ss << "max_angle=" << prof.chest.maxAngle << "\n";
    ss << "max_distance=" << prof.chest.maxDistance << "\n";
    ss << "preview_max_distance=" << prof.chest.previewMaxDistance << "\n";
    ss << "gravity=" << prof.chest.gravity << "\n\n";

    ss << "[" << pfx << "Glute]\n";
    ss << "enabled=" << (prof.glute.enabled ? "true" : "false") << "\n";
    ss << "blend=" << prof.glute.blend << "\n";
    ss << "gravity=" << prof.glute.gravity << "\n";
    ss << "world_inertia=" << prof.glute.worldInertia << "\n";
    ss << "preview_world_inertia=" << prof.glute.previewWorldInertia << "\n";
    ss << "local_inertia=" << prof.glute.localInertia << "\n";
    ss << "world_inertia_smoothing=" << prof.glute.worldInertiaSmoothing << "\n";
    ss << "damping=" << prof.glute.damping << "\n";
    ss << "restoration=" << prof.glute.restoration << "\n";
    ss << "max_angle=" << prof.glute.maxAngle << "\n";
    ss << "pose_ratio=" << prof.glute.poseRatio << "\n";
    ss << "max_distance=" << prof.glute.maxDistance << "\n";
    ss << "preview_max_distance=" << prof.glute.previewMaxDistance << "\n\n";

    ss << "[" << pfx << "Bounce]\n";
    ss << "enabled=" << (prof.bounce.enabled ? "true" : "false") << "\n";
    ss << "idle_decay=" << prof.bounce.idleDecay << "\n";
    ss << "run_threshold=" << prof.bounce.runThreshold << "\n";
    ss << "sprint_threshold=" << prof.bounce.sprintThreshold << "\n\n";

    auto writeGait = [&](const char* name, const BounceGait& g) {
      ss << "[" << pfx << name << "]\n";
      ss << "freq=" << g.freq << "\n";
      ss << "damping=" << g.damping << "\n";
      ss << "impulse=" << g.impulse << "\n";
      ss << "max_offset_cm=" << g.maxOffsetCm << "\n";
      ss << "step_hz=" << g.stepHz << "\n\n";
    };
    writeGait("Bounce.Walk", prof.bounce.walk);
    writeGait("Bounce.Run", prof.bounce.run);
    writeGait("Bounce.Sprint", prof.bounce.sprint);
  };

  writeProfile("", cfg.global, false);
  for (const auto& [cid, prof] : cfg.perChar) {
    if (cid.empty()) continue;
    writeProfile("Char." + cid + ".", prof, true);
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
public:
  std::filesystem::path configPath;
  std::atomic<uint64_t> revision{1};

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
    ClampConfig(next);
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
};

} // namespace EiemPhysicsStudio
