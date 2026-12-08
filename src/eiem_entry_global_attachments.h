#pragma once

namespace RuntimeGlobalAttachments {
using RuntimeShapes::Alive;
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;
namespace Native = EffectDebug;

// Cross-body / Global & Per-Character Bone Attachment runtime:
// - Mounts either an installed EFF Mod's Effect prefab ("mod:<pkg>/<eff>") OR a
//   native Endfield GameObject prefab ("game:assets/.../*.prefab") onto any matched
//   bone (e.g. **/Bip001_Head, **/Bip001_Pelvis, **/Bip001_L_Hand, etc.).
// - Auto-discovers real loaded .prefab paths from ResourceManager/AssetProxy hooks
//   and provides curated verified Endfield presets + collider neutralization.
// - Real-time local Position / Euler Rotation / Scale editing without re-instantiating!
// - Works across open world, operator preview UI (auto layer follow + UI particle flags),
//   and cleanly retires on F11 / disable / model pool release.

struct EffectiveRule {
  std::string key;
  std::string character; // "" = global
  std::string bonePath;
  std::string source;
  std::array<float, 3> position{0.f, 0.f, 0.f};
  std::array<float, 3> rotation{0.f, 0.f, 0.f};
  std::array<float, 3> scale{1.f, 1.f, 1.f};
};

struct GamePrefabCache {
  FullResourceReload::Lease lease;
  bool failed = false;
  std::string error;
};

struct Mounted {
  std::string source;
  Ref owner;
  Ref bone;
  bool isPreview = false;
  // For "mod:" sources
  std::shared_ptr<Native::Generation> modGen;
  std::shared_ptr<Native::Instance> modInst;
  // For "game:" sources
  Ref gameClone;
  std::vector<Ref> gameLayerObjs;
  int gameLayer = -1;
  bool everSpawned = false;
  ULONGLONG nextRespawnAt = 0;
  // Last applied local TRS
  std::array<float, 3> pos{0.f, 0.f, 0.f};
  std::array<float, 3> rot{0.f, 0.f, 0.f};
  std::array<float, 3> scale{1.f, 1.f, 1.f};
  bool trsApplied = false;
  bool failed = false;
  bool activeThisPass = false;
};

struct ColliderApi {
  bool resolved = false;
  Ref colliderType;
  void* setEnabled = nullptr;
} colliderApi;

void EnsureColliderApi() noexcept {
  if (colliderApi.resolved) return;
  colliderApi.resolved = true;
  try {
    size_t count = 0;
    auto assemblies = il2cpp_domain_get_assemblies(il2cpp_domain_get(), &count);
    if (!assemblies || !count) return;
    auto klass = FindClass("UnityEngine", "Collider", assemblies, count);
    if (!klass) return;
    auto ty = il2cpp_type_get_object(il2cpp_class_get_type(klass));
    if (!ty) return;
    colliderApi.colliderType = Ref::Make(ty, false);
    colliderApi.setEnabled = Exact(klass, "set_enabled", {"System.Boolean"}, "System.Void", false);
  } catch (...) {}
}

void DisableClonedColliders(void* clone) noexcept {
  if (!Alive(clone) || !FullResourceReload::api.components) return;
  EnsureColliderApi();
  if (!colliderApi.colliderType.Get() || !colliderApi.setEnabled) return;
  try {
    unsigned char includeInactive = 1;
    void* args[] = {colliderApi.colliderType.Get(), &includeInactive};
    auto arr = Ref::Make(Call(FullResourceReload::api.components, clone, args), false);
    size_t count = 0;
    if (!arr.Get() || !ArrayLength(arr.Get(), &count)) return;
    for (size_t i = 0; i < count; ++i) {
      void* col = nullptr;
      if (!CopyRaw((char*)arr.Get() + 32 + i * sizeof(void*), &col, sizeof(col)) || !Alive(col)) continue;
      unsigned char en = 0;
      void* sa[] = {&en};
      Call(colliderApi.setEnabled, col, sa);
    }
  } catch (...) {}
}

// Thread-safe runtime prefab discovery store
std::mutex discoveredMutex;
std::set<std::string> discoveredPrefabs;
std::string lastRuntimeError;

bool ShouldRecordPrefab(const std::string& lower) {
  if (lower.rfind("assets/", 0) != 0) return false;
  if (lower.size() <= 14 || lower.compare(lower.size() - 7, 7, ".prefab") != 0) return false;
  static const char* kSkip[] = {
    "/ui/", "/uiprefabs/", "/cameras/", "/login/", "/loading/", "/entry/",
    "networkmask", "uicamera", "inputmanagercanvas", "managerconfig",
    "_settings.prefab", "reflectionprobe", "buildingnameui", "detectornode",
    "panel.prefab", "canvas.prefab", "_pp.prefab"
  };
  for (const char* s : kSkip) {
    if (lower.find(s) != lower.npos) return false;
  }
  return true;
}

int ClassifyPrefab(const std::string& lower) {
  if (lower.find("chr_") != lower.npos || lower.find("uimodel") != lower.npos ||
      lower.find("sk_actor") != lower.npos || lower.find("/actors/") != lower.npos) {
    return 5; // Character / Model
  }
  if (lower.find("wpn") != lower.npos || lower.find("weapon") != lower.npos ||
      lower.find("sword") != lower.npos || lower.find("gun") != lower.npos ||
      lower.find("lance") != lower.npos || lower.find("staff") != lower.npos ||
      lower.find("bow") != lower.npos || lower.find("blade") != lower.npos ||
      lower.find("shield") != lower.npos || lower.find("orb") != lower.npos ||
      lower.find("equip") != lower.npos || lower.find("cardgame") != lower.npos ||
      lower.find("drone") != lower.npos || lower.find("box") != lower.npos) {
    return 2; // Weapon / Prop
  }
  if (lower.find("/effects/") != lower.npos || lower.find("p_fx") != lower.npos ||
      lower.find("p_common_") != lower.npos || lower.find("p_char_") != lower.npos) {
    return 3; // VFX / Aura
  }
  return 4; // Decor / Scene
}

std::string PrefabBaseName(const std::string& path) {
  auto slash = path.find_last_of('/');
  std::string name = (slash == path.npos) ? path : path.substr(slash + 1);
  if (name.size() > 7 && EiemGlobalMaterials::LowerAscii(name.substr(name.size() - 7)) == ".prefab") {
    name.resize(name.size() - 7);
  }
  return name;
}

void RecordDiscoveredPrefab(const std::string& rawPath) noexcept {
  if (rawPath.size() < 15) return;
  try {
    std::string norm;
    norm.reserve(rawPath.size());
    for (unsigned char c : rawPath) {
      if (c == '\\') norm.push_back('/');
      else if (c >= 'A' && c <= 'Z') norm.push_back(char(c - 'A' + 'a'));
      else norm.push_back(char(c));
    }
    if (!ShouldRecordPrefab(norm)) return;
    std::lock_guard<std::mutex> lock(discoveredMutex);
    if (discoveredPrefabs.size() < 2000) discoveredPrefabs.insert(std::move(norm));
  } catch (...) {}
}

// Key = (ruleKey, ownerRootPtr, boneTransformPtr)
using MountKey = std::tuple<std::string, uintptr_t, uintptr_t>;
std::map<MountKey, Mounted> mounted;
std::map<std::string, GamePrefabCache> gamePrefabs;

EiemGlobalAttachments::Config cachedConfig;
uint64_t lastStudioRev = 0;
uint64_t lastIniRev = 0;
uint64_t catalogGeneration = 0;
bool lastHidden = false;
std::vector<EffectiveRule> activeRules;

void ApplyLocalTrs(void* go, Mounted& m,
                   const std::array<float, 3>& pos,
                   const std::array<float, 3>& rotDeg,
                   const std::array<float, 3>& scale) {
  if (!Alive(go) || !Native::api.position || !Native::api.rotation || !Native::api.scale) return;
  if (m.trsApplied && m.pos == pos && m.rot == rotDeg && m.scale == scale) return;
  auto t = Ref::Make(Call(FullResourceReload::api.goTransform, go), false);
  if (!Alive(t.Get())) return;
  auto p = pos;
  auto q = RuntimeBodySculpt::EulerDegToQuat(rotDeg);
  auto s = scale;
  for (float& c : s) c = std::clamp(c, 0.01f, 20.f);
  void* pa[] = {p.data()};
  void* ra[] = {q.data()};
  void* sa[] = {s.data()};
  Call(Native::api.position, t.Get(), pa);
  Call(Native::api.rotation, t.Get(), ra);
  Call(Native::api.scale, t.Get(), sa);
  m.pos = pos;
  m.rot = rotDeg;
  m.scale = scale;
  m.trsApplied = true;
}

void RetireMounted(Mounted& m) noexcept {
  try {
    if (m.modInst) {
      --m.modInst->generation->externalPins;
      Native::Retire(m.modInst);
      m.modInst.reset();
    }
    if (m.modGen) {
      --m.modGen->externalPins;
      m.modGen.reset();
      Native::nativeWork = true;
    }
    if (auto obj = m.gameClone.Get(); Alive(obj)) {
      try { Native::Active(obj, false); } catch (...) {}
      try {
        auto t = Ref::Make(Call(FullResourceReload::api.goTransform, obj), false);
        if (Alive(t.Get()) && Native::api.setParent) {
          unsigned char world = 0;
          void* args[] = {nullptr, &world};
          Call(Native::api.setParent, t.Get(), args);
        }
      } catch (...) {}
      try {
        void* dargs[] = {obj};
        Call(RuntimeShapes::api.destroy, nullptr, dargs);
      } catch (...) {}
    }
    m.gameClone = {};
    m.gameLayerObjs.clear();
  } catch (const std::exception& e) {
    Log("[GLOBAL-ATTACH-GAP] retire=%s", e.what());
  }
}

void RetireAll() noexcept {
  for (auto& [k, m] : mounted) RetireMounted(m);
  mounted.clear();
}

void OwnerReleasing(void* root) noexcept {
  if (!root || mounted.empty()) return;
  const auto ownerKey = reinterpret_cast<uintptr_t>(root);
  for (auto it = mounted.begin(); it != mounted.end();) {
    if (std::get<1>(it->first) == ownerKey || it->second.owner.Get() == root) {
      RetireMounted(it->second);
      it = mounted.erase(it);
    } else {
      ++it;
    }
  }
}

const EffectAttachment* FindModEffect(const std::string& source) {
  if (source.rfind("mod:", 0) != 0) return nullptr;
  const auto rest = source.substr(4);
  const auto slash = rest.find('/');
  if (slash == rest.npos) return nullptr;
  const auto pkgId = rest.substr(0, slash);
  const auto effId = rest.substr(slash + 1);
  for (const auto* pkg : RuntimeAttachments::RuntimePackages()) {
    if (!pkg || pkg->id != pkgId) continue;
    const auto& effects = RuntimeAttachments::Effects(*pkg);
    auto it = effects.find(effId);
    if (it != effects.end() && it->second.native && !IsGamePrefabReplacement(it->second)) {
      return &it->second;
    }
  }
  return nullptr;
}

void* EnsureGamePrefab(const std::string& logicalPath) {
  namespace R = FullResourceReload;
  if (!R::enabled || !R::api.load || !R::prefabType.Get()) return nullptr;
  const auto norm = R::NormalizeAssetPath(logicalPath);
  auto& entry = gamePrefabs[norm];
  if (entry.failed) return nullptr;
  if (entry.lease.verified) {
    void* src = entry.lease.source.Get();
    if (Alive(src)) return src;
    R::Dispose(entry.lease);
    entry.lease = {};
  }
  try {
    if (!entry.lease.handle.Get()) {
      R::SourceReadScope scope;
      entry.lease.pathHash = R::Path(norm);
      void* args[] = {
        R::Self(entry.lease.pathHash, R::api.pathClass),
        R::prefabType.Get(),
        R::api.rootCategory.Data(),
        R::api.priority.Data()
      };
      entry.lease.handle = Ref::Make(Call(R::api.load, nullptr, args), false);
      if (!entry.lease.handle.Get()) {
        entry.failed = true;
        entry.error = "ResourceManager load returned null";
        lastRuntimeError = norm + ": " + entry.error;
        Log("[GLOBAL-ATTACH-GAP] gamePrefab=%s reason=%s", norm.c_str(), entry.error.c_str());
        return nullptr;
      }
      return nullptr; // async load started
    }
    auto self = R::Self(entry.lease.handle, R::api.handleClass);
    if (!Scalar<unsigned char>(R::api.done, self)) return nullptr;
    entry.lease.done = true;
    if (Scalar<unsigned char>(R::api.error, self)) {
      entry.failed = true;
      entry.error = "ResourceManager load failed";
      lastRuntimeError = norm + ": " + entry.error;
      R::Dispose(entry.lease);
      Log("[GLOBAL-ATTACH-GAP] gamePrefab=%s reason=%s", norm.c_str(), entry.error.c_str());
      return nullptr;
    }
    R::SourceReadScope scope;
    entry.lease.source = Ref::Make(Call(R::api.get, self), false);
    if (!Alive(entry.lease.source.Get()) || !R::Inherits(entry.lease.source.Get(), "UnityEngine", "GameObject")) {
      entry.failed = true;
      entry.error = "loaded asset is not a GameObject prefab";
      lastRuntimeError = norm + ": " + entry.error;
      R::Dispose(entry.lease);
      Log("[GLOBAL-ATTACH-GAP] gamePrefab=%s reason=%s", norm.c_str(), entry.error.c_str());
      return nullptr;
    }
    entry.lease.verified = true;
    Log("[GLOBAL-ATTACH-PREFAB-READY] path=%s", norm.c_str());
    return entry.lease.source.Get();
  } catch (const std::exception& e) {
    entry.failed = true;
    entry.error = e.what();
    lastRuntimeError = norm + ": " + entry.error;
    Log("[GLOBAL-ATTACH-GAP] gamePrefab=%s reason=%s", norm.c_str(), e.what());
    return nullptr;
  }
}

void FollowGameCloneLayer(Mounted& m, void* ownerRoot) {
  if (!Alive(ownerRoot) || !Native::api.layer || !Native::api.setLayer) return;
  try {
    int layer = Scalar<int>(Native::api.layer, ownerRoot);
    if (layer < 0 || layer >= 32 || m.gameLayer == layer) return;
    for (const auto& obj : m.gameLayerObjs) {
      if (Alive(obj.Get())) {
        void* a[] = {&layer};
        Call(Native::api.setLayer, obj.Get(), a);
      }
    }
    m.gameLayer = layer;
  } catch (...) {}
}

void RebuildEffectiveRules() {
  activeRules.clear();
  if (lastHidden) return;
  size_t seq = 0;
  for (const auto& r : RuntimeControls::boneAttachRules) {
    for (const auto& bp : r.bonePaths) {
      activeRules.push_back({"ini:" + r.id + "#" + std::to_string(seq++), r.character, bp, r.source, r.position, r.rotation, r.scale});
    }
  }
  if (cachedConfig.masterEnabled) {
    auto appendProf = [&](const std::string& ch, const EiemGlobalAttachments::Profile& prof) {
      for (size_t i = 0; i < prof.rules.size(); ++i) {
        const auto& r = prof.rules[i];
        if (!r.Valid()) continue;
        activeRules.push_back({"studio:" + ch + ":" + std::to_string(i) + ":" + r.source + ":" + r.bonePath,
                               ch, r.bonePath, r.source, r.position, r.rotation, r.scale});
      }
    };
    appendProf("", cachedConfig.global);
    for (const auto& [cid, prof] : cachedConfig.perChar) {
      if (!cid.empty()) appendProf(cid, prof);
    }
  }
}

void DumpDiscoveredPrefabs() noexcept {
  try {
    std::vector<std::string> list;
    {
      std::lock_guard<std::mutex> lock(discoveredMutex);
      list.assign(discoveredPrefabs.begin(), discoveredPrefabs.end());
    }
    auto outPath = RuntimeControls::panel.globalAttachments.configPath.parent_path() / "eff_prefabs_dump.txt";
    std::ofstream out(outPath, std::ios::binary | std::ios::trunc);
    if (!out) return;
    out << "# EFF Discovered Game Prefabs (" << list.size() << ")\n";
    out << "# Prefix any line with game: to mount in Ins -> Attachments\n\n";
    for (const auto& p : list) out << "game:" << p << "\n";
    Log("[GLOBAL-ATTACH-PREFAB-DUMP] count=%zu path=%s", list.size(), outPath.u8string().c_str());
  } catch (const std::exception& e) {
    Log("[GLOBAL-ATTACH-GAP] dump=%s", e.what());
  }
}

void ScanCatalog() noexcept {
  try {
    RuntimeBodySculpt::RefreshLiveRigs(true);
    // Allow failed prefabs to be retried on explicit scan
    for (auto it = gamePrefabs.begin(); it != gamePrefabs.end();) {
      if (it->second.failed) it = gamePrefabs.erase(it);
      else ++it;
    }

    auto cat = std::make_shared<EiemGlobalAttachments::Catalog>();
    cat->generation = ++catalogGeneration;
    std::set<std::string> chars;
    for (const auto& [ptr, rig] : RuntimeBodySculpt::rigs) {
      if (Alive(ptr) && !rig.character.empty()) chars.insert(rig.character);
    }
    cat->detectedCharacters.assign(chars.begin(), chars.end());

    for (const auto* pkg : RuntimeAttachments::RuntimePackages()) {
      if (!pkg) continue;
      for (const auto& [eid, eff] : RuntimeAttachments::Effects(*pkg)) {
        if (!eff.native || IsGamePrefabReplacement(eff)) continue;
        std::string key = "mod:" + pkg->id + "/" + eid;
        std::string disp = pkg->id + " :: " + (eff.label.empty() ? eid : eff.label + " (" + eid + ")");
        cat->modEffects.push_back({std::move(key), std::move(disp)});
      }
    }

    // 1) Curated verified Endfield prefabs (category=1)
    struct PresetDef { const char* path; const char* label; };
    static const PresetDef kPresets[] = {
      {"assets/beyond/dynamicassets/gameplay/effects/prefabs/p_common_level_up.prefab",
       u8"[推荐] 升级光环 (p_common_level_up)"},
      {"assets/beyond/dynamicassets/gameplay/effects/prefabs/p_common_skill_power_01.prefab",
       u8"[推荐] 技能蓄能光效 (p_common_skill_power_01)"},
      {"assets/beyond/dynamicassets/gameplay/effects/prefabs/p_fxmap_common_visitor_01_loop.prefab",
       u8"[推荐] 循环光环 (p_fxmap_common_visitor_01_loop)"},
      {"assets/beyond/dynamicassets/gameplay/effects/prefabs/p_common_rangecircle_01.prefab",
       u8"[推荐] 地面光圈 (p_common_rangecircle_01)"},
      {"assets/beyond/arts/effects/map/prefab/decorate/common/p_fxmap_map_bird_02_white.prefab",
       u8"[推荐] 白鸟 (p_fxmap_map_bird_02_white)"},
      {"assets/beyond/arts/effects/map/prefab/decorate/common/p_fxmap_map_bird_hover_01.prefab",
       u8"[推荐] 盘旋飞鸟 (p_fxmap_map_bird_hover_01)"},
      {"assets/beyond/arts/effects/map/prefab/decorate/map02/lv004/p_fxmap_map_lv004_lamp_light_01.prefab",
       u8"[推荐] 提灯光晕 (p_fxmap_map_lv004_lamp_light_01)"},
      {"assets/beyond/dynamicassets/gameplay/interactives/postmodels/dyn_lsm_controlled_big_sword_01.prefab",
       u8"[推荐] 悬浮大剑 (dyn_lsm_controlled_big_sword_01)"},
      {"assets/beyond/dynamicassets/gameplay/interactives/postmodels/int_blue_sword_tianshizhuang_postmodel.prefab",
       u8"[推荐] 蓝光灵剑 (int_blue_sword_tianshizhuang)"},
      {"assets/beyond/dynamicassets/gameplay/cardgame/prefabs/cardgamepoker.prefab",
       u8"[推荐] 扑克牌 (cardgamepoker)"},
    };
    std::set<std::string> seenPaths;
    for (const auto& pr : kPresets) {
      seenPaths.insert(pr.path);
      cat->gamePrefabs.push_back({std::string("game:") + pr.path, pr.label, 1});
    }

    // 2) Live discovered prefabs from this session
    std::vector<std::string> livePaths;
    {
      std::lock_guard<std::mutex> lock(discoveredMutex);
      livePaths.assign(discoveredPrefabs.begin(), discoveredPrefabs.end());
    }
    for (const auto& p : livePaths) {
      if (!seenPaths.insert(p).second) continue;
      const int c = ClassifyPrefab(p);
      const char* tag = (c == 2) ? u8"[武器/道具] " :
                        (c == 3) ? u8"[特效] " :
                        (c == 4) ? u8"[场景] " : u8"[角色] ";
      cat->gamePrefabs.push_back({"game:" + p, std::string(tag) + PrefabBaseName(p), c});
    }

    size_t liveCount = 0, pending = 0, failed = 0;
    for (const auto& [k, m] : mounted) {
      if ((m.modInst && Alive(m.modInst->object.Get())) || Alive(m.gameClone.Get())) {
        ++liveCount;
      } else if (m.failed) {
        ++failed;
      } else {
        bool gFailed = false;
        if (m.source.rfind("game:", 0) == 0) {
          auto it = gamePrefabs.find(FullResourceReload::NormalizeAssetPath(m.source.substr(5)));
          if (it != gamePrefabs.end() && it->second.failed) gFailed = true;
        }
        if (gFailed) ++failed;
        else ++pending;
      }
    }
    cat->activeMounted = liveCount;
    cat->pendingCount = pending;
    cat->failedCount = failed;
    cat->lastError = lastRuntimeError;

    Log("[GLOBAL-ATTACH-SCAN] chars=%zu modEffects=%zu gamePrefabs=%zu liveMounted=%zu pending=%zu failed=%zu",
        cat->detectedCharacters.size(), cat->modEffects.size(), cat->gamePrefabs.size(),
        cat->activeMounted, cat->pendingCount, cat->failedCount);
    RuntimeControls::panel.globalAttachments.PublishCatalog(std::move(cat));
  } catch (const std::exception& e) {
    Log("[GLOBAL-ATTACH-SCAN-GAP] reason=%s", e.what());
  }
}

void Frame() noexcept {
  if (!RuntimeShapes::enabled || !RuntimeShapes::Main() || !Native::enabled) return;
  try {
    if (RuntimeControls::panel.globalAttachments.dumpPrefabsRequested.exchange(false, std::memory_order_acq_rel)) {
      DumpDiscoveredPrefabs();
    }
    if (RuntimeControls::panel.globalAttachments.scanRequested.exchange(false, std::memory_order_acq_rel)) {
      ScanCatalog();
    } else if (RuntimeControls::panel.open.load(std::memory_order_relaxed)) {
      static uint64_t autoScanOwnerRev = ~uint64_t(0);
      static ULONGLONG autoScanAt = 0;
      const uint64_t curRev = FullResourceReload::ownerRevision + RuntimeCharacterScanner::sceneOwnerRevision;
      if (autoScanOwnerRev != curRev) { autoScanOwnerRev = curRev; autoScanAt = GetTickCount64() + 550; }
      if (autoScanAt && GetTickCount64() >= autoScanAt) { autoScanAt = 0; ScanCatalog(); }
    }

    const bool hidden = !active.load(std::memory_order_relaxed) ||
                        RuntimeControls::panel.modsHidden.load() ||
                        RuntimeControls::panel.stopping.load();
    const uint64_t studioRev = RuntimeControls::panel.globalAttachments.revision.load(std::memory_order_acquire);
    if (studioRev != lastStudioRev || RuntimeControls::boneAttachRuleRevision != lastIniRev || hidden != lastHidden) {
      lastStudioRev = studioRev;
      lastIniRev = RuntimeControls::boneAttachRuleRevision;
      lastHidden = hidden;
      cachedConfig = RuntimeControls::panel.globalAttachments.ReadConfig();
      RebuildEffectiveRules();
    }

    if (activeRules.empty()) {
      if (!mounted.empty()) {
        RetireAll();
        Log("[GLOBAL-ATTACH-RESTORE] all=1");
      }
      return;
    }

    // Ensure live character rigs are fresh
    RuntimeBodySculpt::RefreshLiveRigs();
    for (auto& [k, m] : mounted) m.activeThisPass = false;

    const auto clock = NativeBundle::Clock();
    const ULONGLONG nowTick = GetTickCount64();
    std::set<Native::Generation*> stepped;
    bool mountedStateChanged = false;

    for (const auto& [rootPtr, rig] : RuntimeBodySculpt::rigs) {
      if (!Alive(rootPtr) || rig.nodes.empty()) continue;

      // Per-character studio rules override global studio rules if this character has any
      bool hasCharStudioRules = false;
      for (const auto& r : activeRules) {
        if (!r.character.empty() && r.character == rig.character && r.key.rfind("studio:", 0) == 0) {
          hasCharStudioRules = true;
          break;
        }
      }

      for (const auto& rule : activeRules) {
        if (!rule.character.empty() && rule.character != rig.character) continue;
        if (hasCharStudioRules && rule.character.empty() && rule.key.rfind("studio:", 0) == 0) continue;

        auto boneIndices = RuntimeBodySculpt::MatchSelector(rig, rule.bonePath);
        if (boneIndices.empty()) continue;
        const size_t boneIdx = boneIndices.front();
        void* boneT = rig.nodes[boneIdx].transform.Get();
        if (!Alive(boneT)) continue;

        const MountKey mk{rule.key, reinterpret_cast<uintptr_t>(rootPtr), reinterpret_cast<uintptr_t>(boneT)};
        auto [it, inserted] = mounted.try_emplace(mk);
        auto& m = it->second;
        if (inserted || m.source != rule.source) {
          if (!inserted) RetireMounted(m);
          m = Mounted{};
          m.source = rule.source;
          m.owner = Ref::Make(rootPtr, true);
          m.bone = Ref::Make(boneT, true);
          m.isPreview = rig.isPreview;
        }
        m.activeThisPass = true;
        if (m.failed) continue;

        if (rule.source.rfind("mod:", 0) == 0) {
          const auto* eff = FindModEffect(rule.source);
          if (!eff) { m.failed = true; continue; }
          if (!m.modGen) {
            try {
              m.modGen = RuntimeAttachments::Acquire(eff->native, RuntimeAttachments::OwnerPath(rootPtr));
            } catch (const std::exception& e) {
              m.failed = true;
              lastRuntimeError = rule.source + ": " + e.what();
              Log("[GLOBAL-ATTACH-GAP] acquire=%s reason=%s", rule.source.c_str(), e.what());
              continue;
            }
          }
          auto& g = *m.modGen;
          if (g.phase != Native::Phase::Ready && g.phase != Native::Phase::Rejected && stepped.insert(&g).second) {
            try {
              while (g.phase != Native::Phase::Rejected && NativeBundle::Ms(clock) < 1. && Native::Step(g)) {
                if (g.phase == Native::Phase::Ready) break;
              }
            } catch (const std::exception& e) {
              g.phase = Native::Phase::Rejected;
              g.failure = e.what();
              m.failed = true;
              lastRuntimeError = rule.source + ": " + e.what();
              Log("[GLOBAL-ATTACH-GAP] step=%s reason=%s", rule.source.c_str(), e.what());
              continue;
            }
          }
          if (g.phase == Native::Phase::Ready) {
            if (m.modInst && !Alive(m.modInst->object.Get())) {
              --m.modInst->generation->externalPins;
              Native::Retire(m.modInst);
              m.modInst.reset();
            }
            if (!m.modInst) {
              try {
                EffectAttachment temp = *eff;
                temp.position = rule.position;
                temp.rotation = RuntimeBodySculpt::EulerDegToQuat(rule.rotation);
                temp.scale = rule.scale;
                m.modInst = Native::CreateInstance(m.modGen, rootPtr, boneT, &temp, rootPtr, rig.isPreview);
                ++m.modGen->externalPins;
                m.pos = rule.position;
                m.rot = rule.rotation;
                m.scale = rule.scale;
                m.trsApplied = true;
                mountedStateChanged = true;
                Log("[GLOBAL-ATTACH-MOUNT] source=%s char=%s bone=%s preview=%d",
                    rule.source.c_str(), rig.character.c_str(), rule.bonePath.c_str(), int(rig.isPreview));
              } catch (const std::exception& e) {
                m.failed = true;
                lastRuntimeError = rule.source + ": " + e.what();
                Log("[GLOBAL-ATTACH-GAP] mount=%s reason=%s", rule.source.c_str(), e.what());
                continue;
              }
            }
            if (m.modInst && Alive(m.modInst->object.Get())) {
              ApplyLocalTrs(m.modInst->object.Get(), m, rule.position, rule.rotation, rule.scale);
              try { Native::FollowLayer(*m.modInst, rootPtr); } catch (...) {}
            }
          }
        } else if (rule.source.rfind("game:", 0) == 0) {
          const auto logical = rule.source.substr(5);
          void* prefab = EnsureGamePrefab(logical);
          if (!prefab) continue;
          if (!Alive(m.gameClone.Get())) {
            if (m.everSpawned && nowTick < m.nextRespawnAt) continue;
            try {
              FullResourceReload::SourceReadScope scope;
              void* clone = FullResourceReload::originalCloneParent(prefab, boneT, false);
              if (!Alive(clone)) { m.failed = true; continue; }
              m.gameClone = Ref::Make(clone, false);
              m.everSpawned = true;
              m.nextRespawnAt = nowTick + 800;
              m.gameLayerObjs.clear();
              m.gameLayer = -1;
              FullResourceReload::AssemblyTree tree(clone);
              for (const auto& node : tree.nodes) {
                m.gameLayerObjs.push_back(Ref::Make(Call(FullResourceReload::api.componentGo, node.second.Get()), false));
              }
              DisableClonedColliders(clone);
              m.trsApplied = false;
              ApplyLocalTrs(clone, m, rule.position, rule.rotation, rule.scale);
              FollowGameCloneLayer(m, rootPtr);
              if (rig.isPreview && Native::api.renderInUI && Native::api.setRenderInUI && Native::api.particleRendererType.Get()) {
                try {
                  auto psList = Native::Particles(clone);
                  for (const auto& ps : psList) {
                    if (!Alive(ps.Get())) continue;
                    void* la[] = {Native::api.particleRendererType.Get()};
                    auto pr = Ref::Make(Call(Native::api.getComponent, ps.Get(), la), false);
                    if (Alive(pr.Get())) {
                      unsigned char en = 1;
                      void* sa[] = {&en};
                      Call(Native::api.setRenderInUI, pr.Get(), sa);
                    }
                  }
                } catch (...) {}
              }
              Native::Active(clone, true);
              mountedStateChanged = true;
              Log("[GLOBAL-ATTACH-MOUNT] source=%s char=%s bone=%s preview=%d",
                  rule.source.c_str(), rig.character.c_str(), rule.bonePath.c_str(), int(rig.isPreview));
            } catch (const std::exception& e) {
              m.failed = true;
              lastRuntimeError = rule.source + ": " + e.what();
              Log("[GLOBAL-ATTACH-GAP] gameMount=%s reason=%s", rule.source.c_str(), e.what());
              continue;
            }
          } else {
            ApplyLocalTrs(m.gameClone.Get(), m, rule.position, rule.rotation, rule.scale);
            FollowGameCloneLayer(m, rootPtr);
          }
        }
      }
    }

    // Retire any mounted instances no longer active or whose owner/bone died
    for (auto it = mounted.begin(); it != mounted.end();) {
      if (!it->second.activeThisPass || !Alive(it->second.owner.Get()) || !Alive(it->second.bone.Get())) {
        RetireMounted(it->second);
        it = mounted.erase(it);
        mountedStateChanged = true;
      } else {
        ++it;
      }
    }
    if (mountedStateChanged && RuntimeControls::panel.open.load(std::memory_order_relaxed)) {
      ScanCatalog();
    }
  } catch (const std::exception& e) {
    static unsigned failures = 0;
    if (failures++ < 5) Log("[GLOBAL-ATTACH-GAP] frame=%s", e.what());
  }
}

} // namespace RuntimeGlobalAttachments
