#pragma once
// EFF-EX module: full-body landmark scanner & automatic accessory alignment (Phase 3).
// Included at the bottom of eiem_entry_accessory_parts.h inside Entry::RuntimeStage (TU8).
//
// Runs strictly on-demand (when the user clicks "Auto Align" in the panel): zero per-frame cost.
// Supports:
//  - Crotch / Pelvis toys (Yangju, Gangzhu, Ziweiqi) via active body-mesh centerline crotch apex
//  - Dual-breast symmetric accessories (nipple piercings / rings / pendants / pasties) via
//    active-SMR + live-BlendShape + bust-bone-weighted nipple apex detection (1:1 size, zero stretch)
//  - Back / Wings via Spine1 narrow-band rear surface depth
//  - Neck / Chokers via narrowest above-neck cylinder slice + reference-anchored delta
//  - Head / Horns via head bone delta
//  - Limbs (thigh / calf / forearm / upperarm rings) via limb segment cross-section centroid
// Automatically falls back to live skeleton-ratio alignment if no readable body mesh is visible.

namespace Entry {
namespace RuntimeStage {

namespace AccessoryAlign {
using V3 = std::array<float, 3>;
using M4 = std::array<float, 16>;

inline V3 Add(const V3& a, const V3& b) noexcept { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
inline V3 Sub(const V3& a, const V3& b) noexcept { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
inline V3 Scale3(const V3& a, float s) noexcept { return {a[0] * s, a[1] * s, a[2] * s}; }
inline float Dot(const V3& a, const V3& b) noexcept { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
inline V3 Cross(const V3& a, const V3& b) noexcept {
  return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
inline float Len(const V3& a) noexcept { return std::sqrt(Dot(a, a)); }
inline V3 Norm(const V3& a, const V3& fallback = {0.f, 1.f, 0.f}) noexcept {
  const float l = Len(a);
  return (std::isfinite(l) && l > 1e-6f) ? Scale3(a, 1.f / l) : fallback;
}
inline bool Finite3(const V3& v) noexcept {
  return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]);
}

// Column-major Unity Matrix4x4 (m[col*4 + row]) point transform.
inline V3 MulPoint(const M4& m, const V3& p) noexcept {
  return {
      m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12],
      m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13],
      m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + m[14],
  };
}
inline V3 MulDir(const M4& m, const V3& d) noexcept {
  return {
      m[0] * d[0] + m[4] * d[1] + m[8] * d[2],
      m[1] * d[0] + m[5] * d[1] + m[9] * d[2],
      m[2] * d[0] + m[6] * d[1] + m[10] * d[2],
  };
}

// General 4x4 Gauss-Jordan inverse (column-major).
inline bool Invert4x4(const M4& src, M4& dst) noexcept {
  double a[4][8]{};
  for (int c = 0; c < 4; ++c)
    for (int r = 0; r < 4; ++r)
      a[r][c] = double(src[c * 4 + r]);
  for (int i = 0; i < 4; ++i) a[i][4 + i] = 1.0;
  for (int col = 0; col < 4; ++col) {
    int piv = col;
    double best = std::fabs(a[col][col]);
    for (int r = col + 1; r < 4; ++r) {
      const double v = std::fabs(a[r][col]);
      if (v > best) { best = v; piv = r; }
    }
    if (!std::isfinite(best) || best < 1e-12) return false;
    if (piv != col)
      for (int k = 0; k < 8; ++k) std::swap(a[col][k], a[piv][k]);
    const double invP = 1.0 / a[col][col];
    for (int k = 0; k < 8; ++k) a[col][k] *= invP;
    for (int r = 0; r < 4; ++r) {
      if (r == col) continue;
      const double f = a[r][col];
      if (f == 0.0) continue;
      for (int k = 0; k < 8; ++k) a[r][k] -= f * a[col][k];
    }
  }
  for (int c = 0; c < 4; ++c)
    for (int r = 0; r < 4; ++r) {
      const float v = float(a[r][4 + c]);
      if (!std::isfinite(v)) return false;
      dst[c * 4 + r] = v;
    }
  return true;
}

inline bool ReadWorldPos(void* tr, V3& out) noexcept {
  if (!Alive(tr)) return false;
  try {
    if (UnityApi::trWorldPosGetIcall) {
      ::Vector3 v{};
      UnityApi::trWorldPosGetIcall(tr, &v);
      out = {v.x, v.y, v.z};
      return Finite3(out);
    }
    if (UnityApi::trWorldPosGet) {
      out = Scalar<V3>(UnityApi::trWorldPosGet, tr);
      return Finite3(out);
    }
    if (api.getPos) {
      out = Scalar<V3>(api.getPos, tr);
      return Finite3(out);
    }
  } catch (...) {}
  return false;
}

inline bool ReadLocalToWorld(void* tr, M4& out) noexcept {
  if (!Alive(tr)) return false;
  try {
    if (UnityApi::trLocalToWorldIcall) {
      ::Matrix4x4 m{};
      UnityApi::trLocalToWorldIcall(tr, &m);
      memcpy(out.data(), m.m, 64);
      return std::isfinite(out[12]) && std::isfinite(out[13]) && std::isfinite(out[14]);
    }
    if (UnityApi::trLocalToWorld) {
      out = Scalar<M4>(UnityApi::trLocalToWorld, tr);
      return std::isfinite(out[12]) && std::isfinite(out[13]) && std::isfinite(out[14]);
    }
  } catch (...) {}
  return false;
}

inline bool ReadWorldToLocal(void* tr, M4& out) noexcept {
  if (!Alive(tr)) return false;
  try {
    if (UnityApi::trWorldToLocalIcall) {
      ::Matrix4x4 m{};
      UnityApi::trWorldToLocalIcall(tr, &m);
      memcpy(out.data(), m.m, 64);
      return std::isfinite(out[12]) && std::isfinite(out[13]) && std::isfinite(out[14]);
    }
    if (UnityApi::trWorldToLocal) {
      out = Scalar<M4>(UnityApi::trWorldToLocal, tr);
      return std::isfinite(out[12]) && std::isfinite(out[13]) && std::isfinite(out[14]);
    }
  } catch (...) {}
  M4 l2w{};
  return ReadLocalToWorld(tr, l2w) && Invert4x4(l2w, out);
}

inline std::string ObjectNameLower(void* obj) noexcept {
  if (!Alive(obj) || !RuntimeShapes::api.name) return {};
  try {
    if (void* nm = Call(RuntimeShapes::api.name, obj)) return AccessoryDetail::LowerAscii(String(nm));
  } catch (...) {}
  return {};
}

inline bool IsLeftBustBone(const std::string& lower) noexcept {
  return lower.find("breast_l") != std::string::npos || lower.find("l_breast") != std::string::npos ||
         lower.find("xiong_l") != std::string::npos || lower.find("l_xiong") != std::string::npos ||
         lower.find("bust_l") != std::string::npos || lower.find("l_bust") != std::string::npos ||
         lower.find("boob_l") != std::string::npos || lower.find("l_boob") != std::string::npos ||
         lower.find("chest_l") != std::string::npos || lower.find("l_chest") != std::string::npos;
}

inline bool IsRightBustBone(const std::string& lower) noexcept {
  return lower.find("breast_r") != std::string::npos || lower.find("r_breast") != std::string::npos ||
         lower.find("xiong_r") != std::string::npos || lower.find("r_xiong") != std::string::npos ||
         lower.find("bust_r") != std::string::npos || lower.find("r_bust") != std::string::npos ||
         lower.find("boob_r") != std::string::npos || lower.find("r_boob") != std::string::npos ||
         lower.find("chest_r") != std::string::npos || lower.find("r_chest") != std::string::npos;
}

inline bool IsArmOrHandBone(const std::string& lower) noexcept {
  return lower.find("upperarm") != std::string::npos || lower.find("forearm") != std::string::npos ||
         lower.find("hand") != std::string::npos || lower.find("finger") != std::string::npos ||
         lower.find("clavicle") != std::string::npos || lower.find("shoulder") != std::string::npos ||
         lower.find("wrist") != std::string::npos;
}

struct BoneWeightRaw {
  float w[4];
  int32_t i[4];
};

// Inspect accessory Mesh once during MountAccessory to detect dual-breast parts, compute exact
// per-side nipple anchor pivots, and synthesize target-frame bindposes immune to custom bust-bone axes.
inline void AnalyzeAccessoryMesh(AccessoryInstance& inst) noexcept {
  inst.bustLSlot = -1;
  inst.bustRSlot = -1;
  inst.pivotL = inst.pivot;
  inst.pivotR = inst.pivot;
  if (!inst.part) return;
  for (size_t i = 0; i < inst.part->bones.size(); ++i) {
    const auto lo = AccessoryDetail::LowerAscii(inst.part->bones[i]);
    if (inst.bustLSlot < 0 && IsLeftBustBone(lo)) inst.bustLSlot = int(i);
    if (inst.bustRSlot < 0 && IsRightBustBone(lo)) inst.bustRSlot = int(i);
  }
  // Only treat as dual-breast symmetric when the primary bones are bust L/R (not wings whose bone[0] is Spine1).
  if (inst.bustLSlot < 0 || inst.bustRSlot < 0) {
    inst.bustLSlot = -1;
    inst.bustRSlot = -1;
    return;
  }
  if (!inst.part->bones.empty()) {
    const auto b0 = AccessoryDetail::LowerAscii(inst.part->bones[0]);
    if (b0.find("spine") != std::string::npos && inst.part->bones.size() >= 4) {
      // Wings often have [Spine1, breast_L, breast_R, tail_M_01, tail_M_02]: NOT a chest piercing!
      inst.bustLSlot = -1;
      inst.bustRSlot = -1;
      return;
    }
  }

  // 1. Read vertex bounding centroids for left/right sides as a sanity reference.
  V3 boxCtrL = inst.pivot, boxCtrR = inst.pivot;
  bool hasBoxL = false, hasBoxR = false;
  void* mesh = inst.mesh.Get();
  if (Alive(mesh) && UnityApi::meshVertices && UnityApi::meshBoneWeights) {
    try {
      auto vObj = Ref::Make(Call(UnityApi::meshVertices, mesh), false);
      auto bwObj = Ref::Make(Call(UnityApi::meshBoneWeights, mesh), false);
      size_t vCount = 0, bwCount = 0;
      if (vObj.Get() && bwObj.Get() && ArrayLength(vObj.Get(), &vCount) &&
          ArrayLength(bwObj.Get(), &bwCount) && vCount > 0 && vCount == bwCount && vCount <= 250000) {
        const auto verts = RuntimeShapes::Array<V3>(vObj.Get(), vCount);
        const auto bws = RuntimeShapes::Array<BoneWeightRaw>(bwObj.Get(), bwCount);
        V3 minL{1e9f, 1e9f, 1e9f}, maxL{-1e9f, -1e9f, -1e9f};
        V3 minR{1e9f, 1e9f, 1e9f}, maxR{-1e9f, -1e9f, -1e9f};
        size_t cntL = 0, cntR = 0;
        for (size_t k = 0; k < vCount; ++k) {
          float wL = 0.f, wR = 0.f;
          for (int s = 0; s < 4; ++s) {
            if (bws[k].i[s] == inst.bustLSlot) wL += bws[k].w[s];
            else if (bws[k].i[s] == inst.bustRSlot) wR += bws[k].w[s];
          }
          if (wL > 0.4f && wL >= wR) {
            for (int c = 0; c < 3; ++c) { minL[c] = (std::min)(minL[c], verts[k][c]); maxL[c] = (std::max)(maxL[c], verts[k][c]); }
            ++cntL;
          } else if (wR > 0.4f && wR > wL) {
            for (int c = 0; c < 3; ++c) { minR[c] = (std::min)(minR[c], verts[k][c]); maxR[c] = (std::max)(maxR[c], verts[k][c]); }
            ++cntR;
          }
        }
        if (cntL > 0) { boxCtrL = {0.5f * (minL[0] + maxL[0]), 0.5f * (minL[1] + maxL[1]), 0.5f * (minL[2] + maxL[2])}; hasBoxL = true; }
        if (cntR > 0) { boxCtrR = {0.5f * (minR[0] + maxR[0]), 0.5f * (minR[1] + maxR[1]), 0.5f * (minR[2] + maxR[2])}; hasBoxR = true; }
      }
    } catch (...) {}
  }

  // 2. Compute exact source nipple anchor from the original bust bindposes before re-synthesis.
  //    Why: hanging pendants (Ruzhui) have their bbox center 2cm BELOW the nipple, asymmetric rings
  //    (C0_Nipple) skew L/R heights by 1cm, and curved pasties (Rutie) sit 1cm behind the apex.
  //    On Yvonne's baseline rig, the true nipple sits at bust + (+0.0228*eL, +0.0678*eF, +0.0346*eU).
  inst.pivotL = boxCtrL;
  inst.pivotR = boxCtrR;
  V3 eL{-1.f, 0.f, 0.f}, eF{0.f, -1.f, 0.f}, eU{0.f, 0.f, 1.f};
  bool haveMeshBasis = false;
  if (size_t(inst.bustLSlot) < inst.basePoses.size() && size_t(inst.bustRSlot) < inst.basePoses.size()) {
    M4 invSrcL{}, invSrcR{};
    if (Invert4x4(inst.basePoses[size_t(inst.bustLSlot)], invSrcL) &&
        Invert4x4(inst.basePoses[size_t(inst.bustRSlot)], invSrcR)) {
      const V3 srcBL{invSrcL[12], invSrcL[13], invSrcL[14]};
      const V3 srcBR{invSrcR[12], invSrcR[13], invSrcR[14]};
      const bool zUpMesh = std::fabs(srcBL[2]) > std::fabs(srcBL[1]);
      eU = zUpMesh ? V3{0.f, 0.f, 1.f} : V3{0.f, 1.f, 0.f};
      V3 eLraw = Sub(srcBL, srcBR);
      eLraw = Sub(eLraw, Scale3(eU, Dot(eLraw, eU)));
      if (Len(eLraw) > 0.02f) {
        eL = Norm(eLraw, {-1.f, 0.f, 0.f});
        eF = Norm(Cross(eU, eL), zUpMesh ? V3{0.f, -1.f, 0.f} : V3{0.f, 0.f, 1.f});
        haveMeshBasis = true;
        const V3 expNipL = Add(srcBL, Add(Scale3(eL, 0.0228f), Add(Scale3(eF, 0.0678f), Scale3(eU, 0.0346f))));
        const V3 expNipR = Add(srcBR, Add(Scale3(eL, -0.0228f), Add(Scale3(eF, 0.0678f), Scale3(eU, 0.0346f))));
        if (!hasBoxL || Len(Sub(boxCtrL, expNipL)) < 0.048f) inst.pivotL = expNipL;
        if (!hasBoxR || Len(Sub(boxCtrR, expNipR)) < 0.048f) inst.pivotR = expNipR;
      }
    }
  }
  if (!haveMeshBasis) {
    const bool zUpMesh = std::fabs(inst.pivotL[2]) > std::fabs(inst.pivotL[1]);
    eU = zUpMesh ? V3{0.f, 0.f, 1.f} : V3{0.f, 1.f, 0.f};
    V3 eLraw = Sub(inst.pivotL, inst.pivotR);
    eLraw = Sub(eLraw, Scale3(eU, Dot(eLraw, eU)));
    eL = Norm(eLraw, {-1.f, 0.f, 0.f});
    eF = Norm(Cross(eU, eL), zUpMesh ? V3{0.f, -1.f, 0.f} : V3{0.f, 0.f, 1.f});
  }
  inst.pivot = Scale3(Add(inst.pivotL, inst.pivotR), 0.5f);

  // 3. Re-synthesize dual-breast bindposes using the target character's own torso frame so differing
  //    custom breast-bone rest orientations (breast_L_01_jnt vs L_breast_01_jnt vs xiong_L_0_skin_jnt)
  //    never flip nipple piercings 180 deg backward inside the ribcage!
  if (size_t(inst.bustLSlot) < inst.boundBones.size() && size_t(inst.bustRSlot) < inst.boundBones.size() &&
      size_t(inst.bustLSlot) < inst.basePoses.size() && size_t(inst.bustRSlot) < inst.basePoses.size()) {
    V3 pL{}, pR{};
    M4 w2lL{}, w2lR{};
    if (ReadWorldPos(inst.boundBones[size_t(inst.bustLSlot)].Get(), pL) &&
        ReadWorldPos(inst.boundBones[size_t(inst.bustRSlot)].Get(), pR) &&
        ReadWorldToLocal(inst.boundBones[size_t(inst.bustLSlot)].Get(), w2lL) &&
        ReadWorldToLocal(inst.boundBones[size_t(inst.bustRSlot)].Get(), w2lR)) {
      const V3 U_W{0.f, 1.f, 0.f};
      V3 lr = Sub(pL, pR);
      lr = Sub(lr, Scale3(U_W, Dot(lr, U_W)));
      const V3 L_W = Norm(lr, {-1.f, 0.f, 0.f});
      const V3 F_W = Norm(Cross(U_W, L_W), {0.f, 0.f, 1.f});

      // Pure rotation R (det=+1): maps eL->L_W, eF->F_W, eU->U_W (column-major 4x4)
      M4 R = AccessoryMath::Identity();
      for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 3; ++col) {
          R[col * 4 + row] = L_W[row] * eL[col] + F_W[row] * eF[col] + U_W[row] * eU[col];
        }
      }
      const V3 initL = Add(pL, Add(Scale3(L_W, 0.0228f), Add(Scale3(F_W, 0.0678f), Scale3(U_W, 0.0346f))));
      const V3 initR = Add(pR, Add(Scale3(L_W, -0.0228f), Add(Scale3(F_W, 0.0678f), Scale3(U_W, 0.0346f))));
      const V3 initMid = Scale3(Add(initL, initR), 0.5f);

      auto buildSynthBp = [&](const M4& w2l, const V3& worldTarget, const V3& meshPivot) -> M4 {
        const M4 tWorld = AccessoryMath::Translate(worldTarget[0], worldTarget[1], worldTarget[2]);
        const M4 tNegPiv = AccessoryMath::Translate(-meshPivot[0], -meshPivot[1], -meshPivot[2]);
        return AccessoryMath::Mul(w2l, AccessoryMath::Mul(tWorld, AccessoryMath::Mul(R, tNegPiv)));
      };
      inst.basePoses[size_t(inst.bustLSlot)] = buildSynthBp(w2lL, initL, inst.pivotL);
      inst.basePoses[size_t(inst.bustRSlot)] = buildSynthBp(w2lR, initR, inst.pivotR);
      // Also align any auxiliary Spine1/Spine2 slot (e.g. Ruzhui's 9.5%-weighted chain verts) into the exact same frame!
      for (size_t bi = 0; bi < inst.basePoses.size() && bi < inst.boundBones.size(); ++bi) {
        if (int(bi) == inst.bustLSlot || int(bi) == inst.bustRSlot) continue;
        M4 w2lAux{};
        if (ReadWorldToLocal(inst.boundBones[bi].Get(), w2lAux)) {
          inst.basePoses[bi] = buildSynthBp(w2lAux, initMid, inst.pivot);
        }
      }
      inst.adjustApplied = false;  // force UpdateAccessory to push the synthesized bindposes immediately
    }
  }
}

struct BodyLandmarks {
  bool hasFrame = false;
  bool hasMesh = false;
  bool isTrueBodyMesh = false;
  std::string bodyMeshName;
  int activeShapesApplied = 0;
  int bustVertsL = 0, bustVertsR = 0;
  V3 origin{};  // Pelvis world pos
  V3 U{0.f, 1.f, 0.f}, L{-1.f, 0.f, 0.f}, F{0.f, 0.f, 1.f};
  V3 pPelvis{}, pSpine1{}, pSpine2{}, pNeck{}, pHead{};
  V3 pBustL{}, pBustR{}, pThighL{}, pThighR{};
  bool hasPelvis = false, hasSpine1 = false, hasSpine2 = false, hasNeck = false, hasHead = false;
  bool hasBustL = false, hasBustR = false, hasThighL = false, hasThighR = false;

