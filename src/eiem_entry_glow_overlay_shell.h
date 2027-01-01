#pragma once
// EFF-EX: Additive VFX Glow Tattoo Overlay Shell for shader-swapped body renderers.
//
// When RuleBodyRainFlow / RuleBodyAltRainSilk swaps a body skin material from
// HGRP/CharacterNPR_Skin -> HGRP/CharacterNPR (+_SILK_STOCKINGS, -_EMISSION),
// enabling _EMISSION on that clone hits a stripped/incompatible shader variant.
// Instead of disabling body water streaks or mutating _EMISSION on the clone,
// we attach a lightweight sibling SkinnedMeshRenderer sharing the exact host
// sharedMesh + bones + rootBone + skinningRoot with a pure-additive
// HGRP/CharacterNPR_VFX material carrying EFF_GlowTattoo.
//
// Included by eiem_entry_material_overrides.h inside TU6 (eff_runtime_surface.cpp).
namespace Entry {
namespace RuntimeGlowOverlayShell {

using RuntimeShapes::Alive;
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;

struct ShellApi {
  bool bound = false;
  bool available = false;
  void* goClass = nullptr;
  void* goCtor = nullptr;
  void* goAddComponent = nullptr;
  void* matClass = nullptr;
  void* matCtorShader = nullptr;
  void* matSetTag = nullptr;
  void* rendererSetEnabled = nullptr;
  void* rendererSetShadowMode = nullptr;
  void* rendererSetReceiveShadows = nullptr;
  void* objectDestroy = nullptr;
  Ref smrType;
};

inline ShellApi shellApi;
inline Ref observedVfxShader;
inline bool loggedVfxTemplateInfo = false;
inline Ref sharedEmptyMat;

struct PooledMatKey {
  std::string character;
  void* glowTex = nullptr;
  int cullMode = 2;
  bool operator==(const PooledMatKey& o) const noexcept {
    return cullMode == o.cullMode && glowTex == o.glowTex && character == o.character;
  }
};

struct PooledMatKeyHash {
  size_t operator()(const PooledMatKey& k) const noexcept {
    size_t h = std::hash<std::string>{}(k.character);
    h ^= std::hash<void*>{}(k.glowTex) + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
    h ^= std::hash<int>{}(k.cullMode) + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
    return h;
  }
};

struct PooledGlowMat {
  PooledMatKey key;
  Ref mat;
  Ref glowTexRef;
  std::array<float, 4> lastCol{-1.f, -1.f, -1.f, -1.f};
  float lastBright = -1.f;
  bool glowOn = true;
  uint32_t refCount = 0;
};

inline std::unordered_map<PooledMatKey, std::shared_ptr<PooledGlowMat>, PooledMatKeyHash> pooledMats;

struct OverlayRequest {
  void* hostSmr = nullptr;
  std::string character;
  void* glowTex = nullptr;
  void* sampleBaseMat = nullptr;
  size_t totalSlots = 0;
  std::vector<size_t> skinSlots;
};

struct ShellInstance {
  Ref hostSmr;
  Ref hostGo;
  Ref hostMesh;
  Ref go;
  Ref smr;
  void* smrRaw = nullptr;
  std::shared_ptr<PooledGlowMat> pooledMat;
  Ref appliedTex;
  std::string character;
  int cullMode = 2;
  size_t totalSlots = 0;
  std::vector<size_t> skinSlots;
  int blendShapeCount = 0;
  std::vector<float> lastWeights;
  bool lastEnabled = true;
  int lastLayer = -1;
};

inline std::unordered_map<void*, ShellInstance> shells;
inline std::unordered_set<void*> ownOverlayRenderers;

inline bool IsOwnOverlayRenderer(void* r) noexcept {
  return r != nullptr && ownOverlayRenderers.count(r) != 0;
}

inline void ObserveVfxShader(void* shader, void* sampleMat = nullptr) noexcept {
  if (!Alive(shader)) return;
  if (!Alive(observedVfxShader.Get())) {
    observedVfxShader = Ref::Make(shader, true);
  }
  if (!loggedVfxTemplateInfo && Alive(sampleMat) && UnityApi::matRenderQueueGet) {
    loggedVfxTemplateInfo = true;
    try {
      const int q = Scalar<int>(UnityApi::matRenderQueueGet, sampleMat);
      std::string tag;
      if (UnityApi::matGetTag) {
        auto k = Ref::Make(il2cpp_string_new("RenderType"), false);
        if (UnityApi::matGetTagWithDefault) {
          unsigned char searchFallbacks = 0;
          auto def = Ref::Make(il2cpp_string_new(""), false);
          void* a[] = {k.Get(), &searchFallbacks, def.Get()};
          tag = String(Call(UnityApi::matGetTag, sampleMat, a));
        } else {
          unsigned char searchFallbacks = 0;
          void* a[] = {k.Get(), &searchFallbacks};
          tag = String(Call(UnityApi::matGetTag, sampleMat, a));
        }
      }
      Log("[GLOW-VFX-TEMPLATE] queue=%d renderType=%s", q, tag.c_str());
    } catch (...) {}
  }
}

inline void Bind() noexcept {
  if (shellApi.bound) return;
  shellApi.bound = true;
  try {
    size_t count = 0;
    auto domain = il2cpp_domain_get();
    auto assemblies = domain ? il2cpp_domain_get_assemblies(domain, &count) : nullptr;
    if (!assemblies || !count) return;
    shellApi.goClass = UnityApi::gameObjectClass ? UnityApi::gameObjectClass : FindClass("UnityEngine", "GameObject", assemblies, count);
    shellApi.matClass = UnityApi::materialClass ? UnityApi::materialClass : FindClass("UnityEngine", "Material", assemblies, count);
    void* renClass = UnityApi::rendererClass ? UnityApi::rendererClass : FindClass("UnityEngine", "Renderer", assemblies, count);
    void* smrClass = UnityApi::skinnedMeshClass ? UnityApi::skinnedMeshClass : FindClass("UnityEngine", "SkinnedMeshRenderer", assemblies, count);
    void* objClass = UnityApi::objectClass ? UnityApi::objectClass : FindClass("UnityEngine", "Object", assemblies, count);
    if (!shellApi.goClass || !shellApi.matClass || !renClass || !smrClass || !objClass) return;

    shellApi.goCtor = UnityApi::goCtor ? UnityApi::goCtor : Exact(shellApi.goClass, ".ctor", {"System.String"}, "System.Void", false);
    shellApi.goAddComponent = Exact(shellApi.goClass, "AddComponent", {"System.Type"}, "UnityEngine.Component", false);
    shellApi.matCtorShader = Exact(shellApi.matClass, ".ctor", {"UnityEngine.Shader"}, "System.Void", false);
    shellApi.matSetTag = Exact(shellApi.matClass, "SetOverrideTag", {"System.String", "System.String"}, "System.Void", false);
    shellApi.rendererSetEnabled = Exact(renClass, "set_enabled", {"System.Boolean"}, "System.Void", false);
    shellApi.rendererSetShadowMode = Exact(renClass, "set_shadowCastingMode", {"UnityEngine.Rendering.ShadowCastingMode"}, "System.Void", false);
    shellApi.rendererSetReceiveShadows = Exact(renClass, "set_receiveShadows", {"System.Boolean"}, "System.Void", false);
    shellApi.objectDestroy = UnityApi::objectDestroy ? UnityApi::objectDestroy : Exact(objClass, "Destroy", {"UnityEngine.Object"}, "System.Void", true);
    if (void* t = il2cpp_type_get_object(il2cpp_class_get_type(smrClass))) {
      shellApi.smrType = Ref::Make(t, false);
    }
    shellApi.available = shellApi.goCtor && shellApi.goAddComponent && shellApi.matCtorShader &&
                         shellApi.objectDestroy && shellApi.smrType.Get() &&
                         UnityApi::smrSharedMeshGet && UnityApi::smrSharedMeshSet &&
                         UnityApi::smrBonesGet && UnityApi::smrBonesSet &&
                         UnityApi::rendererSetSharedMaterials && UnityApi::arraySetValue &&
                         UnityApi::componentTransform && UnityApi::trGetParent && UnityApi::trSetParent;
    Log("[GLOW-VFX-SHELL-BIND] avail=%d matCtor=%d setEn=%d setShad=%d setTag=%d",
        int(shellApi.available), int(shellApi.matCtorShader != nullptr),
        int(shellApi.rendererSetEnabled != nullptr), int(shellApi.rendererSetShadowMode != nullptr),
        int(shellApi.matSetTag != nullptr));
  } catch (const std::exception& e) {
    Log("[GLOW-VFX-SHELL-GAP] bind=%s", e.what());
  } catch (...) {}
}

inline void* ResolveVfxShader() noexcept {
  if (Alive(observedVfxShader.Get())) return observedVfxShader.Get();
  if (UnityApi::shaderFind) {
    try {
      auto name = Ref::Make(il2cpp_string_new("HGRP/CharacterNPR_VFX"), false);
      void* a[] = {name.Get()};
      if (void* sh = Call(UnityApi::shaderFind, nullptr, a); Alive(sh)) {
        observedVfxShader = Ref::Make(sh, true);
        return sh;
      }
    } catch (...) {}
  }
  return nullptr;
}

inline void DestroyObjectSafe(Ref& ref) noexcept {
  void* p = ref.Get();
  if (Alive(p) && shellApi.objectDestroy) {
    try {
      void* a[] = {p};
      Call(shellApi.objectDestroy, nullptr, a);
    } catch (...) {}
  }
  ref = {};
}

inline void SetFloatIfHas(void* mat, const char* propName, float val) noexcept {
  if (!Alive(mat)) return;
  const int id = UnityApi::PropertyId(propName);
  if (!id) return;
  if (UnityApi::matHasPropertyIdIcall && !UnityApi::matHasPropertyIdIcall(mat, id)) return;
  UnityApi::SetMatFloat(mat, id, val);
}

inline void SetColorIfHas(void* mat, const char* propName, float r, float g, float b, float a) noexcept {
  if (!Alive(mat)) return;
  const int id = UnityApi::PropertyId(propName);
  if (!id) return;
  if (UnityApi::matHasPropertyIdIcall && !UnityApi::matHasPropertyIdIcall(mat, id)) return;
  if (UnityApi::matSetColor) {
    try {
      std::array<float, 4> col{r, g, b, a};
      int pid = id;
      void* args[] = {&pid, col.data()};
      Call(UnityApi::matSetColor, mat, args);
      return;
    } catch (...) {}
  }
  if (UnityApi::matSetVectorIcall) {
    UnityApi::Vec4Aligned v{r, g, b, a};
    UnityApi::matSetVectorIcall(mat, id, &v);
  }
}

inline void SetVectorIfHas(void* mat, const char* propName, float x, float y, float z, float w) noexcept {
  if (!Alive(mat)) return;
  const int id = UnityApi::PropertyId(propName);
  if (!id) return;
  if (UnityApi::matHasPropertyIdIcall && !UnityApi::matHasPropertyIdIcall(mat, id)) return;
  if (UnityApi::matSetVectorIcall) {
    UnityApi::Vec4Aligned v{x, y, z, w};
    UnityApi::matSetVectorIcall(mat, id, &v);
    return;
  }
  if (UnityApi::matSetVector) {
    try {
      std::array<float, 4> vec{x, y, z, w};
      int pid = id;
      void* args[] = {&pid, vec.data()};
      Call(UnityApi::matSetVector, mat, args);
    } catch (...) {}
  }
}

inline void SetTexIfHas(void* mat, const char* propName, void* tex) noexcept {
  if (!Alive(mat) || !UnityApi::matSetTexture) return;
  const int id = UnityApi::PropertyId(propName);
  if (!id) return;
  if (UnityApi::matHasPropertyIdIcall && !UnityApi::matHasPropertyIdIcall(mat, id)) return;
  try {
    int pid = id;
    void* args[] = {&pid, tex};
    Call(UnityApi::matSetTexture, mat, args);
  } catch (...) {}
}

inline void ConfigureVfxMaterialCommon(void* mat, bool additiveVisible, float cullMode) noexcept {
  if (!Alive(mat)) return;
  UnityApi::SetDontUnloadFlag(mat, true);
  if (shellApi.matSetTag) {
    try {
      auto tk = Ref::Make(il2cpp_string_new("RenderType"), false);
      auto tv = Ref::Make(il2cpp_string_new("Transparent"), false);
      void* a[] = {tk.Get(), tv.Get()};
      Call(shellApi.matSetTag, mat, a);
    } catch (...) {}
  }
  if (UnityApi::matRenderQueueSet) {
    try {
      // Draw in the pre-sheer Transparent window (< 3000, > GeometryLast 2500):
      // after all opaque skin & opaque clothes (so opaque clothes still occlude via ZTest=LEqual),
      // and BEFORE semi-transparent/sheer clothes (queue >= 3000, often with _ZWrite=1) so the
      // additive HDR glow lands on the skin first and shines naturally through sheer fabrics.
      int q = 2950;
      void* a[] = {&q};
      Call(UnityApi::matRenderQueueSet, mat, a);
    } catch (...) {}
  }

  // Blend & depth state: pure Additive (Src=One, Dst=One) so black background in EFF_GlowTattoo
  // contributes exact zero while tattoo pixels add crisp HDR glow; ZTest=LEqual keeps clothes occluding it.
  SetFloatIfHas(mat, "_SurfaceType", 1.f);
  SetFloatIfHas(mat, "_BlendMode", 1.f);
  SetFloatIfHas(mat, "_CullMode", cullMode);
  SetFloatIfHas(mat, "_DisableZTest", 0.f);
  SetFloatIfHas(mat, "_ZTest", 4.f);
  SetFloatIfHas(mat, "_ZWrite", 0.f);
  SetFloatIfHas(mat, "_ZWriteWithAlphaTest", 0.f);
  SetFloatIfHas(mat, "_ColorMask", additiveVisible ? 15.f : 0.f);
  SetFloatIfHas(mat, "_SrcBlend", additiveVisible ? 1.f : 0.f);
  SetFloatIfHas(mat, "_DstBlend", 1.f);
  SetFloatIfHas(mat, "_AlphaSrcBlend", 0.f);
  SetFloatIfHas(mat, "_AlphaDstBlend", 1.f);

  // Neutralize vertex-color / particle / procedural / scrolling channels.
  SetFloatIfHas(mat, "_DisableVertColor", 1.f);
  SetFloatIfHas(mat, "_DisableParticleInstanceColor", 1.f);
  SetFloatIfHas(mat, "_InParticle", 0.f);
  SetFloatIfHas(mat, "_IgnorePostExposure", 0.f);
  SetFloatIfHas(mat, "_ProcedureAlpha", 0.f);
  SetFloatIfHas(mat, "_LocalPosUseBindPosePosition", 0.f);
  SetFloatIfHas(mat, "_VertCameraOffset", 0.001f);
  SetFloatIfHas(mat, "_TintColorAlpha", additiveVisible ? 1.f : 0.f);
  SetFloatIfHas(mat, "_MainTexUseDisturb", 0.f);
  SetFloatIfHas(mat, "_MainTexUseFlowmap", 0.f);
  SetFloatIfHas(mat, "_UseMainTexAsAlpha", 0.f);
  SetVectorIfHas(mat, "_MainTexUVSpeed", 0.f, 0.f, 0.f, 0.f);
  SetFloatIfHas(mat, "_MainTexUVRotate", 0.f);
  SetVectorIfHas(mat, "_MainTexUVRotateMat", 1.f, 0.f, 0.f, 1.f);
  SetFloatIfHas(mat, "_MainUVSet", 0.f);
  SetVectorIfHas(mat, "_MainTexUVWeights", 1.f, 0.f, 0.f, 0.f);

  // Ensure every optional VFX sub-feature stays disabled.
  SetFloatIfHas(mat, "_UseMask", 0.f);
  SetFloatIfHas(mat, "_UseBlend", 0.f);
  SetFloatIfHas(mat, "_UseDisturb", 0.f);
  SetFloatIfHas(mat, "_EnableNormalMap", 0.f);
  SetFloatIfHas(mat, "_UseHeightColorGradient", 0.f);
  SetFloatIfHas(mat, "_UseEmission", 0.f);
  SetFloatIfHas(mat, "_UseFresnel", 0.f);
  SetFloatIfHas(mat, "_UseVertexOffset", 0.f);
  SetFloatIfHas(mat, "_UseScreenUV", 0.f);
  SetFloatIfHas(mat, "_UseNearCameraFade", 0.f);
  SetFloatIfHas(mat, "_UseEdgeColor", 0.f);
  SetFloatIfHas(mat, "_UseSoftBlend", 0.f);
  SetFloatIfHas(mat, "_UseCutOff", 0.f);
  SetFloatIfHas(mat, "_UseDissolve", 0.f);
  SetFloatIfHas(mat, "_UseFog", 0.f);
  SetFloatIfHas(mat, "_TransparentSortPriority", -50.f);

  if (!additiveVisible) {
    SetColorIfHas(mat, "_TintColor", 0.f, 0.f, 0.f, 0.f);
    SetFloatIfHas(mat, "_TintColorIntensity", 0.f);
  }
}

inline Ref CreateVfxMaterial(void* vfxShader, bool additiveVisible, float cullMode) {
  if (!Alive(vfxShader) || !shellApi.matClass || !shellApi.matCtorShader) return {};
  auto mat = Ref::Make(il2cpp_object_new(shellApi.matClass), false);
  if (!mat.Get()) return {};
  try {
    void* a[] = {vfxShader};
    Call(shellApi.matCtorShader, mat.Get(), a);
    if (!Alive(mat.Get())) return {};
    ConfigureVfxMaterialCommon(mat.Get(), additiveVisible, cullMode);
    return mat;
  } catch (...) {
    DestroyObjectSafe(mat);
    return {};
  }
}

inline void* EnsureEmptyMaterial(void* vfxShader) noexcept {
  if (Alive(sharedEmptyMat.Get())) return sharedEmptyMat.Get();
  sharedEmptyMat = CreateVfxMaterial(vfxShader, false, 2.f);
  return sharedEmptyMat.Get();
}

inline void ReleasePooledGlowMat(std::shared_ptr<PooledGlowMat>& entry) noexcept {
  if (!entry) return;
  auto owned = std::move(entry);
  if (owned->refCount > 1) {
    --owned->refCount;
    return;
  }
  owned->refCount = 0;
  DestroyObjectSafe(owned->mat);
  auto it = pooledMats.find(owned->key);
  if (it != pooledMats.end() && it->second.get() == owned.get()) {
    pooledMats.erase(it);
  }
}

inline void DestroyShell(ShellInstance& sh) noexcept {
  if (sh.smrRaw) ownOverlayRenderers.erase(sh.smrRaw);
  sh.smrRaw = nullptr;
  sh.smr = {};
  DestroyObjectSafe(sh.go);
  ReleasePooledGlowMat(sh.pooledMat);
}

inline void DestroyAll() noexcept {
  for (auto& [k, sh] : shells) DestroyShell(sh);
  shells.clear();
  for (auto& [k, pm] : pooledMats) {
    if (pm) DestroyObjectSafe(pm->mat);
  }
  pooledMats.clear();
  ownOverlayRenderers.clear();
  DestroyObjectSafe(sharedEmptyMat);
}

inline int SampleMaterialCullMode(void* sampleBaseMat) noexcept {
  if (Alive(sampleBaseMat)) {
    const int cullId = UnityApi::PropertyId("_Cull");
    if (cullId && UnityApi::matHasPropertyIdIcall && UnityApi::matHasPropertyIdIcall(sampleBaseMat, cullId) &&
        UnityApi::matGetFloatIcall) {
      const float c = UnityApi::matGetFloatIcall(sampleBaseMat, cullId);
      if (c == 0.f) return 0;
      if (c == 1.f) return 1;
      if (c == 2.f) return 2;
    }
  }
  return 2;
}

inline bool ComputeGlowColorAndBrightness(ULONGLONG nowMs, const EiemGlobalMaterials::Config& gcfg,
                                          const std::string& character,
                                          std::array<float, 4>& outCol, float& outBright) noexcept {
  if (!gcfg.masterEnabled) return false;
  const EiemGlobalMaterials::QuickStudio* qPtr = nullptr;
  if (!character.empty()) {
    auto cit = gcfg.perChar.find(character);
    if (cit != gcfg.perChar.end() && cit->second.quick.glowEnabled && cit->second.quick.glowEmit) {
      qPtr = &cit->second.quick;
    }
  }
  if (!qPtr && gcfg.global.quick.glowEnabled && gcfg.global.quick.glowEmit) {
    qPtr = &gcfg.global.quick;
  }
  if (!qPtr) return false;

  const float maxBright = std::clamp(qPtr->glowBrightness, 0.2f, 12.0f);
  outCol = {1.f, 1.f, 1.f, 1.f};
  if (qPtr->glowAnimMode == 2) {
    if (qPtr->glowUseTint) outCol = {qPtr->glowColor[0], qPtr->glowColor[1], qPtr->glowColor[2], 1.f};
    outBright = maxBright;
    return true;
  }

  const double tSec = double(nowMs) * 0.001;
  const float spd = std::clamp(qPtr->glowSpeed, 0.05f, 4.0f);
  const float phase = float(0.5 - 0.5 * std::cos(6.283185307179586 * tSec * double(spd)));
  float sx = phase * phase * (3.f - 2.f * phase);
  sx = sx * sx;
  const float minR = std::clamp(qPtr->glowMinRatio, 0.02f, 1.0f);
  outBright = maxBright * (minR + (1.f - minR) * sx);
  if (qPtr->glowAnimMode == 1) {
    const float h = float(std::fmod(tSec * double(spd) * 1.6666667, 1.0));
    const float f = h * 6.f;
    const int sec = int(std::floor(f)) % 6;
    const float frac = f - std::floor(f);
    const float sat = 0.80f;
    const float p0 = 1.f - sat, q0 = 1.f - frac * sat, t0 = 1.f - (1.f - frac) * sat;
    switch (sec) {
      case 0: outCol = {1.f, t0, p0, 1.f}; break;
      case 1: outCol = {q0, 1.f, p0, 1.f}; break;
      case 2: outCol = {p0, 1.f, t0, 1.f}; break;
      case 3: outCol = {p0, q0, 1.f, 1.f}; break;
      case 4: outCol = {t0, p0, 1.f, 1.f}; break;
      default: outCol = {1.f, p0, q0, 1.f}; break;
    }
  } else if (qPtr->glowUseTint) {
    outCol = {qPtr->glowColor[0], qPtr->glowColor[1], qPtr->glowColor[2], 1.f};
  }
  return true;
}

inline void SyncTransformAndLayer(void* hostSmr, void* hostGo, void* ovGo) noexcept {
  try {
    void* hostTr = Call(UnityApi::componentTransform, hostSmr);
    void* ovTr = Call(FullResourceReload::api.goTransform, ovGo);
    if (Alive(hostTr) && Alive(ovTr)) {
      if (UnityApi::trLocalPosGetIcall && UnityApi::trLocalPosSetIcall) {
        Vector3 p{};
        UnityApi::trLocalPosGetIcall(hostTr, &p);
        UnityApi::trLocalPosSetIcall(ovTr, &p);
      } else if (UnityApi::trLocalPosGet && UnityApi::trLocalPosSet) {
        auto p = Scalar<Vector3>(UnityApi::trLocalPosGet, hostTr);
        void* a[] = {&p};
        Call(UnityApi::trLocalPosSet, ovTr, a);
      }
      if (UnityApi::trLocalRotGetIcall && UnityApi::trLocalRotSetIcall) {
        Quaternion q{};
        UnityApi::trLocalRotGetIcall(hostTr, &q);
        UnityApi::trLocalRotSetIcall(ovTr, &q);
      } else if (UnityApi::trLocalRotGet && UnityApi::trLocalRotSet) {
        auto q = Scalar<Quaternion>(UnityApi::trLocalRotGet, hostTr);
        void* a[] = {&q};
        Call(UnityApi::trLocalRotSet, ovTr, a);
      }
      if (UnityApi::trLocalScaleGetIcall && UnityApi::trLocalScaleSetIcall) {
        Vector3 s{};
        UnityApi::trLocalScaleGetIcall(hostTr, &s);
        UnityApi::trLocalScaleSetIcall(ovTr, &s);
      } else if (UnityApi::trLocalScaleGet && UnityApi::trLocalScaleSet) {
        auto s = Scalar<Vector3>(UnityApi::trLocalScaleGet, hostTr);
        void* a[] = {&s};
        Call(UnityApi::trLocalScaleSet, ovTr, a);
      }
    }
    if (Alive(hostGo) && UnityApi::goGetLayer && UnityApi::goSetLayer) {
      int layer = UnityApi::goGetLayerIcall ? UnityApi::goGetLayerIcall(hostGo)
                                            : Scalar<int>(UnityApi::goGetLayer, hostGo);
      void* la[] = {&layer};
      Call(UnityApi::goSetLayer, ovGo, la);
    }
  } catch (...) {}
}

inline bool AssignMaterials(void* ovSmr, void* glowMat, void* vfxShader,
                            size_t totalSlots, const std::vector<size_t>& skinSlots) noexcept {
  if (!Alive(ovSmr) || !Alive(glowMat) || totalSlots == 0 || !shellApi.matClass) return false;
  try {
    auto arr = Ref::Make(il2cpp_array_new(shellApi.matClass, totalSlots), false);
    if (!arr.Get()) return false;
    void* emptyMat = (skinSlots.size() < totalSlots) ? EnsureEmptyMaterial(vfxShader) : nullptr;
    for (size_t i = 0; i < totalSlots; ++i) {
      const bool isSkin = std::find(skinSlots.begin(), skinSlots.end(), i) != skinSlots.end();
      void* m = isSkin ? glowMat : (emptyMat ? emptyMat : glowMat);
      int idx = int(i);
      void* sa[] = {m, &idx};
      Call(UnityApi::arraySetValue, arr.Get(), sa);
    }
    void* ma[] = {arr.Get()};
    Call(UnityApi::rendererSetSharedMaterials, ovSmr, ma);
    return true;
  } catch (...) {
    return false;
  }
}

inline std::shared_ptr<PooledGlowMat> AcquirePooledGlowMat(
    const std::string& character, void* glowTex, int cullMode, void* vfxShader,
    ULONGLONG nowMs, const EiemGlobalMaterials::Config& gcfg) noexcept {
  if (!Alive(glowTex) || !Alive(vfxShader)) return nullptr;
  PooledMatKey key{character, glowTex, cullMode};
  if (auto it = pooledMats.find(key); it != pooledMats.end()) {
    auto& pm = it->second;
    if (pm && Alive(pm->mat.Get()) && pm->glowTexRef.Get() == glowTex) {
      ++pm->refCount;
      return pm;
    }
    if (pm && pm->refCount == 0) DestroyObjectSafe(pm->mat);
    pooledMats.erase(it);
  }
  auto mat = CreateVfxMaterial(vfxShader, true, float(cullMode));
  if (!Alive(mat.Get())) return nullptr;
  SetTexIfHas(mat.Get(), "_MainTex", glowTex);
  auto pm = std::make_shared<PooledGlowMat>();
  pm->key = key;
  pm->mat = std::move(mat);
  pm->glowTexRef = Ref::Make(glowTex, true);
  std::array<float, 4> col{1.f, 1.f, 1.f, 1.f};
  float bright = 5.5f;
  pm->glowOn = ComputeGlowColorAndBrightness(nowMs, gcfg, character, col, bright);
  if (pm->glowOn) {
    SetColorIfHas(pm->mat.Get(), "_TintColor", col[0], col[1], col[2], 1.f);
    SetFloatIfHas(pm->mat.Get(), "_TintColorIntensity", bright);
    pm->lastCol = col;
    pm->lastBright = bright;
  }
  pm->refCount = 1;
  pooledMats.emplace(std::move(key), pm);
  return pm;
}

inline bool CreateShell(const OverlayRequest& req, void* vfxShader,
                        ULONGLONG nowMs, const EiemGlobalMaterials::Config& gcfg,
                        ShellInstance& out) noexcept {
  if (!shellApi.available || !Alive(req.hostSmr) || !Alive(req.glowTex) || !Alive(vfxShader)) return false;
  try {
    void* hostMesh = Call(UnityApi::smrSharedMeshGet, req.hostSmr);
    void* hostBones = Call(UnityApi::smrBonesGet, req.hostSmr);
    void* hostTr = Call(UnityApi::componentTransform, req.hostSmr);
    void* hostGo = UnityApi::componentGo ? Call(UnityApi::componentGo, req.hostSmr) : nullptr;
    if (!Alive(hostMesh) || !hostBones || !Alive(hostTr)) return false;
    void* parentTr = UnityApi::trGetParentIcall ? UnityApi::trGetParentIcall(hostTr)
                                                : Call(UnityApi::trGetParent, hostTr);

    const int cullMode = SampleMaterialCullMode(req.sampleBaseMat);
    auto pm = AcquirePooledGlowMat(req.character, req.glowTex, cullMode, vfxShader, nowMs, gcfg);
    if (!pm || !Alive(pm->mat.Get())) return false;

    auto go = Ref::Make(il2cpp_object_new(shellApi.goClass), false);
    if (!go.Get()) { ReleasePooledGlowMat(pm); return false; }
    {
      auto label = Ref::Make(il2cpp_string_new("EFF_GlowOverlayShell"), false);
      void* ca[] = {label.Get()};
      Call(shellApi.goCtor, go.Get(), ca);
    }
    if (!Alive(go.Get())) { ReleasePooledGlowMat(pm); return false; }

    struct CreateGuard {
      Ref* goRef;
      std::shared_ptr<PooledGlowMat>* pmRef;
      bool ok = false;
      ~CreateGuard() noexcept {
        if (!ok) {
          if (goRef) DestroyObjectSafe(*goRef);
          if (pmRef) ReleasePooledGlowMat(*pmRef);
        }
      }
    } guard{&go, &pm};

    void* ovTr = Call(FullResourceReload::api.goTransform, go.Get());
    if (!Alive(ovTr)) return false;
    if (Alive(parentTr)) {
      unsigned char keepWorld = 0;
      void* pa[] = {parentTr, &keepWorld};
      Call(UnityApi::trSetParent, ovTr, pa);
    }
    SyncTransformAndLayer(req.hostSmr, hostGo, go.Get());

    void* addArgs[] = {shellApi.smrType.Get()};
    void* ovSmr = Call(shellApi.goAddComponent, go.Get(), addArgs);
    if (!Alive(ovSmr)) return false;

    // Disable shadows & copy rendering layer mask.
    if (shellApi.rendererSetShadowMode) {
      int off = 0;
      void* a[] = {&off};
      try { Call(shellApi.rendererSetShadowMode, ovSmr, a); } catch (...) {}
    }
    if (shellApi.rendererSetReceiveShadows) {
      unsigned char off = 0;
      void* a[] = {&off};
      try { Call(shellApi.rendererSetReceiveShadows, ovSmr, a); } catch (...) {}
    }
    if (UnityApi::rendererRenderingLayerMaskGet && UnityApi::rendererRenderingLayerMaskSet) {
      try {
        uint32_t rlm = Scalar<uint32_t>(UnityApi::rendererRenderingLayerMaskGet, req.hostSmr);
        void* a[] = {&rlm};
        Call(UnityApi::rendererRenderingLayerMaskSet, ovSmr, a);
      } catch (...) {}
    }

    // Bind rootBone + skinningRoot + bones BEFORE sharedMesh (Endfield GPU-skinning SRP order).
    void* rootBone = UnityApi::smrRootBoneGet ? Call(UnityApi::smrRootBoneGet, req.hostSmr) : nullptr;
    void* skinRoot = UnityApi::smrSkinningRootGet ? Call(UnityApi::smrSkinningRootGet, req.hostSmr) : nullptr;
    if (Alive(rootBone) && UnityApi::smrRootBoneSet) {
      void* a[] = {rootBone};
      Call(UnityApi::smrRootBoneSet, ovSmr, a);
    }
    if (Alive(skinRoot) && UnityApi::smrSkinningRootSet) {
      void* a[] = {skinRoot};
      Call(UnityApi::smrSkinningRootSet, ovSmr, a);
    }
    {
      void* a[] = {hostBones};
      Call(UnityApi::smrBonesSet, ovSmr, a);
    }
    {
      void* a[] = {hostMesh};
      Call(UnityApi::smrSharedMeshSet, ovSmr, a);
    }

    // Copy bounds & offscreen flag from host SMR.
    std::array<float, 6> bounds{};
    if (UnityApi::GetSmrLocalBounds(req.hostSmr, bounds)) {
      UnityApi::SetSmrLocalBounds(ovSmr, bounds);
    }
    if (UnityApi::smrUpdateWhenOffscreenGet && UnityApi::smrUpdateWhenOffscreenSet) {
      try {
        unsigned char uwo = Scalar<unsigned char>(UnityApi::smrUpdateWhenOffscreenGet, req.hostSmr);
        void* a[] = {&uwo};
        Call(UnityApi::smrUpdateWhenOffscreenSet, ovSmr, a);
      } catch (...) {}
    }

    if (!AssignMaterials(ovSmr, pm->mat.Get(), vfxShader, req.totalSlots, req.skinSlots)) return false;

    int shapeCount = 0;
    if (UnityApi::meshShapeCount) {
      try { shapeCount = std::clamp(Scalar<int>(UnityApi::meshShapeCount, hostMesh), 0, 512); } catch (...) {}
    }
    std::vector<float> weights(size_t(shapeCount), -1.f);
    if (shapeCount > 0 && UnityApi::smrGetWeightIcall && UnityApi::smrSetWeightIcall) {
      for (int i = 0; i < shapeCount; ++i) {
        const float w = UnityApi::smrGetWeightIcall(req.hostSmr, i);
        weights[size_t(i)] = w;
        if (w != 0.f) UnityApi::smrSetWeightIcall(ovSmr, i, w);
      }
    }

    bool initEnabled = true;
    if (!pm->glowOn && shellApi.rendererSetEnabled) {
      try {
        unsigned char en = 0;
        void* a[] = {&en};
        Call(shellApi.rendererSetEnabled, ovSmr, a);
        initEnabled = false;
      } catch (...) {}
    }

    guard.ok = true;
    out.hostSmr = Ref::Make(req.hostSmr, true);
    out.hostGo = Alive(hostGo) ? Ref::Make(hostGo, true) : Ref{};
    out.hostMesh = Ref::Make(hostMesh, true);
    out.go = std::move(go);
    out.smr = Ref::Make(ovSmr, true);
    out.smrRaw = ovSmr;
    out.pooledMat = std::move(pm);
    out.appliedTex = Ref::Make(req.glowTex, true);
    out.character = req.character;
    out.cullMode = cullMode;
    out.totalSlots = req.totalSlots;
    out.skinSlots = req.skinSlots;
    out.blendShapeCount = shapeCount;
    out.lastWeights = std::move(weights);
    out.lastEnabled = initEnabled;
    if (Alive(hostGo) && UnityApi::goGetLayer) {
      try {
        out.lastLayer = UnityApi::goGetLayerIcall ? UnityApi::goGetLayerIcall(hostGo)
                                                  : Scalar<int>(UnityApi::goGetLayer, hostGo);
      } catch (...) {}
    }
    ownOverlayRenderers.insert(ovSmr);
    Log("[GLOW-VFX-SHELL-CREATE] ch=%s host=%p ov=%p slots=%zu/%zu shapes=%d cull=%d",
        req.character.c_str(), req.hostSmr, ovSmr, req.skinSlots.size(), req.totalSlots, shapeCount, cullMode);
    return true;
  } catch (const std::exception& e) {
    static unsigned hits = 0;
    if (hits++ < 8 || hits % 300 == 0)
      Log("[GLOW-VFX-SHELL-GAP] create=%s", e.what());
    return false;
  } catch (...) {
    return false;
  }
}

inline void Sync(const std::unordered_map<void*, OverlayRequest>& requests,
                 ULONGLONG nowMs, const EiemGlobalMaterials::Config& gcfg) noexcept {
  if (requests.empty()) {
    if (!shells.empty()) {
      for (auto& [k, sh] : shells) DestroyShell(sh);
      shells.clear();
    }
    return;
  }
  Bind();
  if (!shellApi.available) return;
  void* vfxShader = ResolveVfxShader();
  if (!Alive(vfxShader)) {
    static unsigned missLogs = 0;
    if (missLogs++ < 5) Log("[GLOW-VFX-SHELL-GAP] shader=HGRP/CharacterNPR_VFX not found yet");
    return;
  }

  // Destroy shells whose host SMR no longer needs a VFX glow overlay.
  bool changed = false;
  for (auto it = shells.begin(); it != shells.end();) {
    auto reqIt = requests.find(it->first);
    if (reqIt == requests.end() || !Alive(it->first) || !Alive(reqIt->second.glowTex)) {
      DestroyShell(it->second);
      it = shells.erase(it);
      changed = true;
    } else {
      ++it;
    }
  }

  // Create or update active shells.
  for (const auto& [hostPtr, req] : requests) {
    if (!Alive(hostPtr) || !Alive(req.glowTex)) continue;
    auto it = shells.find(hostPtr);
    if (it != shells.end()) {
      auto& sh = it->second;
      void* curHostMesh = nullptr;
      try {
        if (Alive(hostPtr)) curHostMesh = Call(UnityApi::smrSharedMeshGet, hostPtr);
      } catch (...) {}
      const bool intact = (sh.hostSmr.Get() == hostPtr) && Alive(hostPtr) &&
                          Alive(sh.go.Get()) && Alive(sh.smr.Get()) &&
                          sh.pooledMat && Alive(sh.pooledMat->mat.Get()) &&
                          Alive(curHostMesh) && (sh.hostMesh.Get() == curHostMesh);
      if (intact) {
        const int wantCull = SampleMaterialCullMode(req.sampleBaseMat);
        const bool matChanged = (sh.appliedTex.Get() != req.glowTex) ||
                                (sh.character != req.character) ||
                                (sh.cullMode != wantCull);
        if (matChanged) {
          auto nextPm = AcquirePooledGlowMat(req.character, req.glowTex, wantCull, vfxShader, nowMs, gcfg);
          if (nextPm && Alive(nextPm->mat.Get()) &&
              AssignMaterials(sh.smr.Get(), nextPm->mat.Get(), vfxShader, req.totalSlots, req.skinSlots)) {
            ReleasePooledGlowMat(sh.pooledMat);
            sh.pooledMat = std::move(nextPm);
            sh.appliedTex = Ref::Make(req.glowTex, true);
            sh.character = req.character;
            sh.cullMode = wantCull;
            sh.totalSlots = req.totalSlots;
            sh.skinSlots = req.skinSlots;
            changed = true;
          } else {
            ReleasePooledGlowMat(nextPm);
          }
        } else if (sh.totalSlots != req.totalSlots || sh.skinSlots != req.skinSlots) {
          if (AssignMaterials(sh.smr.Get(), sh.pooledMat->mat.Get(), vfxShader, req.totalSlots, req.skinSlots)) {
            sh.totalSlots = req.totalSlots;
            sh.skinSlots = req.skinSlots;
          }
        }
        continue;
      }
      DestroyShell(sh);
      shells.erase(it);
      changed = true;
    }
    ShellInstance created;
    if (CreateShell(req, vfxShader, nowMs, gcfg, created)) {
      shells.emplace(hostPtr, std::move(created));
      changed = true;
    }
  }
  if (changed) {
    Log("[GLOW-VFX-SHELL-SYNC] active=%zu mats=%zu", shells.size(), pooledMats.size());
  }
}

inline void TickFrame(ULONGLONG nowMs, const EiemGlobalMaterials::Config& gcfg, bool forceHide) noexcept {
  if (shells.empty()) return;

  // 1) Update each pooled VFX material once per frame (only 1-4 materials total) with dirty gating
  //    so static glow performs ZERO Material writes per frame!
  static int tintColId = 0, tintIntId = 0;
  if (!tintColId) tintColId = UnityApi::PropertyId("_TintColor");
  if (!tintIntId) tintIntId = UnityApi::PropertyId("_TintColorIntensity");
  for (auto& [key, pm] : pooledMats) {
    if (!pm) continue;
    void* mat = pm->mat.Get();
    if (!Alive(mat)) {
      pm->glowOn = false;
      continue;
    }
    std::array<float, 4> col{1.f, 1.f, 1.f, 1.f};
    float bright = 0.f;
    pm->glowOn = !forceHide && ComputeGlowColorAndBrightness(nowMs, gcfg, pm->key.character, col, bright);
    if (pm->glowOn) {
      if (std::abs(col[0] - pm->lastCol[0]) > 1e-4f ||
          std::abs(col[1] - pm->lastCol[1]) > 1e-4f ||
          std::abs(col[2] - pm->lastCol[2]) > 1e-4f) {
        if (tintColId && UnityApi::matSetColor) {
          try {
            int pid = tintColId;
            void* args[] = {&pid, col.data()};
            Call(UnityApi::matSetColor, mat, args);
            pm->lastCol = col;
          } catch (...) {}
        } else {
          SetColorIfHas(mat, "_TintColor", col[0], col[1], col[2], 1.f);
          pm->lastCol = col;
        }
      }
      if (std::abs(bright - pm->lastBright) > 1e-4f) {
        if (tintIntId) {
          UnityApi::SetMatFloat(mat, tintIntId, bright);
          pm->lastBright = bright;
        } else {
          SetFloatIfHas(mat, "_TintColorIntensity", bright);
          pm->lastBright = bright;
        }
      }
    }
  }

  // 2) Sync visibility, layer, and BlendShape weights on the few active shells (~4-8 total).
  for (auto it = shells.begin(); it != shells.end();) {
    auto& sh = it->second;
    void* host = sh.hostSmr.Get();
    void* ovSmr = sh.smr.Get();
    void* ovGo = sh.go.Get();
    void* mat = sh.pooledMat ? sh.pooledMat->mat.Get() : nullptr;
    if (host != it->first || !Alive(host) || !Alive(ovSmr) || !Alive(ovGo) || !Alive(mat)) {
      DestroyShell(sh);
      it = shells.erase(it);
      continue;
    }

    bool hostVisible = !forceHide && sh.pooledMat->glowOn;
    if (hostVisible) {
      try {
        if (RendererCompositor::originalGetEnabled) {
          if (!RendererCompositor::originalGetEnabled(host)) hostVisible = false;
        } else if (RuntimeShapes::api.getEnabled &&
                   Scalar<unsigned char>(RuntimeShapes::api.getEnabled, host) == 0) {
          hostVisible = false;
        }
        if (hostVisible) {
          void* hgo = sh.hostGo.Get();
          if (Alive(hgo)) {
            if (RuntimeShapes::api.activeInHierarchyIcall) {
              if (RuntimeShapes::api.activeInHierarchyIcall(hgo) == 0) hostVisible = false;
            } else if (RuntimeShapes::api.activeInHierarchy) {
              if (Scalar<unsigned char>(RuntimeShapes::api.activeInHierarchy, hgo) == 0) hostVisible = false;
            }
          }
        }
      } catch (...) {}
    }

    if (hostVisible != sh.lastEnabled && shellApi.rendererSetEnabled) {
      try {
        unsigned char en = hostVisible ? 1 : 0;
        void* a[] = {&en};
        Call(shellApi.rendererSetEnabled, ovSmr, a);
        sh.lastEnabled = hostVisible;
      } catch (...) {}
    }
    if (hostVisible) {
      // Keep layer synced if character transitions between world/cutscene/UI layers.
      void* hgo = sh.hostGo.Get();
      if (Alive(hgo) && (UnityApi::goGetLayerIcall || UnityApi::goGetLayer) && UnityApi::goSetLayer) {
        try {
          int layer = UnityApi::goGetLayerIcall ? UnityApi::goGetLayerIcall(hgo)
                                                : Scalar<int>(UnityApi::goGetLayer, hgo);
          if (layer != sh.lastLayer) {
            void* la[] = {&layer};
            Call(UnityApi::goSetLayer, ovGo, la);
            sh.lastLayer = layer;
          }
        } catch (...) {}
      }
      // Sync active BlendShape weights (zero cost for body meshes with 0 shapes).
      if (sh.blendShapeCount > 0 && UnityApi::smrGetWeightIcall && UnityApi::smrSetWeightIcall) {
        for (int i = 0; i < sh.blendShapeCount; ++i) {
          const float w = UnityApi::smrGetWeightIcall(host, i);
          if (std::abs(w - sh.lastWeights[size_t(i)]) > 1e-4f) {
            UnityApi::smrSetWeightIcall(ovSmr, i, w);
            sh.lastWeights[size_t(i)] = w;
          }
        }
      }
    }
    ++it;
  }
}

}  // namespace RuntimeGlowOverlayShell
}  // namespace Entry
