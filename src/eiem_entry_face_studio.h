#pragma once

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
  int segment = 0; // 1 = TongueMd01Joint (base), 2 = TongueMd02Joint (tip)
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
  bool appliedLastFrame = false;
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

std::string ResolveCharacterForCore(void* core) {
  namespace R = FullResourceReload;
  try {
    void* anim = GameFaceAnimation::ReadReference(core, GameFaceAnimation::api.baseAnimator);
    if (!Alive(anim)) anim = GameFaceAnimation::ReadReference(core, GameFaceAnimation::api.faceAnimator);
    if (!Alive(anim)) return {};
    void* go = Call(R::api.componentGo, anim);
    if (!Alive(go)) return {};
    // 1. Direct name check (strict chr_<digits>_<code>, skip NPCs)
    auto ch = EiemGlobalMaterials::ExtractCharacterCode(String(Call(RuntimeShapes::api.name, go)));
    if (!ch.empty() && !RuntimeCharacterScanner::IsExcludedNpc(go, {}, ch)) return ch;
    // 2. Walk up parents looking for a tracked playable root or character-named ancestor
    void* t = Call(R::api.goTransform, go);
    for (int depth = 0; depth < 8 && Alive(t); ++depth) {
      void* pgo = Call(R::api.componentGo, t);
      if (Alive(pgo)) {
        for (const auto& [k, part] : R::liveParts) {
          if (part.part.Get() && part.root.Get() == pgo) {
            if (RuntimeCharacterScanner::IsNpcPath(part.path)) return {};
            ch = EiemCharacterMods::Character(R::NormalizeAssetPath(part.path));
            if (!ch.empty() && !RuntimeCharacterScanner::IsExcludedNpc(pgo, part.path, ch)) return ch;
          }
        }
        for (const auto& [k, model] : R::liveUIModels) {
          if (model.loader.Get() && model.root.Get() == pgo) {
            ch = EiemCharacterMods::Character(R::NormalizeAssetPath(model.path));
            if (!ch.empty() && !RuntimeCharacterScanner::IsExcludedNpc(pgo, model.path, ch)) return ch;
          }
        }
        ch = EiemGlobalMaterials::ExtractCharacterCode(String(Call(RuntimeShapes::api.name, pgo)));
        if (!ch.empty() && !RuntimeCharacterScanner::IsExcludedNpc(pgo, {}, ch)) return ch;
      }
      t = Call(R::api.parent, t);
    }
    ch = RuntimeCharacterScanner::ResolveCharacterCodeDeep(go, {}, false);
    if (!ch.empty() && !RuntimeCharacterScanner::IsExcludedNpc(go, {}, ch)) return ch;
  } catch (...) {}
  return {};
}

