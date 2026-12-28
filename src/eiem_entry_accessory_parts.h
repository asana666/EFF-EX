#pragma once
// EFF-EX module: mod Part accessories (TU8 eff_runtime_stage; monolithic build via eiem_entry_stage.h).
//
// Global Bone Attachments source "part:<pkg>/<PartId>" mounts one Format 3 [Part...] of an installed
// Mod (skinned Mesh + its native Material + its shape.* blend-shape bindings) onto ANY live character:
//  - the Part Mesh/Material load through the same native paths as Stage [ActorPrefab] parts
//    (AuthorPartMeshLoad disk job -> in-memory AssetBundle -> Mesh; MaterialSwitch -> Material);
//  - a readable Mesh is cloned per mount, so every character gets its own bindposes: the rule's
//    pos/rot/scale become a body-space adjustment A (pivot = Mesh bounds centre) baked as
//    bindpose_i * A, which moves multi-bone skinned parts consistently (Phase 2, per character);
//  - SkinnedMeshRenderer bones are the TARGET character's own bones (resolved by the caller from
//    the Mesh bone paths), so the part follows the body exactly like the Mod's own Replace parts;
//  - blend shapes follow the source Mod's live variables (Part shape.<channel>=$var, x100), so
//    [Animation...] autoplay tracks keep animating the accessory.
// The cross-TU contract lives in entry_stage_api.h; nothing here is visible to TU5.

