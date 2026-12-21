#pragma once
// EFF-EX module (ported onto upstream v2.0.32; included in TU6 eff_runtime_surface.cpp).
namespace Entry {

namespace RuntimeFaceStudio {
using RuntimeShapes::Alive;
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;
using GameFaceAnimation::FaceOffset;
using GameFaceAnimation::FaceVector;
using GameFaceAnimation::DirectFacePose;

// Runtime Expression Override engine:
// 1. Hooks into RuntimeGameBones::FaceUpdated (right after SkeletalMorphCore.Update)
//    to apply facial bone morph controls directly via GameFaceAnimation::directFaceApi.
// 2. Applies SkinnedMeshRenderer BlendShape weight overrides in TailGameLoop.LateUpdate.
// 3. Shader-level _UseEmotionMap/_EmotionIndex/_EmotionBlend/_EyeHighLight are compiled
//    into RuntimeMaterialOverrides for 100% lossless SRP-batcher-safe material control.

struct CachedMorphBone {
  Ref transform;
  FaceOffset rest;
  std::optional<EiemAuthorBoneAnimation::TransformSample> before, applied;
};

struct CachedTongueBone {
  Ref transform;
  int segment = 0; // 1 = TongueMd01Joint (base), 2..4 = TongueMd02..04Joint
  bool chained = false; // true when parent is a tongue joint (local -X forward, -Y down)
  std::optional<EiemAuthorBoneAnimation::TransformSample> before, applied;
};

struct ObservedCore {
  Ref core;
  Ref avatar;
  std::string character;
  std::vector<std::string> controlNames;
  // Built lazily when morph overrides are active for this core
  bool boneCacheBuilt = false;
  std::map<int, CachedMorphBone> bones; // boneID -> bone
  // controlName -> list of (boneID, offset)
  std::map<std::string, std::vector<std::pair<int, FaceOffset>>> controlOffsets;
  std::vector<CachedTongueBone> tongueBones;
  Ref lipUpTransform;
  Ref lipDnTransform;
  std::vector<int> highlightBoneIds;
  uint64_t compiledStudioRev = ~uint64_t(0);
  std::string compiledCharacter;
  std::vector<std::pair<int, FaceOffset>> compiledOffsets;
  std::vector<int> compiledShrinkIds;
  float compiledHlShrinkScale = 1.f;
  bool appliedLastFrame = false;
  bool isNpcExcluded = false;
  uint8_t resolveAttempts = 0;
  ULONGLONG nextResolveRetryTick = 0;
};

struct SavedBlendShape {
  Ref renderer;
  Ref mesh;
  std::map<int, std::tuple<float, float, bool>> channels; // index -> (before, applied, activeThisPass)
};

std::unordered_map<void*, ObservedCore> cores;
std::unordered_map<void*, SavedBlendShape> trackedShapes;
EiemFaceStudio::Config cachedConfig;
uint64_t lastStudioRev = 0;
uint64_t catalogGeneration = 0;
bool lastHidden = false;
bool anyMorphConfigured = false;
bool anyShapeConfigured = false;

std::string ResolveCharacterForCore(void* core, bool* outExcludedNpc = nullptr) {
  if (outExcludedNpc) *outExcludedNpc = false;
  namespace R = FullResourceReload;
  try {
    void* anim = GameFaceAnimation::ReadReference(core, GameFaceAnimation::api.baseAnimator);
    if (!Alive(anim)) anim = GameFaceAnimation::ReadReference(core, GameFaceAnimation::api.faceAnimator);
    if (!Alive(anim)) return {};
    void* go = Call(R::api.componentGo, anim);
    if (!Alive(go)) return {};
    if (RuntimeCharacterScanner::IsExcludedNpc(go, {}, {})) {
      if (outExcludedNpc) *outExcludedNpc = true;
      return {};
    }
    // 1. Direct name check (strict chr_<digits>_<code>, skip NPCs)
    auto ch = EiemGlobalMaterials::ExtractCharacterCode(String(Call(RuntimeShapes::api.name, go)));
    if (!ch.empty()) {
      if (RuntimeCharacterScanner::IsExcludedNpc(go, {}, ch)) {
        if (outExcludedNpc) *outExcludedNpc = true;
        return {};
      }
      return ch;
    }
    // 2. Walk up parents looking for a tracked playable root or character-named ancestor
    void* t = Call(R::api.goTransform, go);
    for (int depth = 0; depth < 8 && Alive(t); ++depth) {
      void* pgo = Call(R::api.componentGo, t);
      if (Alive(pgo)) {
        for (const auto& [k, part] : R::liveParts) {
          if (part.part.Get() && part.root.Get() == pgo) {
            if (RuntimeCharacterScanner::IsNpcPath(part.path)) {
              if (outExcludedNpc) *outExcludedNpc = true;
              return {};
            }
            ch = EiemCharacterMods::Character(R::NormalizeAssetPath(part.path));
            if (!ch.empty()) {
              if (RuntimeCharacterScanner::IsExcludedNpc(pgo, part.path, ch)) {
                if (outExcludedNpc) *outExcludedNpc = true;
                return {};
              }
              return ch;
            }
          }
        }
        for (const auto& [k, model] : R::liveUIModels) {
          if (model.loader.Get() && model.root.Get() == pgo) {
            ch = EiemCharacterMods::Character(R::NormalizeAssetPath(model.path));
            if (!ch.empty()) {
              if (RuntimeCharacterScanner::IsExcludedNpc(pgo, model.path, ch)) {
                if (outExcludedNpc) *outExcludedNpc = true;
                return {};
              }
              return ch;
            }
          }
        }
        ch = EiemGlobalMaterials::ExtractCharacterCode(String(Call(RuntimeShapes::api.name, pgo)));
        if (!ch.empty()) {
          if (RuntimeCharacterScanner::IsExcludedNpc(pgo, {}, ch)) {
            if (outExcludedNpc) *outExcludedNpc = true;
            return {};
          }
          return ch;
        }
      }
      t = Call(R::api.parent, t);
    }
    ch = RuntimeCharacterScanner::ResolveCharacterCodeDeep(go, {}, false);
    if (!ch.empty()) {
      if (RuntimeCharacterScanner::IsExcludedNpc(go, {}, ch)) {
        if (outExcludedNpc) *outExcludedNpc = true;
        return {};
      }
      return ch;
    }
  } catch (...) {}
  return {};
}

void BuildCoreBoneCache(ObservedCore& entry, void* core, void* avatar) {
  entry.bones.clear();
  entry.controlOffsets.clear();
  entry.tongueBones.clear();
  entry.lipUpTransform = {};
  entry.lipDnTransform = {};
  entry.highlightBoneIds.clear();
  entry.compiledStudioRev = ~uint64_t(0);
  entry.compiledOffsets.clear();
  entry.compiledShrinkIds.clear();
  entry.boneCacheBuilt = true;
  const auto& dapi = GameFaceAnimation::directFaceApi;
  if (!dapi.complete || !dapi.basePose || !dapi.mappingBones || !dapi.transforms) return;
  try {
    Call(dapi.complete, core);
    const auto transforms = FullResourceReload::ReferenceArray(GameFaceAnimation::ReadReference(core, dapi.transforms));
    const auto names = FullResourceReload::ReferenceArray(GameFaceAnimation::ReadReference(avatar, GameFaceAnimation::api.controlNames));
    const auto mappings = FullResourceReload::ReferenceArray(GameFaceAnimation::ReadReference(avatar, GameFaceAnimation::api.mappings), names.size());
    const auto neutral = FullResourceReload::ReferenceArray(GameFaceAnimation::ReadReference(avatar, dapi.basePose));

    std::map<int, size_t> baseSlot;
    for (size_t i = 0; i < neutral.size(); ++i) {
      if (neutral[i]) baseSlot.emplace(DirectFacePose::Integer(neutral[i], dapi.boneId), i);
    }

    auto ensureBone = [&](int id, size_t slot) -> bool {
      if (entry.bones.count(id)) return true;
      void* args[] = {&id};
      const int rtIdx = Scalar<int>(dapi.boneIndex, core, args);
      if (rtIdx < 0 || size_t(rtIdx) >= transforms.size()) return false;
      void* t = transforms[size_t(rtIdx)];
      if (!Alive(t)) return false;
      entry.bones.emplace(id, CachedMorphBone{Ref::Make(t, true), DirectFacePose::Offset(neutral[slot]), {}, {}});
      return true;
    };

    for (size_t i = 0; i < names.size(); ++i) {
      if (!names[i] || !mappings[i]) continue;
      const auto ctrlName = String(names[i]);
      if (ctrlName.empty()) continue;
      auto arr = GameFaceAnimation::ReadReference(mappings[i], dapi.mappingBones);
      if (!arr) continue;
      std::vector<std::pair<int, FaceOffset>> list;
      for (auto row : FullResourceReload::ReferenceArray(arr)) {
        if (!row) continue;
        const int id = DirectFacePose::Integer(row, dapi.boneId);
        auto bIt = baseSlot.find(id);
        if (id < 0 || bIt == baseSlot.end()) continue;
        if (DirectFacePose::Integer(neutral[bIt->second], dapi.boneHash) != DirectFacePose::Integer(row, dapi.boneHash)) continue;
        const auto off = DirectFacePose::Offset(row);
        if (std::any_of(off.position.begin(), off.position.end(), [](float v) { return std::abs(v) > 1.f; }) ||
            (off.position == FaceVector{} && off.rotation == FaceVector{} && off.scale == FaceVector{})) continue;
        if (ensureBone(id, bIt->second)) {
          list.emplace_back(id, off);
        }
      }
      if (!list.empty()) entry.controlOffsets.emplace(ctrlName, std::move(list));
    }
    // Discover native TongueMd01..04Joint + lipMupJoint/lipMdnJoint anchors
    std::set<void*> tongueSeen;
    auto checkTongue = [&](auto&& self, void* tr) -> void {
      if (!Alive(tr) || !tongueSeen.insert(tr).second) return;
      auto nm = EiemGlobalMaterials::LowerAscii(String(Call(RuntimeShapes::api.name, tr)));
      if (nm == "lipmupjoint" && !entry.lipUpTransform.Get()) {
        entry.lipUpTransform = Ref::Make(tr, true);
      } else if (nm == "lipmdnjoint" && !entry.lipDnTransform.Get()) {
        entry.lipDnTransform = Ref::Make(tr, true);
      }
      int seg = 0;
      if (nm.find("tonguemd01") != nm.npos || nm == "tongue01" || nm == "tongue_01") seg = 1;
      else if (nm.find("tonguemd02") != nm.npos || nm == "tongue02" || nm == "tongue_02") seg = 2;
      else if (nm.find("tonguemd03") != nm.npos || nm == "tongue03" || nm == "tongue_03") seg = 3;
      else if (nm.find("tonguemd04") != nm.npos || nm == "tongue04" || nm == "tongue_04") seg = 4;
      if (seg > 0) {
        bool isChained = false;
        if (FullResourceReload::api.parent) {
          void* par = Call(FullResourceReload::api.parent, tr);
          if (Alive(par)) {
            auto pnm = EiemGlobalMaterials::LowerAscii(String(Call(RuntimeShapes::api.name, par)));
            if (pnm.find("tongue") != pnm.npos) isChained = true;
          }
        }
        entry.tongueBones.push_back({Ref::Make(tr, true), seg, isChained, {}, {}});
        if (FullResourceReload::api.childCount && FullResourceReload::api.getChild) {
          const int cc = Scalar<int>(FullResourceReload::api.childCount, tr);
          for (int ci = 0; ci < cc && ci < 16; ++ci) {
            int idx = ci;
            void* ca[] = {&idx};
            self(self, Call(FullResourceReload::api.getChild, tr, ca));
          }
        }
      }
    };
    for (void* tr : transforms) checkTongue(checkTongue, tr);
    if ((entry.tongueBones.empty() || !entry.lipUpTransform.Get() || !entry.lipDnTransform.Get()) &&
        !entry.bones.empty() && FullResourceReload::api.parent &&
        FullResourceReload::api.childCount && FullResourceReload::api.getChild) {
      void* sampleT = entry.bones.begin()->second.transform.Get();
      void* faceHead = Alive(sampleT) ? Call(FullResourceReload::api.parent, sampleT) : nullptr;
      if (Alive(faceHead)) {
        const int cc = Scalar<int>(FullResourceReload::api.childCount, faceHead);
        for (int ci = 0; ci < cc && ci < 256; ++ci) {
          int idx = ci;
          void* ca[] = {&idx};
          checkTongue(checkTongue, Call(FullResourceReload::api.getChild, faceHead, ca));
        }
      }
    }
    std::sort(entry.tongueBones.begin(), entry.tongueBones.end(),
              [](const CachedTongueBone& a, const CachedTongueBone& b) { return a.segment < b.segment; });
    std::set<int> hlSeen;
    for (const auto& [cname, blist] : entry.controlOffsets) {
      if (EiemGlobalMaterials::LowerAscii(cname).find("highligh") != std::string::npos) {
        for (const auto& [bid, off] : blist) {
          if (hlSeen.insert(bid).second) entry.highlightBoneIds.push_back(bid);
        }
      }
    }
    if (!entry.bones.empty() || !entry.tongueBones.empty()) RuntimeBones::BindMethods();
  } catch (const std::exception& e) {
    Log("[FACE-STUDIO-GAP] buildCache=%s", e.what());
  }
}

void RestoreCoreBones(ObservedCore& entry, void* core) noexcept {
  if (!entry.appliedLastFrame) return;
  entry.appliedLastFrame = false;
  try {
    if (Alive(core) && GameFaceAnimation::directFaceApi.complete &&
        Scalar<unsigned char>(GameFaceAnimation::api.ready, core)) {
      Call(GameFaceAnimation::directFaceApi.complete, core);
    }
    for (auto& [id, bone] : entry.bones) {
      if (!bone.before || !bone.applied) continue;
      void* t = bone.transform.Get();
      if (Alive(t)) {
        RuntimeBones::Write(t, *bone.before);
      }
      bone.before.reset();
      bone.applied.reset();
    }
    for (auto& tb : entry.tongueBones) {
      if (!tb.before || !tb.applied) continue;
      void* t = tb.transform.Get();
      if (Alive(t)) RuntimeBones::Write(t, *tb.before);
      tb.before.reset();
      tb.applied.reset();
    }
  } catch (...) {}
}

const EiemFaceStudio::Profile* ResolveProfileFor(const std::string& character) {
  if (!cachedConfig.masterEnabled) return nullptr;
  if (!character.empty()) {
    auto it = cachedConfig.perChar.find(character);
    if (it != cachedConfig.perChar.end() && it->second.HasAnyActive()) return &it->second;
  }
  if (cachedConfig.global.HasAnyActive()) return &cachedConfig.global;
  return nullptr;
}

void SyncConfigIfNeeded() {
  const bool hidden = !active.load(std::memory_order_relaxed) ||
                      RuntimeControls::panel.modsHidden.load() ||
                      RuntimeControls::panel.stopping.load();
  const uint64_t rev = RuntimeControls::panel.faceStudio.revision.load(std::memory_order_acquire);
  if (rev == lastStudioRev && hidden == lastHidden) return;
  lastStudioRev = rev;
  lastHidden = hidden;
  cachedConfig = RuntimeControls::panel.faceStudio.ReadConfig();
  anyMorphConfigured = false;
  anyShapeConfigured = false;
  if (!hidden && cachedConfig.masterEnabled) {
    auto inspect = [&](const EiemFaceStudio::Profile& p) {
      if (!p.enabled) return;
      if (p.eyeHighlightOverride && !EiemGlobalMaterials::Nearly(p.eyeHighlightEnable, 1.f)) anyMorphConfigured = true;
      if (p.eyeRollAmount > 1e-3f || p.mouthOpenAmount > 1e-3f || p.tongueOutAmount > 1e-3f) anyMorphConfigured = true;
      for (const auto& [k, v] : p.morphWeights) if (std::fabs(v) > 1e-4f) { anyMorphConfigured = true; break; }
      for (const auto& [k, v] : p.blendShapes) if (std::fabs(v) > 1e-3f) { anyShapeConfigured = true; break; }
    };
    inspect(cachedConfig.global);
    for (const auto& [cid, p] : cachedConfig.perChar) inspect(p);
  }
}

// Invoked from RuntimeGameBones::FaceUpdated right AFTER originalFace(core, delta, info)
void OnFaceUpdated(void* core) noexcept {
  if (!core || !GameFaceAnimation::api.ready || !RuntimeGameBones::OnMainThread()) return;
  try {
    if (!Scalar<unsigned char>(GameFaceAnimation::api.ready, core)) return;
    void* avatar = GameFaceAnimation::ReadReference(core, GameFaceAnimation::api.avatar);
    if (!Alive(avatar)) return;

    auto [it, inserted] = cores.try_emplace(core);
    auto& entry = it->second;
    if (inserted || entry.core.Get() != core || entry.avatar.Get() != avatar) {
      entry = ObservedCore{};
      entry.core = Ref::Make(core, true);
      entry.avatar = Ref::Make(avatar, true);
      entry.character = ResolveCharacterForCore(core, &entry.isNpcExcluded);
      entry.resolveAttempts = 1;
      entry.nextResolveRetryTick = GetTickCount64() + 2000;
      if (entry.isNpcExcluded) return;
      // Read control names once for scanner & presets
      auto namesObj = GameFaceAnimation::ReadReference(avatar, GameFaceAnimation::api.controlNames);
      if (namesObj) {
        for (auto s : FullResourceReload::ReferenceArray(namesObj)) {
          if (s) {
            auto str = String(s);
            if (!str.empty()) entry.controlNames.push_back(std::move(str));
          }
        }
      }
    } else if (entry.isNpcExcluded) {
      if (entry.appliedLastFrame) RestoreCoreBones(entry, core);
      return;
    } else if (entry.character.empty() && entry.resolveAttempts < 3) {
      const ULONGLONG nowTick = GetTickCount64();
      if (nowTick >= entry.nextResolveRetryTick) {
        ++entry.resolveAttempts;
        entry.nextResolveRetryTick = nowTick + 2000;
        entry.character = ResolveCharacterForCore(core, &entry.isNpcExcluded);
        if (entry.isNpcExcluded) {
          if (entry.appliedLastFrame) RestoreCoreBones(entry, core);
          return;
        }
      }
    }

    SyncConfigIfNeeded();
    if (!anyMorphConfigured || lastHidden) {
      if (entry.appliedLastFrame) RestoreCoreBones(entry, core);
      return;
    }

    const auto* prof = ResolveProfileFor(entry.character);
    const bool wantHighlightBones = prof && prof->enabled && prof->eyeHighlightOverride &&
                                    !EiemGlobalMaterials::Nearly(prof->eyeHighlightEnable, 1.f);
    const bool wantQuickExpr = prof && prof->enabled &&
                               (prof->eyeRollAmount > 1e-3f || prof->mouthOpenAmount > 1e-3f || prof->tongueOutAmount > 1e-3f);
    if (!prof || !prof->enabled || (prof->morphWeights.empty() && !wantHighlightBones && !wantQuickExpr)) {
      if (entry.appliedLastFrame) RestoreCoreBones(entry, core);
      return;
    }

    if (!entry.boneCacheBuilt) BuildCoreBoneCache(entry, core, avatar);
    if (entry.bones.empty() || entry.controlOffsets.empty()) return;

    // Rebuild blended bone offsets ONLY when Face Studio config or character changes (zero per-frame heap allocs!)
    bool recompiled = false;
    if (entry.compiledStudioRev != lastStudioRev || entry.compiledCharacter != entry.character) {
      recompiled = true;
      entry.compiledStudioRev = lastStudioRev;
      entry.compiledCharacter = entry.character;
      entry.compiledOffsets.clear();
      entry.compiledShrinkIds.clear();
      entry.compiledHlShrinkScale = (prof->eyeHighlightEnable <= 0.05f) ? 0.f : std::clamp(prof->eyeHighlightEnable, 0.f, 1.f);
      std::map<int, FaceOffset> blendedByBone;
      auto accumulateCtrl = [&](const std::string& ctrlName, float weight) {
        if (std::fabs(weight) <= 1e-4f) return;
        auto cit = entry.controlOffsets.find(ctrlName);
        if (cit == entry.controlOffsets.end()) return;
        for (const auto& [boneId, off] : cit->second) {
          auto& b = blendedByBone[boneId];
          for (size_t a = 0; a < 3; ++a) {
            b.position[a] += off.position[a] * weight;
            b.rotation[a] += off.rotation[a] * weight;
            b.scale[a] += off.scale[a] * weight;
          }
        }
      };
      for (const auto& [ctrlName, weight] : prof->morphWeights) {
        accumulateCtrl(ctrlName, weight);
      }
      if (wantHighlightBones) {
        if (prof->eyeHighlightEnable < 1.f) {
          const bool userManual = prof->morphWeights.count("eye_highlighscale_d_L_ctrl") ||
                                  prof->morphWeights.count("eye_highlighscale_d_R_ctrl");
          if (!userManual) {
            for (int bid : entry.highlightBoneIds) {
              entry.compiledShrinkIds.push_back(bid);
              blendedByBone[bid];
            }
            std::sort(entry.compiledShrinkIds.begin(), entry.compiledShrinkIds.end());
          }
        } else {
          const float grow = std::clamp((prof->eyeHighlightEnable - 1.f) * 1.4f, 0.f, 2.f);
          if (!prof->morphWeights.count("eye_highlighscale_u_L_ctrl")) accumulateCtrl("eye_highlighscale_u_L_ctrl", grow);
          if (!prof->morphWeights.count("eye_highlighscale_u_R_ctrl")) accumulateCtrl("eye_highlighscale_u_R_ctrl", grow);
        }
      }
      if (prof->eyeRollAmount > 1e-3f) {
        const float r = std::clamp(prof->eyeRollAmount, 0.f, 2.f);
        if (!prof->morphWeights.count("eye_offset_u_L_ctrl")) accumulateCtrl("eye_offset_u_L_ctrl", r * 1.45f);
        if (!prof->morphWeights.count("eye_offset_u_R_ctrl")) accumulateCtrl("eye_offset_u_R_ctrl", r * 1.45f);
        if (!prof->morphWeights.count("eye_offset_r_L_ctrl")) accumulateCtrl("eye_offset_r_L_ctrl", r * 0.28f);
        if (!prof->morphWeights.count("eye_offset_l_R_ctrl")) accumulateCtrl("eye_offset_l_R_ctrl", r * 0.28f);
        if (!prof->morphWeights.count("eye_lowereyelid_a_L_ctrl")) accumulateCtrl("eye_lowereyelid_a_L_ctrl", r * 0.40f);
        if (!prof->morphWeights.count("eye_lowereyelid_a_R_ctrl")) accumulateCtrl("eye_lowereyelid_a_R_ctrl", r * 0.40f);
        if (!prof->morphWeights.count("eye_scale_d_L_ctrl")) accumulateCtrl("eye_scale_d_L_ctrl", r * 0.25f);
        if (!prof->morphWeights.count("eye_scale_d_R_ctrl")) accumulateCtrl("eye_scale_d_R_ctrl", r * 0.25f);
      }
      const float effMouthOpen = std::clamp(std::max(prof->mouthOpenAmount, prof->tongueOutAmount * 0.60f), 0.f, 2.f);
      if (effMouthOpen > 1e-3f) {
        if (!prof->morphWeights.count("mouth_surprised_l_a_ctrl")) accumulateCtrl("mouth_surprised_l_a_ctrl", effMouthOpen * 0.95f);
        if (!prof->morphWeights.count("mouth_a_happy_ctrl")) accumulateCtrl("mouth_a_happy_ctrl", effMouthOpen * 0.55f);
        if (!prof->morphWeights.count("mouth_scale_u_M_ctrl")) accumulateCtrl("mouth_scale_u_M_ctrl", effMouthOpen * 0.40f);
      }
      entry.compiledOffsets.assign(blendedByBone.begin(), blendedByBone.end());
    }
    if (entry.compiledOffsets.empty() && prof->tongueOutAmount <= 1e-3f) {
      if (entry.appliedLastFrame) RestoreCoreBones(entry, core);
      return;
    }

    // Complete Unity's facial JobHandle before touching facial bone Transforms
    if (GameFaceAnimation::directFaceApi.complete) {
      Call(GameFaceAnimation::directFaceApi.complete, core);
    }
    RuntimeBones::BindMethods();

    // Restore stale bones only when the compiled offset set changed.
    if (recompiled) {
      size_t offIdx = 0;
      const size_t offCount = entry.compiledOffsets.size();
      for (auto& [boneId, bone] : entry.bones) {
        while (offIdx < offCount && entry.compiledOffsets[offIdx].first < boneId) ++offIdx;
        if (offIdx < offCount && entry.compiledOffsets[offIdx].first == boneId) continue;
        if (bone.before && bone.applied) {
          void* t = bone.transform.Get();
          if (Alive(t)) RuntimeBones::Write(t, *bone.before);
          bone.before.reset();
          bone.applied.reset();
        }
      }
    }

    // Write only active morphed bones (O(compiledOffsets), not all facial bones).
    for (const auto& [boneId, offset] : entry.compiledOffsets) {
      auto bit = entry.bones.find(boneId);
      if (bit == entry.bones.end()) continue;
      auto& bone = bit->second;
      void* t = bone.transform.Get();
      if (!Alive(t)) continue;
      if (!bone.before) bone.before = DirectFacePose::Current(t);
      auto target = GameFaceAnimation::ComposeFaceBone(bone.rest, offset);
      if (!entry.compiledShrinkIds.empty() &&
          std::binary_search(entry.compiledShrinkIds.begin(), entry.compiledShrinkIds.end(), boneId)) {
        target[7] = bone.rest.scale[0] * entry.compiledHlShrinkScale;
        target[8] = bone.rest.scale[1] * entry.compiledHlShrinkScale;
        target[9] = bone.rest.scale[2] * entry.compiledHlShrinkScale;
      }
      bone.applied = target;
      RuntimeBones::Write(t, target);
    }
    // Drive native TongueMd01..04Joint via Lip-Anchored + Inverse-Quaternion Universal Projection:
    // Works identically for flat siblings (pelica/aglina) and chained rigs with any bind-pose rotation (liino/zhuangfy).
    const float tOut = std::clamp(prof->tongueOutAmount, 0.f, 2.f);
    if (tOut > 1e-3f && !entry.tongueBones.empty()) {
      auto qNorm = [](std::array<float, 4> q) -> std::array<float, 4> {
        const float len = std::sqrt(q[0]*q[0] + q[1]*q[1] + q[2]*q[2] + q[3]*q[3]);
        if (len < 1e-6f) return {0.f, 0.f, 0.f, 1.f};
        return {q[0]/len, q[1]/len, q[2]/len, q[3]/len};
      };
      auto qConj = [](const std::array<float, 4>& q) -> std::array<float, 4> {
        return {-q[0], -q[1], -q[2], q[3]};
      };
      auto qMul = [](const std::array<float, 4>& a, const std::array<float, 4>& b) -> std::array<float, 4> {
        return {
          a[3]*b[0] + a[0]*b[3] + a[1]*b[2] - a[2]*b[1],
          a[3]*b[1] - a[0]*b[2] + a[1]*b[3] + a[2]*b[0],
          a[3]*b[2] + a[0]*b[1] - a[1]*b[0] + a[2]*b[3],
          a[3]*b[3] - a[0]*b[0] - a[1]*b[1] - a[2]*b[2]
        };
      };
      auto qRot = [](const std::array<float, 4>& q, const std::array<float, 3>& v) -> std::array<float, 3> {
        const float tx = 2.f * (q[1]*v[2] - q[2]*v[1]);
        const float ty = 2.f * (q[2]*v[0] - q[0]*v[2]);
        const float tz = 2.f * (q[0]*v[1] - q[1]*v[0]);
        return {
          v[0] + q[3]*tx + (q[1]*tz - q[2]*ty),
          v[1] + q[3]*ty + (q[2]*tx - q[0]*tz),
          v[2] + q[3]*tz + (q[0]*ty - q[1]*tx)
        };
      };

      const size_t nSeg = entry.tongueBones.size();
      std::vector<std::array<float, 3>> restHeadPos(nSeg, {0.f, 0.f, 0.f});
      std::array<float, 3> curPos = {0.f, 0.f, 0.f};
      std::array<float, 4> curRot = {0.f, 0.f, 0.f, 1.f};
      std::array<float, 3> curScale = {1.f, 1.f, 1.f};
      for (size_t i = 0; i < nSeg; ++i) {
        auto& tb = entry.tongueBones[i];
        void* t = tb.transform.Get();
        if (!Alive(t)) continue;
        if (!tb.before) tb.before = DirectFacePose::Current(t);
        const auto& b = *tb.before;
        const std::array<float, 3> lp = {b[0], b[1], b[2]};
        const auto lr = qNorm({b[3], b[4], b[5], b[6]});
        if (!tb.chained || i == 0) {
          curPos = lp;
          curRot = lr;
        } else {
          const std::array<float, 3> scaled = {lp[0]*curScale[0], lp[1]*curScale[1], lp[2]*curScale[2]};
          const auto off = qRot(curRot, scaled);
          curPos = {curPos[0] + off[0], curPos[1] + off[1], curPos[2] + off[2]};
          curRot = qNorm(qMul(curRot, lr));
        }
        curScale = {b[7], b[8], b[9]};
        restHeadPos[i] = curPos;
      }

      // Compute live mouth opening center & lip plane in head space (after mouth-open morphs)
      float mouthX = restHeadPos[0][0] - 0.002f;
      float mouthY = restHeadPos[0][1] + 0.022f;
      float mouthZ = restHeadPos[0][2];
      float downSign = 1.f;
      void* lu = entry.lipUpTransform.Get();
      void* ld = entry.lipDnTransform.Get();
      if (Alive(lu) && Alive(ld)) {
        const auto pup = DirectFacePose::Current(lu);
        const auto pdn = DirectFacePose::Current(ld);
        downSign = (pdn[0] >= pup[0]) ? 1.f : -1.f;
        mouthX = 0.45f * pup[0] + 0.55f * pdn[0];
        mouthY = 0.50f * pup[1] + 0.50f * pdn[1];
        mouthZ = 0.50f * pup[2] + 0.50f * pdn[2];
      }

      const float blend = std::clamp(tOut, 0.f, 1.f);
      const float baseY = mouthY - 0.014f + 0.003f * tOut;
      const float tipY = mouthY + 0.004f + 0.007f * tOut;
      const float maxDrop = 0.0045f * tOut;

      std::array<float, 3> prevHeadPos = {0.f, 0.f, 0.f};
      std::array<float, 4> prevHeadRot = {0.f, 0.f, 0.f, 1.f};
      std::array<float, 3> prevScale = {1.f, 1.f, 1.f};
      for (size_t i = 0; i < nSeg; ++i) {
        auto& tb = entry.tongueBones[i];
        void* t = tb.transform.Get();
        if (!Alive(t) || !tb.before) continue;
        const float u = (nSeg <= 1) ? 1.f : (float(i) / float(nSeg - 1));
        const float ty = (1.f - u) * baseY + u * tipY;
        float tx = mouthX;
        if (ty > mouthY) {
          const float outFrac = std::clamp((ty - mouthY) / std::max(0.005f, tipY - mouthY), 0.f, 1.f);
          tx = mouthX + downSign * (maxDrop * outFrac * outFrac);
        }
        const std::array<float, 3> desiredHead = {
          restHeadPos[i][0] + (tx - restHeadPos[i][0]) * blend,
          restHeadPos[i][1] + (ty - restHeadPos[i][1]) * blend,
          restHeadPos[i][2] + (mouthZ - restHeadPos[i][2]) * blend
        };

        auto target = *tb.before;
        const auto lr = qNorm({target[3], target[4], target[5], target[6]});
        if (!tb.chained || i == 0) {
          target[0] = desiredHead[0];
          target[1] = desiredHead[1];
          target[2] = desiredHead[2];
          prevHeadPos = desiredHead;
          prevHeadRot = lr;
        } else {
          const std::array<float, 3> deltaHead = {
            desiredHead[0] - prevHeadPos[0],
            desiredHead[1] - prevHeadPos[1],
            desiredHead[2] - prevHeadPos[2]
          };
          const auto localDelta = qRot(qConj(prevHeadRot), deltaHead);
          const float sx = std::fabs(prevScale[0]) > 0.01f ? prevScale[0] : 1.f;
          const float sy = std::fabs(prevScale[1]) > 0.01f ? prevScale[1] : 1.f;
          const float sz = std::fabs(prevScale[2]) > 0.01f ? prevScale[2] : 1.f;
          target[0] = localDelta[0] / sx;
          target[1] = localDelta[1] / sy;
          target[2] = localDelta[2] / sz;
          prevHeadPos = desiredHead;
          prevHeadRot = qNorm(qMul(prevHeadRot, lr));
        }
        // Subtle tip taper on leaf segment only so parent scale never distorts children
        if (i + 1 == nSeg) {
          target[9] *= std::max(0.75f, 1.f - 0.10f * tOut);
        }
        prevScale = {target[7], target[8], target[9]};
        tb.applied = target;
        RuntimeBones::Write(t, target);
      }
    } else {
      for (auto& tb : entry.tongueBones) {
        if (!tb.before || !tb.applied) continue;
        void* t = tb.transform.Get();
        if (Alive(t)) RuntimeBones::Write(t, *tb.before);
        tb.before.reset();
        tb.applied.reset();
      }
    }
    entry.appliedLastFrame = true;
  } catch (const std::exception& e) {
    static unsigned failures = 0;
    if (failures++ < 5) Log("[FACE-STUDIO-GAP] core=%p reason=%s", core, e.what());
  }
}

void RestoreAllShapes() noexcept {
  for (auto& [rPtr, saved] : trackedShapes) {
    void* r = saved.renderer.Get();
    void* m = saved.mesh.Get();
    if (r == rPtr && Alive(r) && Alive(m) && RuntimeShapes::SourceMesh(r) == m) {
      for (const auto& [idx, st] : saved.channels) {
        try {
          int index = idx;
          float before = std::get<0>(st);
          float applied = std::get<1>(st);
          void* ra[] = {&index};
          if (std::fabs(Scalar<float>(RuntimeShapes::api.getWeight, r, ra) - applied) < 1e-3f) {
            void* wa[] = {&index, &before};
            Call(RuntimeShapes::api.setWeight, r, wa);
          }
        } catch (...) {}
      }
    }
  }
  trackedShapes.clear();
}

void ScanLiveFaces(bool manual = true) noexcept {
  namespace R = FullResourceReload;
  try {
    auto catalog = std::make_shared<EiemFaceStudio::FaceCatalog>();
    catalog->generation = ++catalogGeneration;
    std::map<std::string, EiemFaceStudio::CharacterFaceInfo> byChar;

    // 1. Collect from observed SkeletalMorphCores (skip NPCs)
    RuntimeCharacterScanner::RefreshNpcBlacklist();
    for (auto it = cores.begin(); it != cores.end();) {
      if (!Alive(it->second.core.Get())) { it = cores.erase(it); continue; }
      auto& entry = it->second;
      if (entry.character.empty()) entry.character = ResolveCharacterForCore(it->first);
      if (!entry.character.empty() && !RuntimeCharacterScanner::IsExcludedNpc(nullptr, {}, entry.character)) {
        auto& info = byChar[entry.character];
        info.character = entry.character;
        info.hasSkeletalMorph = true;
        if (info.morphControls.empty()) info.morphControls = entry.controlNames;
      }
      ++it;
    }

    // 2. Collect BlendShapes & EmotionShader flags from all live playable character renderers
    RuntimeCharacterScanner::ScanSceneAnimators(false);
    struct OwnerMeta { Ref root; std::string character; };
    std::unordered_map<void*, OwnerMeta> live;
    const auto add = [&](const Ref& ref, const std::string& path) {
      auto root = ref.Get();
      if (!RuntimeCharacterScanner::IsRootActive(root) || RuntimeCharacterScanner::IsNpcPath(path)) return;
      std::string ch = RuntimeCharacterScanner::ResolveCharacterCodeDeep(root, path, false);
      if (!ch.empty() && !RuntimeCharacterScanner::IsExcludedNpc(root, path, ch))
        live.try_emplace(root, OwnerMeta{ref, std::move(ch)});
    };
    for (const auto& [k, part] : R::liveParts) if (part.part.Get()) add(part.root, part.path);
    for (const auto& [k, model] : R::liveUIModels) if (model.loader.Get()) add(model.root, model.path);
    for (const auto& [k, clone] : R::liveControlledClones) add(clone.root, clone.path);
    for (const auto& [k, clone] : R::liveMaterialClones) add(clone.root, clone.path);
    for (const auto& [k, perf] : RuntimeGlobalCloth::performance) add(perf.root, perf.path);
    for (const auto& [k, so] : RuntimeCharacterScanner::sceneOwners) {
      if (RuntimeCharacterScanner::IsRootActive(so.root.Get()) && !so.character.empty() &&
          !RuntimeCharacterScanner::IsExcludedNpc(so.root.Get(), {}, so.character))
        live.try_emplace(so.root.Get(), OwnerMeta{so.root, so.character});
    }

    for (const auto& [rootPtr, meta] : live) {
      auto& info = byChar[meta.character];
      info.character = meta.character;
      info.hasEmotionShader = true; // HGRP/CharacterNPR_Skin has _UseEmotionMap on Endfield characters
      std::set<std::string> shapeSet(info.blendShapes.begin(), info.blendShapes.end());
      for (const auto& comp : R::Components(rootPtr)) {
        void* rObj = comp.Get();
        if (!Alive(rObj) || RuntimeShapes::RendererKind(rObj) != 137) continue;
        void* mesh = RuntimeShapes::SourceMesh(rObj);
        if (!Alive(mesh)) continue;
        const int count = Scalar<int>(RuntimeShapes::api.shapeCount, mesh);
        for (int i = 0; i < count && i < 256; ++i) {
          int idx = i;
          void* a[] = {&idx};
          auto name = String(Call(RuntimeShapes::api.shapeName, mesh, a));
          if (!name.empty() && shapeSet.insert(name).second) {
            info.blendShapes.push_back(std::move(name));
          }
        }
      }
    }

    for (auto& [cid, info] : byChar) {
      catalog->characters.push_back(std::move(info));
    }
    std::stable_sort(catalog->characters.begin(), catalog->characters.end(),
      [](const EiemFaceStudio::CharacterFaceInfo& a, const EiemFaceStudio::CharacterFaceInfo& b) {
        if ((a.morphControls.size() > 0) != (b.morphControls.size() > 0)) return a.morphControls.size() > 0;
        if ((a.blendShapes.size() > 0) != (b.blendShapes.size() > 0)) return a.blendShapes.size() > 0;
        return a.character < b.character;
      });
    for (const auto& c : catalog->characters) {
      catalog->detectedCharacters.push_back(c.character);
    }

    // Dump face controls & blendshapes to plugin/eff_face_dump.txt
    const auto cfgPath = RuntimeControls::panel.faceStudio.configPath;
    if (manual && !cfgPath.empty()) {
      try {
        std::ofstream dump(cfgPath.parent_path() / "eff_face_dump.txt", std::ios::binary | std::ios::trunc);
        if (dump) {
          for (const auto& c : catalog->characters) {
            dump << "=== " << c.character << " morphs=" << c.morphControls.size()
                 << " blendShapes=" << c.blendShapes.size() << " ===\n";
            if (!c.morphControls.empty()) {
              dump << "  [SkeletalMorphCore Controls]\n";
              for (const auto& m : c.morphControls) dump << "    " << m << "\n";
            }
            if (!c.blendShapes.empty()) {
              dump << "  [BlendShapes]\n";
              for (const auto& b : c.blendShapes) dump << "    " << b << "\n";
            }
          }
        }
      } catch (...) {}
    }

    if (manual || settings.DetailedDiagnostics()) {
      Log("[FACE-STUDIO-SCAN] chars=%zu cores=%zu", catalog->characters.size(), cores.size());
    }
    RuntimeControls::panel.faceStudio.PublishCatalog(std::move(catalog));
  } catch (const std::exception& e) {
    Log("[FACE-STUDIO-SCAN-GAP] reason=%s", e.what());
  }
}

void Frame() noexcept {
  if (!RuntimeShapes::enabled || !RuntimeShapes::Main()) return;
  try {
    static ULONGLONG lastAutoScanTick = 0;
    if (RuntimeControls::panel.faceStudio.scanRequested.exchange(false, std::memory_order_acq_rel)) {
      ScanLiveFaces(true);
      lastAutoScanTick = GetTickCount64();
    } else if (RuntimeControls::panel.open.load(std::memory_order_relaxed)) {
      static uint64_t autoScanOwnerRev = ~uint64_t(0);
      static ULONGLONG autoScanAt = 0;
      const uint64_t curRev = RuntimeCharacterScanner::CharOwnerRevision() + RuntimeCharacterScanner::sceneOwnerRevision;
      const ULONGLONG nowTick = GetTickCount64();
      if (autoScanOwnerRev != curRev) {
        autoScanOwnerRev = curRev;
        const ULONGLONG earliest = lastAutoScanTick ? (lastAutoScanTick + 4000) : 0;
        autoScanAt = std::max(nowTick + 1100, earliest);
      }
      if (autoScanAt && nowTick >= autoScanAt) { autoScanAt = 0; lastAutoScanTick = nowTick; ScanLiveFaces(false); }
    }
    SyncConfigIfNeeded();

    // Prune dead cores periodically
    for (auto it = cores.begin(); it != cores.end();) {
      if (!Alive(it->second.core.Get())) it = cores.erase(it);
      else ++it;
    }

    if (!anyShapeConfigured || lastHidden) {
      if (!trackedShapes.empty()) RestoreAllShapes();
      return;
    }

    namespace R = FullResourceReload;
    for (auto& [rPtr, saved] : trackedShapes) {
      for (auto& [idx, st] : saved.channels) std::get<2>(st) = false;
    }

    struct CachedFaceMesh {
      Ref renderer;
      Ref mesh;
      std::vector<std::pair<int, std::string>> channels;
    };
    struct CachedFaceRoot {
      Ref root;
      std::string character;
      bool isUiModel = false;
      std::vector<CachedFaceMesh> meshes;
    };
    static std::vector<CachedFaceRoot> cachedFaceRoots;
    static uint64_t cachedFaceRev = ~uint64_t(0);
    static uint64_t cachedFaceCfgRev = ~uint64_t(0);
    static ULONGLONG nextFaceCacheRefresh = 0;

    const uint64_t curFaceRev = RuntimeCharacterScanner::CharOwnerRevision() + R::materialCloneRevision + RuntimeCharacterScanner::sceneOwnerRevision;
    const uint64_t curFaceCfgRev = RuntimeControls::panel.faceStudio.revision.load(std::memory_order_acquire);
    const ULONGLONG nowFaceTick = GetTickCount64();
    if (cachedFaceRev != curFaceRev || cachedFaceCfgRev != curFaceCfgRev || nowFaceTick >= nextFaceCacheRefresh) {
      cachedFaceRev = curFaceRev;
      cachedFaceCfgRev = curFaceCfgRev;
      nextFaceCacheRefresh = nowFaceTick + 10000;
      cachedFaceRoots.clear();
      std::unordered_set<void*> seenRoots;
      auto collectRoot = [&](void* root, const std::string& path, bool isUi) {
        if (!Alive(root) || !seenRoots.insert(root).second) return;
        std::string ch = !path.empty() ? EiemCharacterMods::Character(R::NormalizeAssetPath(path)) : std::string();
        if (ch.empty()) {
          try { ch = EiemGlobalMaterials::ExtractCharacterCode(String(Call(RuntimeShapes::api.name, root))); } catch (...) {}
        }
        const auto* prof = ResolveProfileFor(ch);
        if (!prof || !prof->enabled || prof->blendShapes.empty()) return;
        CachedFaceRoot cfr{Ref::Make(root, true), std::move(ch), isUi, {}};
        for (const auto& comp : R::Components(root)) {
          void* rObj = comp.Get();
          if (!Alive(rObj) || RuntimeShapes::RendererKind(rObj) != 137) continue;
          void* mesh = RuntimeShapes::SourceMesh(rObj);
          if (!Alive(mesh)) continue;
          const int count = Scalar<int>(RuntimeShapes::api.shapeCount, mesh);
          if (count <= 0) continue;
          CachedFaceMesh cfm{Ref::Make(rObj, true), Ref::Make(mesh, true), {}};
          for (int i = 0; i < count && i < 256; ++i) {
            int idx = i;
            void* na[] = {&idx};
            auto name = String(Call(RuntimeShapes::api.shapeName, mesh, na));
            auto wit = prof->blendShapes.find(name);
            if (wit != prof->blendShapes.end() && std::fabs(wit->second) > 1e-3f) {
              cfm.channels.emplace_back(idx, std::move(name));
            }
          }
          if (!cfm.channels.empty()) cfr.meshes.push_back(std::move(cfm));
        }
        if (!cfr.meshes.empty()) cachedFaceRoots.push_back(std::move(cfr));
      };
      for (const auto& [k, part] : R::liveParts) if (part.part.Get() && !RuntimeCharacterScanner::IsNpcPath(part.path)) collectRoot(part.root.Get(), part.path, false);
      for (const auto& [k, model] : R::liveUIModels) if (model.loader.Get()) collectRoot(model.root.Get(), model.path, true);
      for (const auto& [k, clone] : R::liveControlledClones) if (!RuntimeCharacterScanner::IsNpcPath(clone.path)) collectRoot(clone.root.Get(), clone.path, false);
      for (const auto& [k, clone] : R::liveMaterialClones) if (!RuntimeCharacterScanner::IsNpcPath(clone.path)) collectRoot(clone.root.Get(), clone.path, false);
      for (const auto& [k, so] : RuntimeCharacterScanner::sceneOwners) collectRoot(so.root.Get(), {}, false);
    }

    for (const auto& cfr : cachedFaceRoots) {
      void* root = cfr.root.Get();
      if (!Alive(root)) continue;
      if (!cfr.isUiModel && !RuntimeCharacterScanner::IsRootActive(root)) continue;
      const auto* prof = ResolveProfileFor(cfr.character);
      if (!prof || !prof->enabled || prof->blendShapes.empty()) continue;
      for (const auto& cfm : cfr.meshes) {
        void* rObj = cfm.renderer.Get();
        void* mesh = cfm.mesh.Get();
        if (!Alive(rObj) || !Alive(mesh)) continue;
        for (const auto& [idx, name] : cfm.channels) {
          auto wit = prof->blendShapes.find(name);
          if (wit == prof->blendShapes.end() || std::fabs(wit->second) <= 1e-3f) continue;
          auto& entry = trackedShapes.try_emplace(rObj, SavedBlendShape{Ref::Make(rObj, true), Ref::Make(mesh, true), {}}).first->second;
          if (entry.renderer.Get() != rObj || entry.mesh.Get() != mesh) {
            entry = SavedBlendShape{Ref::Make(rObj, true), Ref::Make(mesh, true), {}};
          }
          int iIdx = idx;
          void* na[] = {&iIdx};
          const float cur = Scalar<float>(RuntimeShapes::api.getWeight, rObj, na);
          auto cit = entry.channels.find(idx);
          if (cit == entry.channels.end()) {
            cit = entry.channels.emplace(idx, std::make_tuple(cur, wit->second, true)).first;
          } else {
            if (std::fabs(cur - std::get<1>(cit->second)) > 1e-2f) std::get<0>(cit->second) = cur;
            std::get<1>(cit->second) = wit->second;
            std::get<2>(cit->second) = true;
          }
          float target = std::clamp(wit->second, 0.f, 150.f);
          if (std::fabs(cur - target) > 1e-3f) {
            void* wa[] = {&iIdx, &target};
            Call(RuntimeShapes::api.setWeight, rObj, wa);
          }
        }
      }
    }
    // Restore deactivated BlendShape channels
    for (auto it = trackedShapes.begin(); it != trackedShapes.end();) {
      void* r = it->second.renderer.Get();
      void* m = it->second.mesh.Get();
      if (r != it->first || !Alive(r) || !Alive(m) || RuntimeShapes::SourceMesh(r) != m) {
        it = trackedShapes.erase(it);
        continue;
      }
      for (auto cit = it->second.channels.begin(); cit != it->second.channels.end();) {
        if (!std::get<2>(cit->second)) {
          try {
            int idx = cit->first;
            float before = std::get<0>(cit->second);
            float applied = std::get<1>(cit->second);
            void* ra[] = {&idx};
            if (std::fabs(Scalar<float>(RuntimeShapes::api.getWeight, r, ra) - applied) < 1e-2f) {
              void* wa[] = {&idx, &before};
              Call(RuntimeShapes::api.setWeight, r, wa);
            }
          } catch (...) {}
          cit = it->second.channels.erase(cit);
        } else {
          ++cit;
        }
      }
      if (it->second.channels.empty()) it = trackedShapes.erase(it);
      else ++it;
    }
  } catch (const std::exception& e) {
    static unsigned failures = 0;
    if (failures++ < 5) Log("[FACE-STUDIO-GAP] frame=%s", e.what());
  }
}

} // namespace RuntimeFaceStudio
}  // namespace Entry