  bool hasCrotch = false;
  V3 crotchApex{};
  float crotchU = 0.f;
  bool hasNipples = false;
  V3 nippleL{}, nippleR{};
  V3 nipNormL{}, nipNormR{};
  bool hasBack = false;
  V3 backSpine1{};
  bool hasNeckSurface = false;
  V3 neckCenter{};
  float neckRadius = 0.0261f;

  // Retained world-space body mesh sample (for arbitrary limb cross-section alignment).
  std::vector<V3> bodyWorldVerts;
};

inline bool IsLikelyBodySmr(void* smr, void* mesh, size_t vCount, int& scoreOut, bool& isBodyOut,
                            std::string& meshNameOut) noexcept {
  scoreOut = 0;
  isBodyOut = false;
  meshNameOut.clear();
  if (vCount < 1200 || vCount > 250000) return false;
  const std::string name = ObjectNameLower(mesh);
  meshNameOut = name;
  if (name.find("eff_accessory") != std::string::npos) return false;
  if (name.find("hair") != std::string::npos || name.find("face") != std::string::npos ||
      name.find("eye") != std::string::npos || name.find("brow") != std::string::npos ||
      name.find("lash") != std::string::npos || name.find("wpn") != std::string::npos ||
      name.find("weapon") != std::string::npos || name.find("shadow") != std::string::npos ||
      name.find("wing") != std::string::npos || name.find("halo") != std::string::npos)
    return false;
  std::string goName;
  if (FullResourceReload::api.componentGo) {
    try {
      if (void* rgo = Call(FullResourceReload::api.componentGo, smr)) goName = ObjectNameLower(rgo);
    } catch (...) {}
  }
  if (goName.find("eff_accessory") != std::string::npos) return false;

  int score = int((std::min)(vCount, size_t(60000)) / 100);
  if (name.find("body") != std::string::npos || goName.find("body") != std::string::npos) {
    score += 20000;
    isBodyOut = true;
  } else if (name.find("cloth") != std::string::npos || goName.find("cloth") != std::string::npos) {
    score += 2000;
  }
  scoreOut = score;
  return true;
}

inline float ReadSmrShapeWeight(void* smr, int shapeIndex) noexcept {
  try {
    if (UnityApi::smrGetWeightIcall) return UnityApi::smrGetWeightIcall(smr, shapeIndex);
    if (UnityApi::smrGetWeight) {
      int idx = shapeIndex;
      void* a[] = {&idx};
      return Scalar<float>(UnityApi::smrGetWeight, smr, a);
    }
  } catch (...) {}
  return 0.f;
}

// Apply all currently active SkinnedMeshRenderer BlendShapes directly to CPU vertex/normal arrays
// so breast-size / body-morph sliders ($boobsize, boob_up, boob_down, pregnant, etc.) are reflected
// with sub-millimeter precision before CPU skinning!
inline int ApplyActiveBlendShapes(void* smr, void* mesh, size_t vc,
                                  std::vector<V3>& verts, std::vector<V3>& nrms, bool hasNrm) noexcept {
  if (!UnityApi::meshShapeCount || !UnityApi::meshFrameCount || !UnityApi::meshFrameWeight ||
      !UnityApi::meshFrameVertices || !UnityApi::vec3Class ||
      (!UnityApi::smrGetWeightIcall && !UnityApi::smrGetWeight))
    return 0;
  int applied = 0;
  try {
    const int nShapes = Scalar<int>(UnityApi::meshShapeCount, mesh);
    if (nShapes <= 0 || nShapes > 512) return 0;

    // Collect active shapes first so we skip allocating Vector3[] when all weights are zero.
    std::vector<std::pair<int, float>> active;
    for (int s = 0; s < nShapes; ++s) {
      const float w = ReadSmrShapeWeight(smr, s);
      if (std::isfinite(w) && std::fabs(w) > 0.05f && std::fabs(w) <= 1000.f) {
        active.emplace_back(s, w);
      }
    }
    if (active.empty()) return 0;

    // Allocate reusable managed delta buffers once for the entire shape pass.
    auto dvObj = Ref::Make(il2cpp_array_new(UnityApi::vec3Class, vc), false);
    auto dnObj = Ref::Make(il2cpp_array_new(UnityApi::vec3Class, vc), false);
    auto dtObj = Ref::Make(il2cpp_array_new(UnityApi::vec3Class, vc), false);
    if (!dvObj.Get() || !dnObj.Get() || !dtObj.Get()) return 0;

    auto readFrame = [&](int s, int f, std::vector<V3>& dvOut, std::vector<V3>& dnOut) -> bool {
      void* args[] = {&s, &f, dvObj.Get(), dnObj.Get(), dtObj.Get()};
      Call(UnityApi::meshFrameVertices, mesh, args);
      dvOut = RuntimeShapes::Array<V3>(dvObj.Get(), vc);
      if (hasNrm) dnOut = RuntimeShapes::Array<V3>(dnObj.Get(), vc);
      return dvOut.size() == vc;
    };

    std::vector<V3> dvA, dnA, dvB, dnB;
    for (const auto& [s, w] : active) {
      int sIdx = s;
      void* fcArgs[] = {&sIdx};
      const int fc = Scalar<int>(UnityApi::meshFrameCount, mesh, fcArgs);
      if (fc <= 0 || fc > 16) continue;

      std::vector<float> fWeights(size_t(fc), 100.f);
      for (int f = 0; f < fc; ++f) {
        int fIdx = f;
        void* fwArgs[] = {&sIdx, &fIdx};
        fWeights[size_t(f)] = Scalar<float>(UnityApi::meshFrameWeight, mesh, fwArgs);
      }

      if (fc == 1) {
        const float fw = fWeights[0];
        const float factor = (std::fabs(fw) > 1e-4f) ? (w / fw) : (w * 0.01f);
        if (readFrame(s, 0, dvA, dnA)) {
          for (size_t k = 0; k < vc; ++k) {
            verts[k][0] += dvA[k][0] * factor;
            verts[k][1] += dvA[k][1] * factor;
            verts[k][2] += dvA[k][2] * factor;
            if (hasNrm && dnA.size() == vc) {
              nrms[k][0] += dnA[k][0] * factor;
              nrms[k][1] += dnA[k][1] * factor;
              nrms[k][2] += dnA[k][2] * factor;
            }
          }
          ++applied;
        }
      } else {
        // Multi-frame BlendShape piecewise linear evaluation (Unity standard).
        int hi = 0;
        while (hi < fc && fWeights[size_t(hi)] < w) ++hi;
        if (hi == 0) {
          const float fw = fWeights[0];
          const float factor = (std::fabs(fw) > 1e-4f) ? (w / fw) : (w * 0.01f);
          if (readFrame(s, 0, dvA, dnA)) {
            for (size_t k = 0; k < vc; ++k) {
              for (int c = 0; c < 3; ++c) {
                verts[k][c] += dvA[k][c] * factor;
                if (hasNrm && dnA.size() == vc) nrms[k][c] += dnA[k][c] * factor;
              }
            }
            ++applied;
          }
        } else if (hi >= fc) {
          const float fw = fWeights[size_t(fc - 1)];
          const float factor = (std::fabs(fw) > 1e-4f) ? (w / fw) : (w * 0.01f);
          if (readFrame(s, fc - 1, dvA, dnA)) {
            for (size_t k = 0; k < vc; ++k) {
              for (int c = 0; c < 3; ++c) {
                verts[k][c] += dvA[k][c] * factor;
                if (hasNrm && dnA.size() == vc) nrms[k][c] += dnA[k][c] * factor;
              }
            }
            ++applied;
          }
        } else {
          const int lo = hi - 1;
          const float denom = fWeights[size_t(hi)] - fWeights[size_t(lo)];
          const float t = (std::fabs(denom) > 1e-4f) ? ((w - fWeights[size_t(lo)]) / denom) : 1.f;
          if (readFrame(s, lo, dvA, dnA) && readFrame(s, hi, dvB, dnB)) {
            for (size_t k = 0; k < vc; ++k) {
              for (int c = 0; c < 3; ++c) {
                verts[k][c] += dvA[k][c] * (1.f - t) + dvB[k][c] * t;
                if (hasNrm && dnA.size() == vc && dnB.size() == vc)
                  nrms[k][c] += dnA[k][c] * (1.f - t) + dnB[k][c] * t;
              }
            }
            ++applied;
          }
        }
      }
    }
  } catch (...) {}
  return applied;
}

inline BodyLandmarks ScanTargetBody(const AccessoryInstance& inst, const AccessoryRigBones& rig) noexcept {
  BodyLandmarks lm;
  lm.hasPelvis = ReadWorldPos(rig.pelvis, lm.pPelvis);
  lm.hasSpine1 = ReadWorldPos(rig.spine1, lm.pSpine1);
  lm.hasSpine2 = ReadWorldPos(rig.spine2, lm.pSpine2);
  lm.hasNeck   = ReadWorldPos(rig.neck,   lm.pNeck);
  lm.hasHead   = ReadWorldPos(rig.head,   lm.pHead);
  lm.hasBustL  = ReadWorldPos(rig.bustL,  lm.pBustL);
  lm.hasBustR  = ReadWorldPos(rig.bustR,  lm.pBustR);
  lm.hasThighL = ReadWorldPos(rig.thighL, lm.pThighL);
  lm.hasThighR = ReadWorldPos(rig.thighR, lm.pThighR);

  if (!lm.hasPelvis) return lm;
  lm.origin = lm.pPelvis;
  // 1. Orthonormal torso frame (U=up, L=left, F=forward)
  if (lm.hasNeck) lm.U = Norm(Sub(lm.pNeck, lm.pPelvis), {0.f, 1.f, 0.f});
  else if (lm.hasSpine2) lm.U = Norm(Sub(lm.pSpine2, lm.pPelvis), {0.f, 1.f, 0.f});
  else lm.U = {0.f, 1.f, 0.f};

  V3 leftRaw{-1.f, 0.f, 0.f};
  if (lm.hasThighL && lm.hasThighR) leftRaw = Sub(lm.pThighL, lm.pThighR);
  else if (lm.hasBustL && lm.hasBustR) leftRaw = Sub(lm.pBustL, lm.pBustR);
  leftRaw = Sub(leftRaw, Scale3(lm.U, Dot(leftRaw, lm.U)));
  lm.L = Norm(leftRaw, {-1.f, 0.f, 0.f});
  lm.F = Norm(Cross(lm.U, lm.L), {0.f, 0.f, 1.f});
  if (lm.hasBustL && lm.hasBustR && lm.hasSpine2) {
    const V3 bustMid = Scale3(Add(lm.pBustL, lm.pBustR), 0.5f);
    if (Dot(Sub(bustMid, lm.pSpine2), lm.F) < 0.f) lm.F = Scale3(lm.F, -1.f);
  }
  lm.hasFrame = true;

  // 2. Live-scan ownerRoot for the currently ENABLED & ACTIVE readable body SkinnedMeshRenderer!
  //    (Never scan disabled body variants or hidden original bodies!)
  if (!UnityApi::smrSharedMeshGet || !UnityApi::smrBonesGet || !UnityApi::meshIsReadable ||
      !UnityApi::meshVertices || !UnityApi::meshBoneWeights || !UnityApi::meshBindPoses)
    return lm;

  void* bestSmr = nullptr;
  void* bestMesh = nullptr;
  int bestScore = -1;
  size_t bestVerts = 0;
  bool bestIsBody = false;
  std::string bestName;

  auto considerSmr = [&](void* smr) {
    if (!Alive(smr) || smr == inst.smr.Get()) return;
    if (!RuntimeShapes::ActualEnabled(smr)) return;
    if (FullResourceReload::api.componentGo) {
      void* rgo = Call(FullResourceReload::api.componentGo, smr);
      if (rgo && !RuntimeShapes::ActiveInHierarchy(rgo)) return;
    }
    void* mesh = Call(UnityApi::smrSharedMeshGet, smr);
    if (!Alive(mesh)) return;
    if (Scalar<unsigned char>(UnityApi::meshIsReadable, mesh) == 0) return;
    const int vc = UnityApi::meshVertexCount ? Scalar<int>(UnityApi::meshVertexCount, mesh) : 0;
    int sc = 0;
    bool isBody = false;
    std::string nm;
    if (vc > 0 && IsLikelyBodySmr(smr, mesh, size_t(vc), sc, isBody, nm) && sc > bestScore) {
      bestScore = sc;
      bestSmr = smr;
      bestMesh = mesh;
      bestVerts = size_t(vc);
      bestIsBody = isBody;
      bestName = std::move(nm);
    }
  };

  void* root = inst.ownerRoot.Get();
  if (Alive(root)) {
    try {
      FullResourceReload::ForEachRenderer(root, [&](void* ren) {
        if (RuntimeShapes::RendererKind(ren) != 137) return;
        try { considerSmr(ren); } catch (...) {}
      });
    } catch (...) {}
  }
  if (!bestSmr) {
    for (const auto& s : inst.ownerSkins) {
      try { considerSmr(s.Get()); } catch (...) {}
    }
  }
  if (!bestSmr || !bestMesh || bestVerts == 0) return lm;

  lm.isTrueBodyMesh = bestIsBody;
  lm.bodyMeshName = bestName;

  try {
    auto vObj = Ref::Make(Call(UnityApi::meshVertices, bestMesh), false);
    auto bwObj = Ref::Make(Call(UnityApi::meshBoneWeights, bestMesh), false);
    auto bpObj = Ref::Make(Call(UnityApi::meshBindPoses, bestMesh), false);
    auto bObj = Ref::Make(Call(UnityApi::smrBonesGet, bestSmr), false);
    size_t vc = 0, bwc = 0, bpc = 0, bc = 0;
    if (!vObj.Get() || !bwObj.Get() || !bpObj.Get() || !bObj.Get() ||
        !ArrayLength(vObj.Get(), &vc) || !ArrayLength(bwObj.Get(), &bwc) ||
        !ArrayLength(bpObj.Get(), &bpc) || !ArrayLength(bObj.Get(), &bc) ||
        vc == 0 || vc != bwc || bpc == 0 || bc == 0)
      return lm;

    auto verts = RuntimeShapes::Array<V3>(vObj.Get(), vc);
    const auto bws = RuntimeShapes::Array<BoneWeightRaw>(bwObj.Get(), bwc);
    const auto bps = RuntimeShapes::Array<M4>(bpObj.Get(), bpc);
    const auto bones = RuntimeShapes::Array<void*>(bObj.Get(), bc);
    const size_t nBones = (std::min)(bpc, bc);

    std::vector<V3> nrms;
    bool hasNrm = false;
    if (UnityApi::meshNormals) {
      try {
        auto nObj = Ref::Make(Call(UnityApi::meshNormals, bestMesh), false);
        size_t nc = 0;
        if (nObj.Get() && ArrayLength(nObj.Get(), &nc) && nc == vc) {
          nrms = RuntimeShapes::Array<V3>(nObj.Get(), nc);
          hasNrm = true;
        }
      } catch (...) {}
    }

    // Apply live BlendShape morphs (boobsize / boob_up / boob_down / pregnant / etc.) BEFORE skinning!
    lm.activeShapesApplied = ApplyActiveBlendShapes(bestSmr, bestMesh, vc, verts, nrms, hasNrm);

    std::vector<M4> skin(nBones);
    std::vector<bool> skinValid(nBones, false);
    std::vector<unsigned char> boneRole(nBones, 0);  // 1=bustL, 2=bustR, 4=arm/hand
    for (size_t b = 0; b < nBones; ++b) {
      M4 l2w{};
      if (ReadLocalToWorld(bones[b], l2w)) {
        skin[b] = AccessoryMath::Mul(l2w, bps[b]);
        skinValid[b] = true;
      }
      if (bones[b] && rig.bustL && bones[b] == rig.bustL) {
        boneRole[b] = 1;
      } else if (bones[b] && rig.bustR && bones[b] == rig.bustR) {
        boneRole[b] = 2;
      } else {
        const auto bn = ObjectNameLower(bones[b]);
        if (IsLeftBustBone(bn)) boneRole[b] = 1;
        else if (IsRightBustBone(bn)) boneRole[b] = 2;
        else if (IsArmOrHandBone(bn)) boneRole[b] = 4;
      }
    }

    lm.bodyWorldVerts.reserve(vc);
    std::vector<V3> bodyWorldNorms;
    if (hasNrm) bodyWorldNorms.reserve(vc);
    std::vector<float> wBustL(vc, 0.f), wBustR(vc, 0.f), wArm(vc, 0.f);

    for (size_t k = 0; k < vc; ++k) {
      const auto& bw = bws[k];
      V3 wp{0.f, 0.f, 0.f};
      V3 wn{0.f, 0.f, 0.f};
      float wsum = 0.f;
      for (int s = 0; s < 4; ++s) {
        const float w = bw.w[s];
        const int bi = bw.i[s];
        if (w <= 1e-4f || bi < 0 || size_t(bi) >= nBones) continue;
        const unsigned char role = boneRole[size_t(bi)];
        if (role == 1) wBustL[k] += w;
        else if (role == 2) wBustR[k] += w;
        else if (role == 4) wArm[k] += w;
        if (!skinValid[size_t(bi)]) continue;
        wp = Add(wp, Scale3(MulPoint(skin[size_t(bi)], verts[k]), w));
        if (hasNrm) wn = Add(wn, Scale3(MulDir(skin[size_t(bi)], nrms[k]), w));
        wsum += w;
      }
      if (wsum > 1e-3f) {
        wp = Scale3(wp, 1.f / wsum);
        lm.bodyWorldVerts.push_back(wp);
        if (hasNrm) bodyWorldNorms.push_back(Norm(wn, lm.F));
      } else {
        lm.bodyWorldVerts.push_back(lm.pPelvis);
        if (hasNrm) bodyWorldNorms.push_back(lm.F);
      }
    }
    lm.hasMesh = !lm.bodyWorldVerts.empty();

    auto proj = [&](const V3& p) -> V3 {
      const V3 d = Sub(p, lm.origin);
      return {Dot(d, lm.L), Dot(d, lm.F), Dot(d, lm.U)};  // {left, fwd, up}
    };
    const V3 spine1P = lm.hasSpine1 ? proj(lm.pSpine1) : V3{0.f, 0.f, 0.16f};
    const V3 spine2P = lm.hasSpine2 ? proj(lm.pSpine2) : V3{0.f, 0.f, 0.28f};
    const V3 neckP   = lm.hasNeck   ? proj(lm.pNeck)   : V3{0.f, 0.f, 0.43f};
    const V3 bustLP  = lm.hasBustL  ? proj(lm.pBustL)  : V3{+0.045f, 0.04f, 0.30f};
    const V3 bustRP  = lm.hasBustR  ? proj(lm.pBustR)  : V3{-0.045f, 0.04f, 0.30f};

    // (a) Crotch apex: ONLY on a true body mesh (never skirts/cloth!).
    //     Use narrow sagittal strip (|left| < 8mm, |fwd| < 6.5cm) in [-0.195m, -0.095m] below Pelvis
    //     and average the lowest 6mm cluster (verified to match Yvonne's ground-truth apex to 0.1mm).
    if (lm.isTrueBodyMesh) {
      float minU = 1e9f;
      for (const auto& wp : lm.bodyWorldVerts) {
        const V3 q = proj(wp);
        if (std::fabs(q[0]) < 0.008f && std::fabs(q[1]) < 0.065f && q[2] < -0.095f && q[2] > -0.195f) {
          if (q[2] < minU) minU = q[2];
        }
      }
      if (minU < 1e8f) {
        V3 sum{0.f, 0.f, 0.f};
        int cnt = 0;
        for (const auto& wp : lm.bodyWorldVerts) {
          const V3 q = proj(wp);
          if (std::fabs(q[0]) < 0.008f && std::fabs(q[1]) < 0.065f && q[2] >= minU && q[2] <= minU + 0.006f) {
            sum = Add(sum, wp);
            ++cnt;
          }
        }
        if (cnt > 0) {
          lm.crotchApex = Scale3(sum, 1.f / float(cnt));
          lm.crotchU = minU;
          lm.hasCrotch = true;
        }
      }
    }

    // (b) Left & right nipple apexes:
    //     Primary: ONLY vertices skinned to the left/right bust bones (wBust > 0.20), completely immune
    //     to hands, arms, sleeves, collars, ribbons, or hair in front of the chest!
    //     Fallback (flat rigs without bust weights): chest box excluding arm/hand-weighted vertices.
    {
      int cntWL = 0, cntWR = 0;
      float maxFL = -1e9f, maxFR = -1e9f;
      for (size_t k = 0; k < vc; ++k) {
        if (wBustL[k] > 0.20f && wBustL[k] >= wBustR[k]) {
          const V3 q = proj(lm.bodyWorldVerts[k]);
          if (q[0] > 0.015f) {
            ++cntWL;
            if (q[1] > maxFL) maxFL = q[1];
          }
        } else if (wBustR[k] > 0.20f && wBustR[k] > wBustL[k]) {
          const V3 q = proj(lm.bodyWorldVerts[k]);
          if (q[0] < -0.015f) {
            ++cntWR;
            if (q[1] > maxFR) maxFR = q[1];
          }
        }
      }
      lm.bustVertsL = cntWL;
      lm.bustVertsR = cntWR;
      const bool useWeights = (cntWL >= 8 && cntWR >= 8 && maxFL > -1e8f && maxFR > -1e8f);

      if (!useWeights) {
        maxFL = -1e9f;
        maxFR = -1e9f;
        for (size_t k = 0; k < vc; ++k) {
          if (wArm[k] > 0.20f) continue;
          const V3 q = proj(lm.bodyWorldVerts[k]);
          if (q[1] <= spine2P[1] + 0.01f) continue;
          if (q[0] > 0.020f && q[0] < 0.16f && std::fabs(q[2] - bustLP[2]) < 0.085f) {
            if (q[1] > maxFL) maxFL = q[1];
          } else if (q[0] < -0.020f && q[0] > -0.16f && std::fabs(q[2] - bustRP[2]) < 0.085f) {
            if (q[1] > maxFR) maxFR = q[1];
          }
        }
      }

      if (maxFL > -1e8f && maxFR > -1e8f) {
        V3 sumL{0.f, 0.f, 0.f}, sumR{0.f, 0.f, 0.f};
        V3 nSumL{0.f, 0.f, 0.f}, nSumR{0.f, 0.f, 0.f};
        int cL = 0, cR = 0;
        for (size_t k = 0; k < vc; ++k) {
          const V3 q = proj(lm.bodyWorldVerts[k]);
          const bool okL = useWeights
              ? (wBustL[k] > 0.20f && wBustL[k] >= wBustR[k] && q[0] > 0.015f && q[1] >= maxFL - 0.004f)
              : (wArm[k] <= 0.20f && q[0] > 0.020f && q[0] < 0.16f && std::fabs(q[2] - bustLP[2]) < 0.085f && q[1] >= maxFL - 0.004f);
          const bool okR = useWeights
              ? (wBustR[k] > 0.20f && wBustR[k] > wBustL[k] && q[0] < -0.015f && q[1] >= maxFR - 0.004f)
              : (wArm[k] <= 0.20f && q[0] < -0.020f && q[0] > -0.16f && std::fabs(q[2] - bustRP[2]) < 0.085f && q[1] >= maxFR - 0.004f);
          if (okL) {
            sumL = Add(sumL, lm.bodyWorldVerts[k]);
            if (hasNrm) nSumL = Add(nSumL, bodyWorldNorms[k]);
            ++cL;
          } else if (okR) {
            sumR = Add(sumR, lm.bodyWorldVerts[k]);
            if (hasNrm) nSumR = Add(nSumR, bodyWorldNorms[k]);
            ++cR;
          }
        }
        if (cL > 0 && cR > 0) {
          lm.nippleL = Scale3(sumL, 1.f / float(cL));
          lm.nippleR = Scale3(sumR, 1.f / float(cR));
          lm.nipNormL = hasNrm ? Norm(nSumL, lm.F) : lm.F;
          lm.nipNormR = hasNrm ? Norm(nSumR, lm.F) : lm.F;
          lm.hasNipples = true;
        }
      }
    }

    // (c) Back surface AT the exact Spine1 wing-root height (narrow +/-2.8cm band centered at spine1 + 0.119m * scale)
    const float torsoScale = (lm.hasNeck && lm.hasPelvis)
        ? std::clamp(AccessoryAlign::Len(AccessoryAlign::Sub(lm.pNeck, lm.pPelvis)) / 0.431f, 0.72f, 1.25f)
        : 1.f;
    const float targetBackU = spine1P[2] + 0.1189f * torsoScale;
    float minBackF = 1e9f;
    for (const auto& wp : lm.bodyWorldVerts) {
      const V3 q = proj(wp);
      if (std::fabs(q[0]) < 0.045f && std::fabs(q[2] - targetBackU) < 0.028f && q[1] < spine1P[1]) {
        if (q[1] < minBackF) minBackF = q[1];
      }
    }
    if (minBackF < 1e8f) {
      V3 sum{0.f, 0.f, 0.f};
      int cnt = 0;
      for (const auto& wp : lm.bodyWorldVerts) {
        const V3 q = proj(wp);
        if (std::fabs(q[0]) < 0.045f && std::fabs(q[2] - targetBackU) < 0.028f && q[1] <= minBackF + 0.008f) {
          sum = Add(sum, wp);
          ++cnt;
        }
      }
      if (cnt > 0) { lm.backSpine1 = Scale3(sum, 1.f / float(cnt)); lm.hasBack = true; }
    }

    // (d) Neck cross-section: ONLY on true body mesh, scan horizontal 5mm slices STRICTLY ABOVE
    //     Bip001_Neck (+1.5cm .. +6.0cm) and pick the NARROWEST cylinder slice (immune to clavicles & collars!).
    if (lm.hasNeck && lm.isTrueBodyMesh) {
      float bestR = 1e9f;
      V3 bestCtr{};
      bool foundNeck = false;
      for (int si = 0; si < 10; ++si) {
        const float targetU = neckP[2] + 0.015f + 0.005f * float(si);
        V3 sum{0.f, 0.f, 0.f};
        std::vector<V3> sPts;
        for (const auto& wp : lm.bodyWorldVerts) {
          const V3 q = proj(wp);
          if (std::fabs(q[0]) < 0.065f && std::fabs(q[1] - neckP[1]) < 0.065f &&
              std::fabs(q[2] - targetU) < 0.006f) {
            sum = Add(sum, wp);
            sPts.push_back(wp);
          }
        }
        if (sPts.size() < 10) continue;
        const V3 ctr = Scale3(sum, 1.f / float(sPts.size()));
        float rSum = 0.f;
        for (const auto& p : sPts) {
          const V3 d = Sub(p, ctr);
          const V3 radial = Sub(d, Scale3(lm.U, Dot(d, lm.U)));
          rSum += Len(radial);
        }
        const float r = rSum / float(sPts.size());
        if (r > 0.015f && r < bestR) {
          bestR = r;
          bestCtr = ctr;
          foundNeck = true;
        }
      }
      if (foundNeck) {
        lm.neckCenter = bestCtr;
        lm.neckRadius = std::clamp(bestR, 0.018f, 0.055f);
        lm.hasNeckSurface = true;
      }
    }

    const V3 nipLQ = lm.hasNipples ? proj(lm.nippleL) : V3{0.f, 0.f, 0.f};
    const V3 nipRQ = lm.hasNipples ? proj(lm.nippleR) : V3{0.f, 0.f, 0.f};
    Log("[GLOBAL-ATTACH-AUTOALIGN-DIAG] body=%s trueBody=%d vc=%zu shapes=%d bustW=(%d,%d) nipL=(%.3f,%.3f,%.3f) nipR=(%.3f,%.3f,%.3f) crotchU=%.3f neckR=%.4f",
        lm.bodyMeshName.c_str(), int(lm.isTrueBodyMesh), vc, lm.activeShapesApplied,
        lm.bustVertsL, lm.bustVertsR,
        nipLQ[0], nipLQ[1], nipLQ[2], nipRQ[0], nipRQ[1], nipRQ[2],
        lm.hasCrotch ? lm.crotchU : 0.f, lm.hasNeckSurface ? lm.neckRadius : 0.f);
  } catch (...) {}

  return lm;
}

inline int DetectZone(const AccessoryInstance& inst) noexcept {
  // 1=crotch, 2=breast, 3=back, 4=neck, 5=head, 6=limb
  if (inst.bustLSlot >= 0 && inst.bustRSlot >= 0) return 2;
  if (!inst.part || inst.part->bones.empty()) return 1;
  const auto b0 = AccessoryDetail::LowerAscii(inst.part->bones[0]);
  if (b0.find("neck") != std::string::npos) return 4;
  if (b0.find("head") != std::string::npos) return 5;
  if (b0.find("spine1") != std::string::npos || b0.find("spine2") != std::string::npos) return 3;
  if (b0.find("pelvis") != std::string::npos) return 1;
  for (const auto& b : inst.part->bones) {
    const auto lo = AccessoryDetail::LowerAscii(b);
    if (lo.find("head") != std::string::npos) return 5;
    if (lo.find("neck") != std::string::npos) return 4;
    if (lo.find("thigh") != std::string::npos || lo.find("calf") != std::string::npos ||
        lo.find("forearm") != std::string::npos || lo.find("upperarm") != std::string::npos ||
        lo.find("hand") != std::string::npos || lo.find("foot") != std::string::npos)
      return 6;
  }
  return 1;
}

inline int FindBoneSlotContaining(const AccessoryInstance& inst, const char* token) noexcept {
  if (!inst.part) return -1;
  for (size_t i = 0; i < inst.part->bones.size(); ++i) {
    if (AccessoryDetail::LowerAscii(inst.part->bones[i]).find(token) != std::string::npos) return int(i);
  }
  return -1;
}

// Convert a world-space point into the accessory's bindpose mesh space via bone slot `slot`.
inline bool WorldToAccessoryMesh(const AccessoryInstance& inst, int slot, const V3& worldPt, V3& meshOut) noexcept {
  if (slot < 0 || size_t(slot) >= inst.basePoses.size() || size_t(slot) >= inst.boundBones.size()) return false;
  void* boneTr = inst.boundBones[size_t(slot)].Get();
  M4 w2l{}, invBp{};
  if (!ReadWorldToLocal(boneTr, w2l) || !Invert4x4(inst.basePoses[size_t(slot)], invBp)) return false;
  const V3 boneLocal = MulPoint(w2l, worldPt);
  meshOut = MulPoint(invBp, boneLocal);
  return Finite3(meshOut);
}

inline void ClampPos(V3& p) noexcept {
  for (int c = 0; c < 3; ++c) p[c] = std::isfinite(p[c]) ? std::clamp(p[c], -0.60f, 0.60f) : 0.f;
}

}  // namespace AccessoryAlign