namespace Entry {
namespace RuntimeStage {

#ifndef EIEM_ACCESSORY_MOUNT_DEFINED
#define EIEM_ACCESSORY_MOUNT_DEFINED 1
struct AccessoryMount {
  void* parent = nullptr;
  void* ownerRoot = nullptr;
  void* rootBone = nullptr;
  std::vector<void*> bones;
  std::string name;
};
#endif

struct AccessoryPart {
  std::string package, part, materialId, error;
  std::string stage = "request";  // what the load is waiting for (diagnostics)
  uint64_t generation = 0;
  bool failed = false;
  bool materialRetried = false;
  std::shared_ptr<AuthorPartMeshLoad> disk;
  std::shared_ptr<AuthorBundle> bundle;
  std::string assetPath;
  RuntimeShapes::SwitchMaterialLease material;
  std::vector<std::string> bones;
  std::map<std::string, std::string> shapeControls;  // blend-shape channel -> $variable
};

// Which of the owner's renderers tell whether the body is on screen. Normally the "body" ones; but a Mod may
// skip the body slot and draw the whole body from an outfit slot, and then they never render at all. Until a
// body renderer has been seen once, an outfit that keeps rendering without it means the body slot is unused.
struct AccessoryOwnerGroup {
  static constexpr int kUnusedAfterFrames = 60;
  bool bodyActive = false;  // ownerSkins currently holds the "body" renderers
  bool bodySeen = false;    // a body renderer was rendered since the mount: trust it from now on
  bool useOutfit = false;   // body slot judged unused
  int outfitStreak = 0;
  // Once per frame while bodyActive; true = just switched to the outfit renderers (rescan).
  bool Step(bool bodyRendered, bool outfitRendered) noexcept {
    if (bodyRendered) bodySeen = true;
    if (bodySeen) { outfitStreak = 0; return false; }
    outfitStreak = outfitRendered ? outfitStreak + 1 : 0;
    if (outfitStreak < kUnusedAfterFrames) return false;
    outfitStreak = 0;
    return useOutfit = true;
  }
};

struct AccessoryInstance {
  std::shared_ptr<AccessoryPart> part;
  Ref go, smr, mesh;
  bool ownsMesh = false;
  std::vector<std::array<float, 16>> basePoses;
  std::vector<Ref> boundBones;
  int bustLSlot = -1, bustRSlot = -1;
  std::array<float, 3> pivot{0.f, 0.f, 0.f};
  std::array<float, 3> pivotL{0.f, 0.f, 0.f};
  std::array<float, 3> pivotR{0.f, 0.f, 0.f};
  std::array<float, 9> applied{0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f};
  bool adjustApplied = false;
  struct ShapeSlot { int index = -1; std::string variable; float last = NAN; };
  std::vector<ShapeSlot> shapes;
  std::shared_ptr<EiemAnimationSamples::Owner> animationOwner;  // keeps source Mod's .effanim active even when source character is off-field
  Ref ownerRoot;
  Ref ownerTransform;
  struct OwnerSkin {
    Ref smr, go, tr;
    void* lastMat = nullptr;
    bool isVfxMat = false;
    std::string lastMatName;
  };
  std::vector<OwnerSkin> ownerSkins;
  std::vector<OwnerSkin> outfitSkins;  // only filled while the body slot has not been seen rendering
  AccessoryOwnerGroup ownerGroup;
  // Dual-breast parts mounted before the body Mesh was active use the live (animated) pose for their
  // bindposes; retried until the rest pose of the real body Mesh is available.
  bool bustRestPending = false;
  int bustRestTries = 0;
  unsigned bustRestNext = 0;
  void* smrRawKey = nullptr;
  int layer = -1;
  int ownerLayerSeen = -1;
  uint32_t renderMask = 0;
  int visibleState = -1;
  unsigned tick = 0;
};

namespace AccessoryMath {
using M = std::array<float, 16>;  // Unity Matrix4x4 field order (column-major: m00 m10 m20 m30 m01 ...)
inline M Identity() { M m{}; m[0] = m[5] = m[10] = m[15] = 1.f; return m; }
inline M Mul(const M& a, const M& b) {
  M r{};
  for (int c = 0; c < 4; ++c)
    for (int row = 0; row < 4; ++row) {
      float s = 0.f;
      for (int k = 0; k < 4; ++k) s += a[k * 4 + row] * b[c * 4 + k];
      r[c * 4 + row] = s;
    }
  return r;
}
inline M Translate(float x, float y, float z) { auto m = Identity(); m[12] = x; m[13] = y; m[14] = z; return m; }
inline M Scale(float x, float y, float z) { M m{}; m[0] = x; m[5] = y; m[10] = z; m[15] = 1.f; return m; }
inline M RotX(float deg) {
  const float r = deg * 0.017453292519943295f, c = std::cos(r), s = std::sin(r);
  auto m = Identity(); m[5] = c; m[6] = s; m[9] = -s; m[10] = c; return m;
}
inline M RotY(float deg) {
  const float r = deg * 0.017453292519943295f, c = std::cos(r), s = std::sin(r);
  auto m = Identity(); m[0] = c; m[2] = -s; m[8] = s; m[10] = c; return m;
}
inline M RotZ(float deg) {
  const float r = deg * 0.017453292519943295f, c = std::cos(r), s = std::sin(r);
  auto m = Identity(); m[0] = c; m[1] = s; m[4] = -s; m[5] = c; return m;
}
// Body-space adjustment about the part pivot; Euler follows Unity Quaternion.Euler (Z, then X, then Y).
inline M Adjust(const std::array<float, 3>& pivot, const std::array<float, 3>& pos,
                const std::array<float, 3>& rotDeg, const std::array<float, 3>& scale) {
  auto r = Mul(RotY(rotDeg[1]), Mul(RotX(rotDeg[0]), RotZ(rotDeg[2])));
  auto s = Scale(scale[0], scale[1], scale[2]);
  return Mul(Translate(pivot[0] + pos[0], pivot[1] + pos[1], pivot[2] + pos[2]),
             Mul(r, Mul(s, Translate(-pivot[0], -pivot[1], -pivot[2]))));
}
}  // namespace AccessoryMath

namespace AccessoryDetail {
inline bool Finite3(const std::array<float, 3>& v) {
  return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]);
}
// Format 3 Mods can be installed as "<id>_INSTANCE_<hex digest>"; rules may name either form.
inline std::string BaseModId(const std::string& id) {
  const auto at = id.find("_INSTANCE_");
  if (at == std::string::npos || at == 0) return id;
  const auto tail = id.substr(at + 10);
  if (tail.size() < 16 || !std::all_of(tail.begin(), tail.end(), [](unsigned char c) { return std::isxdigit(c) != 0; }))
    return id;
  return id.substr(0, at);
}
inline std::string LowerAscii(std::string s) {
  for (auto& ch : s) if (ch >= 'A' && ch <= 'Z') ch = char(ch - 'A' + 'a');
  return s;
}
inline int ReadLayer(void* go) noexcept {
  if (!Alive(go)) return -1;
  try {
    if (UnityApi::goGetLayerIcall) return UnityApi::goGetLayerIcall(go);
    if (api.getLayer) return Scalar<int>(api.getLayer, go);
  } catch (...) {}
  return -1;
}
inline std::unordered_set<void*> activeAccessorySmrs;
inline int ReadShadowCastingMode(void* ren) noexcept {
  if (!Alive(ren)) return -1;
  try {
    if (UnityApi::rendererShadowModeIcall) return UnityApi::rendererShadowModeIcall(ren);
    if (UnityApi::rendererShadowMode) return Scalar<int>(UnityApi::rendererShadowMode, ren);
  } catch (...) {}
  return -1;
}
inline bool ReadMatFloat(void* mat, int propId, float& out) noexcept {
  if (!Alive(mat) || !propId) return false;
  try {
    if (!UnityApi::MatHasPropertyId(mat, propId)) return false;
    if (UnityApi::matGetFloatIcall) {
      const float v = UnityApi::matGetFloatIcall(mat, propId);
      if (!std::isfinite(v)) return false;
      out = v;
      return true;
    }
    if (UnityApi::matGetFloat) {
      int key = propId;
      void* args[] = {&key};
      const float v = UnityApi::Scalar<float>(UnityApi::matGetFloat, mat, args);
      if (!std::isfinite(v)) return false;
      out = v;
      return true;
    }
  } catch (...) {}
  return false;
}
inline bool IsTransformCollapsed(void* tr) noexcept {
  if (!Alive(tr) || !UnityApi::trLossyScaleIcall) return false;
  try {
    Vector3 sc{};
    UnityApi::trLossyScaleIcall(tr, &sc);
    if (!std::isfinite(sc.x) || !std::isfinite(sc.y) || !std::isfinite(sc.z)) return false;
    return std::max({std::abs(sc.x), std::abs(sc.y), std::abs(sc.z)}) < 1e-3f;
  } catch (...) { return false; }
}
inline bool IsMaterialVanished(AccessoryInstance::OwnerSkin& skin, void* ren) noexcept {
  void* mat = nullptr;
  try { mat = UnityApi::GetSharedMaterial(ren); } catch (...) {}
  if (!Alive(mat)) return true;  // empty vanish material array
  bool matChanged = false;
  if (mat != skin.lastMat) {
    skin.lastMat = mat;
    matChanged = true;
    try { skin.lastMatName = UnityApi::Name(mat); } catch (...) { skin.lastMatName.clear(); }
    skin.isVfxMat = (skin.lastMatName.find("_VFXInstance") != std::string::npos ||
                     skin.lastMatName.find("_vfx") != std::string::npos);
  }
  bool dissolveKw = false;
  try { dissolveKw = UnityApi::MatIsKeywordEnabled(mat, "VFX_CHARACTER_DISSOLVE"); } catch (...) {}
  if (dissolveKw) {
    static unsigned visDiag = 0;
    if (visDiag < 16) {
      ++visDiag;
      Log("[EFF-EX-ACCESSORY-VIS] reason=dissolve_kw mat=%s ren=%p", skin.lastMatName.c_str(), ren);
    }
    return true;
  }
  if (skin.isVfxMat) {
    static int idAlpha = 0, idDither = 0, idActorAlpha = 0, idOpacity = 0, idDissolve = 0, idDissolveAmt = 0;
    static bool idsInit = false;
    if (!idsInit) {
      idsInit = true;
      try {
        idAlpha = UnityApi::PropertyId("_Alpha");
        idDither = UnityApi::PropertyId("_DitherAlpha");
        idActorAlpha = UnityApi::PropertyId("_ActorAlpha");
        idOpacity = UnityApi::PropertyId("_Opacity");
        idDissolve = UnityApi::PropertyId("_Dissolve");
        idDissolveAmt = UnityApi::PropertyId("_DissolveAmount");
      } catch (...) {}
    }
    float a = -1.f, da = -1.f, aa = -1.f, op = -1.f, dis = -1.f, disa = -1.f;
    const bool hasA = ReadMatFloat(mat, idAlpha, a);
    const bool hasDa = ReadMatFloat(mat, idDither, da);
    const bool hasAa = ReadMatFloat(mat, idActorAlpha, aa);
    const bool hasOp = ReadMatFloat(mat, idOpacity, op);
    const bool hasDis = ReadMatFloat(mat, idDissolve, dis);
    const bool hasDisa = ReadMatFloat(mat, idDissolveAmt, disa);
    if (matChanged) {
      static unsigned vfxDiag = 0;
      if (vfxDiag < 16) {
        ++vfxDiag;
        void* rgo = skin.go.Get();
        uint32_t mask = 0;
        if (api.getRenderingLayerMask) { try { mask = Scalar<uint32_t>(api.getRenderingLayerMask, ren); } catch (...) {} }
        Log("[EFF-EX-ACCESSORY-VIS] vfxMat=%s vis=%d en=%d act=%d mask=0x%X sh=%d a=%.2f da=%.2f aa=%.2f op=%.2f dis=%.2f disa=%.2f",
            skin.lastMatName.c_str(), int(UnityApi::IsVisible(ren)), int(RuntimeShapes::ActualEnabled(ren)),
            int(rgo ? RuntimeShapes::ActiveInHierarchy(rgo) : true), mask, ReadShadowCastingMode(ren),
            hasA ? a : -1.f, hasDa ? da : -1.f, hasAa ? aa : -1.f, hasOp ? op : -1.f,
            hasDis ? dis : -1.f, hasDisa ? disa : -1.f);
      }
    }
    if ((hasA && a < 0.1f) || (hasDa && da < 0.1f) || (hasAa && aa < 0.1f) || (hasOp && op < 0.1f)) return true;
    if ((hasDis && dis > 0.9f) || (hasDisa && disa > 0.9f)) return true;
  }
  return false;
}
inline bool IsOwnerSkinRendered(AccessoryInstance::OwnerSkin& skin) noexcept {
  void* ren = skin.smr.Get();
  void* rgo = skin.go.Get();
  void* tr = skin.tr.Get();
  if (!Alive(ren) || !RuntimeShapes::ActualEnabled(ren)) return false;
  if (rgo && (!Alive(rgo) || !RuntimeShapes::ActiveInHierarchy(rgo))) return false;
  if (RuntimeShapes::api.forceRenderingOff) {
    try { if (Scalar<unsigned char>(RuntimeShapes::api.forceRenderingOff, ren) != 0) return false; } catch (...) {}
  }
  if (api.getRenderingLayerMask) {
    try { if (Scalar<uint32_t>(api.getRenderingLayerMask, ren) == 0) return false; } catch (...) {}
  }
  if (ReadShadowCastingMode(ren) == 3) return false;  // ShadowCastingMode.ShadowsOnly
  if (!UnityApi::IsVisible(ren)) return false;
  if (IsTransformCollapsed(tr)) return false;
  if (IsMaterialVanished(skin, ren)) return false;
  return true;
}
inline bool IsExcludedOwnerSkinName(const std::string& low) noexcept {
  if (low.empty()) return false;
  if (low.rfind("eff_accessory_", 0) == 0) return true;
  static const char* const kSkip[] = {
    "vfx", "_fx", "fx_", "effect", "butterfly", "wpn", "weapon",
    "shadow", "outline", "collider", "dummy", "trail", "particle",
    "_lod1", "_lod2", "_lod3", "shadowproxy", "hairshadow"
  };
  for (const char* tok : kSkip) {
    if (low.find(tok) != std::string::npos) return true;
  }
  return false;
}
inline bool IsStrictBodySkinName(const std::string& low) noexcept {
  return !low.empty() && low.find("body") != std::string::npos;
}
inline bool IsPrimaryBodySkinName(const std::string& low) noexcept {
  if (low.empty()) return false;
  static const char* const kBody[] = { "face", "head", "hair", "s_actor_", "cloth" };
  for (const char* tok : kBody) {
    if (low.find(tok) != std::string::npos) return true;
  }
  return false;
}
inline std::string ReadObjectNameLower(void* obj) noexcept {
  if (!Alive(obj) || !RuntimeShapes::api.name) return {};
  try { return LowerAscii(String(Call(RuntimeShapes::api.name, obj))); } catch (...) { return {}; }
}
// Owner render context: track only real body SMRs (never other accessories, LODs, or VFX/weapon SMRs).
inline void ScanOwner(AccessoryInstance& inst) noexcept {
  inst.ownerSkins.clear();
  inst.outfitSkins.clear();
  inst.ownerGroup.bodyActive = false;
  inst.ownerTransform = {};
  void* root = inst.ownerRoot.Get();
  if (!Alive(root)) return;
  if (FullResourceReload::api.goTransform) {
    try {
      void* rt = Call(FullResourceReload::api.goTransform, root);
      if (Alive(rt)) inst.ownerTransform = Ref::Make(rt, true);
    } catch (...) {}
  }
  std::vector<AccessoryInstance::OwnerSkin> strictBodySkins;
  std::vector<AccessoryInstance::OwnerSkin> clothSkins;    // "cloth" subset of the primary group
  std::vector<AccessoryInstance::OwnerSkin> primarySkins;
  std::vector<AccessoryInstance::OwnerSkin> fallbackSkins;
  try {
    FullResourceReload::ForEachRenderer(root, [&](void* ren) {
      if (ren == inst.smr.Get() || activeAccessorySmrs.count(ren) != 0 ||
          RuntimeShapes::RendererKind(ren) != 137) return;
      void* rgo = FullResourceReload::api.componentGo ? Call(FullResourceReload::api.componentGo, ren) : nullptr;
      const std::string goLow = ReadObjectNameLower(rgo);
      const std::string meshLow = ReadObjectNameLower(RuntimeShapes::SourceMesh(ren));
      if (IsExcludedOwnerSkinName(goLow) || IsExcludedOwnerSkinName(meshLow)) return;
      AccessoryInstance::OwnerSkin skin;
      skin.smr = Ref::Make(ren, true);
      if (Alive(rgo)) {
        skin.go = Ref::Make(rgo, true);
        if (FullResourceReload::api.goTransform) {
          try {
            void* tr = Call(FullResourceReload::api.goTransform, rgo);
            if (Alive(tr)) skin.tr = Ref::Make(tr, true);
          } catch (...) {}
        }
      }
      if (IsStrictBodySkinName(goLow) || IsStrictBodySkinName(meshLow)) strictBodySkins.push_back(std::move(skin));
      else if (IsPrimaryBodySkinName(goLow) || IsPrimaryBodySkinName(meshLow)) {
        if (goLow.find("cloth") != std::string::npos || meshLow.find("cloth") != std::string::npos) clothSkins.push_back(skin);
        primarySkins.push_back(std::move(skin));
      }
      else fallbackSkins.push_back(std::move(skin));
    });
  } catch (...) {}
  auto& group = inst.ownerGroup;
  for (auto& skin : strictBodySkins) {
    if (group.bodySeen) break;
    group.bodySeen = IsOwnerSkinRendered(skin);
  }
  if (group.bodySeen) group.useOutfit = false;
  if (!strictBodySkins.empty() && !group.useOutfit) {
    group.bodyActive = true;
    inst.ownerSkins = std::move(strictBodySkins);
    if (!group.bodySeen) inst.outfitSkins = std::move(clothSkins);
  } else if (group.useOutfit && !clothSkins.empty()) {
    inst.ownerSkins = std::move(clothSkins);
  } else {
    inst.ownerSkins = !primarySkins.empty() ? std::move(primarySkins) : std::move(fallbackSkins);
  }

  int layer = -1;
  uint32_t mask = 0;
  for (auto& skin : inst.ownerSkins) {
    if (!IsOwnerSkinRendered(skin)) continue;
    void* ren = skin.smr.Get();
    void* rgo = skin.go.Get();
    if (layer < 0) layer = ReadLayer(rgo);
    if (mask == 0 && api.getRenderingLayerMask) {
      try { mask = Scalar<uint32_t>(api.getRenderingLayerMask, ren); } catch (...) {}
    }
    if (layer >= 0 && mask != 0) break;
  }
  if (layer < 0 || mask == 0) {
    for (const auto& skin : inst.ownerSkins) {
      void* ren = skin.smr.Get();
      void* rgo = skin.go.Get();
      if (!Alive(ren) || !RuntimeShapes::ActualEnabled(ren)) continue;
      if (rgo && (!Alive(rgo) || !RuntimeShapes::ActiveInHierarchy(rgo))) continue;
      if (layer < 0) layer = ReadLayer(rgo);
      if (mask == 0 && api.getRenderingLayerMask) {
        try { mask = Scalar<uint32_t>(api.getRenderingLayerMask, ren); } catch (...) {}
      }
      if (layer >= 0 && mask != 0) break;
    }
  }
  if (layer < 0) layer = ReadLayer(root);
  if (layer >= 0 && layer < 32 && layer != inst.layer && api.setLayer && Alive(inst.go.Get())) {
    try { int lv = layer; void* a[] = {&lv}; Call(api.setLayer, inst.go.Get(), a); inst.layer = layer; } catch (...) {}
  }
  if (mask != 0 && mask != inst.renderMask && api.setRenderingLayerMask && Alive(inst.smr.Get())) {
    try { uint32_t mv = mask; void* a[] = {&mv}; Call(api.setRenderingLayerMask, inst.smr.Get(), a); inst.renderMask = mask; } catch (...) {}
  }
  inst.ownerLayerSeen = ReadLayer(root);
}
inline void SetRendered(AccessoryInstance& inst, bool on) noexcept {
  const int want = on ? 1 : 0;
  if (inst.visibleState == want || !Alive(inst.smr.Get()) || !api.setRendererEnabled) return;
  try { unsigned char v = on ? 1 : 0; void* a[] = {&v}; Call(api.setRendererEnabled, inst.smr.Get(), a); inst.visibleState = want; } catch (...) {}
}
inline void WriteWeight(void* smr, int index, float weight) {
  if (UnityApi::smrSetWeightIcall) { UnityApi::smrSetWeightIcall(smr, index, weight); return; }
  Require(UnityApi::smrSetWeight != nullptr, "SetBlendShapeWeight unavailable");
  void* a[] = {&index, &weight};
  Call(UnityApi::smrSetWeight, smr, a);
}
}  // namespace AccessoryDetail

