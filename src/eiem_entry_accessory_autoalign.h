#pragma once
// EFF-EX module: full-body landmark scanner & automatic accessory alignment (Phase 3).
// Included at the bottom of eiem_entry_accessory_parts.h inside Entry::RuntimeStage (TU8).
//
// Runs strictly on-demand (when the user clicks "Auto Align" in the panel): zero per-frame cost.
// Architecture (Rest-Pose Bind-Space Alignment):
//  - Scans the currently enabled & active readable body SkinnedMeshRenderer purely in its own
//    neutral rest pose (verts + live BlendShape weights), with bone frames read from inv(bindPoses).
//  - Zero dependency on animated world transforms (no idle sway, breathing, leg-spread, hip-twist,
//    neck-tilt ellipse bloat, or mount-time pitch error).
//  - Maps rest-pose surface landmarks straight into accessory mesh space via:
//      boneLocal = bodyBindPose[bodyBone] * landmarkRest
//      meshPt    = inv(accBasePose[accSlot]) * boneLocal
//    which guarantees mathematically exact tracking across every animation frame and pose forever.
//  - Dual-breast symmetric accessories (nipple piercings / rings / pendants / pasties) also
//    re-synthesize their bust L/R (and auxiliary Spine1/Spine2) bindposes directly from the target
//    body's rest-pose bindposes so custom bust-bone local rotations never twist or flip them.
#include "eiem_accessory_align_types.h"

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

inline std::string LeafLower(const std::string& path) noexcept {
  const auto slash = path.rfind('/');
  return AccessoryDetail::LowerAscii(slash == std::string::npos ? path : path.substr(slash + 1));
}

inline bool IsSideLeftName(const std::string& lo) noexcept {
  return lo.find("_l_") != std::string::npos || lo.find("l_") == 0 ||
         (lo.size() >= 2 && lo.substr(lo.size() - 2) == "_l") ||
         lo.find("_left") != std::string::npos || lo.find("left_") != std::string::npos;
}

inline bool IsSideRightName(const std::string& lo) noexcept {
  return lo.find("_r_") != std::string::npos || lo.find("r_") == 0 ||
         (lo.size() >= 2 && lo.substr(lo.size() - 2) == "_r") ||
         lo.find("_right") != std::string::npos || lo.find("right_") != std::string::npos;
}

inline bool IsLeftBustBone(const std::string& pathOrName) noexcept {
  const std::string lo = LeafLower(pathOrName);
  if (lo.find("clavicle") != std::string::npos || lo.find("shoulder") != std::string::npos ||
      lo.find("upperarm") != std::string::npos || lo.find("forearm") != std::string::npos)
    return false;
  const bool isBust = lo.find("breast") != std::string::npos || lo.find("xiong_") != std::string::npos ||
                      lo.find("bust") != std::string::npos || lo.find("boob") != std::string::npos ||
                      lo.find("chest_l") != std::string::npos || lo.find("l_chest") != std::string::npos;
  return isBust && IsSideLeftName(lo);
}

inline bool IsRightBustBone(const std::string& pathOrName) noexcept {
  const std::string lo = LeafLower(pathOrName);
  if (lo.find("clavicle") != std::string::npos || lo.find("shoulder") != std::string::npos ||
      lo.find("upperarm") != std::string::npos || lo.find("forearm") != std::string::npos)
    return false;
  const bool isBust = lo.find("breast") != std::string::npos || lo.find("xiong_") != std::string::npos ||
                      lo.find("bust") != std::string::npos || lo.find("boob") != std::string::npos ||
                      lo.find("chest_r") != std::string::npos || lo.find("r_chest") != std::string::npos;
  return isBust && IsSideRightName(lo);
}

inline bool IsArmOrHandBone(const std::string& pathOrName) noexcept {
  const std::string lo = LeafLower(pathOrName);
  return lo.find("upperarm") != std::string::npos || lo.find("forearm") != std::string::npos ||
         lo.find("hand") != std::string::npos || lo.find("finger") != std::string::npos ||
         lo.find("clavicle") != std::string::npos || lo.find("shoulder") != std::string::npos ||
         lo.find("wrist") != std::string::npos;
}

struct BoneWeightRaw {
  float w[4];
  int32_t i[4];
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

inline bool FindBestBodySmr(const AccessoryInstance& inst, void*& bestSmr, void*& bestMesh,
                            bool& bestIsBody, std::string& bestName,
                            const AccessoryRigBones* rig = nullptr) noexcept {
  bestSmr = nullptr;
  bestMesh = nullptr;
  bestIsBody = false;
  bestName.clear();
  if (!UnityApi::smrSharedMeshGet || !UnityApi::smrBonesGet || !UnityApi::meshIsReadable ||
      !UnityApi::meshVertices || !UnityApi::meshBoneWeights || !UnityApi::meshBindPoses)
    return false;

  int bestScore = -1;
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
    if (vc > 0 && IsLikelyBodySmr(smr, mesh, size_t(vc), sc, isBody, nm)) {
      try {
        auto bObj = Ref::Make(Call(UnityApi::smrBonesGet, smr), false);
        size_t bc = 0;
        if (bObj.Get() && ArrayLength(bObj.Get(), &bc) && bc > 0) {
          if (bc >= 15) sc += 6000;
          if (rig) {
            const auto bones = RuntimeShapes::Array<void*>(bObj.Get(), bc);
            bool hasTorso = false, hasBust = false;
            for (void* tr : bones) {
              if (!tr) continue;
              if ((rig->pelvis && tr == rig->pelvis) || (rig->spine1 && tr == rig->spine1)) hasTorso = true;
              if ((rig->bustL && tr == rig->bustL) || (rig->bustR && tr == rig->bustR)) hasBust = true;
            }
            if (hasTorso) sc += 8000;
            if (hasBust) sc += 4000;
          }
        }
      } catch (...) {}
      if (sc > bestScore) {
        bestScore = sc;
        bestSmr = smr;
        bestMesh = mesh;
        bestIsBody = isBody;
        bestName = std::move(nm);
      }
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
      try { considerSmr(s.smr.Get()); } catch (...) {}
    }
  }
  return bestSmr != nullptr && bestMesh != nullptr;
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

// Apply all currently active SkinnedMeshRenderer BlendShapes directly to rest-pose vertex/normal arrays
// so breast-size / body-morph sliders ($boobsize, boob_up, boob_down, pregnant, etc.) are reflected
// with sub-millimeter precision in pure rest pose.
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