void BuildCoreBoneCache(ObservedCore& entry, void* core, void* avatar) {
  entry.bones.clear();
  entry.controlOffsets.clear();
  entry.tongueBones.clear();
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
    // Discover native TongueMd01Joint / TongueMd02Joint under face_Head
    std::set<void*> tongueSeen;
    auto checkTongue = [&](void* tr) {
      if (!Alive(tr) || !tongueSeen.insert(tr).second) return;
      auto nm = EiemGlobalMaterials::LowerAscii(String(Call(RuntimeShapes::api.name, tr)));
      if (nm.find("tonguemd01") != nm.npos || nm == "tongue01" || nm == "tongue_01") {
        entry.tongueBones.push_back({Ref::Make(tr, true), 1, {}, {}});
      } else if (nm.find("tonguemd02") != nm.npos || nm == "tongue02" || nm == "tongue_02") {
        entry.tongueBones.push_back({Ref::Make(tr, true), 2, {}, {}});
      }
    };
    for (void* tr : transforms) checkTongue(tr);
    if (entry.tongueBones.empty() && !entry.bones.empty() && FullResourceReload::api.parent &&
        FullResourceReload::api.childCount && FullResourceReload::api.getChild) {
      void* sampleT = entry.bones.begin()->second.transform.Get();
      void* faceHead = Alive(sampleT) ? Call(FullResourceReload::api.parent, sampleT) : nullptr;
      if (Alive(faceHead)) {
        const int cc = Scalar<int>(FullResourceReload::api.childCount, faceHead);
        for (int ci = 0; ci < cc && ci < 256; ++ci) {
          int idx = ci;
          void* ca[] = {&idx};
          checkTongue(Call(FullResourceReload::api.getChild, faceHead, ca));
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
      entry.character = ResolveCharacterForCore(core);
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
    } else if (entry.character.empty()) {
      entry.character = ResolveCharacterForCore(core);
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

    // Accumulate blended offsets only for bones touched by non-zero active controls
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
    // Drive real 3D eye highlight mesh bones when eyeHighlightOverride is active
    // (unless the user already manually set eye_highlighscale_* in morphWeights!)
    if (wantHighlightBones) {
      if (prof->eyeHighlightEnable < 1.f) {
        const float shrink = std::clamp(1.f - prof->eyeHighlightEnable, 0.f, 1.f);
        if (!prof->morphWeights.count("eye_highlighscale_d_L_ctrl")) accumulateCtrl("eye_highlighscale_d_L_ctrl", shrink);
        if (!prof->morphWeights.count("eye_highlighscale_d_R_ctrl")) accumulateCtrl("eye_highlighscale_d_R_ctrl", shrink);
      } else {
        const float grow = std::clamp((prof->eyeHighlightEnable - 1.f) * 1.4f, 0.f, 2.f);
        if (!prof->morphWeights.count("eye_highlighscale_u_L_ctrl")) accumulateCtrl("eye_highlighscale_u_L_ctrl", grow);
        if (!prof->morphWeights.count("eye_highlighscale_u_R_ctrl")) accumulateCtrl("eye_highlighscale_u_R_ctrl", grow);
      }
    }
    // Drive universal Eye Roll / Mouth Open sliders via SkeletalMorphCore controls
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
    if (blendedByBone.empty() && prof->tongueOutAmount <= 1e-3f) {
      if (entry.appliedLastFrame) RestoreCoreBones(entry, core);
      return;
    }

    // Complete Unity's facial JobHandle before touching facial bone Transforms
    if (GameFaceAnimation::directFaceApi.complete) {
      Call(GameFaceAnimation::directFaceApi.complete, core);
    }
    RuntimeBones::BindMethods();

    // Write active morphed bones AND restore any bone that was touched by a previous preset but not this one!
    for (auto& [boneId, bone] : entry.bones) {
      void* t = bone.transform.Get();
      if (!Alive(t)) continue;
      auto bit = blendedByBone.find(boneId);
      if (bit != blendedByBone.end()) {
        if (!bone.before) bone.before = DirectFacePose::Current(t);
        const auto target = GameFaceAnimation::ComposeFaceBone(bone.rest, bit->second);
        bone.applied = target;
        RuntimeBones::Write(t, target);
      } else if (bone.before && bone.applied) {
        RuntimeBones::Write(t, *bone.before);
        bone.before.reset();
        bone.applied.reset();
      }
    }
    // Drive native TongueMd01Joint / TongueMd02Joint (+X down, +Y forward in face_Head local space)
    const float tOut = std::clamp(prof->tongueOutAmount, 0.f, 2.f);
    for (auto& tb : entry.tongueBones) {
      void* t = tb.transform.Get();
      if (!Alive(t)) continue;
      if (tOut > 1e-3f) {
        if (!tb.before) tb.before = DirectFacePose::Current(t);
        auto target = *tb.before;
        if (tb.segment == 1) {
          target[0] -= 0.0010f * tOut; // slightly up to clear lower lip cleanly
          target[1] += 0.0155f * tOut; // forward out of mouth
        } else {
          target[0] += 0.0035f * tOut; // gentle downward rest on lower lip
          target[1] += 0.0235f * tOut; // forward tip extension
          target[7] *= (1.f + 0.04f * tOut);
          target[8] *= (1.f + 0.10f * tOut);
          target[9] *= std::max(0.65f, 1.f - 0.14f * tOut); // taper width for rounder tip
        }
        tb.applied = target;
        RuntimeBones::Write(t, target);
      } else if (tb.before && tb.applied) {
        RuntimeBones::Write(t, *tb.before);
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

void ScanLiveFaces() noexcept {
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
      if (!Alive(root) || RuntimeCharacterScanner::IsNpcPath(path)) return;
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
      if (Alive(so.root.Get()) && !so.character.empty() &&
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
    if (!cfgPath.empty()) {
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

    Log("[FACE-STUDIO-SCAN] chars=%zu cores=%zu", catalog->characters.size(), cores.size());
    RuntimeControls::panel.faceStudio.PublishCatalog(std::move(catalog));
  } catch (const std::exception& e) {
    Log("[FACE-STUDIO-SCAN-GAP] reason=%s", e.what());
  }
}

void Frame() noexcept {
  if (!RuntimeShapes::enabled || !RuntimeShapes::Main()) return;
  try {
    if (RuntimeControls::panel.faceStudio.scanRequested.exchange(false, std::memory_order_acq_rel)) {
      ScanLiveFaces();
    } else if (RuntimeControls::panel.open.load(std::memory_order_relaxed)) {
      static uint64_t autoScanOwnerRev = ~uint64_t(0);
      static ULONGLONG autoScanAt = 0;
      const uint64_t curRev = FullResourceReload::ownerRevision + RuntimeCharacterScanner::sceneOwnerRevision;
      if (autoScanOwnerRev != curRev) { autoScanOwnerRev = curRev; autoScanAt = GetTickCount64() + 500; }
      if (autoScanAt && GetTickCount64() >= autoScanAt) { autoScanAt = 0; ScanLiveFaces(); }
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

    const auto processRoot = [&](void* root, const std::string& path) {
      if (!Alive(root)) return;
      std::string ch = !path.empty() ? EiemCharacterMods::Character(R::NormalizeAssetPath(path)) : std::string();
      if (ch.empty()) {
        try { ch = EiemGlobalMaterials::ExtractCharacterCode(String(Call(RuntimeShapes::api.name, root))); } catch (...) {}
      }
      const auto* prof = ResolveProfileFor(ch);
      if (!prof || !prof->enabled || prof->blendShapes.empty()) return;

      for (const auto& comp : R::Components(root)) {
        void* rObj = comp.Get();
        if (!Alive(rObj) || RuntimeShapes::RendererKind(rObj) != 137) continue;
        void* mesh = RuntimeShapes::SourceMesh(rObj);
        if (!Alive(mesh)) continue;
        const int count = Scalar<int>(RuntimeShapes::api.shapeCount, mesh);
        if (count <= 0) continue;
        for (int i = 0; i < count && i < 256; ++i) {
          int idx = i;
          void* na[] = {&idx};
          auto name = String(Call(RuntimeShapes::api.shapeName, mesh, na));
          auto wit = prof->blendShapes.find(name);
          if (wit == prof->blendShapes.end() || std::fabs(wit->second) <= 1e-3f) continue;

          auto& entry = trackedShapes.try_emplace(rObj, SavedBlendShape{Ref::Make(rObj, true), Ref::Make(mesh, true), {}}).first->second;
          if (entry.renderer.Get() != rObj || entry.mesh.Get() != mesh) {
            entry = SavedBlendShape{Ref::Make(rObj, true), Ref::Make(mesh, true), {}};
          }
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
            void* wa[] = {&idx, &target};
            Call(RuntimeShapes::api.setWeight, rObj, wa);
          }
        }
      }
    };

    for (const auto& [k, part] : R::liveParts) if (part.part.Get() && !RuntimeCharacterScanner::IsNpcPath(part.path)) processRoot(part.root.Get(), part.path);
    for (const auto& [k, model] : R::liveUIModels) if (model.loader.Get()) processRoot(model.root.Get(), model.path);
    for (const auto& [k, clone] : R::liveControlledClones) if (!RuntimeCharacterScanner::IsNpcPath(clone.path)) processRoot(clone.root.Get(), clone.path);
    for (const auto& [k, clone] : R::liveMaterialClones) if (!RuntimeCharacterScanner::IsNpcPath(clone.path)) processRoot(clone.root.Get(), clone.path);
    for (const auto& [k, so] : RuntimeCharacterScanner::sceneOwners) processRoot(so.root.Get(), {});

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