std::shared_ptr<AccessoryPart> RequestAccessoryPart(const std::string& package, const std::string& part) noexcept {
  auto r = std::make_shared<AccessoryPart>();
  r->package = package;
  r->part = part;
  try {
    Require(RuntimeShapes::Main(), "accessory Part request must run on the Unity thread");
    auto generation = DemandLoadingProbe::CurrentInstalledGeneration();
    Require(bool(generation), "Mod generation not installed yet");
    r->generation = generation->serial;
    auto authorIt = generation->authors.find(package);
    if (authorIt == generation->authors.end()) {
      for (auto it = generation->authors.begin(); it != generation->authors.end(); ++it)
        if (AccessoryDetail::BaseModId(it->first) == package) { authorIt = it; break; }
    }
    Require(authorIt != generation->authors.end() && authorIt->second && authorIt->second->catalog,
            "Mod not loaded (or not Format 3): " + package);
    r->package = authorIt->first;  // installed (possibly _INSTANCE_) id: controls, variables, materials
    auto catalogPtr = authorIt->second->catalog;
    const auto& manifest = catalogPtr->Manifest();
    auto partIt = manifest.parts.find(part);
    Require(partIt != manifest.parts.end(), "Part not found in Mod " + package + ": " + part);
    Require(!partIt->second.mesh.empty(), "Part has no Mesh: " + part);
    r->materialId = partIt->second.material;
    if (const auto graph = RuntimeControls::controlGraph) {
      for (const auto& pkg : *graph) {
        if (pkg.id != r->package) continue;
        if (auto p = pkg.parts.find(part); p != pkg.parts.end()) r->shapeControls = p->second.shapes;
        break;
      }
    }
    Require(queueEvent, "accessory Part disk worker unavailable");
    r->disk = std::make_shared<AuthorPartMeshLoad>();
    r->disk->catalog = catalogPtr;
    r->disk->partId = part;
    {
      std::lock_guard<std::mutex> lock(authorInputMutex);
      authorPartMeshQueue.emplace_back(r->disk);
    }
    SetEvent(queueEvent);
    if (!r->materialId.empty()) {
      Require(RuntimeShapes::requestSwitchMaterial != nullptr, "accessory Part material loader unavailable");
      r->material = RuntimeShapes::requestSwitchMaterial(nullptr, r->package, r->materialId, false, false);
      Require(bool(r->material.ptr), "accessory Part material request failed: " + r->materialId);
    }
    Log("[EFF-EX-ACCESSORY-REQUEST] part=%s/%s material=%s shapes=%zu",
        r->package.c_str(), part.c_str(), r->materialId.c_str(), r->shapeControls.size());
  } catch (const std::exception& e) {
    r->failed = true;
    r->error = e.what();
  }
  return r;
}