    std::vector<std::pair<int, float>> active;
    for (int s = 0; s < nShapes; ++s) {
      const float w = ReadSmrShapeWeight(smr, s);
      if (std::isfinite(w) && std::fabs(w) > 0.05f && std::fabs(w) <= 1000.f) {
        active.emplace_back(s, w);
      }
    }
    if (active.empty()) return 0;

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
            for (int c = 0; c < 3; ++c) {
              verts[k][c] += dvA[k][c] * factor;
              if (hasNrm && dnA.size() == vc) nrms[k][c] += dnA[k][c] * factor;
            }
          }
          ++applied;
        }
      } else {
        int hi = 0;
        while (hi < fc && fWeights[size_t(hi)] < w) ++hi;
        if (hi == 0 || hi >= fc) {
          const int fi = (hi == 0) ? 0 : (fc - 1);
          const float fw = fWeights[size_t(fi)];
          const float factor = (std::fabs(fw) > 1e-4f) ? (w / fw) : (w * 0.01f);
          if (readFrame(s, fi, dvA, dnA)) {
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

struct BodyLandmarks {
  bool hasFrame = false;
  bool hasMesh = false;
  bool isTrueBodyMesh = false;
  std::string bodyMeshName;
  int activeShapesApplied = 0;
  int bustVertsL = 0, bustVertsR = 0;

  // Retained body bind-pose tables (exact bone pointer -> body bone index -> bindpose matrix)
  std::vector<void*> bodyBones;
  std::vector<M4> bodyBindPoses;

  // Rest-pose orthonormal torso frame (in body mesh rest space)
  V3 origin{};
  V3 U{0.f, 0.f, 1.f}, L{-1.f, 0.f, 0.f}, F{0.f, -1.f, 0.f};
  V3 pPelvis{}, pSpine1{}, pSpine2{}, pNeck{}, pHead{};
  V3 pBustL{}, pBustR{}, pThighL{}, pThighR{};
  bool hasPelvis = false, hasSpine1 = false, hasSpine2 = false, hasNeck = false, hasHead = false;
  bool hasBustL = false, hasBustR = false, hasThighL = false, hasThighR = false;
  int idxPelvis = -1, idxSpine1 = -1, idxSpine2 = -1, idxNeck = -1, idxHead = -1;
  int idxBustL = -1, idxBustR = -1;

  bool hasCrotch = false;
  V3 crotchApex{};
  V3 crotchDpel{};
  bool hasNipples = false;
  bool nipUsedDensity = false;
  float nipDensRatioL = 0.f, nipDensRatioR = 0.f;
  V3 nippleL{}, nippleR{};
  V3 nipLdBL{}, nipRdBR{};
  bool hasBack = false;
  V3 backSpine1{};
  bool hasNeckSurface = false;
  V3 neckCenter{};
  float neckRx = 0.0281f, neckRy = 0.0293f;
  float neckRadius = 0.0293f;

  // Retained rest-pose body vertices (with active BlendShapes applied) for limb centroid fallback.
  std::vector<V3> restVerts;

  int FindBodyBone(void* targetBoneTr) const noexcept {
    if (!targetBoneTr) return -1;
    for (size_t i = 0; i < bodyBones.size(); ++i) {
      if (bodyBones[i] == targetBoneTr) return int(i);
    }
    return -1;
  }
};

// Re-synthesize dual-breast bindposes directly from a rest-pose body SMR's bindposes (preferred)
// or live transforms (fallback only if no readable body mesh is currently active).
// allowLive=false: rest pose only; leaves basePoses untouched when it is unavailable.
inline bool SynthesizeDualBreastBindposes(AccessoryInstance& inst,
                                          const BodyLandmarks* lm,
                                          bool allowLive) noexcept {
  if (inst.bustLSlot < 0 || inst.bustRSlot < 0) return false;
  if (size_t(inst.bustLSlot) >= inst.boundBones.size() || size_t(inst.bustRSlot) >= inst.boundBones.size() ||
      size_t(inst.bustLSlot) >= inst.basePoses.size() || size_t(inst.bustRSlot) >= inst.basePoses.size())
    return false;

  // Compute accessory mesh rest basis (eL, eF, eU) from its ORIGINAL baseline pivots/bindposes ONCE.
  const bool zUpMesh = std::fabs(inst.pivotL[2]) > std::fabs(inst.pivotL[1]);
  const V3 eU = zUpMesh ? V3{0.f, 0.f, 1.f} : V3{0.f, 1.f, 0.f};
  V3 eLraw = Sub(inst.pivotL, inst.pivotR);
  eLraw = Sub(eLraw, Scale3(eU, Dot(eLraw, eU)));
  const V3 eL = Norm(eLraw, {-1.f, 0.f, 0.f});
  const V3 eF = Norm(Cross(eU, eL), zUpMesh ? V3{0.f, -1.f, 0.f} : V3{0.f, 0.f, 1.f});

  auto buildRot = [&](const V3& tL, const V3& tF, const V3& tU) -> M4 {
    M4 R = AccessoryMath::Identity();
    for (int row = 0; row < 3; ++row)
      for (int col = 0; col < 3; ++col)
        R[col * 4 + row] = tL[row] * eL[col] + tF[row] * eF[col] + tU[row] * eU[col];
    return R;
  };
  auto buildBp = [](const M4& boneSpaceMat, const V3& targetAnchor, const M4& R, const V3& meshPivot) -> M4 {
    const M4 tTarget = AccessoryMath::Translate(targetAnchor[0], targetAnchor[1], targetAnchor[2]);
    const M4 tNegPiv = AccessoryMath::Translate(-meshPivot[0], -meshPivot[1], -meshPivot[2]);
    return AccessoryMath::Mul(boneSpaceMat, AccessoryMath::Mul(tTarget, AccessoryMath::Mul(R, tNegPiv)));
  };

  // Preferred path: 100% pure rest-pose bindposes from the active body SMR (zero animation tilt!).
  if (lm && lm->hasFrame && lm->hasMesh && !lm->bodyBindPoses.empty()) {
    int bL = lm->FindBodyBone(inst.boundBones[size_t(inst.bustLSlot)].Get());
    int bR = lm->FindBodyBone(inst.boundBones[size_t(inst.bustRSlot)].Get());
    if (bL < 0) bL = lm->idxBustL;
    if (bR < 0) bR = lm->idxBustR;
    if (bL >= 0 && bR >= 0 && size_t(bL) < lm->bodyBindPoses.size() && size_t(bR) < lm->bodyBindPoses.size()) {
      M4 invL{}, invR{};
      if (Invert4x4(lm->bodyBindPoses[size_t(bL)], invL) && Invert4x4(lm->bodyBindPoses[size_t(bR)], invR)) {
        const V3 pL{invL[12], invL[13], invL[14]};
        const V3 pR{invR[12], invR[13], invR[14]};
        const M4 R = buildRot(lm->L, lm->F, lm->U);
        // Yvonne baseline sculpted-nipple pole offset relative to breast_L/R_01_jnt:
        // dBL_lfu = (+0.0280, +0.0704, +0.0372)
        const V3 initL = Add(pL, Add(Scale3(lm->L, +0.0280f), Add(Scale3(lm->F, 0.0704f), Scale3(lm->U, 0.0372f))));
        const V3 initR = Add(pR, Add(Scale3(lm->L, -0.0280f), Add(Scale3(lm->F, 0.0704f), Scale3(lm->U, 0.0372f))));
        const V3 initMid = Scale3(Add(initL, initR), 0.5f);
        inst.basePoses[size_t(inst.bustLSlot)] = buildBp(lm->bodyBindPoses[size_t(bL)], initL, R, inst.pivotL);
        inst.basePoses[size_t(inst.bustRSlot)] = buildBp(lm->bodyBindPoses[size_t(bR)], initR, R, inst.pivotR);
        // Keep auxiliary Spine1/Spine2 slots (e.g. Ruzhui's 9.5%-weighted collarbone chain) in the exact same rest frame.
        for (size_t bi = 0; bi < inst.basePoses.size() && bi < inst.boundBones.size(); ++bi) {
          if (int(bi) == inst.bustLSlot || int(bi) == inst.bustRSlot) continue;
          int bAux = lm->FindBodyBone(inst.boundBones[bi].Get());
          if (bAux < 0 && inst.part) {
            const auto lo = LeafLower(inst.part->bones[bi]);
            if (lo.find("spine1") != std::string::npos) bAux = lm->idxSpine1;
            else if (lo.find("spine2") != std::string::npos) bAux = lm->idxSpine2;
            else if (lo.find("neck") != std::string::npos) bAux = lm->idxNeck;
          }
          if (bAux >= 0 && size_t(bAux) < lm->bodyBindPoses.size()) {
            inst.basePoses[bi] = buildBp(lm->bodyBindPoses[size_t(bAux)], initMid, R, inst.pivot);
          }
        }
        inst.adjustApplied = false;
        inst.bustRestPending = false;
        return true;
      }
    }
  }
  if (!allowLive) return false;

  // Fallback path (only if no readable body mesh is currently visible on mount).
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
    const M4 R = buildRot(L_W, F_W, U_W);
    const V3 initL = Add(pL, Add(Scale3(L_W, +0.0280f), Add(Scale3(F_W, 0.0704f), Scale3(U_W, 0.0372f))));
    const V3 initR = Add(pR, Add(Scale3(L_W, -0.0280f), Add(Scale3(F_W, 0.0704f), Scale3(U_W, 0.0372f))));
    const V3 initMid = Scale3(Add(initL, initR), 0.5f);
    inst.basePoses[size_t(inst.bustLSlot)] = buildBp(w2lL, initL, R, inst.pivotL);
    inst.basePoses[size_t(inst.bustRSlot)] = buildBp(w2lR, initR, R, inst.pivotR);
    for (size_t bi = 0; bi < inst.basePoses.size() && bi < inst.boundBones.size(); ++bi) {
      if (int(bi) == inst.bustLSlot || int(bi) == inst.bustRSlot) continue;
      M4 w2lAux{};
      if (ReadWorldToLocal(inst.boundBones[bi].Get(), w2lAux))
        inst.basePoses[bi] = buildBp(w2lAux, initMid, R, inst.pivot);
    }
    inst.adjustApplied = false;
    return true;
  }
  return false;
}

inline BodyLandmarks ScanTargetBody(const AccessoryInstance& inst, const AccessoryRigBones& rig) noexcept {
  BodyLandmarks lm;

  // 1. Find currently enabled & active readable body SMR.
  void* bestSmr = nullptr;
  void* bestMesh = nullptr;
  bool bestIsBody = false;
  std::string bestName;
  if (!FindBestBodySmr(inst, bestSmr, bestMesh, bestIsBody, bestName, &rig)) {
    // No readable body mesh: fall back to live skeleton positions for torso-ratio fallback.
    lm.hasPelvis = ReadWorldPos(rig.pelvis, lm.pPelvis);
    lm.hasNeck = ReadWorldPos(rig.neck, lm.pNeck);
    lm.hasFrame = lm.hasPelvis;
    return lm;
  }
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

    // Apply live BlendShape morphs (boobsize / boob_up / boob_down / pregnant / etc.) in REST POSE!
    lm.activeShapesApplied = ApplyActiveBlendShapes(bestSmr, bestMesh, vc, verts, nrms, hasNrm);

    lm.bodyBones.assign(bones.begin(), bones.begin() + nBones);
    lm.bodyBindPoses.assign(bps.begin(), bps.begin() + nBones);

    // 2. Identify semantic body bone indices & rest-pose positions from inv(bps[b]).
    std::vector<unsigned char> boneRole(nBones, 0);  // 1=bustL, 2=bustR, 4=arm/hand
    auto boneRestPos = [&](size_t bi, V3& out) -> bool {
      M4 inv{};
      if (!Invert4x4(bps[bi], inv)) return false;
      out = {inv[12], inv[13], inv[14]};
      return Finite3(out);
    };

    for (size_t b = 0; b < nBones; ++b) {
      void* tr = bones[b];
      const std::string bn = ObjectNameLower(tr);
      if (tr && rig.pelvis && tr == rig.pelvis) { lm.idxPelvis = int(b); }
      else if (tr && rig.spine1 && tr == rig.spine1) { lm.idxSpine1 = int(b); }
      else if (tr && rig.spine2 && tr == rig.spine2) { lm.idxSpine2 = int(b); }
      else if (tr && rig.neck && tr == rig.neck) { lm.idxNeck = int(b); }
      else if (tr && rig.head && tr == rig.head) { lm.idxHead = int(b); }
      else if (lm.idxPelvis < 0 && bn == "bip001_pelvis") lm.idxPelvis = int(b);
      else if (lm.idxSpine1 < 0 && bn == "bip001_spine1") lm.idxSpine1 = int(b);
      else if (lm.idxSpine2 < 0 && bn == "bip001_spine2") lm.idxSpine2 = int(b);
      else if (lm.idxNeck < 0 && bn == "bip001_neck") lm.idxNeck = int(b);
      else if (lm.idxHead < 0 && bn == "bip001_head") lm.idxHead = int(b);

      if ((tr && rig.bustL && tr == rig.bustL) || IsLeftBustBone(bn)) {
        boneRole[b] = 1;
        if (lm.idxBustL < 0) lm.idxBustL = int(b);
      } else if ((tr && rig.bustR && tr == rig.bustR) || IsRightBustBone(bn)) {
        boneRole[b] = 2;
        if (lm.idxBustR < 0) lm.idxBustR = int(b);
      } else if (IsArmOrHandBone(bn)) {
        boneRole[b] = 4;
      }

      if (tr && rig.thighL && tr == rig.thighL) lm.hasThighL = boneRestPos(b, lm.pThighL);
      else if (tr && rig.thighR && tr == rig.thighR) lm.hasThighR = boneRestPos(b, lm.pThighR);
      else if (!lm.hasThighL && bn == "bip001_l_thigh") lm.hasThighL = boneRestPos(b, lm.pThighL);
      else if (!lm.hasThighR && bn == "bip001_r_thigh") lm.hasThighR = boneRestPos(b, lm.pThighR);
    }

    if (lm.idxPelvis >= 0) lm.hasPelvis = boneRestPos(size_t(lm.idxPelvis), lm.pPelvis);
    if (lm.idxSpine1 >= 0) lm.hasSpine1 = boneRestPos(size_t(lm.idxSpine1), lm.pSpine1);
    if (lm.idxSpine2 >= 0) lm.hasSpine2 = boneRestPos(size_t(lm.idxSpine2), lm.pSpine2);
    if (lm.idxNeck >= 0)   lm.hasNeck   = boneRestPos(size_t(lm.idxNeck),   lm.pNeck);
    if (lm.idxHead >= 0)   lm.hasHead   = boneRestPos(size_t(lm.idxHead),   lm.pHead);
    if (lm.idxBustL >= 0)  lm.hasBustL  = boneRestPos(size_t(lm.idxBustL),  lm.pBustL);
    if (lm.idxBustR >= 0)  lm.hasBustR  = boneRestPos(size_t(lm.idxBustR),  lm.pBustR);

    // 3. Build rock-solid REST-POSE orthonormal torso frame (L=left, F=forward, U=up).
    const V3 refBase = lm.hasPelvis ? lm.pPelvis : (lm.hasSpine1 ? lm.pSpine1 : V3{0.f, 0.f, 0.f});
    lm.origin = refBase;
    if (lm.hasNeck && lm.hasPelvis) lm.U = Norm(Sub(lm.pNeck, lm.pPelvis), {0.f, 0.f, 1.f});
    else if (lm.hasNeck && lm.hasSpine1) lm.U = Norm(Sub(lm.pNeck, lm.pSpine1), {0.f, 0.f, 1.f});
    else if (lm.hasSpine2 && lm.hasSpine1) lm.U = Norm(Sub(lm.pSpine2, lm.pSpine1), {0.f, 0.f, 1.f});
    else {
      const bool zUp = std::fabs(refBase[2]) > std::fabs(refBase[1]);
      lm.U = zUp ? V3{0.f, 0.f, 1.f} : V3{0.f, 1.f, 0.f};
    }

    V3 leftRaw{-1.f, 0.f, 0.f};
    if (lm.hasBustL && lm.hasBustR) leftRaw = Sub(lm.pBustL, lm.pBustR);
    else if (lm.hasThighL && lm.hasThighR) leftRaw = Sub(lm.pThighL, lm.pThighR);
    leftRaw = Sub(leftRaw, Scale3(lm.U, Dot(leftRaw, lm.U)));
    lm.L = Norm(leftRaw, {-1.f, 0.f, 0.f});
    lm.F = Norm(Cross(lm.U, lm.L), {0.f, -1.f, 0.f});
    // Guarantee F points toward the FRONT of the chest (breasts are always in front of Spine1/Spine2).
    if (lm.hasBustL && lm.hasBustR && (lm.hasSpine1 || lm.hasSpine2)) {
      const V3 bustMid = Scale3(Add(lm.pBustL, lm.pBustR), 0.5f);
      const V3 spRef = lm.hasSpine2 ? lm.pSpine2 : lm.pSpine1;
      if (Dot(Sub(bustMid, spRef), lm.F) < 0.f) lm.F = Scale3(lm.F, -1.f);
    }
    lm.hasFrame = true;
    lm.hasMesh = !verts.empty();
    lm.restVerts = std::move(verts);

    // 4. Accumulate bust & arm bone weights per vertex.
    std::vector<float> wBustL(vc, 0.f), wBustR(vc, 0.f), wArm(vc, 0.f);
    for (size_t k = 0; k < vc; ++k) {
      const auto& bw = bws[k];
      for (int s = 0; s < 4; ++s) {
        const float w = bw.w[s];
        const int bi = bw.i[s];
        if (w <= 1e-4f || bi < 0 || size_t(bi) >= nBones) continue;
        const unsigned char role = boneRole[size_t(bi)];
        if (role == 1) wBustL[k] += w;
        else if (role == 2) wBustR[k] += w;
        else if (role == 4) wArm[k] += w;
      }
    }

    auto proj = [&](const V3& p) -> V3 {
      const V3 d = Sub(p, lm.origin);
      return {Dot(d, lm.L), Dot(d, lm.F), Dot(d, lm.U)};  // {left, fwd, up}
    };
    const V3 spine1P = lm.hasSpine1 ? proj(lm.pSpine1) : V3{0.f, 0.f, 0.16f};
    const V3 spine2P = lm.hasSpine2 ? proj(lm.pSpine2) : V3{0.f, 0.f, 0.28f};
    const V3 neckP   = lm.hasNeck   ? proj(lm.pNeck)   : V3{0.f, 0.f, 0.43f};
    const V3 bustLP  = lm.hasBustL  ? proj(lm.pBustL)  : V3{+0.045f, 0.04f, 0.30f};
    const V3 bustRP  = lm.hasBustR  ? proj(lm.pBustR)  : V3{-0.045f, 0.04f, 0.30f};

    // (a) Crotch apex in REST POSE (only on true body meshes, never cloth/skirts).
    //     Verified: both Yvonne & Lizhiyan have 0 vertices inside |x|<10mm; using |left|<16mm hits
    //     exact rest-pose crotch (Yvonne: dPel_lfu = (0.000, +0.008, -0.150)).
    if (lm.isTrueBodyMesh && lm.hasPelvis) {
      float minU = 1e9f;
      for (const auto& vp : lm.restVerts) {
        const V3 q = proj(vp);
        if (std::fabs(q[0]) < 0.016f && std::fabs(q[1]) < 0.065f && q[2] < -0.095f && q[2] > -0.205f) {
          if (q[2] < minU) minU = q[2];
        }
      }
      if (minU < 1e8f) {
        V3 sum{0.f, 0.f, 0.f};
        int cnt = 0;
        for (const auto& vp : lm.restVerts) {
          const V3 q = proj(vp);
          if (std::fabs(q[0]) < 0.016f && std::fabs(q[1]) < 0.065f && q[2] >= minU && q[2] <= minU + 0.006f) {
            sum = Add(sum, vp);
            ++cnt;
          }
        }
        if (cnt > 0) {
          lm.crotchApex = Scale3(sum, 1.f / float(cnt));
          lm.crotchDpel = proj(lm.crotchApex);
          lm.hasCrotch = true;
        }
      }
    }

    // (b) Left & right nipple apexes in REST POSE (with active BlendShapes applied!).
    {
      int cntWL = 0, cntWR = 0;
      float maxFL = -1e9f, maxFR = -1e9f;
      for (size_t k = 0; k < vc; ++k) {
        if (wBustL[k] > 0.20f && wBustL[k] >= wBustR[k]) {
          const V3 q = proj(lm.restVerts[k]);
          if (q[0] > 0.015f) { ++cntWL; if (q[1] > maxFL) maxFL = q[1]; }
        } else if (wBustR[k] > 0.20f && wBustR[k] > wBustL[k]) {
          const V3 q = proj(lm.restVerts[k]);
          if (q[0] < -0.015f) { ++cntWR; if (q[1] > maxFR) maxFR = q[1]; }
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
          const V3 q = proj(lm.restVerts[k]);
          if (q[1] <= spine2P[1] + 0.01f) continue;
          if (q[0] > 0.020f && q[0] < 0.16f && std::fabs(q[2] - bustLP[2]) < 0.085f) {
            if (q[1] > maxFL) maxFL = q[1];
          } else if (q[0] < -0.020f && q[0] > -0.16f && std::fabs(q[2] - bustRP[2]) < 0.085f) {
            if (q[1] > maxFR) maxFR = q[1];
          }
        }
      }

      if (maxFL > -1e8f && maxFR > -1e8f) {
        auto findNipplePeak = [&](bool isLeft, float maxF, float& ratioOut, bool& usedDensOut) -> std::pair<bool, V3> {
          ratioOut = 0.f;
          usedDensOut = false;
          std::vector<size_t> cap;
          V3 fSum{0.f, 0.f, 0.f};
          int fCnt = 0;
          for (size_t k = 0; k < vc; ++k) {
            const V3 q = proj(lm.restVerts[k]);
            const bool inSide = useWeights
                ? (isLeft ? (wBustL[k] > 0.20f && wBustL[k] >= wBustR[k] && q[0] > 0.015f)
                          : (wBustR[k] > 0.20f && wBustR[k] > wBustL[k] && q[0] < -0.015f))
                : (isLeft ? (wArm[k] <= 0.20f && q[0] > 0.020f && q[0] < 0.16f && std::fabs(q[2] - bustLP[2]) < 0.085f)
                          : (wArm[k] <= 0.20f && q[0] < -0.020f && q[0] > -0.16f && std::fabs(q[2] - bustRP[2]) < 0.085f));
            if (!inSide) continue;
            if (q[1] >= maxF - 0.004f) { fSum = Add(fSum, lm.restVerts[k]); ++fCnt; }
            if (q[1] >= maxF - 0.022f) cap.push_back(k);
          }
          if (fCnt == 0) return {false, {}};
          const V3 maxFAvg = Scale3(fSum, 1.f / float(fCnt));
          if (cap.size() >= 24) {
            if (cap.size() > 1200) {
              std::vector<size_t> sub;
              sub.reserve(1200);
              const size_t n = cap.size();
              for (size_t i = 0; i < 1200; ++i) sub.push_back(cap[(i * n) / 1200]);
              cap.swap(sub);
            }
            const size_t m = cap.size();
            constexpr float kRad2 = 0.0035f * 0.0035f;
            std::vector<int> dens(m, 0);
            int maxDens = 0;
            size_t bestIdx = 0;
            for (size_t i = 0; i < m; ++i) {
              const V3& pi = lm.restVerts[cap[i]];
              int d = 0;
              for (size_t j = 0; j < m; ++j) {
                const V3& pj = lm.restVerts[cap[j]];
                const float dx = pi[0] - pj[0], dy = pi[1] - pj[1], dz = pi[2] - pj[2];
                if (dx * dx + dy * dy + dz * dz <= kRad2) ++d;
              }
              dens[i] = d;
              if (d > maxDens) { maxDens = d; bestIdx = i; }
            }
            std::vector<int> tmp = dens;
            std::nth_element(tmp.begin(), tmp.begin() + m / 2, tmp.end());
            const int medianDens = tmp[m / 2];
            ratioOut = float(maxDens) / float((std::max)(medianDens, 1));
            if (maxDens >= 12 && ratioOut >= 2.2f) {
              const int thresh = int(0.85f * float(maxDens));
              const V3& peakPt = lm.restVerts[cap[bestIdx]];
              constexpr float kGuard2 = 0.015f * 0.015f;
              V3 dSum{0.f, 0.f, 0.f};
              int dCnt = 0;
              for (size_t i = 0; i < m; ++i) {
                if (dens[i] < thresh) continue;
                const V3& pi = lm.restVerts[cap[i]];
                const float dx = pi[0] - peakPt[0], dy = pi[1] - peakPt[1], dz = pi[2] - peakPt[2];
                if (dx * dx + dy * dy + dz * dz <= kGuard2) {
                  dSum = Add(dSum, pi);
                  ++dCnt;
                }
              }
              if (dCnt > 0) {
                usedDensOut = true;
                return {true, Scale3(dSum, 1.f / float(dCnt))};
              }
            }
          }
          return {true, maxFAvg};
        };

        float rL = 0.f, rR = 0.f;
        bool usedL = false, usedR = false;
        const auto pL = findNipplePeak(true, maxFL, rL, usedL);
        const auto pR = findNipplePeak(false, maxFR, rR, usedR);
        lm.nipDensRatioL = rL;
        lm.nipDensRatioR = rR;
        lm.nipUsedDensity = usedL || usedR;
        if (pL.first && pR.first) {
          lm.nippleL = pL.second;
          lm.nippleR = pR.second;
          if (lm.hasBustL) {
            const V3 d = Sub(lm.nippleL, lm.pBustL);
            lm.nipLdBL = {Dot(d, lm.L), Dot(d, lm.F), Dot(d, lm.U)};
          }
          if (lm.hasBustR) {
            const V3 d = Sub(lm.nippleR, lm.pBustR);
            lm.nipRdBR = {Dot(d, lm.L), Dot(d, lm.F), Dot(d, lm.U)};
          }
          lm.hasNipples = true;
        }
      }
    }

    // (c) Back surface AT the exact Spine1 wing-root height in REST POSE.
    const float torsoScale = (lm.hasNeck && lm.hasPelvis)
        ? std::clamp(Len(Sub(lm.pNeck, lm.pPelvis)) / 0.4313f, 0.72f, 1.25f)
        : 1.f;
    if (lm.hasSpine1) {
      const float targetBackU = spine1P[2] + 0.1189f * torsoScale;
      float minBackF = 1e9f;
      for (const auto& vp : lm.restVerts) {
        const V3 q = proj(vp);
        if (std::fabs(q[0]) < 0.045f && std::fabs(q[2] - targetBackU) < 0.025f && q[1] < spine1P[1]) {
          if (q[1] < minBackF) minBackF = q[1];
        }
      }
      if (minBackF < 1e8f) {
        V3 sum{0.f, 0.f, 0.f};
        int cnt = 0;
        for (const auto& vp : lm.restVerts) {
          const V3 q = proj(vp);
          if (std::fabs(q[0]) < 0.045f && std::fabs(q[2] - targetBackU) < 0.025f && q[1] <= minBackF + 0.008f) {
            sum = Add(sum, vp);
            ++cnt;
          }
        }
        if (cnt > 0) { lm.backSpine1 = Scale3(sum, 1.f / float(cnt)); lm.hasBack = true; }
      }
    }

    // (d) Neck cross-section AT the exact choker wearing height (+4.0cm above Bip001_Neck) in REST POSE.
    //     Uses 5th-95th percentile bounding midpoint (immune to uneven front/back vertex density).
    //     Verified: Yvonne at dz=+0.040m -> mid_y=+0.0083 vs neck_y=+0.0113 (d=-0.0030), rx=0.0281, ry=0.0293.
    if (lm.hasNeck && lm.isTrueBodyMesh) {
      const float targetU = neckP[2] + 0.040f * torsoScale;
      std::vector<float> qLs, qFs;
      for (const auto& vp : lm.restVerts) {
        const V3 q = proj(vp);
        if (std::fabs(q[0]) < 0.048f && std::fabs(q[1] - neckP[1]) < 0.055f &&
            std::fabs(q[2] - targetU) < 0.006f) {
          qLs.push_back(q[0]);
          qFs.push_back(q[1]);
        }
      }
      if (qLs.size() >= 10) {
        std::sort(qLs.begin(), qLs.end());
        std::sort(qFs.begin(), qFs.end());
        const size_t lo = qLs.size() * 5 / 100;
        const size_t hi = qLs.size() - 1 - lo;
        const float minL = qLs[lo], maxL = qLs[hi];
        const float minF = qFs[lo], maxF = qFs[hi];
        const float rx = 0.5f * (maxL - minL);
        const float ry = 0.5f * (maxF - minF);
        const float midL = 0.5f * (minL + maxL);
        const float midF = 0.5f * (minF + maxF);
        lm.neckCenter = Add(lm.origin, Add(Scale3(lm.L, midL), Add(Scale3(lm.F, midF), Scale3(lm.U, targetU))));
        lm.neckRx = std::clamp(rx, 0.018f, 0.050f);
        lm.neckRy = std::clamp(ry, 0.018f, 0.050f);
        lm.neckRadius = (std::max)(lm.neckRx, lm.neckRy);
        lm.hasNeckSurface = true;
      }
    }

    Log("[GLOBAL-ATTACH-AUTOALIGN-DIAG] mode=rest-bp body=%s trueBody=%d vc=%zu shapes=%d bustW=(%d,%d) nipMode=%s(%.1f,%.1f) nipL_dBL=(%.4f,%.4f,%.4f) nipR_dBR=(%.4f,%.4f,%.4f) crotch_dPel=(%.4f,%.4f,%.4f) neckR=(%.4f,%.4f)",
        lm.bodyMeshName.c_str(), int(lm.isTrueBodyMesh), vc, lm.activeShapesApplied,
        lm.bustVertsL, lm.bustVertsR,
        lm.nipUsedDensity ? "dens" : "maxF", lm.nipDensRatioL, lm.nipDensRatioR,
        lm.nipLdBL[0], lm.nipLdBL[1], lm.nipLdBL[2],
        lm.nipRdBR[0], lm.nipRdBR[1], lm.nipRdBR[2],
        lm.crotchDpel[0], lm.crotchDpel[1], lm.crotchDpel[2],
        lm.hasNeckSurface ? lm.neckRx : 0.f, lm.hasNeckSurface ? lm.neckRy : 0.f);
  } catch (...) {}

  return lm;
}

// Lightweight bind-pose-only frame extraction for mount-time dual-breast bindpose synthesis.
// Reads ONLY meshBindPoses + smrBonesGet (zero vertex/normal/boneWeight copies, zero BlendShapes, zero O(N^2) scan).
inline BodyLandmarks ScanTargetBindFrameOnly(const AccessoryInstance& inst) noexcept {
  BodyLandmarks lm;
  void* bestSmr = nullptr;
  void* bestMesh = nullptr;
  bool bestIsBody = false;
  std::string bestName;
  if (!FindBestBodySmr(inst, bestSmr, bestMesh, bestIsBody, bestName, nullptr)) return lm;
  lm.isTrueBodyMesh = bestIsBody;
  lm.bodyMeshName = bestName;
  try {
    auto bpObj = Ref::Make(Call(UnityApi::meshBindPoses, bestMesh), false);
    auto bObj = Ref::Make(Call(UnityApi::smrBonesGet, bestSmr), false);
    size_t bpc = 0, bc = 0;
    if (!bpObj.Get() || !bObj.Get() ||
        !ArrayLength(bpObj.Get(), &bpc) || !ArrayLength(bObj.Get(), &bc) ||
        bpc == 0 || bc == 0)
      return lm;
    const auto bps = RuntimeShapes::Array<M4>(bpObj.Get(), bpc);
    const auto bones = RuntimeShapes::Array<void*>(bObj.Get(), bc);
    const size_t nBones = (std::min)(bpc, bc);
    lm.bodyBones.assign(bones.begin(), bones.begin() + nBones);
    lm.bodyBindPoses.assign(bps.begin(), bps.begin() + nBones);

    auto boneRestPos = [&](size_t bi, V3& out) -> bool {
      M4 inv{};
      if (!Invert4x4(bps[bi], inv)) return false;
      out = {inv[12], inv[13], inv[14]};
      return Finite3(out);
    };
    for (size_t b = 0; b < nBones; ++b) {
      const std::string bn = ObjectNameLower(bones[b]);
      if (lm.idxPelvis < 0 && bn == "bip001_pelvis") lm.idxPelvis = int(b);
      else if (lm.idxSpine1 < 0 && bn == "bip001_spine1") lm.idxSpine1 = int(b);
      else if (lm.idxSpine2 < 0 && bn == "bip001_spine2") lm.idxSpine2 = int(b);
      else if (lm.idxNeck < 0 && bn == "bip001_neck") lm.idxNeck = int(b);
      else if (lm.idxHead < 0 && bn == "bip001_head") lm.idxHead = int(b);
      if (lm.idxBustL < 0 && IsLeftBustBone(bn)) lm.idxBustL = int(b);
      else if (lm.idxBustR < 0 && IsRightBustBone(bn)) lm.idxBustR = int(b);
      if (!lm.hasThighL && bn == "bip001_l_thigh") lm.hasThighL = boneRestPos(b, lm.pThighL);
      else if (!lm.hasThighR && bn == "bip001_r_thigh") lm.hasThighR = boneRestPos(b, lm.pThighR);
    }
    if (lm.idxPelvis >= 0) lm.hasPelvis = boneRestPos(size_t(lm.idxPelvis), lm.pPelvis);
    if (lm.idxSpine1 >= 0) lm.hasSpine1 = boneRestPos(size_t(lm.idxSpine1), lm.pSpine1);
    if (lm.idxSpine2 >= 0) lm.hasSpine2 = boneRestPos(size_t(lm.idxSpine2), lm.pSpine2);
    if (lm.idxNeck >= 0)   lm.hasNeck   = boneRestPos(size_t(lm.idxNeck),   lm.pNeck);
    if (lm.idxHead >= 0)   lm.hasHead   = boneRestPos(size_t(lm.idxHead),   lm.pHead);
    if (lm.idxBustL >= 0)  lm.hasBustL  = boneRestPos(size_t(lm.idxBustL),  lm.pBustL);
    if (lm.idxBustR >= 0)  lm.hasBustR  = boneRestPos(size_t(lm.idxBustR),  lm.pBustR);

    const V3 refBase = lm.hasPelvis ? lm.pPelvis : (lm.hasSpine1 ? lm.pSpine1 : V3{0.f, 0.f, 0.f});
    lm.origin = refBase;
    if (lm.hasNeck && lm.hasPelvis) lm.U = Norm(Sub(lm.pNeck, lm.pPelvis), {0.f, 0.f, 1.f});
    else if (lm.hasNeck && lm.hasSpine1) lm.U = Norm(Sub(lm.pNeck, lm.pSpine1), {0.f, 0.f, 1.f});
    else if (lm.hasSpine2 && lm.hasSpine1) lm.U = Norm(Sub(lm.pSpine2, lm.pSpine1), {0.f, 0.f, 1.f});
    else {
      const bool zUp = std::fabs(refBase[2]) > std::fabs(refBase[1]);
      lm.U = zUp ? V3{0.f, 0.f, 1.f} : V3{0.f, 1.f, 0.f};
    }
    V3 leftRaw{-1.f, 0.f, 0.f};
    if (lm.hasBustL && lm.hasBustR) leftRaw = Sub(lm.pBustL, lm.pBustR);
    else if (lm.hasThighL && lm.hasThighR) leftRaw = Sub(lm.pThighL, lm.pThighR);
    leftRaw = Sub(leftRaw, Scale3(lm.U, Dot(leftRaw, lm.U)));
    lm.L = Norm(leftRaw, {-1.f, 0.f, 0.f});
    lm.F = Norm(Cross(lm.U, lm.L), {0.f, -1.f, 0.f});
    if (lm.hasBustL && lm.hasBustR && (lm.hasSpine1 || lm.hasSpine2)) {
      const V3 bustMid = Scale3(Add(lm.pBustL, lm.pBustR), 0.5f);
      const V3 spRef = lm.hasSpine2 ? lm.pSpine2 : lm.pSpine1;
      if (Dot(Sub(bustMid, spRef), lm.F) < 0.f) lm.F = Scale3(lm.F, -1.f);
    }
    lm.hasFrame = true;
    lm.hasMesh = true;
  } catch (...) {}
  return lm;
}

// Inspect accessory Mesh once during MountAccessory to detect dual-breast parts, compute exact
// per-side nipple anchor pivots, and synthesize rest-pose bindposes from the active body SMR.
inline void AnalyzeAccessoryMesh(AccessoryInstance& inst) noexcept {
  inst.bustLSlot = -1;
  inst.bustRSlot = -1;
  inst.pivotL = inst.pivot;
  inst.pivotR = inst.pivot;
  if (!inst.part) return;
  for (size_t i = 0; i < inst.part->bones.size(); ++i) {
    if (inst.bustLSlot < 0 && IsLeftBustBone(inst.part->bones[i])) inst.bustLSlot = int(i);
    if (inst.bustRSlot < 0 && IsRightBustBone(inst.part->bones[i])) inst.bustRSlot = int(i);
  }
  if (inst.bustLSlot < 0 || inst.bustRSlot < 0) {
    inst.bustLSlot = -1;
    inst.bustRSlot = -1;
    return;
  }
  if (!inst.part->bones.empty()) {
    const auto b0 = LeafLower(inst.part->bones[0]);
    if (b0.find("spine") != std::string::npos && inst.part->bones.size() >= 4) {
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

  // 2. Anchor pivots directly at the exact Yvonne baseline nipple point relative to source bust bindposes.
  inst.pivotL = boxCtrL;
  inst.pivotR = boxCtrR;
  if (size_t(inst.bustLSlot) < inst.basePoses.size() && size_t(inst.bustRSlot) < inst.basePoses.size()) {
    M4 invSrcL{}, invSrcR{};
    if (Invert4x4(inst.basePoses[size_t(inst.bustLSlot)], invSrcL) &&
        Invert4x4(inst.basePoses[size_t(inst.bustRSlot)], invSrcR)) {
      const V3 srcBL{invSrcL[12], invSrcL[13], invSrcL[14]};
      const V3 srcBR{invSrcR[12], invSrcR[13], invSrcR[14]};
      const bool zUpMesh = std::fabs(srcBL[2]) > std::fabs(srcBL[1]);
      const V3 eU = zUpMesh ? V3{0.f, 0.f, 1.f} : V3{0.f, 1.f, 0.f};
      V3 eLraw = Sub(srcBL, srcBR);
      eLraw = Sub(eLraw, Scale3(eU, Dot(eLraw, eU)));
      if (Len(eLraw) > 0.02f) {
        const V3 eL = Norm(eLraw, {-1.f, 0.f, 0.f});
        const V3 eF = Norm(Cross(eU, eL), zUpMesh ? V3{0.f, -1.f, 0.f} : V3{0.f, 0.f, 1.f});
        const V3 expNipL = Add(srcBL, Add(Scale3(eL, +0.0280f), Add(Scale3(eF, 0.0704f), Scale3(eU, 0.0372f))));
        const V3 expNipR = Add(srcBR, Add(Scale3(eL, -0.0280f), Add(Scale3(eF, 0.0704f), Scale3(eU, 0.0372f))));
        if (!hasBoxL || Len(Sub(boxCtrL, expNipL)) < 0.048f) inst.pivotL = expNipL;
        if (!hasBoxR || Len(Sub(boxCtrR, expNipR)) < 0.048f) inst.pivotR = expNipR;
      }
    }
  }
  inst.pivot = Scale3(Add(inst.pivotL, inst.pivotR), 0.5f);

  // 3. Synthesize target-character bindposes from the active body SMR's rest-pose bindposes (fallback to live only if unavailable).
  const auto lm = ScanTargetBindFrameOnly(inst);
  if (!SynthesizeDualBreastBindposes(inst, lm.hasMesh ? &lm : nullptr, false)) {
    SynthesizeDualBreastBindposes(inst, nullptr, true);
    inst.bustRestPending = true;  // UpdateAccessory retries once the body is on screen
  }
}

inline void RetryDualBreastRestPose(AccessoryInstance& inst) noexcept {
  const auto lm = ScanTargetBindFrameOnly(inst);
  if (lm.hasMesh && SynthesizeDualBreastBindposes(inst, &lm, false) && inst.part)
    Log("[EFF-EX-ACCESSORY-REST] part=%s body=%s tries=%d", inst.part->part.c_str(), lm.bodyMeshName.c_str(),
        inst.bustRestTries);
}

inline int DetectZone(const AccessoryInstance& inst) noexcept {
  // 1=crotch, 2=breast, 3=back, 4=neck, 5=head, 6=limb
  if (inst.bustLSlot >= 0 && inst.bustRSlot >= 0) return 2;
  if (!inst.part || inst.part->bones.empty()) return 1;
  const auto b0 = LeafLower(inst.part->bones[0]);
  if (b0.find("neck") != std::string::npos) return 4;
  if (b0.find("head") != std::string::npos) return 5;
  if (b0.find("spine1") != std::string::npos || b0.find("spine2") != std::string::npos) return 3;
  if (b0.find("pelvis") != std::string::npos) return 1;
  for (const auto& b : inst.part->bones) {
    const auto lo = LeafLower(b);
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
    if (LeafLower(inst.part->bones[i]).find(token) != std::string::npos) return int(i);
  }
  return -1;
}

// Convert a REST-POSE body point directly into the accessory's bindpose mesh space via bone slot `accSlot`.
inline bool RestBodyToAccessoryMesh(const AccessoryInstance& inst, const BodyLandmarks& lm,
                                    int accSlot, int fallbackBodyIdx, const V3& restPt, V3& meshOut) noexcept {
  if (accSlot < 0 || size_t(accSlot) >= inst.basePoses.size() || size_t(accSlot) >= inst.boundBones.size())
    return false;
  int bodyIdx = lm.FindBodyBone(inst.boundBones[size_t(accSlot)].Get());
  if (bodyIdx < 0) bodyIdx = fallbackBodyIdx;
  if (bodyIdx < 0 || size_t(bodyIdx) >= lm.bodyBindPoses.size()) return false;
  M4 invAccBp{};
  if (!Invert4x4(inst.basePoses[size_t(accSlot)], invAccBp)) return false;
  const V3 boneLocal = MulPoint(lm.bodyBindPoses[size_t(bodyIdx)], restPt);
  meshOut = MulPoint(invAccBp, boneLocal);
  return Finite3(meshOut);
}

inline void ClampPos(V3& p) noexcept {
  for (int c = 0; c < 3; ++c) p[c] = std::isfinite(p[c]) ? std::clamp(p[c], -0.60f, 0.60f) : 0.f;
}

}  // namespace AccessoryAlign

bool AccessoryIsDualBreast(const AccessoryInstance& inst) noexcept {
  return inst.bustLSlot >= 0 && inst.bustRSlot >= 0;
}

AccessoryAlignResult AutoAlignAccessory(AccessoryInstance& inst,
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
      if (!lm.hasMesh || !lm.hasNipples) {
        out.fallback = true;
        out.note = lm.hasMesh ? "chest apex not detected" : "body mesh unreadable (skeleton fallback)";
        out.ok = true;
        out.pos = {0.f, 0.f, 0.f};
        out.scale = {1.f, 1.f, 1.f};
        return out;
      }
      // Refresh dual-breast basePoses cleanly from the active body SMR's rest-pose bindposes so any
      // earlier mount-time fallback or outfit change never leaves a stale tilted rotation!
      AccessoryAlign::SynthesizeDualBreastBindposes(inst, &lm, false);

      AccessoryAlign::V3 targetMeshL{}, targetMeshR{};
      if (!AccessoryAlign::RestBodyToAccessoryMesh(inst, lm, inst.bustLSlot, lm.idxBustL, lm.nippleL, targetMeshL) ||
          !AccessoryAlign::RestBodyToAccessoryMesh(inst, lm, inst.bustRSlot, lm.idxBustR, lm.nippleR, targetMeshR)) {
        out.note = "breast bindpose unavailable";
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
      out.note = (lm.activeShapesApplied > 0) ? "rest-bp+shapes dual-nipple" : "rest-bp dual-nipple";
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
      const bool zUpMesh = std::fabs(srcPelvis[2]) > std::fabs(srcPelvis[1]);
      // Yvonne rest-pose crotch (|left|<16mm, lowest 6mm): dPel_lfu = (0.000, +0.0080, -0.1504).
      const AccessoryAlign::V3 srcCrotch = zUpMesh
          ? AccessoryAlign::V3{srcPelvis[0], srcPelvis[1] - 0.0080f, srcPelvis[2] - 0.1504f}
          : AccessoryAlign::V3{srcPelvis[0], srcPelvis[1] - 0.1504f, srcPelvis[2] + 0.0080f};

      if (lm.hasCrotch) {
        AccessoryAlign::V3 targetCrotchMesh{};
        if (AccessoryAlign::RestBodyToAccessoryMesh(inst, lm, slot, lm.idxPelvis, lm.crotchApex, targetCrotchMesh)) {
          out.pos = AccessoryAlign::Sub(targetCrotchMesh, srcCrotch);
          out.pos[0] = 0.f;
          if (zUpMesh) {
            out.pos[1] = std::clamp(out.pos[1], -0.018f, 0.018f);
            out.pos[2] = std::clamp(out.pos[2], -0.025f, 0.025f);
          } else {
            out.pos[1] = std::clamp(out.pos[1], -0.025f, 0.025f);
            out.pos[2] = std::clamp(out.pos[2], -0.018f, 0.018f);
          }
          out.rot = {0.f, 0.f, 0.f};
          out.scale = {1.f, 1.f, 1.f};
          out.ok = true;
          out.note = "rest-bp crotch-apex";
          return out;
        }
      }
      if (lm.hasNeck && lm.hasPelvis) {
        const float ratio = std::clamp(AccessoryAlign::Len(AccessoryAlign::Sub(lm.pNeck, lm.pPelvis)) / 0.4313f, 0.75f, 1.20f);
        const float dy = std::clamp((1.f - ratio) * 0.1504f, -0.025f, 0.025f);
        out.pos = zUpMesh ? AccessoryAlign::V3{0.f, 0.f, dy} : AccessoryAlign::V3{0.f, dy, 0.f};
        out.scale = {1.f, 1.f, 1.f};
        out.ok = true;
        out.fallback = true;
        out.note = "skeleton torso-ratio";
        return out;
      }
      {
        AccessoryAlign::V3 livePel{}, liveNck{};
        if (AccessoryAlign::ReadWorldPos(rig.pelvis, livePel) && AccessoryAlign::ReadWorldPos(rig.neck, liveNck)) {
          const float ratio = std::clamp(AccessoryAlign::Len(AccessoryAlign::Sub(liveNck, livePel)) / 0.4313f, 0.75f, 1.20f);
          const float dy = std::clamp((1.f - ratio) * 0.1504f, -0.025f, 0.025f);
          out.pos = zUpMesh ? AccessoryAlign::V3{0.f, 0.f, dy} : AccessoryAlign::V3{0.f, dy, 0.f};
          out.scale = {1.f, 1.f, 1.f};
          out.ok = true;
          out.fallback = true;
          out.note = "skeleton live-torso-ratio";
          return out;
        }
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
      // Yvonne rest-pose back surface at Spine1 + 0.1189m: dSp1_lfu = (0, -0.0676, +0.1269).
      const AccessoryAlign::V3 srcBack = zUpMesh
          ? AccessoryAlign::V3{srcSpine[0], srcSpine[1] + 0.0676f, srcSpine[2] + 0.1269f}
          : AccessoryAlign::V3{srcSpine[0], srcSpine[1] + 0.1269f, srcSpine[2] - 0.0676f};
      if (lm.hasBack) {
        AccessoryAlign::V3 targetBackMesh{};
        if (AccessoryAlign::RestBodyToAccessoryMesh(inst, lm, slot, lm.idxSpine1, lm.backSpine1, targetBackMesh)) {
          out.pos = AccessoryAlign::Sub(targetBackMesh, srcBack);
          out.pos[0] = 0.f;
          AccessoryAlign::ClampPos(out.pos);
          out.scale = {1.f, 1.f, 1.f};
          out.ok = true;
          out.note = "rest-bp back-surface";
          return out;
        }
      }
      out.pos = {0.f, 0.f, 0.f};
      out.scale = {1.f, 1.f, 1.f};
      out.ok = true;
      out.fallback = true;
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
        // Yvonne rest-pose neck bounding midpoint at dz=+0.040m above Bip001_Neck: mid_y=+0.0083 vs neck_y=+0.0113 (d=-0.0030).
        const AccessoryAlign::V3 srcNeckRef = zUpMesh
            ? AccessoryAlign::V3{srcNeck[0], srcNeck[1] - 0.0030f, srcNeck[2] + 0.0400f}
            : AccessoryAlign::V3{srcNeck[0], srcNeck[1] + 0.0400f, srcNeck[2] + 0.0030f};
        AccessoryAlign::V3 targetNeckMesh{};
        if (AccessoryAlign::RestBodyToAccessoryMesh(inst, lm, slot, lm.idxNeck, lm.neckCenter, targetNeckMesh)) {
          out.pos = AccessoryAlign::Sub(targetNeckMesh, srcNeckRef);
          out.pos[0] = 0.f;
          if (zUpMesh) {
            out.pos[1] = std::clamp(out.pos[1], -0.016f, 0.016f);
            out.pos[2] = std::clamp(out.pos[2], -0.010f, 0.010f);
          } else {
            out.pos[1] = std::clamp(out.pos[1], -0.010f, 0.010f);
            out.pos[2] = std::clamp(out.pos[2], -0.016f, 0.016f);
          }
          // Inner-ring envelope scaling against C0_Choker_W0 clearance (rx=0.0290, ry=0.0308) / Yvonne (0.0281, 0.0293).
          const float sReq = (std::max)(lm.neckRx / 0.0285f, lm.neckRy / 0.0295f);
          float s = 1.f;
          if (sReq > 1.02f) s = std::clamp(sReq * 1.02f, 1.f, 1.28f);
          else if (sReq < 0.92f) s = std::clamp(sReq * 1.02f, 0.80f, 1.f);
          out.scale = {s, s, s};
          out.ok = true;
          out.note = "rest-bp neck-envelope";
          return out;
        }
      }
      out.pos = {0.f, 0.f, 0.f};
      out.scale = {1.f, 1.f, 1.f};
      out.ok = true;
      out.fallback = true;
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
        if (AccessoryAlign::RestBodyToAccessoryMesh(inst, lm, slot, lm.idxHead, lm.pHead, targetHeadMesh)) {
          out.pos = AccessoryAlign::Sub(targetHeadMesh, srcHead);
          out.pos[0] = 0.f;
          AccessoryAlign::ClampPos(out.pos);
          out.scale = {1.f, 1.f, 1.f};
          out.ok = true;
          out.note = "rest-bp head-anchor";
          return out;
        }
      }
      out.pos = {0.f, 0.f, 0.f};
      out.scale = {1.f, 1.f, 1.f};
      out.ok = true;
      out.fallback = true;
      out.note = "skeleton head-default";
      return out;
    }

    // 6. Limb rings (thigh / calf / forearm / upperarm)
    out.zone = "limb";
    const int slot = 0;
    if (lm.hasMesh && size_t(slot) < inst.boundBones.size() && size_t(slot) < inst.basePoses.size()) {
      const int bodyIdx = lm.FindBodyBone(inst.boundBones[0].Get());
      if (bodyIdx >= 0 && size_t(bodyIdx) < lm.bodyBindPoses.size()) {
        AccessoryAlign::M4 invBodyBp{};
        if (AccessoryAlign::Invert4x4(lm.bodyBindPoses[size_t(bodyIdx)], invBodyBp)) {
          const auto accRest = AccessoryAlign::MulPoint(AccessoryMath::Mul(invBodyBp, inst.basePoses[0]), inst.pivot);
          AccessoryAlign::V3 sum{0.f, 0.f, 0.f};
          int cnt = 0;
          for (const auto& vp : lm.restVerts) {
            if (AccessoryAlign::Len(AccessoryAlign::Sub(vp, accRest)) < 0.08f) {
              sum = AccessoryAlign::Add(sum, vp);
              ++cnt;
            }
          }
          if (cnt >= 10) {
            const auto limbCtr = AccessoryAlign::Scale3(sum, 1.f / float(cnt));
            AccessoryAlign::V3 targetMesh{};
            if (AccessoryAlign::RestBodyToAccessoryMesh(inst, lm, slot, bodyIdx, limbCtr, targetMesh)) {
              out.pos = AccessoryAlign::Sub(targetMesh, inst.pivot);
              AccessoryAlign::ClampPos(out.pos);
              out.scale = {1.f, 1.f, 1.f};
              out.ok = true;
              out.note = "rest-bp limb-centroid";
              return out;
            }
          }
        }
      }
    }
    out.pos = {0.f, 0.f, 0.f};
    out.scale = {1.f, 1.f, 1.f};
    out.ok = true;
    out.fallback = true;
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
