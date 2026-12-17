#pragma once
// EFF-EX shared live-character scanner (playable-character roots, NPC/prop exclusion, scene
// Animator scan) used by the Material/Face Studio, body sculpt and bone attachments.
// Header-only with C++17 inline state so TU5/TU6/TU7 share one instance in the split build.
namespace Entry {
namespace RuntimeCharacterScanner {
using RuntimeShapes::Alive;
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;

struct SceneOwner {
  Ref root;
  std::string character;
  bool isPreview = false;
};

struct ScannerApi {
  Ref animatorType;
  void* findObjects2 = nullptr; // UnityEngine.Object.FindObjectsOfType(Type, bool)
  void* findObjects1 = nullptr; // UnityEngine.Object.FindObjectsOfType(Type)
  void* findAll = nullptr;      // UnityEngine.Resources.FindObjectsOfTypeAll(Type) (last resort)
  bool initialized = false;
};
inline ScannerApi scannerApi;

inline std::unordered_map<void*, SceneOwner> sceneOwners;
inline std::unordered_map<void*, Ref> knownNpcRoots;
inline std::set<std::string> knownNpcCodes;
inline int lastSceneScanFrame = -9999;
inline uint64_t sceneOwnerRevision = 0;

inline bool IsNpcPath(const std::string& path) {
  if (path.empty()) return false;
  const auto low = EiemGlobalMaterials::LowerAscii(path);
  return low.find("/npc/") != std::string::npos ||
         low.find("/npcs/") != std::string::npos ||
         low.find("/enemy/") != std::string::npos ||
         low.find("/enemies/") != std::string::npos ||
         low.find("/monster/") != std::string::npos ||
         low.find("/boss/") != std::string::npos ||
         low.find("/doodad/") != std::string::npos ||
         low.find("/interactive/") != std::string::npos;
}

inline bool IsNpcOrPropName(const std::string& name) {
  if (name.empty()) return false;
  const auto low = EiemGlobalMaterials::LowerAscii(name);
  return low.find("npc_") != std::string::npos ||
         low.find("_npc") != std::string::npos ||
         low.rfind("eny_", 0) == 0 ||
         low.rfind("int_", 0) == 0 ||
         low.rfind("dyn_", 0) == 0 ||
         low.rfind("att_widget_", 0) == 0 ||
         low.rfind("abilityentity_", 0) == 0 ||
         low.rfind("wpn_", 0) == 0 ||
         low.rfind("p_", 0) == 0;
}

inline bool IsRootActive(void* root) noexcept {
  if (!Alive(root)) return false;
  if (!RuntimeShapes::api.activeInHierarchy) return true;
  try {
    return Scalar<unsigned char>(RuntimeShapes::api.activeInHierarchy, root) != 0;
  } catch (...) {
    return true;
  }
}

inline bool IsKnownPlayableCode(const std::string& code) {
  return code != "minghe" && EiemGlobalMaterials::KnownCharacterZhName(code) != nullptr;
}

inline void RefreshNpcBlacklist() noexcept {
  try {
  namespace R = FullResourceReload;
  // Prune dead root pointers, keep knownNpcCodes for the session
  for (auto it = knownNpcRoots.begin(); it != knownNpcRoots.end();) {
    if (it->second.Get() != it->first || !Alive(it->first)) it = knownNpcRoots.erase(it);
    else ++it;
  }
  auto inspect = [&](const Ref& ref, const std::string& path) {
    if (!IsNpcPath(path)) return;
    void* root = ref.Get();
    if (Alive(root) && !knownNpcRoots.count(root)) knownNpcRoots.emplace(root, Ref::Make(root, true));
    const auto norm = R::NormalizeAssetPath(path);
    auto ch = EiemCharacterMods::Character(norm);
    if (ch.empty()) ch = EiemGlobalMaterials::ExtractCharacterCode(norm);
    if (!ch.empty() && !IsKnownPlayableCode(ch)) knownNpcCodes.insert(std::move(ch));
  };
  for (const auto& [k, part] : R::liveParts) if (part.part.Get()) inspect(part.root, part.path);
  for (const auto& [k, clone] : R::liveControlledClones) inspect(clone.root, clone.path);
  for (const auto& [k, clone] : R::liveMaterialClones) inspect(clone.root, clone.path);

  } catch (const std::exception& eexNoexceptGuard) {
    static unsigned eexGuardHits = 0;  // first 8, then every 600th: never floods eff_log.txt
    if (eexGuardHits++ < 8 || eexGuardHits % 600 == 0)
      Log("[EFF-EX-GUARD] fn=%s hits=%u reason=%s", "RefreshNpcBlacklist", eexGuardHits, eexNoexceptGuard.what());
  } catch (...) {
    static unsigned eexGuardUnknown = 0;
    if (eexGuardUnknown++ < 8 || eexGuardUnknown % 600 == 0)
      Log("[EFF-EX-GUARD] fn=%s hits=%u reason=unknown", "RefreshNpcBlacklist", eexGuardUnknown);
  }
}

inline bool IsExcludedNpc(void* root, const std::string& path, const std::string& ch) noexcept {
  try {
  if (IsNpcPath(path)) return true;
  if (root) { auto it = knownNpcRoots.find(root); if (it != knownNpcRoots.end() && it->second.Get() == root) return true; }
  if (!ch.empty() && (ch == "minghe" || knownNpcCodes.count(ch))) return true;
  if (Alive(root)) {
    try {
      const auto n = String(Call(RuntimeShapes::api.name, root));
      if (IsNpcOrPropName(n)) return true;
    } catch (...) {}
  }
  return false;

  } catch (const std::exception& eexNoexceptGuard) {
    static unsigned eexGuardHits = 0;  // first 8, then every 600th: never floods eff_log.txt
    if (eexGuardHits++ < 8 || eexGuardHits % 600 == 0)
      Log("[EFF-EX-GUARD] fn=%s hits=%u reason=%s", "IsExcludedNpc", eexGuardHits, eexNoexceptGuard.what());
    return false;
  } catch (...) {
    static unsigned eexGuardUnknown = 0;
    if (eexGuardUnknown++ < 8 || eexGuardUnknown % 600 == 0)
      Log("[EFF-EX-GUARD] fn=%s hits=%u reason=unknown", "IsExcludedNpc", eexGuardUnknown);
    return false;
  }
  return false;
}

inline void EnsureScannerApi() noexcept {
  if (scannerApi.initialized) return;
  scannerApi.initialized = true;
  try {
    size_t count = 0;
    auto domain = il2cpp_domain_get();
    auto assemblies = domain ? il2cpp_domain_get_assemblies(domain, &count) : nullptr;
    if (!assemblies || !count) return;
    if (auto animClass = FindClass("UnityEngine", "Animator", assemblies, count)) {
      scannerApi.animatorType = FullResourceReload::Type(animClass);
    }
    if (auto objClass = FindClass("UnityEngine", "Object", assemblies, count)) {
      scannerApi.findObjects2 = Exact(objClass, "FindObjectsOfType", {"System.Type", "System.Boolean"}, "UnityEngine.Object[]", true);
      if (!scannerApi.findObjects2) {
        scannerApi.findObjects1 = Exact(objClass, "FindObjectsOfType", {"System.Type"}, "UnityEngine.Object[]", true);
      }
    }
    if (auto resources = FindClass("UnityEngine", "Resources", assemblies, count)) {
      scannerApi.findAll = Exact(resources, "FindObjectsOfTypeAll", {"System.Type"}, "UnityEngine.Object[]", true);
    }
  } catch (...) {}
}

inline bool LooksLikePreviewName(const std::string& text) {
  const auto low = EiemGlobalMaterials::LowerAscii(text);
  return low.find("uimodel") != std::string::npos || low.find("/uimodels/") != std::string::npos;
}

inline std::string ResolveCharacterCodeDeep(void* root, const std::string& path, bool allowChildScan = false) noexcept {
  namespace R = FullResourceReload;
  try {
    if (IsNpcPath(path)) return {};
    if (!path.empty()) {
      const auto norm = R::NormalizeAssetPath(path);
      if (auto ch = EiemCharacterMods::Character(norm); !ch.empty()) {
        return IsExcludedNpc(root, norm, ch) ? std::string() : ch;
      }
      if (auto ch = EiemGlobalMaterials::ExtractCharacterCode(norm); !ch.empty()) {
        return IsExcludedNpc(root, norm, ch) ? std::string() : ch;
      }
    }
    if (!Alive(root)) return {};
    const auto rootName = String(Call(RuntimeShapes::api.name, root));
    if (IsNpcOrPropName(rootName)) return {};
    if (auto ch = EiemGlobalMaterials::ExtractCharacterCode(rootName); !ch.empty()) {
      return IsExcludedNpc(root, path, ch) ? std::string() : ch;
    }

    // Climb up to 2 parent GameObjects in case Animator sits on a child node under chr_XXXX_...
    if (R::api.goTransform && R::api.parent && R::api.componentGo) {
      void* t = Call(R::api.goTransform, root);
      for (int d = 0; d < 2 && Alive(t); ++d) {
        t = Call(R::api.parent, t);
        if (!Alive(t)) break;
        void* pgo = Call(R::api.componentGo, t);
        if (!Alive(pgo)) break;
        const auto pn = String(Call(RuntimeShapes::api.name, pgo));
        if (IsNpcOrPropName(pn)) return {};
        if (auto ch = EiemGlobalMaterials::ExtractCharacterCode(pn); !ch.empty()) {
          return IsExcludedNpc(pgo, path, ch) ? std::string() : ch;
        }
      }
    }

    // Only scan child Renderers when explicitly allowed (known character owner, never arbitrary scene props/platforms!)
    if (allowChildScan) {
      size_t inspected = 0;
      for (const auto& comp : R::Components(root)) {
        void* rObj = comp.Get();
        if (!Alive(rObj) || !RuntimeShapes::RendererKind(rObj)) continue;
        if (++inspected > 12) break;
        if (auto ch = EiemGlobalMaterials::ExtractCharacterCode(String(Call(RuntimeShapes::api.name, rObj))); !ch.empty())
          return IsExcludedNpc(root, path, ch) ? std::string() : ch;
        if (void* mesh = RuntimeShapes::SourceMesh(rObj); Alive(mesh)) {
          if (auto ch = EiemGlobalMaterials::ExtractCharacterCode(String(Call(RuntimeShapes::api.name, mesh))); !ch.empty())
            return IsExcludedNpc(root, path, ch) ? std::string() : ch;
        }
        if (UnityApi::rendererSharedMaterials) {
          auto mats = Ref::Make(Call(UnityApi::rendererSharedMaterials, rObj), false);
          if (mats.Get()) {
            for (auto mat : R::ReferenceArray(mats.Get())) {
              if (!Alive(mat)) continue;
              if (auto ch = EiemGlobalMaterials::ExtractCharacterCode(String(Call(RuntimeShapes::api.name, mat))); !ch.empty())
                return IsExcludedNpc(root, path, ch) ? std::string() : ch;
            }
          }
        }
      }
    }
  } catch (...) {}
  return {};
}

inline void PruneSceneOwners() noexcept {
  try {
  RefreshNpcBlacklist();
  for (auto it = sceneOwners.begin(); it != sceneOwners.end();) {
    if (it->second.root.Get() != it->first || !IsRootActive(it->first) ||
        IsExcludedNpc(it->first, {}, it->second.character)) {
      it = sceneOwners.erase(it);
      ++sceneOwnerRevision;
    } else {
      ++it;
    }
  }

  } catch (const std::exception& eexNoexceptGuard) {
    static unsigned eexGuardHits = 0;  // first 8, then every 600th: never floods eff_log.txt
    if (eexGuardHits++ < 8 || eexGuardHits % 600 == 0)
      Log("[EFF-EX-GUARD] fn=%s hits=%u reason=%s", "PruneSceneOwners", eexGuardHits, eexNoexceptGuard.what());
  } catch (...) {
    static unsigned eexGuardUnknown = 0;
    if (eexGuardUnknown++ < 8 || eexGuardUnknown % 600 == 0)
      Log("[EFF-EX-GUARD] fn=%s hits=%u reason=unknown", "PruneSceneOwners", eexGuardUnknown);
  }
}

inline void ScanSceneAnimators(bool force = false, std::vector<std::string>* unresolvedOut = nullptr) noexcept {
  try {
  namespace R = FullResourceReload;
  if (!RuntimeShapes::enabled || !RuntimeShapes::Main()) return;
  PruneSceneOwners();
  const int frame = RuntimeShapes::lastFrame;
  static ULONGLONG lastSceneScanTick = 0;
  const ULONGLONG nowScanTick = GetTickCount64();
  if (!force && (frame == lastSceneScanFrame || (lastSceneScanTick && nowScanTick - lastSceneScanTick < 2000))) return;
  lastSceneScanFrame = frame;
  lastSceneScanTick = nowScanTick;
  EnsureScannerApi();
  if (!scannerApi.animatorType.Get() || !R::api.componentGo) return;

  try {
    void* arrObj = nullptr;
    bool usedAllResources = false;
    if (scannerApi.findObjects2) {
      unsigned char includeInactive = 1;
      void* args[] = {scannerApi.animatorType.Get(), &includeInactive};
      arrObj = Call(scannerApi.findObjects2, nullptr, args);
    } else if (scannerApi.findObjects1) {
      void* args[] = {scannerApi.animatorType.Get()};
      arrObj = Call(scannerApi.findObjects1, nullptr, args);
    } else if (scannerApi.findAll) {
      void* args[] = {scannerApi.animatorType.Get()};
      arrObj = Call(scannerApi.findAll, nullptr, args);
      usedAllResources = true;
    }
    if (!arrObj) return;

    auto animArr = Ref::Make(arrObj, false);
    const auto animators = R::ReferenceArray(animArr.Get());
    size_t addedOrUpdated = 0;
    size_t unresolvedLogged = 0;

    for (void* anim : animators) {
      if (!Alive(anim)) continue;
      void* go = Call(R::api.componentGo, anim);
      if (!Alive(go)) continue;

      if (usedAllResources) {
        bool isSceneObj = false;
        if (RuntimeShapes::api.activeInHierarchy && Scalar<unsigned char>(RuntimeShapes::api.activeInHierarchy, go))
          isSceneObj = true;
        if (!isSceneObj && R::api.goTransform && R::api.parent) {
          void* t = Call(R::api.goTransform, go);
          if (Alive(t) && Alive(Call(R::api.parent, t))) isSceneObj = true;
        }
        if (!isSceneObj) {
          const auto n = String(Call(RuntimeShapes::api.name, go));
          if (n.find("(Clone)") != std::string::npos) isSceneObj = true;
        }
        if (!isSceneObj) continue;
      }

      // Climb up to 2 parents to anchor strictly on a chr_<digits>_<code> root (never platforms/props/NPCs!)
      void* anchor = go;
      std::string anchorName = String(Call(RuntimeShapes::api.name, anchor));
      if (R::api.goTransform && R::api.parent) {
        void* t = Call(R::api.goTransform, anchor);
        for (int d = 0; d < 2 && Alive(t); ++d) {
          void* pt = Call(R::api.parent, t);
          if (!Alive(pt)) break;
          void* pgo = Call(R::api.componentGo, pt);
          if (!Alive(pgo)) break;
          const auto pn = String(Call(RuntimeShapes::api.name, pgo));
          if (!IsNpcOrPropName(pn) && !EiemGlobalMaterials::ExtractCharacterCode(pn).empty()) {
            anchor = pgo;
            anchorName = pn;
          }
          t = pt;
        }
      }

      if (IsNpcOrPropName(anchorName) || !IsRootActive(anchor)) continue;
      const auto ch = ResolveCharacterCodeDeep(anchor, {}, false);
      if (!ch.empty()) {
        const bool preview = LooksLikePreviewName(anchorName) || (R::liveUIModels.count(anchor) != 0);
        // Exclude static baked scene NPCs (world chr_* models without "(Clone)" that aren't UI models or tracked playable parts)
        bool isTrackedPlayable = preview;
        if (!isTrackedPlayable) {
          for (const auto& [k, part] : R::liveParts) {
            if (part.part.Get() && part.root.Get() == anchor && !IsNpcPath(part.path)) { isTrackedPlayable = true; break; }
          }
        }
        if (!isTrackedPlayable && anchorName.find("(Clone)") == std::string::npos) continue;

        auto it = sceneOwners.find(anchor);
        if (it == sceneOwners.end() || it->second.character != ch || it->second.isPreview != preview) {
          sceneOwners.insert_or_assign(anchor, SceneOwner{Ref::Make(anchor, true), ch, preview});
          ++sceneOwnerRevision;
          ++addedOrUpdated;
        }
      } else if (unresolvedOut && unresolvedLogged < 16) {
        // Only log unrecognized roots that look like humanoid characters (not VFX/props/weapons!)
        const auto lowAnchor = EiemGlobalMaterials::LowerAscii(anchorName);
        if (lowAnchor.find("postmodel") == std::string::npos && lowAnchor.find("uimodel") == std::string::npos) continue;
        bool hasBip = false;
        if (R::api.goTransform && R::api.childCount && R::api.getChild) {
          void* t = Call(R::api.goTransform, anchor);
          const int cc = Alive(t) ? Scalar<int>(R::api.childCount, t) : 0;
          for (int i = 0; i < cc && i < 16; ++i) {
            int idx = i;
            void* a[] = {&idx};
            void* c = Call(R::api.getChild, t, a);
            if (!Alive(c)) continue;
            const auto cn = EiemGlobalMaterials::LowerAscii(String(Call(RuntimeShapes::api.name, c)));
            if (cn == "bip001") { hasBip = true; break; }
          }
        }
        if (hasBip) {
          unresolvedOut->push_back(anchorName);
          ++unresolvedLogged;
        }
      }
    }

    if (force) {
      std::set<std::string> chSet;
      for (const auto& [ptr, so] : sceneOwners) if (!so.character.empty()) chSet.insert(so.character);
      std::string joined;
      for (const auto& c : chSet) { if (!joined.empty()) joined += ','; joined += c; }
      if (force || addedOrUpdated > 0 || settings.DetailedDiagnostics()) {
        Log("[CHAR-SCAN] animators=%zu sceneOwners=%zu updated=%zu chars=[%s]",
            animators.size(), sceneOwners.size(), addedOrUpdated, joined.c_str());
      }
      if (unresolvedOut && !unresolvedOut->empty()) {
        std::string u;
        for (const auto& name : *unresolvedOut) { if (!u.empty()) u += ','; u += name; }
        Log("[CHAR-SCAN-UNRESOLVED] count=%zu roots=[%s]", unresolvedOut->size(), u.c_str());
      }
    }
  } catch (const std::exception& e) {
    static unsigned failures = 0;
    if (failures++ < 5) Log("[CHAR-SCAN-GAP] reason=%s", e.what());
  }

  } catch (const std::exception& eexNoexceptGuard) {
    static unsigned eexGuardHits = 0;  // first 8, then every 600th: never floods eff_log.txt
    if (eexGuardHits++ < 8 || eexGuardHits % 600 == 0)
      Log("[EFF-EX-GUARD] fn=%s hits=%u reason=%s", "ScanSceneAnimators", eexGuardHits, eexNoexceptGuard.what());
  } catch (...) {
    static unsigned eexGuardUnknown = 0;
    if (eexGuardUnknown++ < 8 || eexGuardUnknown % 600 == 0)
      Log("[EFF-EX-GUARD] fn=%s hits=%u reason=unknown", "ScanSceneAnimators", eexGuardUnknown);
  }
}

// EFF-EX "character owner" revision, derived from upstream's PrefabOwnerRegistry.
// Upstream bumps ownerRevision for every world-streaming owner change (props, NPCs, effects). The
// EFF-EX studios only care about playable-character models, so this counter advances only when the
// set of live character roots actually changes. Main thread only.
inline std::unordered_map<std::string, bool> charOwnerPathCache;
inline std::set<std::string> charOwnerExtraPaths;  // normalized prefab paths named by active material overrides
inline uint64_t charOwnerExtraRevision = 0;
inline void SetCharOwnerExtraPaths(std::set<std::string> paths) {
  if (paths == charOwnerExtraPaths) return;
  PrefabOwnerRegistry::materialOverridePaths = paths;
  charOwnerExtraPaths.swap(paths);
  charOwnerPathCache.clear();
  ++charOwnerExtraRevision;
}
inline bool IsCharOwnerPath(const std::string& path) {
  if (path.empty()) return false;
  if (auto it = charOwnerPathCache.find(path); it != charOwnerPathCache.end()) return it->second;
  const auto norm = FullResourceReload::NormalizeAssetPath(path);
  bool result = false;
  if (!IsNpcPath(norm)) {
    result = !EiemCharacterMods::Character(norm).empty() || charOwnerExtraPaths.count(norm) != 0;
  }
  if (charOwnerPathCache.size() > 4096) charOwnerPathCache.clear();
  charOwnerPathCache.emplace(path, result);
  return result;
}
inline uint64_t charOwnerRevisionValue = 0, charOwnerHash = 0;
inline uint64_t charOwnerSeenOwnerRev = ~uint64_t(0), charOwnerSeenExtraRev = ~uint64_t(0);
inline uint64_t CharOwnerRevision() noexcept {
  const uint64_t rev = PrefabOwnerRegistry::ownerRevision;
  if (rev == charOwnerSeenOwnerRev && charOwnerExtraRevision == charOwnerSeenExtraRev) return charOwnerRevisionValue;
  charOwnerSeenOwnerRev = rev;
  charOwnerSeenExtraRev = charOwnerExtraRevision;
  uint64_t h = 1469598103934665603ULL;
  const auto mix = [&](uint64_t v) { h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2); };
  try {
    for (const auto& [key, part] : PrefabOwnerRegistry::liveParts)
      if (part.part.Get() && part.root.Get() && IsCharOwnerPath(part.path)) { mix(uintptr_t(part.root.Get())); mix(1); }
    for (const auto& [key, model] : PrefabOwnerRegistry::liveUIModels)
      if (model.root.Get() && IsCharOwnerPath(model.path)) { mix(uintptr_t(model.root.Get())); mix(2); }
    for (const auto& [key, clone] : PrefabOwnerRegistry::liveControlledClones)
      if (clone.root.Get() && IsCharOwnerPath(clone.path)) { mix(uintptr_t(clone.root.Get())); mix(3); }
  } catch (...) {
    mix(rev);  // never miss a change on unexpected state
  }
  if (h != charOwnerHash) { charOwnerHash = h; ++charOwnerRevisionValue; }
  return charOwnerRevisionValue;
}
} // namespace RuntimeCharacterScanner
}  // namespace Entry