int PollAccessoryPart(AccessoryPart& r) noexcept {
  if (r.failed) return -1;
  try {
    r.stage = "mesh-disk";
    if (!r.disk || !r.disk->ready.load(std::memory_order_acquire)) return 0;
    Require(r.disk->error.empty(), r.disk->error);
    Require(bool(r.disk->mesh), "accessory Part Mesh absent: " + r.part);
    const auto& mesh = *r.disk->mesh;
    r.stage = "mesh-bundle";
    if (r.bundle && (r.bundle->unload.Get() ||
                     (!r.bundle->input && !r.bundle->request.Get() && !Alive(r.bundle->bundle.Get())))) {
      r.bundle.reset();
    }
    if (!r.bundle) {
      r.bundle = RequestAuthorMemoryBundle("eff-mesh:" + mesh.native.first, mesh.declaration.hash, mesh.input);
      if (!r.bundle) return 0;  // an older copy of the same CAB is still unloading
      r.assetPath = mesh.declaration.path;
      r.bones = mesh.declaration.bones;
      auto& asset = r.bundle->assets.try_emplace(r.assetPath).first->second;
      if (!asset.assetType.Get()) asset.assetType = api.meshType;
    } else if (r.bundle->retireAfterFrame != 0) {
      r.bundle->retireAfterFrame = 0;
    }
    Require(r.bundle->error.empty(), r.bundle->error);
    auto& asset = r.bundle->assets.try_emplace(r.assetPath).first->second;
    if (!asset.assetType.Get()) asset.assetType = api.meshType;
    if (asset.object.Get() && !Alive(asset.object.Get()) && !asset.request.Get() && asset.error.empty()) {
      asset.object = {};  // native Mesh was reclaimed by Resources.UnloadUnusedAssets(); trigger reload
    }
    Require(asset.error.empty(), asset.error);
    bool ready = Alive(asset.object.Get());
    r.stage = !Alive(r.bundle->bundle.Get()) ? "mesh-bundle" : (ready ? "material" : "mesh-asset");
    if (r.material.ptr) {
      const auto status = r.material.ptr->status;
      Require(status != RuntimeShapes::SwitchMaterial::Failed, "accessory Part material load failed: " + r.materialId);
      if (status != RuntimeShapes::SwitchMaterial::Ready) {
        ready = false;
      } else if (Alive(r.material.ptr->object.Get())) {
        r.materialRetried = false;
      } else if (!r.materialRetried && !r.materialId.empty() && RuntimeShapes::requestSwitchMaterial) {
        r.material = RuntimeShapes::requestSwitchMaterial(nullptr, r.package, r.materialId, false, false);
        r.materialRetried = true;
        ready = false;
      } else {
        Require(Alive(r.material.ptr->object.Get()), "accessory Part material was destroyed: " + r.materialId);
      }
    }
    if (ready) r.stage = "ready";
    return ready ? 1 : 0;
  } catch (const std::exception& e) {
    r.failed = true;
    r.error = e.what();
    // Same-CAB conflicts are not permanent: let the bundle entry retire so a later retry can load it.
    if (r.bundle) r.bundle->retireAfterFrame = RuntimeShapes::lastFrame + 4;
    return -1;
  }
}

