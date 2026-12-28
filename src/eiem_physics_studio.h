#pragma once
#include "eiem_global_materials.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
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

struct Config {
  bool masterEnabled = false;       // Off until the user turns it on and picks characters
  std::set<std::string> characters; // Short codes that get the physics; empty = nobody
  ChestPhysics chest;
  GlutePhysics glute;
  GluteBounce bounce;

  bool Active() const { return masterEnabled && !characters.empty(); }
  bool Allows(const std::string& code) const {
    return masterEnabled && !code.empty() && characters.count(code) != 0;
  }
  // Presets and resets change how the physics feels, never who gets it.
  void ApplyPreset(Config preset) {
    preset.masterEnabled = masterEnabled;
    preset.characters = characters;
    *this = std::move(preset);
  }
  bool ClothParamsEqual(const Config& o) const {
    return masterEnabled == o.masterEnabled && characters == o.characters && chest == o.chest && glute == o.glute;
  }
  bool operator==(const Config& o) const { return ClothParamsEqual(o) && bounce == o.bounce; }
  bool operator!=(const Config& o) const { return !(*this == o); }
};

inline Config PresetJelly2033() {
  Config c;
  c.chest.enabled = true;
  c.chest.blend = 0.95f;
  c.chest.worldInertia = 0.45f;
  c.chest.previewWorldInertia = 0.70f;
  c.chest.localInertia = 0.90f;
  c.chest.worldInertiaSmoothing = 0.72f;
  c.chest.damping = 0.18f;
  c.chest.restoration = 0.24f;
  c.chest.maxAngle = 21.0f;
  c.chest.maxDistance = 5.0f;
  c.chest.previewMaxDistance = 5.0f;
  c.glute.enabled = true;
  c.glute.blend = 1.0f;
  c.glute.gravity = 1.02f;
  c.glute.worldInertia = 1.0f;
  c.glute.previewWorldInertia = 0.85f;
  c.glute.localInertia = 1.0f;
  c.glute.worldInertiaSmoothing = 0.01f;
  c.glute.damping = 0.017f;
  c.glute.restoration = 0.077f;
  c.glute.maxAngle = 50.0f;
  c.glute.poseRatio = 0.022f;
  c.glute.maxDistance = 5.0f;
  c.glute.previewMaxDistance = 5.0f;
  c.bounce.enabled = true;
  c.bounce.idleDecay = 5.61f;
  c.bounce.runThreshold = 2.6f;
  c.bounce.sprintThreshold = 4.4f;
  c.bounce.walk = {3.0f, 3.91f, 1.0f, 6.0f, 1.5f};
  c.bounce.run = {3.2f, 3.5f, 1.25f, 8.0f, 1.6f};
  c.bounce.sprint = {3.6f, 4.0f, 1.50f, 10.0f, 1.8f};
  return c;
}

inline Config PresetSubtle() {
  Config c;
  c.chest.enabled = true;
  c.chest.blend = 0.70f;
  c.chest.worldInertia = 0.10f;
  c.chest.previewWorldInertia = 0.35f;
  c.chest.maxAngle = 10.0f;
  c.chest.damping = 0.24f;
  c.chest.restoration = 0.32f;
  c.glute.enabled = true;
  c.glute.blend = 0.80f;
  c.glute.gravity = 0.6f;
  c.glute.worldInertia = 0.75f;
  c.glute.damping = 0.10f;
  c.glute.restoration = 0.12f;
  c.glute.maxAngle = 35.0f;
  c.glute.poseRatio = 0.82f;
  c.bounce.enabled = true;
  c.bounce.idleDecay = 12.0f;
  c.bounce.walk = {2.6f, 5.5f, 0.50f, 3.5f, 1.5f};
  c.bounce.run = {3.0f, 4.5f, 0.75f, 5.0f, 1.6f};
  c.bounce.sprint = {3.4f, 5.0f, 0.95f, 6.5f, 1.8f};
  return c;
}