bool AccessoryIsDualBreast(const AccessoryInstance& inst) noexcept {
  return inst.bustLSlot >= 0 && inst.bustRSlot >= 0;
}

AccessoryAlignResult AutoAlignAccessory(const AccessoryInstance& inst,
                                        const AccessoryRigBones& rig,
                                        int zoneOverride) noexcept {
  AccessoryAlignResult out;
  try {
    if (!AccessoryAlive(inst) || !inst.part || inst.basePoses.empty() || inst.boundBones.empty()) {
      out.note = "accessory not mounted";
      return out;
    }
    const auto lm = AccessoryAlign::ScanTargetBody(inst, rig);
    if (!lm.hasFrame) {
      out.note = "target skeleton unavailable";
      return out;
    }
    const int zone = (zoneOverride >= 1 && zoneOverride <= 6) ? zoneOverride : AccessoryAlign::DetectZone(inst);
    out.usedBodyMesh = lm.hasMesh;
    out.dualBreast = AccessoryIsDualBreast(inst);

    // 1. Dual-breast symmetric alignment (nipple piercings / rings / pendants / pasties)
    if (zone == 2 && inst.bustLSlot >= 0 && inst.bustRSlot >= 0) {
      out.zone = "breast";
      if (!lm.hasNipples) {
        out.note = lm.hasMesh ? "chest apex not detected" : "body mesh unreadable (skeleton fallback)";
        out.ok = true;
        out.pos = {0.f, 0.f, 0.f};
        out.scale = {1.f, 1.f, 1.f};
        return out;
      }
      AccessoryAlign::V3 targetMeshL{}, targetMeshR{};
      if (!AccessoryAlign::WorldToAccessoryMesh(inst, inst.bustLSlot, lm.nippleL, targetMeshL) ||
          !AccessoryAlign::WorldToAccessoryMesh(inst, inst.bustRSlot, lm.nippleR, targetMeshR)) {
        out.note = "breast bone transform unavailable";
        return out;
      }
      const auto dL = AccessoryAlign::Sub(targetMeshL, inst.pivotL);
      const auto dR = AccessoryAlign::Sub(targetMeshR, inst.pivotR);
      const float signL = (inst.pivotL[0] >= 0.f) ? 1.f : -1.f;
      out.pos = {
          0.5f * (signL * dL[0] - signL * dR[0]),
          0.5f * (dL[1] + dR[1]),
          0.5f * (dL[2] + dR[2]),
      };
      AccessoryAlign::ClampPos(out.pos);
      out.rot = {0.f, 0.f, 0.f};
      out.scale = {1.f, 1.f, 1.f};
      out.ok = true;
      out.note = (lm.activeShapesApplied > 0) ? "body-mesh+shapes dual-nipple" : "body-mesh dual-nipple";
      return out;
    }

    // 2. Crotch / Pelvis toys (Yangju, Gangzhu, Ziweiqi)
    if (zone == 1) {
      out.zone = "crotch";
      int slot = AccessoryAlign::FindBoneSlotContaining(inst, "pelvis");
      if (slot < 0) slot = 0;
      AccessoryAlign::M4 invBp{};
      if (!AccessoryAlign::Invert4x4(inst.basePoses[size_t(slot)], invBp)) {
        out.note = "pelvis bindpose non-invertible";
        return out;
      }
      const AccessoryAlign::V3 srcPelvis{invBp[12], invBp[13], invBp[14]};
      // Yvonne baseline: pelvis=(0,-0.0022,0.9459), crotch=(0,-0.0176,0.7959) => offset=(0,-0.0154,-0.1500).
      const bool zUpMesh = std::fabs(srcPelvis[2]) > std::fabs(srcPelvis[1]);
      const AccessoryAlign::V3 srcCrotch = zUpMesh
          ? AccessoryAlign::V3{srcPelvis[0], srcPelvis[1] - 0.0154f, srcPelvis[2] - 0.1500f}
          : AccessoryAlign::V3{srcPelvis[0], srcPelvis[1] - 0.1500f, srcPelvis[2] + 0.0154f};

      if (lm.hasCrotch) {
        AccessoryAlign::V3 targetCrotchMesh{};
        if (AccessoryAlign::WorldToAccessoryMesh(inst, slot, lm.crotchApex, targetCrotchMesh)) {
          out.pos = AccessoryAlign::Sub(targetCrotchMesh, srcCrotch);
          // Pelvis toys are always centered on the sagittal plane; clamp to realistic anatomical bounds.
          out.pos[0] = 0.f;
          if (zUpMesh) {
            out.pos[1] = std::clamp(out.pos[1], -0.022f, 0.022f);
            out.pos[2] = std::clamp(out.pos[2], -0.032f, 0.032f);
          } else {
            out.pos[1] = std::clamp(out.pos[1], -0.032f, 0.032f);
            out.pos[2] = std::clamp(out.pos[2], -0.022f, 0.022f);
          }
          out.rot = {0.f, 0.f, 0.f};
          out.scale = {1.f, 1.f, 1.f};
          out.ok = true;
          out.note = "body-mesh crotch-apex";
          return out;
        }
      }
      // Skeleton fallback: scale vertical pelvis-to-crotch offset by target torso height vs Yvonne (0.431m)
      if (lm.hasNeck && lm.hasPelvis) {
        const float ratio = std::clamp(AccessoryAlign::Len(AccessoryAlign::Sub(lm.pNeck, lm.pPelvis)) / 0.431f, 0.75f, 1.20f);
        const float dy = std::clamp((1.f - ratio) * 0.150f, -0.030f, 0.030f);
        out.pos = zUpMesh ? AccessoryAlign::V3{0.f, 0.f, dy} : AccessoryAlign::V3{0.f, dy, 0.f};
        out.scale = {1.f, 1.f, 1.f};
        out.ok = true;
        out.note = "skeleton torso-ratio";
        return out;
      }
      out.note = "crotch landmark unavailable";
      return out;
    }

    // 3. Back / Wings (Spine1/Spine2)
    if (zone == 3) {
      out.zone = "back";
      int slot = AccessoryAlign::FindBoneSlotContaining(inst, "spine1");
      if (slot < 0) slot = AccessoryAlign::FindBoneSlotContaining(inst, "spine2");
      if (slot < 0) slot = 0;
      AccessoryAlign::M4 invBp{};
      if (!AccessoryAlign::Invert4x4(inst.basePoses[size_t(slot)], invBp)) {
        out.note = "spine bindpose non-invertible";
        return out;
      }
      const AccessoryAlign::V3 srcSpine{invBp[12], invBp[13], invBp[14]};
      const bool zUpMesh = std::fabs(srcSpine[2]) > std::fabs(srcSpine[1]);
      // Yvonne baseline: Spine1=(0,-0.0283,1.1121), back surface=(0,+0.0427,1.2310) => offset=(0,+0.0710,+0.1189)
      const AccessoryAlign::V3 srcBack = zUpMesh
          ? AccessoryAlign::V3{srcSpine[0], srcSpine[1] + 0.0710f, srcSpine[2] + 0.1189f}
          : AccessoryAlign::V3{srcSpine[0], srcSpine[1] + 0.1189f, srcSpine[2] - 0.0710f};
      if (lm.hasBack) {
        AccessoryAlign::V3 targetBackMesh{};
        if (AccessoryAlign::WorldToAccessoryMesh(inst, slot, lm.backSpine1, targetBackMesh)) {
          out.pos = AccessoryAlign::Sub(targetBackMesh, srcBack);
          out.pos[0] = 0.f;  // keep wings laterally centered
          AccessoryAlign::ClampPos(out.pos);
          out.scale = {1.f, 1.f, 1.f};
          out.ok = true;
          out.note = "body-mesh back-surface";
          return out;
        }
      }
      out.pos = {0.f, 0.f, 0.f};
      out.scale = {1.f, 1.f, 1.f};
      out.ok = true;
      out.note = "skeleton spine-anchor";
      return out;
    }

    // 4. Neck / Chokers
    if (zone == 4) {
      out.zone = "neck";
      int slot = AccessoryAlign::FindBoneSlotContaining(inst, "neck");
      if (slot < 0) slot = 0;
      AccessoryAlign::M4 invBp{};
      if (lm.hasNeckSurface && AccessoryAlign::Invert4x4(inst.basePoses[size_t(slot)], invBp)) {
        const AccessoryAlign::V3 srcNeck{invBp[12], invBp[13], invBp[14]};
        const bool zUpMesh = std::fabs(srcNeck[2]) > std::fabs(srcNeck[1]);
        // Yvonne narrowest-neck cylinder reference relative to Bip001_Neck: (0, -0.0131, +0.0392), radius=0.0261m.
        const AccessoryAlign::V3 srcNeckRef = zUpMesh
            ? AccessoryAlign::V3{srcNeck[0], srcNeck[1] - 0.0131f, srcNeck[2] + 0.0392f}
            : AccessoryAlign::V3{srcNeck[0], srcNeck[1] + 0.0392f, srcNeck[2] + 0.0131f};
        AccessoryAlign::V3 targetNeckMesh{};
        if (AccessoryAlign::WorldToAccessoryMesh(inst, slot, lm.neckCenter, targetNeckMesh)) {
          out.pos = AccessoryAlign::Sub(targetNeckMesh, srcNeckRef);
          out.pos[0] = 0.f;
          if (zUpMesh) {
            out.pos[1] = std::clamp(out.pos[1], -0.020f, 0.020f);
            out.pos[2] = std::clamp(out.pos[2], -0.025f, 0.025f);
          } else {
            out.pos[1] = std::clamp(out.pos[1], -0.025f, 0.025f);
            out.pos[2] = std::clamp(out.pos[2], -0.020f, 0.020f);
          }
          float s = std::clamp(lm.neckRadius / 0.0261f, 0.84f, 1.16f);
          if (std::fabs(s - 1.f) < 0.06f) s = 1.f;  // deadband: keep 1.0x when neck girth is nearly identical
          out.scale = {s, s, s};
          out.ok = true;
          out.note = "body-mesh neck-cylinder";
          return out;
        }
      }
      out.pos = {0.f, 0.f, 0.f};
      out.scale = {1.f, 1.f, 1.f};
      out.ok = true;
      out.note = "skeleton neck-anchor";
      return out;
    }

    // 5. Head / Horns / Ears
    if (zone == 5) {
      out.zone = "head";
      int slot = AccessoryAlign::FindBoneSlotContaining(inst, "head");
      if (slot < 0) slot = 0;
      AccessoryAlign::M4 invBp{};
      if (lm.hasHead && AccessoryAlign::Invert4x4(inst.basePoses[size_t(slot)], invBp)) {
        const AccessoryAlign::V3 srcHead{invBp[12], invBp[13], invBp[14]};
        AccessoryAlign::V3 targetHeadMesh{};
        if (AccessoryAlign::WorldToAccessoryMesh(inst, slot, lm.pHead, targetHeadMesh)) {
          out.pos = AccessoryAlign::Sub(targetHeadMesh, srcHead);
          out.pos[0] = 0.f;
          AccessoryAlign::ClampPos(out.pos);
          out.scale = {1.f, 1.f, 1.f};
          out.ok = true;
          out.note = "skeleton head-anchor";
          return out;
        }
      }
      out.pos = {0.f, 0.f, 0.f};
      out.scale = {1.f, 1.f, 1.f};
      out.ok = true;
      out.note = "skeleton head-default";
      return out;
    }

    // 6. Limb rings (thigh / calf / forearm / upperarm)
    out.zone = "limb";
    const int slot = 0;
    if (lm.hasMesh && size_t(slot) < inst.boundBones.size() && size_t(slot) < inst.basePoses.size()) {
      AccessoryAlign::M4 l2w{};
      if (AccessoryAlign::ReadLocalToWorld(inst.boundBones[0].Get(), l2w)) {
        const auto accWorld = AccessoryAlign::MulPoint(AccessoryMath::Mul(l2w, inst.basePoses[0]), inst.pivot);
        AccessoryAlign::V3 sum{0.f, 0.f, 0.f};
        int cnt = 0;
        for (const auto& wp : lm.bodyWorldVerts) {
          if (AccessoryAlign::Len(AccessoryAlign::Sub(wp, accWorld)) < 0.08f) {
            sum = AccessoryAlign::Add(sum, wp);
            ++cnt;
          }
        }
        if (cnt >= 10) {
          const auto limbCtr = AccessoryAlign::Scale3(sum, 1.f / float(cnt));
          AccessoryAlign::V3 targetMesh{};
          if (AccessoryAlign::WorldToAccessoryMesh(inst, slot, limbCtr, targetMesh)) {
            out.pos = AccessoryAlign::Sub(targetMesh, inst.pivot);
            AccessoryAlign::ClampPos(out.pos);
            out.scale = {1.f, 1.f, 1.f};
            out.ok = true;
            out.note = "body-mesh limb-centroid";
            return out;
          }
        }
      }
    }
    out.pos = {0.f, 0.f, 0.f};
    out.scale = {1.f, 1.f, 1.f};
    out.ok = true;
    out.note = "skeleton limb-anchor";
    return out;
  } catch (const std::exception& e) {
    out.note = e.what();
    return out;
  } catch (...) {
    out.note = "unknown error";
    return out;
  }
}

}  // namespace RuntimeStage
}  // namespace Entry