const std::vector<std::string>& AccessoryBones(const AccessoryPart& part) noexcept { return part.bones; }
std::string AccessoryError(const AccessoryPart& part) { return part.error; }
std::string AccessoryStage(const AccessoryPart& part) { return part.stage; }
uint64_t AccessoryGeneration(const AccessoryPart& part) noexcept { return part.generation; }

void DestroyAccessory(AccessoryInstance& inst) noexcept {
  try {
    if (RuntimeShapes::managedAlive) {
      if (auto go = inst.go.Get(); Alive(go)) {
        try {
          if (api.setActive) { unsigned char off = 0; void* a[] = {&off}; Call(api.setActive, go, a); }
        } catch (...) {}
        try {
          auto t = Ref::Make(Call(FullResourceReload::api.goTransform, go), false);
          if (Alive(t.Get()) && api.setParent) {
            unsigned char keep = 0; void* a[] = {nullptr, &keep}; Call(api.setParent, t.Get(), a);
          }
        } catch (...) {}
        try { void* d[] = {go}; Call(RuntimeShapes::api.destroy, nullptr, d); } catch (...) {}
      }
      if (inst.ownsMesh) {
        if (auto mesh = inst.mesh.Get(); Alive(mesh)) {
          try { void* d[] = {mesh}; Call(RuntimeShapes::api.destroy, nullptr, d); } catch (...) {}
        }
      }
    }
  } catch (...) {}
  if (inst.smrRawKey) {
    AccessoryDetail::activeAccessorySmrs.erase(inst.smrRawKey);
    inst.smrRawKey = nullptr;
  }
  if (void* s = inst.smr.Get()) AccessoryDetail::activeAccessorySmrs.erase(s);
  inst.go = {};
  inst.smr = {};
  inst.mesh = {};
  inst.ownerSkins.clear();
  inst.outfitSkins.clear();
  inst.boundBones.clear();
  inst.ownerRoot = {};
  inst.ownerTransform = {};
  inst.animationOwner.reset();
  if (inst.part && inst.part->bundle && inst.part.use_count() <= 2) inst.part->bundle->retireAfterFrame = RuntimeShapes::lastFrame + 4;
  inst.part.reset();
}

bool AccessoryAlive(const AccessoryInstance& inst) noexcept {
  return Alive(inst.go.Get()) && Alive(inst.smr.Get()) && Alive(inst.mesh.Get());
}

std::vector<std::weak_ptr<AccessoryInstance>> mountedAccessories;

bool AccessoryPackageVisible(const std::string& package) noexcept {
  try {
    for (size_t i = 0; i < mountedAccessories.size();) {
      const auto inst = mountedAccessories[i].lock();
      if (!inst || !AccessoryAlive(*inst)) {
        mountedAccessories[i] = std::move(mountedAccessories.back());
        mountedAccessories.pop_back();
        continue;
      }
      if (inst->visibleState != 0 && inst->part && inst->part->package == package) return true;
      ++i;
    }
  } catch (...) {}
  return false;
}