inline void ClampConfig(Config& cfg) {
  for (auto it = cfg.characters.begin(); it != cfg.characters.end();)
    if (it->empty() || EiemCharacterMods::IsMinorOperator(*it)) it = cfg.characters.erase(it);
    else ++it;

  auto& ch = cfg.chest;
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

  auto& gl = cfg.glute;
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

  auto& bn = cfg.bounce;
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

inline Config LoadConfigFile(const std::filesystem::path& path) {
  using EiemGlobalMaterials::ParseBool;
  using EiemGlobalMaterials::ParseFloat;
  using EiemGlobalMaterials::TrimLine;
  Config cfg;
  std::ifstream in(path, std::ios::binary);
  if (!in) return cfg;
  std::string line, section;
  auto parseGait = [](BounceGait& g, const std::string& key, const std::string& val) {
    if (key == "freq") g.freq = ParseFloat(val, g.freq);
    else if (key == "damping") g.damping = ParseFloat(val, g.damping);
    else if (key == "impulse") g.impulse = ParseFloat(val, g.impulse);
    else if (key == "max_offset_cm") g.maxOffsetCm = ParseFloat(val, g.maxOffsetCm);
    else if (key == "step_hz") g.stepHz = ParseFloat(val, g.stepHz);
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
      else if (key == "characters") {
        cfg.characters.clear();
        std::stringstream list(val);
        for (std::string id; std::getline(list, id, ',');)
          if (id = EiemCharacterMods::ShortCharacterCode(TrimLine(id)); !id.empty()) cfg.characters.insert(id);
      }
    } else if (section == "Chest") {
      auto& ch = cfg.chest;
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
    } else if (section == "Glute") {
      auto& gl = cfg.glute;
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
    } else if (section == "Bounce") {
      auto& bn = cfg.bounce;
      if (key == "enabled") bn.enabled = ParseBool(val, bn.enabled);
      else if (key == "idle_decay") bn.idleDecay = ParseFloat(val, bn.idleDecay);
      else if (key == "run_threshold") bn.runThreshold = ParseFloat(val, bn.runThreshold);
      else if (key == "sprint_threshold") bn.sprintThreshold = ParseFloat(val, bn.sprintThreshold);
    } else if (section == "Bounce.Walk") {
      parseGait(cfg.bounce.walk, key, val);
    } else if (section == "Bounce.Run") {
      parseGait(cfg.bounce.run, key, val);
    } else if (section == "Bounce.Sprint") {
      parseGait(cfg.bounce.sprint, key, val);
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
  ss << "characters=";
  for (auto it = cfg.characters.begin(); it != cfg.characters.end(); ++it)
    ss << (it == cfg.characters.begin() ? "" : ",") << *it;
  ss << "\n\n";

  ss << "[Chest]\n";
  ss << "enabled=" << (cfg.chest.enabled ? "true" : "false") << "\n";
  ss << "blend=" << cfg.chest.blend << "\n";
  ss << "world_inertia=" << cfg.chest.worldInertia << "\n";
  ss << "preview_world_inertia=" << cfg.chest.previewWorldInertia << "\n";
  ss << "local_inertia=" << cfg.chest.localInertia << "\n";
  ss << "world_inertia_smoothing=" << cfg.chest.worldInertiaSmoothing << "\n";
  ss << "damping=" << cfg.chest.damping << "\n";
  ss << "restoration=" << cfg.chest.restoration << "\n";
  ss << "max_angle=" << cfg.chest.maxAngle << "\n";
  ss << "max_distance=" << cfg.chest.maxDistance << "\n";
  ss << "preview_max_distance=" << cfg.chest.previewMaxDistance << "\n";
  ss << "gravity=" << cfg.chest.gravity << "\n\n";

  ss << "[Glute]\n";
  ss << "enabled=" << (cfg.glute.enabled ? "true" : "false") << "\n";
  ss << "blend=" << cfg.glute.blend << "\n";
  ss << "gravity=" << cfg.glute.gravity << "\n";
  ss << "world_inertia=" << cfg.glute.worldInertia << "\n";
  ss << "preview_world_inertia=" << cfg.glute.previewWorldInertia << "\n";
  ss << "local_inertia=" << cfg.glute.localInertia << "\n";
  ss << "world_inertia_smoothing=" << cfg.glute.worldInertiaSmoothing << "\n";
  ss << "damping=" << cfg.glute.damping << "\n";
  ss << "restoration=" << cfg.glute.restoration << "\n";
  ss << "max_angle=" << cfg.glute.maxAngle << "\n";
  ss << "pose_ratio=" << cfg.glute.poseRatio << "\n";
  ss << "max_distance=" << cfg.glute.maxDistance << "\n";
  ss << "preview_max_distance=" << cfg.glute.previewMaxDistance << "\n\n";

  ss << "[Bounce]\n";
  ss << "enabled=" << (cfg.bounce.enabled ? "true" : "false") << "\n";
  ss << "idle_decay=" << cfg.bounce.idleDecay << "\n";
  ss << "run_threshold=" << cfg.bounce.runThreshold << "\n";
  ss << "sprint_threshold=" << cfg.bounce.sprintThreshold << "\n\n";

  auto writeGait = [&](const char* name, const BounceGait& g) {
    ss << "[" << name << "]\n";
    ss << "freq=" << g.freq << "\n";
    ss << "damping=" << g.damping << "\n";
    ss << "impulse=" << g.impulse << "\n";
    ss << "max_offset_cm=" << g.maxOffsetCm << "\n";
    ss << "step_hz=" << g.stepHz << "\n\n";
  };
  writeGait("Bounce.Walk", cfg.bounce.walk);
  writeGait("Bounce.Run", cfg.bounce.run);
  writeGait("Bounce.Sprint", cfg.bounce.sprint);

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
