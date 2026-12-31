#pragma once
#include "eiem_zh_tw.h"
// EFF-EX module (ported onto upstream v2.0.32; included in TU6 eff_runtime_surface.cpp).
namespace Entry {

namespace RuntimeGlobalAttachments {
using RuntimeShapes::Alive;
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;
namespace Native = EffectDebug;

// Cross-body / Global & Per-Character Bone Attachment runtime (manual import only):
// - Mounts user-imported "mod:<pkg>/<eff>" OR "game:assets/.../*.prefab" onto any matched
//   bone (e.g. **/Bip001_Head, **/Bip001_Pelvis, **/Bip001_L_Hand, etc.).
// - EFF-EX: "part:<pkg>/<PartId>" mounts a Mod's skinned [Part] (Mesh + Material + shape.*
//   animation) onto the character's OWN bones (RuntimeStage accessory parts, TU8). For these the
//   rule bone is ignored and pos/rot/scale are a body-space adjustment baked into per-character
//   bindposes (pivot = part centre), so a per-character profile fits each body.
// - Real-time local Position / Euler Rotation / Scale editing without re-instantiating!
// - Neutralizes UnityEngine.Collider on cloned game prefabs to prevent self-collision.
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
  // For "part:" sources (EFF-EX accessory parts, owned by TU8)
  std::shared_ptr<RuntimeStage::AccessoryInstance> accessory;
  uint64_t partGeneration = 0;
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

std::string lastRuntimeError;
std::string lastAlignMessage;
uint64_t alignMessageSeq = 0;

// Key = (ruleKey, ownerRootPtr, boneTransformPtr)
using MountKey = std::tuple<std::string, uintptr_t, uintptr_t>;
std::map<MountKey, Mounted> mounted;
std::map<std::string, GamePrefabCache> gamePrefabs;
// "part:" sources: one shared load per source (Mesh bundle + Material lease), retried after failures.
struct PartLoadEntry {
  std::shared_ptr<RuntimeStage::AccessoryPart> load;
  ULONGLONG retryAt = 0;
  ULONGLONG requestedAt = 0;
  bool waitLogged = false;
  std::string error;
};
std::map<std::string, PartLoadEntry> partLoads;

EiemGlobalAttachments::Config cachedConfig;
uint64_t lastStudioRev = 0;
uint64_t lastIniRev = 0;
uint64_t catalogGeneration = 0;
bool lastHidden = false;
bool rulesMatchLogged = false;  // one [GLOBAL-ATTACH-MATCH] line per rule rebuild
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
    if (m.accessory) {
      RuntimeStage::DestroyAccessory(*m.accessory);
      m.accessory.reset();
    }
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
  partLoads.clear();
}

bool IsPartSource(const std::string& source) noexcept { return source.rfind("part:", 0) == 0; }

// Shared Part load for a "part:<pkg>/<PartId>" source; nullptr while a failed load waits to retry.
std::shared_ptr<RuntimeStage::AccessoryPart> EnsurePartLoad(const std::string& source, ULONGLONG nowTick) {
  auto& e = partLoads[source];
  const uint64_t serial = DemandLoadingProbe::CurrentInstalledGenerationSerial();
  if (e.load && RuntimeStage::AccessoryGeneration(*e.load) != serial) e.load.reset();  // F10 reload
  if (!e.load) {
    if (e.retryAt && nowTick < e.retryAt) return {};
    const auto rest = source.substr(5);
    const auto slash = rest.find('/');
    if (slash == rest.npos || slash == 0 || slash + 1 >= rest.size()) {
      e.error = "invalid part source (use part:<pkg>/<PartId>)";
      e.retryAt = nowTick + 30000;
      return {};
    }
    e.load = RuntimeStage::RequestAccessoryPart(rest.substr(0, slash), rest.substr(slash + 1));
    e.requestedAt = nowTick;
    e.waitLogged = false;
  }
  return e.load;
}

void* RigNode(const RuntimeBodySculpt::CachedRig& rig, size_t idx) {
  return idx < rig.nodes.size() && Alive(rig.nodes[idx].transform.Get()) ? rig.nodes[idx].transform.Get() : nullptr;
}

// Target-character bone for one Mesh bone path: full suffix, leaf, semantic alias (bust_L/R, limbs, spine), then nearest ancestor.
void* ResolveRigBone(const RuntimeBodySculpt::CachedRig& rig, const std::string& path, bool& exact) {
  exact = false;
  auto pick = [&](const std::string& selector) -> void* {
    auto idx = RuntimeBodySculpt::MatchSelector(rig, selector);
    size_t best = size_t(-1);
    for (size_t i : idx) {
      if (!Alive(rig.nodes[i].transform.Get())) continue;
      if (best == size_t(-1) || rig.nodes[i].relPath.size() < rig.nodes[best].relPath.size()) best = i;
    }
    return best == size_t(-1) ? nullptr : rig.nodes[best].transform.Get();
  };
  if (path.empty()) return nullptr;
  if (void* t = pick("**/" + path)) { exact = true; return t; }
  // Leaf exact match first
  const auto leafSlash = path.find_last_of('/');
  const auto leafName = leafSlash == path.npos ? path : path.substr(leafSlash + 1);
  if (!leafName.empty()) {
    if (void* t = pick("**/" + leafName)) { exact = true; return t; }
    // Semantic cross-character bone aliases (e.g. breast_L_01_jnt <-> L_breast_01_jnt!)
    const auto lo = EiemGlobalMaterials::LowerAscii(leafName);
    auto pickSemantic = [&](size_t idx) -> void* {
      if (void* t = RigNode(rig, idx)) { exact = true; return t; }
      return nullptr;
    };
    if (lo.find("breast_l") != lo.npos || lo.find("l_breast") != lo.npos ||
        lo.find("breast_base_l") != lo.npos || lo.find("xiong_l") != lo.npos ||
        lo.find("bust_l") != lo.npos || lo.find("l_bust") != lo.npos ||
        lo.find("boob_l") != lo.npos || lo.find("l_boob") != lo.npos) {
      if (!rig.bustL.empty()) { if (void* t = pickSemantic(rig.bustL.front())) return t; }
    } else if (lo.find("breast_r") != lo.npos || lo.find("r_breast") != lo.npos ||
               lo.find("breast_base_r") != lo.npos || lo.find("xiong_r") != lo.npos ||
               lo.find("bust_r") != lo.npos || lo.find("r_bust") != lo.npos ||
               lo.find("boob_r") != lo.npos || lo.find("r_boob") != lo.npos) {
      if (!rig.bustR.empty()) { if (void* t = pickSemantic(rig.bustR.front())) return t; }
    } else if (lo.find("lthightwist") != lo.npos || lo.find("l_thightwist") != lo.npos) {
      if (void* t = pickSemantic(rig.thighTwistL)) return t;
      if (void* t = pickSemantic(rig.thighL)) return t;
    } else if (lo.find("rthightwist") != lo.npos || lo.find("r_thightwist") != lo.npos) {
      if (void* t = pickSemantic(rig.thighTwistR)) return t;
      if (void* t = pickSemantic(rig.thighR)) return t;
    } else if (lo.find("l_thigh") != lo.npos) {
      if (void* t = pickSemantic(rig.thighL)) return t;
    } else if (lo.find("r_thigh") != lo.npos) {
      if (void* t = pickSemantic(rig.thighR)) return t;
    } else if (lo.find("l_calf") != lo.npos) {
      if (void* t = pickSemantic(rig.calfL)) return t;
    } else if (lo.find("r_calf") != lo.npos) {
      if (void* t = pickSemantic(rig.calfR)) return t;
    } else if (lo.find("pelvis") != lo.npos) {
      if (void* t = pickSemantic(rig.pelvisIdx)) return t;
    } else if (lo.find("spine2") != lo.npos) {
      if (void* t = pickSemantic(rig.spine2Idx)) return t;
    } else if (lo.find("spine1") != lo.npos) {
      if (void* t = pickSemantic(rig.spine1Idx)) return t;
    } else if (lo.find("neck") != lo.npos) {
      if (void* t = pickSemantic(rig.neckIdx)) return t;
    } else if (lo.find("head") != lo.npos) {
      if (void* t = pickSemantic(rig.headIdx)) return t;
    }
  }
  // Fallback: walk up ancestor chain
  std::string cur = path;
  for (;;) {
    const auto slash = cur.find_last_of('/');
    if (slash == cur.npos || slash == 0) break;
    cur.resize(slash);
    const auto s2 = cur.find_last_of('/');
    const auto anc = s2 == cur.npos ? cur : cur.substr(s2 + 1);
    if (!anc.empty()) {
      if (void* t = pick("**/" + anc)) { exact = false; return t; }
    }
  }
  return nullptr;
}

void MountPartSource(Mounted& m, const EffectiveRule& rule, void* rootPtr,
                     const RuntimeBodySculpt::CachedRig& rig, ULONGLONG nowTick, bool& changed) {
  const uint64_t serial = DemandLoadingProbe::CurrentInstalledGenerationSerial();
  if (m.accessory && (!RuntimeStage::AccessoryAlive(*m.accessory) || m.partGeneration != serial)) {
    RuntimeStage::DestroyAccessory(*m.accessory);
    m.accessory.reset();
    changed = true;
  }
  if (!m.accessory) {
    if (m.everSpawned && nowTick < m.nextRespawnAt) return;
    auto load = EnsurePartLoad(rule.source, nowTick);
    if (!load) return;
    const int state = RuntimeStage::PollAccessoryPart(*load);
    if (state == 0) {
      auto& e = partLoads[rule.source];
      if (!e.waitLogged && e.requestedAt && nowTick - e.requestedAt > 8000) {
        e.waitLogged = true;
        Log("[GLOBAL-ATTACH-WAIT] part=%s stage=%s waitedMs=%llu", rule.source.c_str(),
            RuntimeStage::AccessoryStage(*load).c_str(), (unsigned long long)(nowTick - e.requestedAt));
      }
      return;
    }
    if (state < 0) {
      auto& e = partLoads[rule.source];
      e.error = RuntimeStage::AccessoryError(*load);
      e.retryAt = nowTick + 10000;
      e.load.reset();
      lastRuntimeError = rule.source + ": " + e.error;
      changed = true;  // republish the catalog so the panel shows the failure
      Log("[GLOBAL-ATTACH-GAP] part=%s reason=%s retryInMs=10000", rule.source.c_str(), e.error.c_str());
      return;
    }
    RuntimeStage::AccessoryMount mount;
    mount.parent = rig.rootTransform.Get();
    mount.ownerRoot = rootPtr;
    mount.name = "EFF_Accessory_" + rule.source.substr(rule.source.find('/') + 1);
    size_t matched = 0;
    for (const auto& bp : RuntimeStage::AccessoryBones(*load)) {
      bool exact = false;
      void* t = ResolveRigBone(rig, bp, exact);
      if (exact) ++matched;
      if (!t) t = RigNode(rig, rig.pelvisIdx);
      if (!t) t = RigNode(rig, rig.bipRootIdx);
      mount.bones.push_back(t);
    }
    // Skip transient skill afterimages / VFX clones that lack a real character skeleton.
    if (matched == 0 && !RigNode(rig, rig.pelvisIdx)) {
      return;
    }
    mount.rootBone = RigNode(rig, rig.rootScaleIdx);
    if (!mount.rootBone) mount.rootBone = RigNode(rig, rig.bipRootIdx);
    if (!mount.rootBone) mount.rootBone = rig.rootTransform.Get();
    for (auto& b : mount.bones) if (!b) b = mount.rootBone;
    if (!Alive(mount.parent)) mount.parent = mount.rootBone;
    std::string error;
    m.accessory = RuntimeStage::MountAccessory(load, mount, error);
    m.everSpawned = true;
    m.nextRespawnAt = nowTick + 800;
    if (!m.accessory) {
      m.failed = true;
      changed = true;
      lastRuntimeError = rule.source + ": " + error;
      Log("[GLOBAL-ATTACH-GAP] partMount=%s char=%s reason=%s", rule.source.c_str(), rig.character.c_str(), error.c_str());
      return;
    }
    m.partGeneration = RuntimeStage::AccessoryGeneration(*load);
    changed = true;
    Log("[GLOBAL-ATTACH-MOUNT] source=%s char=%s bones=%zu matched=%zu preview=%d",
        rule.source.c_str(), rig.character.c_str(), mount.bones.size(), matched, int(rig.isPreview));
  }
  RuntimeStage::UpdateAccessory(*m.accessory, rule.position, rule.rotation, rule.scale);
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
      if (IsPartSource(r.source)) break;  // skinned parts bind their own bones: one mount per rule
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
  {
    size_t parts = 0, perCharRules = 0;
    std::string chars;
    for (const auto& r : activeRules) {
      if (IsPartSource(r.source)) ++parts;
      if (!r.character.empty()) { ++perCharRules; if (chars.find(r.character) == std::string::npos) chars += r.character + ","; }
    }
    size_t configured = cachedConfig.global.rules.size();
    for (const auto& [cid, prof] : cachedConfig.perChar) configured += prof.rules.size();
    Log("[GLOBAL-ATTACH-RULES] master=%d hidden=%d configured=%zu ini=%zu active=%zu parts=%zu perChar=%zu chars=[%s]",
        int(cachedConfig.masterEnabled), int(lastHidden), configured, RuntimeControls::boneAttachRules.size(),
        activeRules.size(), parts, perCharRules, chars.c_str());
    rulesMatchLogged = false;
  }
  // Drop shared "part:" loads (Mesh bundle + Material lease) that no rule references any more.
  for (auto it = partLoads.begin(); it != partLoads.end();) {
    const bool used = std::any_of(activeRules.begin(), activeRules.end(),
                                  [&](const EffectiveRule& r) { return r.source == it->first; });
    it = used ? std::next(it) : partLoads.erase(it);
  }
}

void ScanCatalog(bool manual = true) noexcept {
  try {
    RuntimeBodySculpt::RefreshLiveRigs(true, nullptr, manual);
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

    size_t liveCount = 0, pending = 0, failed = 0;
    for (const auto& [k, m] : mounted) {
      if ((m.modInst && Alive(m.modInst->object.Get())) || Alive(m.gameClone.Get()) ||
          (m.accessory && RuntimeStage::AccessoryAlive(*m.accessory))) {
        ++liveCount;
      } else if (m.failed || (IsPartSource(m.source) && partLoads.count(m.source) &&
                              !partLoads.at(m.source).error.empty() && !partLoads.at(m.source).load)) {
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
    cat->lastAlignMessage = lastAlignMessage;
    cat->alignSeq = alignMessageSeq;
    for (const auto& [k, m] : mounted) {
      if (m.accessory && RuntimeStage::AccessoryAlive(*m.accessory) &&
          RuntimeStage::AccessoryIsDualBreast(*m.accessory)) {
        cat->dualBreastParts.insert(m.source);
      }
    }
    auto prev = RuntimeControls::panel.globalAttachments.ReadCatalog();
    if (manual || !prev || prev->availableParts.empty()) {
      RuntimeStage::ListAccessoryParts(cat->availableParts, &cat->availablePartLabels);
    } else {
      cat->availableParts = prev->availableParts;
      cat->availablePartLabels = prev->availablePartLabels;
    }

    if (manual || settings.DetailedDiagnostics()) {
      Log("[GLOBAL-ATTACH-SCAN] chars=%zu liveMounted=%zu pending=%zu failed=%zu",
          cat->detectedCharacters.size(), cat->activeMounted, cat->pendingCount, cat->failedCount);
    }
    RuntimeControls::panel.globalAttachments.PublishCatalog(std::move(cat));
  } catch (const std::exception& e) {
    Log("[GLOBAL-ATTACH-SCAN-GAP] reason=%s", e.what());
  }
}

void Frame() noexcept {
  try {
  if (!RuntimeShapes::enabled || !RuntimeShapes::Main() || !Native::enabled) return;
  try {
    static ULONGLONG lastAutoScanTick = 0;
    if (RuntimeControls::panel.globalAttachments.scanRequested.exchange(false, std::memory_order_acq_rel)) {
      ScanCatalog(true);
      lastAutoScanTick = GetTickCount64();
    } else if (RuntimeControls::panel.open.load(std::memory_order_relaxed)) {
      static uint64_t autoScanOwnerRev = ~uint64_t(0);
      static ULONGLONG autoScanAt = 0;
      const uint64_t curRev = RuntimeCharacterScanner::CharOwnerRevision() + RuntimeCharacterScanner::sceneOwnerRevision;
      const ULONGLONG nowTick = GetTickCount64();
      if (autoScanOwnerRev != curRev) {
        autoScanOwnerRev = curRev;
        const ULONGLONG earliest = lastAutoScanTick ? (lastAutoScanTick + 4000) : 0;
        autoScanAt = std::max(nowTick + 1200, earliest);
      }
      if (autoScanAt && nowTick >= autoScanAt) { autoScanAt = 0; lastAutoScanTick = nowTick; ScanCatalog(false); }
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

    // Ensure live character rigs are fresh (revision-gated with 500ms fallback poll)
    static uint64_t lastAttachOwnerRev = ~uint64_t(0);
    static uint64_t lastAttachCloneRev = ~uint64_t(0);
    static uint64_t lastAttachSceneRev = ~uint64_t(0);
    static size_t lastAttachPerfCount = ~size_t(0);
    static size_t lastAttachTimelineCount = ~size_t(0);
    static ULONGLONG nextAttachRigPollTick = 0;
    const ULONGLONG curTick = GetTickCount64();
    const uint64_t curOwnerRev = RuntimeCharacterScanner::CharOwnerRevision();
    const uint64_t curCloneRev = FullResourceReload::materialCloneRevision;
    const uint64_t curSceneRev = RuntimeCharacterScanner::sceneOwnerRevision;
    const size_t curPerfCount = RuntimeGlobalCloth::performance.size();
    const size_t curTimelineCount = RuntimeGlobalCloth::timelineActors.size();
    if (RuntimeBodySculpt::rigs.empty() ||
        curOwnerRev != lastAttachOwnerRev ||
        curCloneRev != lastAttachCloneRev ||
        curSceneRev != lastAttachSceneRev ||
        curPerfCount != lastAttachPerfCount ||
        curTimelineCount != lastAttachTimelineCount ||
        curTick >= nextAttachRigPollTick) {
      lastAttachOwnerRev = curOwnerRev;
      lastAttachCloneRev = curCloneRev;
      lastAttachSceneRev = curSceneRev;
      lastAttachPerfCount = curPerfCount;
      lastAttachTimelineCount = curTimelineCount;
      nextAttachRigPollTick = curTick + 500;
      RuntimeBodySculpt::RefreshLiveRigs();
    }
    for (auto& [k, m] : mounted) m.activeThisPass = false;

    const auto clock = NativeBundle::Clock();
    const ULONGLONG nowTick = GetTickCount64();
    std::set<Native::Generation*> stepped;
    bool mountedStateChanged = false;

    if (!rulesMatchLogged) {
      rulesMatchLogged = true;
      std::string rigChars;
      size_t matchedRules = 0;
      for (const auto& [rootPtr, rig] : RuntimeBodySculpt::rigs) {
        rigChars += rig.character + (rig.isPreview ? "(ui)," : ",");
      }
      for (const auto& r : activeRules) {
        bool any = false;
        for (const auto& [rootPtr, rig] : RuntimeBodySculpt::rigs)
          if (Alive(rootPtr) && !rig.nodes.empty() && (r.character.empty() || r.character == rig.character)) { any = true; break; }
        if (any) ++matchedRules;
        else Log("[GLOBAL-ATTACH-MATCH] rule=%s char=%s source=%s liveCharacter=0", r.key.c_str(), r.character.c_str(), r.source.c_str());
      }
      Log("[GLOBAL-ATTACH-MATCH] rules=%zu matched=%zu rigs=[%s]", activeRules.size(), matchedRules, rigChars.c_str());
    }

    for (const auto& [rootPtr, rig] : RuntimeBodySculpt::rigs) {
      if (!Alive(rootPtr) || rig.nodes.empty()) continue;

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

        const bool partSource = IsPartSource(rule.source);
        void* boneT = nullptr;
        if (partSource) {
          // Skinned parts bind every Mesh bone themselves; the mount key only needs a stable anchor.
          boneT = rig.rootTransform.Get();
        } else {
          auto boneIndices = RuntimeBodySculpt::MatchSelector(rig, rule.bonePath);
          if (boneIndices.empty()) continue;
          boneT = rig.nodes[boneIndices.front()].transform.Get();
        }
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

        if (partSource) {
          MountPartSource(m, rule, rootPtr, rig, nowTick, mountedStateChanged);
        } else if (rule.source.rfind("mod:", 0) == 0) {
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
              // v2.0.27: 3D UIModel cameras (CharUI layer 13) reject m_RenderInUI == 1;
              // preserve authored renderInUI flag and follow the owner GameObject layer.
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
    // Phase 3: process on-demand full-body auto-align requests from the panel.
    auto alignReqs = RuntimeControls::panel.globalAttachments.TakeAutoAlignRequests();
    if (!alignReqs.empty()) {
      auto cfg = RuntimeControls::panel.globalAttachments.ReadConfig();
      bool anyUpdated = false;
      int okCount = 0, failCount = 0;
      std::string lastSummary;
      for (const auto& req : alignReqs) {
        auto* prof = req.character.empty() ? &cfg.global
                                           : (cfg.perChar.count(req.character) ? &cfg.perChar[req.character] : nullptr);
        if (!prof || prof->rules.empty()) {
          lastSummary = EiemZhTw::Text(u8"当前目标没有可对齐的部件规则");
          continue;
        }
        const int iStart = (req.ruleIndex >= 0 && req.ruleIndex < int(prof->rules.size())) ? req.ruleIndex : 0;
        const int iEnd   = (req.ruleIndex >= 0 && req.ruleIndex < int(prof->rules.size())) ? req.ruleIndex + 1 : int(prof->rules.size());
        for (int idx = iStart; idx < iEnd; ++idx) {
          auto& r = prof->rules[size_t(idx)];
          if (!r.enabled || !IsPartSource(r.source)) continue;
          const std::string keyPrefix = "studio:" + req.character + ":" + std::to_string(idx) + ":";
          const Mounted* foundMount = nullptr;
          const RuntimeBodySculpt::CachedRig* foundRig = nullptr;
          for (const auto& [mk, m] : mounted) {
            if (std::get<0>(mk).rfind(keyPrefix, 0) != 0) continue;
            if (!m.accessory || !RuntimeStage::AccessoryAlive(*m.accessory)) continue;
            void* ownerPtr = m.owner.Get();
            auto rit = RuntimeBodySculpt::rigs.find(ownerPtr);
            if (rit == RuntimeBodySculpt::rigs.end()) continue;
            // Prefer non-preview world rig, or take whichever is live
            if (!foundMount || (foundRig && foundRig->isPreview && !rit->second.isPreview)) {
              foundMount = &m;
              foundRig = &rit->second;
            }
          }
          if (!foundMount || !foundRig) {
            ++failCount;
            lastSummary = EiemZhTw::Text(u8"未找到已挂载的活体角色，请先让目标角色上场并等待部件加载完成");
            continue;
          }
          RuntimeStage::AccessoryRigBones rb;
          rb.pelvis = RigNode(*foundRig, foundRig->pelvisIdx);
          rb.spine1 = RigNode(*foundRig, foundRig->spine1Idx);
          rb.spine2 = RigNode(*foundRig, foundRig->spine2Idx);
          rb.neck   = RigNode(*foundRig, foundRig->neckIdx);
          rb.head   = RigNode(*foundRig, foundRig->headIdx);
          rb.bustL  = !foundRig->bustL.empty() ? RigNode(*foundRig, foundRig->bustL.front()) : nullptr;
          rb.bustR  = !foundRig->bustR.empty() ? RigNode(*foundRig, foundRig->bustR.front()) : nullptr;
          rb.thighL = RigNode(*foundRig, foundRig->thighL);
          rb.thighR = RigNode(*foundRig, foundRig->thighR);
          rb.calfL  = RigNode(*foundRig, foundRig->calfL);
          rb.calfR  = RigNode(*foundRig, foundRig->calfR);

          auto res = RuntimeStage::AutoAlignAccessory(*foundMount->accessory, rb, req.zoneOverride);
          const std::string itemName = r.label.empty() ? r.source.substr(5) : r.label;
          const std::array<float, 3> zero{0.f, 0.f, 0.f}, one{1.f, 1.f, 1.f};
          const bool handTuned = r.position != zero || r.rotation != zero || r.scale != one;
          if (res.ok && res.fallback && handTuned) {
            // Nothing was measured on this body: a default would wipe the user's own values.
            ++failCount;
            lastSummary = std::string(EiemZhTw::Text(u8"没有量到身体特征点，已保留原本的数值: ")) + itemName;
            Log("[GLOBAL-ATTACH-AUTOALIGN-KEEP] char=%s part=%s zone=%s reason=%s",
                foundRig->character.c_str(), r.source.c_str(), res.zone.c_str(), res.note.c_str());
          } else if (res.ok) {
            r.position = res.pos;
            r.rotation = res.rot;
            r.scale = res.scale;
            r.uniformScale = (std::fabs(res.scale[0] - res.scale[1]) < 1e-4f && std::fabs(res.scale[1] - res.scale[2]) < 1e-4f);
            anyUpdated = true;
            ++okCount;
            const char* modeZh = res.fallback ? EiemZhTw::Text(u8"骨架估算") : EiemZhTw::Text(u8"身体网格");
            lastSummary = std::string(EiemZhTw::Text(u8"已自动对齐 ")) + itemName + " (" + modeZh + "/" + res.zone + ")";
            Log("[GLOBAL-ATTACH-AUTOALIGN] char=%s part=%s zone=%s mode=%s pos=(%.4f,%.4f,%.4f) scale=%.3f",
                foundRig->character.c_str(), r.source.c_str(), res.zone.c_str(), res.note.c_str(),
                res.pos[0], res.pos[1], res.pos[2], res.scale[0]);
          } else {
            ++failCount;
            lastSummary = std::string(EiemZhTw::Text(u8"自动对齐失败: ")) + res.note;
            Log("[GLOBAL-ATTACH-AUTOALIGN-GAP] char=%s part=%s reason=%s",
                foundRig->character.c_str(), r.source.c_str(), res.note.c_str());
          }
        }
      }
      if (anyUpdated) {
        RuntimeControls::panel.globalAttachments.WriteConfig(std::move(cfg));
        RuntimeControls::panel.globalAttachments.SaveNow();
        if (okCount > 1) {
          lastSummary = std::string(EiemZhTw::Text(u8"已批量自动对齐 ")) + std::to_string(okCount) + EiemZhTw::Text(u8" 个部件") +
                        (failCount > 0 ? (std::string(u8" (") + std::to_string(failCount) + EiemZhTw::Text(u8" 个跳过)")) : "");
        }
      }
      lastAlignMessage = lastSummary;
      ++alignMessageSeq;
      mountedStateChanged = true;
    }

    if (mountedStateChanged && RuntimeControls::panel.open.load(std::memory_order_relaxed)) {
      ScanCatalog();
    }
  } catch (const std::exception& e) {
    static unsigned failures = 0;
    if (failures++ < 5) Log("[GLOBAL-ATTACH-GAP] frame=%s", e.what());
  }

  } catch (const std::exception& eexNoexceptGuard) {
    static unsigned eexGuardHits = 0;  // first 8, then every 600th: never floods eff_log.txt
    if (eexGuardHits++ < 8 || eexGuardHits % 600 == 0)
      Log("[EFF-EX-GUARD] fn=%s hits=%u reason=%s", "Frame", eexGuardHits, eexNoexceptGuard.what());
  } catch (...) {
    static unsigned eexGuardUnknown = 0;
    if (eexGuardUnknown++ < 8 || eexGuardUnknown % 600 == 0)
      Log("[EFF-EX-GUARD] fn=%s hits=%u reason=unknown", "Frame", eexGuardUnknown);
  }
}

} // namespace RuntimeGlobalAttachments
}  // namespace Entry