namespace AccessoryAlign {
inline void AnalyzeAccessoryMesh(AccessoryInstance& inst) noexcept;
inline void RetryDualBreastRestPose(AccessoryInstance& inst) noexcept;
}  // namespace AccessoryAlign

std::shared_ptr<AccessoryInstance> MountAccessory(const std::shared_ptr<AccessoryPart>& part,
                                                  const AccessoryMount& mount, std::string& error) noexcept {
  auto inst = std::make_shared<AccessoryInstance>();
  try {
    Require(part && PollAccessoryPart(*part) == 1, "accessory Part not ready");
    Require(mount.bones.size() == part->bones.size() && !mount.bones.empty(),
            "accessory bone palette differs from the Part Mesh");
    Require(Alive(mount.parent) && Alive(mount.rootBone), "accessory parent/root bone absent");
    Require(RuntimeGameBones::api.skinType.Get() && api.setSkinMesh && api.setSkinBones && api.transformClass &&
                api.setArrayItem && RuntimeShapes::api.destroy,
            "SkinnedMeshRenderer API unavailable");
    void* srcMesh = part->bundle->assets.at(part->assetPath).object.Get();
    Require(Alive(srcMesh), "accessory Part Mesh destroyed");
    inst->part = part;
    inst->ownerRoot = Ref::Make(mount.ownerRoot, true);

    // 1. Per-mount Mesh (readable Meshes only: shape-carrying Parts are always readable).
    bool readable = false;
    if (UnityApi::meshIsReadable) {
      try { readable = Scalar<unsigned char>(UnityApi::meshIsReadable, srcMesh) != 0; } catch (...) {}
    }
    void* mesh = srcMesh;
    if (readable && UnityApi::objectInstantiate && UnityApi::meshBindPoses && api.setMeshBindPoses && api.matrixClass) {
      void* a[] = {srcMesh};
      void* clone = Call(UnityApi::objectInstantiate, nullptr, a);
      if (Alive(clone)) {
        inst->mesh = Ref::Make(clone, false);
        inst->ownsMesh = true;
        mesh = clone;
        if (api.setObjectName) {
          auto label = Ref::Make(il2cpp_string_new(("EFF_Accessory_" + part->part).c_str()), false);
          void* n[] = {label.Get()};
          try { Call(api.setObjectName, clone, n); } catch (...) {}
        }
        auto poses = Ref::Make(Call(UnityApi::meshBindPoses, clone), false);
        size_t count = 0;
        if (poses.Get() && ArrayLength(poses.Get(), &count) && count == part->bones.size())
          inst->basePoses = RuntimeShapes::Array<std::array<float, 16>>(poses.Get(), count);
      }
    }
    if (!inst->ownsMesh) inst->mesh = Ref::Make(srcMesh, true);
    if (api.getMeshBounds) {
      try {
        const auto b = Scalar<std::array<float, 6>>(api.getMeshBounds, mesh);
        if (std::isfinite(b[0]) && std::isfinite(b[1]) && std::isfinite(b[2])) inst->pivot = {b[0], b[1], b[2]};
      } catch (...) {}
    }

    // 2. GameObject + SkinnedMeshRenderer bound to the TARGET character's bones.
    RuntimeAuthorTransforms::Bind();
    auto pair = RuntimeAuthorTransforms::Create(mount.name.empty() ? "EFF_Accessory_" + part->part : mount.name, mount.parent);
    inst->go = pair.first;
    void* smrArgs[] = {RuntimeGameBones::api.skinType.Get()};
    void* smr = Call(RuntimeAuthorTransforms::api.add, inst->go.Get(), smrArgs);
    Require(Alive(smr), "accessory SkinnedMeshRenderer creation failed");
    inst->smr = Ref::Make(smr, true);
    inst->smrRawKey = smr;
    AccessoryDetail::activeAccessorySmrs.insert(smr);
    auto boneArr = Ref::Make(il2cpp_array_new(api.transformClass, mount.bones.size()), false);
    Require(boneArr.Get(), "accessory bone array allocation failed");
    inst->boundBones.clear();
    inst->boundBones.reserve(mount.bones.size());
    for (size_t i = 0; i < mount.bones.size(); ++i) {
      void* b = Alive(mount.bones[i]) ? mount.bones[i] : mount.rootBone;
      inst->boundBones.push_back(Ref::Make(b, true));
      int idx = int(i);
      void* sa[] = {b, &idx};
      Call(api.setArrayItem, boneArr.Get(), sa);
    }
    // Endfield's GPU-skinning SRP needs m_SkinningRoot: copy the body's own roots when they exist.
    void* rootBone = mount.rootBone;
    void* skinningRoot = nullptr;
    try {
      FullResourceReload::ForEachRenderer(mount.ownerRoot, [&](void* ren) {
        if (skinningRoot || ren == smr || RuntimeShapes::RendererKind(ren) != 137) return;
        void* sr = api.getSkinningRoot ? Call(api.getSkinningRoot, ren) : nullptr;
        void* rb = api.getSkinRootBone ? Call(api.getSkinRootBone, ren) : nullptr;
        if (Alive(sr)) { skinningRoot = sr; if (Alive(rb)) rootBone = rb; }
      });
    } catch (...) {}
    if (!skinningRoot) skinningRoot = mount.rootBone;
    if (api.setSkinRootBone) { void* a[] = {rootBone}; Call(api.setSkinRootBone, smr, a); }
    if (api.setSkinningRoot) { void* a[] = {skinningRoot}; Call(api.setSkinningRoot, smr, a); }
    else if (api.setSkinningRootIcall) api.setSkinningRootIcall(smr, skinningRoot);
    { void* a[] = {boneArr.Get()}; Call(api.setSkinBones, smr, a); }  // bones BEFORE sharedMesh (Unity binding order)
    { void* a[] = {mesh}; Call(api.setSkinMesh, smr, a); }
    if (part->material.ptr && Alive(part->material.ptr->object.Get())) {
      void* matObj = part->material.ptr->object.Get();
      bool assigned = false;
      if (api.setSharedMaterials && api.materialClass) {
        auto mats = Ref::Make(il2cpp_array_new(api.materialClass, 1), false);
        if (mats.Get()) {
          int idx = 0; void* sa[] = {matObj, &idx}; Call(api.setArrayItem, mats.Get(), sa);
          void* a[] = {mats.Get()}; Call(api.setSharedMaterials, smr, a); assigned = true;
        }
      }
      if (!assigned && api.setSharedMaterial) { void* a[] = {matObj}; Call(api.setSharedMaterial, smr, a); }
    }
    bool boundsSet = false;
    if (api.setSkinBounds || UnityApi::CanSetSmrLocalBounds()) {
      // localBounds are relative to rootBone, whose axes differ per rig (Root vs Bip001): use a
      // rootBone-centred box that covers the whole body plus any body-space adjustment.
      std::array<float, 6> bounds{0.f, 0.f, 0.f, 2.5f, 2.5f, 2.5f};
      if (UnityApi::SetSmrLocalBounds(smr, bounds)) boundsSet = true;
      else if (api.setSkinBounds) { void* a[] = {bounds.data()}; try { Call(api.setSkinBounds, smr, a); boundsSet = true; } catch (...) {} }
    }
    if (!boundsSet && RuntimeGameBones::api.setUpdateWhenOffscreen) {
      unsigned char on = 1; void* a[] = {&on}; Call(RuntimeGameBones::api.setUpdateWhenOffscreen, smr, a);
    }

    // 3. Blend-shape channels driven by the source Mod's variables.
    if (!part->shapeControls.empty() && UnityApi::meshShapeCount && UnityApi::meshShapeName) {
      const int n = Scalar<int>(UnityApi::meshShapeCount, mesh);
      std::map<std::string, int> exact, lower;
      for (int i = 0; i < n && i < 4096; ++i) {
        int idx = i; void* a[] = {&idx};
        auto name = String(Call(UnityApi::meshShapeName, mesh, a));
        exact.emplace(name, i);
        lower.emplace(AccessoryDetail::LowerAscii(name), i);
        if (auto dot = name.rfind('.'); dot != name.npos) lower.emplace(AccessoryDetail::LowerAscii(name.substr(dot + 1)), i);
      }
      for (const auto& [channel, variable] : part->shapeControls) {
        int index = -1;
        if (auto it = exact.find(channel); it != exact.end()) index = it->second;
        else if (auto it2 = lower.find(AccessoryDetail::LowerAscii(channel)); it2 != lower.end()) index = it2->second;
        if (index >= 0) inst->shapes.push_back({index, variable, NAN});
      }
    }
    if (!inst->shapes.empty() && part->disk && part->disk->catalog) {
      inst->animationOwner = part->disk->catalog->AcquireAnimationOwner();
    }

    AccessoryAlign::AnalyzeAccessoryMesh(*inst);
    AccessoryDetail::ScanOwner(*inst);
    if (api.setActive) { unsigned char on = 1; void* a[] = {&on}; Call(api.setActive, inst->go.Get(), a); }
    Log("[EFF-EX-ACCESSORY-MOUNT] part=%s/%s bones=%zu clone=%d poses=%zu shapes=%zu/%zu animOwner=%d dualBreast=%d layer=%d mask=0x%X",
        part->package.c_str(), part->part.c_str(), mount.bones.size(), int(inst->ownsMesh), inst->basePoses.size(),
        inst->shapes.size(), part->shapeControls.size(), int(bool(inst->animationOwner)),
        int(inst->bustLSlot >= 0 && inst->bustRSlot >= 0), inst->layer, inst->renderMask);
    mountedAccessories.push_back(inst);
    return inst;
  } catch (const std::exception& e) {
    error = e.what();
    DestroyAccessory(*inst);
    return {};
  }
}

void UpdateAccessory(AccessoryInstance& inst, const std::array<float, 3>& pos,
                     const std::array<float, 3>& rotDeg, const std::array<float, 3>& scaleIn) noexcept {
  try {
    if (!AccessoryAlive(inst) || !inst.part) return;
    if (inst.bustRestPending && inst.visibleState == 1 && inst.tick >= inst.bustRestNext) {
      inst.bustRestNext = inst.tick + (30u << (std::min)(inst.bustRestTries, 5));  // 30 .. 960 frames
      ++inst.bustRestTries;
      AccessoryAlign::RetryDualBreastRestPose(inst);
    }
    // Phase 2: per-character body-space adjustment baked into the cloned Mesh bindposes.
    std::array<float, 3> scale = scaleIn;
    for (auto& c : scale) c = std::isfinite(c) ? std::clamp(c, 0.05f, 20.f) : 1.f;
    if (inst.ownsMesh && !inst.basePoses.empty() && AccessoryDetail::Finite3(pos) && AccessoryDetail::Finite3(rotDeg)) {
      const std::array<float, 9> want{pos[0], pos[1], pos[2], rotDeg[0], rotDeg[1], rotDeg[2], scale[0], scale[1], scale[2]};
      if (!inst.adjustApplied || want != inst.applied) {
        std::vector<std::array<float, 16>> poses;
        poses.reserve(inst.basePoses.size());
        if (inst.bustLSlot >= 0 && inst.bustRSlot >= 0) {
          // Symmetric dual-breast mode (nipple piercings / rings / pasties):
          // pos.x widens/narrows left & right symmetrically about each side's own pivot (zero piercing stretch!).
          const float signL = (inst.pivotL[0] >= 0.f) ? 1.f : -1.f;
          const auto adjL = AccessoryMath::Adjust(inst.pivotL, {signL * pos[0], pos[1], pos[2]},
                                                  {rotDeg[0], signL * rotDeg[1], signL * rotDeg[2]}, scale);
          const auto adjR = AccessoryMath::Adjust(inst.pivotR, {-signL * pos[0], pos[1], pos[2]},
                                                  {rotDeg[0], -signL * rotDeg[1], -signL * rotDeg[2]}, scale);
          const auto adjMid = AccessoryMath::Adjust(inst.pivot, {0.f, pos[1], pos[2]},
                                                    {rotDeg[0], 0.f, 0.f}, scale);
          for (size_t bi = 0; bi < inst.basePoses.size(); ++bi) {
            const auto& adj = (int(bi) == inst.bustLSlot) ? adjL : (int(bi) == inst.bustRSlot) ? adjR : adjMid;
            poses.push_back(AccessoryMath::Mul(inst.basePoses[bi], adj));
          }
        } else {
          const auto adjust = AccessoryMath::Adjust(inst.pivot, pos, rotDeg, scale);
          for (const auto& bp : inst.basePoses) poses.push_back(AccessoryMath::Mul(bp, adjust));
        }
        auto arr = Ref::Make(il2cpp_array_new(api.matrixClass, poses.size()), false);
        Require(arr.Get(), "accessory bindpose array allocation failed");
        memcpy(reinterpret_cast<char*>(arr.Get()) + 32, poses.data(), poses.size() * sizeof(poses[0]));
        void* a[] = {arr.Get()};
        Call(api.setMeshBindPoses, inst.mesh.Get(), a);
        inst.applied = want;
        inst.adjustApplied = true;
      }
    }
    // Blend shapes follow the source Mod's live (animated) variables.
    if (!inst.shapes.empty()) try {
      const auto& values = RuntimeControls::EffectiveValues(inst.part->package);
      for (auto& slot : inst.shapes) {
        auto it = values.find(slot.variable);
        if (it == values.end() || !std::isfinite(it->second) ||
            std::abs(it->second) > EiemControlProgram::MaxShapeWeight) continue;
        const float target = float(it->second * 100.0);
        if (slot.last == target) continue;
        AccessoryDetail::WriteWeight(inst.smr.Get(), slot.index, target);
        slot.last = target;
      }
    } catch (...) {}  // source Mod variables unavailable this frame (e.g. controls reloading)
    // Render context: follow the owner's layer/mask and hide IMMEDIATELY when the body disappears
    // (e.g. lizhiyan butterfly dash). Checked every frame; full rescan every 120 frames or layer change.
    ++inst.tick;
    const int ownerLayer = AccessoryDetail::ReadLayer(inst.ownerRoot.Get());
    if (inst.ownerSkins.empty() || ownerLayer != inst.ownerLayerSeen || inst.tick % 120 == 0) {
      AccessoryDetail::ScanOwner(inst);
    }
    bool anyBody = false;
    bool anyAliveSkin = false;
    if (!AccessoryDetail::IsTransformCollapsed(inst.ownerTransform.Get())) {
      anyBody = inst.ownerSkins.empty();
      for (auto& skin : inst.ownerSkins) {
        void* ren = skin.smr.Get();
        if (!Alive(ren)) continue;
        anyAliveSkin = true;
        if (!AccessoryDetail::IsOwnerSkinRendered(skin)) continue;
        anyBody = true;
        void* rgo = skin.go.Get();
        const int bodyLayer = AccessoryDetail::ReadLayer(rgo);
        if (bodyLayer >= 0 && bodyLayer < 32 && bodyLayer != inst.layer &&
            api.setLayer && Alive(inst.go.Get())) {
          try { int lv = bodyLayer; void* a[] = {&lv}; Call(api.setLayer, inst.go.Get(), a); inst.layer = bodyLayer; } catch (...) {}
        }
        if (api.getRenderingLayerMask && api.setRenderingLayerMask && Alive(inst.smr.Get())) {
          try {
            const uint32_t bodyMask = Scalar<uint32_t>(api.getRenderingLayerMask, ren);
            if (bodyMask != 0 && bodyMask != inst.renderMask) {
              uint32_t mv = bodyMask;
              void* a[] = {&mv};
              Call(api.setRenderingLayerMask, inst.smr.Get(), a);
              inst.renderMask = bodyMask;
            }
          } catch (...) {}
        }
        break;
      }
      if (!anyAliveSkin && !inst.ownerSkins.empty()) {
        AccessoryDetail::ScanOwner(inst);
        anyBody = inst.ownerSkins.empty();
      }
      if (inst.ownerGroup.bodyActive) {
        bool outfitRendered = false;
        if (!anyBody && !inst.ownerGroup.bodySeen) {
          for (auto& skin : inst.outfitSkins)
            if (AccessoryDetail::IsOwnerSkinRendered(skin)) { outfitRendered = true; break; }
        }
        if (inst.ownerGroup.Step(anyBody, outfitRendered)) {
          Log("[EFF-EX-ACCESSORY-VIS] part=%s body slot never renders: following the outfit renderers",
              inst.part->part.c_str());
          AccessoryDetail::ScanOwner(inst);
        }
      }
    }
    AccessoryDetail::SetRendered(inst, anyBody);
  } catch (const std::exception& e) {
    static unsigned failures = 0;
    if (failures++ < 8) Log("[EFF-EX-ACCESSORY-GAP] update=%s", e.what());
  }
}

void ListAccessoryParts(std::vector<std::string>& out, std::map<std::string, std::string>* labels) noexcept {
  out.clear();
  if (labels) labels->clear();
  try {
    auto generation = DemandLoadingProbe::CurrentInstalledGeneration();
    if (!generation) return;
    std::set<std::string> seen;
    std::vector<std::string> labeled, unlabeled;
    for (const auto& [pkgId, author] : generation->authors) {
      if (!author || !author->catalog) continue;
      const auto& manifest = author->catalog->Manifest();
      const auto baseId = AccessoryDetail::BaseModId(pkgId);  // stable across reinstalls
      const std::string& modTitle = manifest.label.empty() ? baseId : manifest.label;
      for (const auto& [partId, part] : manifest.parts) {
        if (part.mesh.empty() || part.additive) continue;
        auto src = "part:" + baseId + "/" + partId;
        if (!seen.insert(src).second) continue;
        const bool hasCustomLabel = !part.label.empty() || !manifest.label.empty();
        if (labels && hasCustomLabel) {
          (*labels)[src] = modTitle + " / " + (part.label.empty() ? partId : part.label);
        }
        (hasCustomLabel ? labeled : unlabeled).push_back(std::move(src));
        if (labeled.size() + unlabeled.size() >= 4096) break;
      }
      if (labeled.size() + unlabeled.size() >= 4096) break;
    }
    out.reserve(labeled.size() + unlabeled.size());
    for (auto& s : labeled) out.push_back(std::move(s));
    for (auto& s : unlabeled) out.push_back(std::move(s));
  } catch (...) {}
}

}  // namespace RuntimeStage
}  // namespace Entry
#include "eiem_entry_accessory_autoalign.h"  // EFF-EX: full-body landmark auto-align (Phase 3)
