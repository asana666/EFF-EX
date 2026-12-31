#pragma once
#include "eiem_leg_fit.h"
// EFF-EX module (ported onto upstream v2.0.32; included in TU6 eff_runtime_surface.cpp).
namespace Entry {

namespace RuntimeBodySculpt {
// Local copies of RuntimeBones::SameRotation / RuntimeGameBones::OnMainThread: this module lives
// in TU5 (demand) in the split build, so it cannot reach TU7's non-exported helpers.
inline bool SameRotationEx(const EiemAuthorBoneAnimation::Rotation& a,const EiemAuthorBoneAnimation::Rotation& b) noexcept {
  const auto sign = a[0]*b[0] + a[1]*b[1] + a[2]*b[2] + a[3]*b[3] < 0 ? -1.f : 1.f;
  for (size_t i = 0; i < a.size(); ++i)
    if (std::abs(a[i] - sign*b[i]) > 1e-6f) return false;
  return true;
}
inline bool OnMainThreadEx() noexcept { return RuntimeShapes::enabled && UnityApi::OnMainThreadFast(); }
using RuntimeShapes::Alive;
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;
using EiemAuthorBoneAnimation::Rotation;
using EiemAuthorBoneAnimation::TransformSample;

// Live character bone sculpting runtime:
// - Discovers all live character skeletons (open world, preview UI, standalone clones, timeline).
// - Resolves semantic bone groups (bust, glute, waist, head, thighs, calves, pelvis, clavicles, root)
//   AND arbitrary custom bone selectors (exact path or **/suffix).
// - Applies TRS overrides AFTER Animator + IK + BeyondBoneCloth:
//     * BeforeCloth() temporarily restores localPosition offsets before ClothUpdate so physics never drifts.
//     * AfterCloth() immediately re-applies our sculpted TRS after ClothUpdate / MagicaCloth!
//     * Frame() applies in TailGameLoop.LateUpdate (covering frames/preview where ClothUpdate ran earlier).
// - Leg length additionally re-plants the feet per frame (eiem_leg_fit.h). That correction is a separate
//   top layer: ReleaseLegFit() peels it off before anything else reads or writes the same bones, and
//   BeforeIk() / AfterIk() let the game's foot IK solve on its own leg length instead of ours.
// - Snapshots native baselines per Transform* and restores cleanly on disable, reset, or F11.

struct BoneDelta {
  std::array<float, 3> scaleMul{1.f, 1.f, 1.f};
  std::array<float, 3> posAdd{0.f, 0.f, 0.f};
  std::array<float, 3> rotEulerDeg{0.f, 0.f, 0.f};
  bool counterScaleChildren = false;

  bool IsNeutral() const {
    using EiemGlobalMaterials::Nearly;
    return Nearly(scaleMul[0], 1.f) && Nearly(scaleMul[1], 1.f) && Nearly(scaleMul[2], 1.f) &&
           Nearly(posAdd[0], 0.f) && Nearly(posAdd[1], 0.f) && Nearly(posAdd[2], 0.f) &&
           Nearly(rotEulerDeg[0], 0.f) && Nearly(rotEulerDeg[1], 0.f) && Nearly(rotEulerDeg[2], 0.f);
  }
};

struct TrackedBone {
  Ref transform;
  std::array<float, 3> basePos{0.f, 0.f, 0.f};
  Rotation baseRot{0.f, 0.f, 0.f, 1.f};
  std::array<float, 3> baseScale{1.f, 1.f, 1.f};
  std::array<float, 3> appliedPos{0.f, 0.f, 0.f};
  Rotation appliedRot{0.f, 0.f, 0.f, 1.f};
  std::array<float, 3> appliedScale{1.f, 1.f, 1.f};
  bool wrotePos = false;
  bool wroteRot = false;
  bool wroteScale = false;
  bool activeThisPass = false;
};

struct BoneNode {
  Ref transform;
  std::string name;
  std::string lowerName;
  std::string parentName;
  std::string relPath;
  void* parentPtr = nullptr;
  bool skinned = false;
};

struct CachedRig {
  Ref root;
  Ref rootTransform;
  std::string character;
  bool isPreview = false;
  std::vector<BoneNode> nodes;
  std::unordered_map<void*, size_t> ptrToIndex;
  std::unordered_map<std::string, std::vector<size_t>> byLowerName;
  std::unordered_map<std::string, size_t> byRelPath;
  // Semantic bone indices for fast per-frame evaluation
  size_t rootScaleIdx = size_t(-1); // Prefer "Root" (parent of Bip001, at ground y=0, never animated!)
  size_t bipRootIdx = size_t(-1);   // Bip001
  size_t pelvisIdx = size_t(-1);
  size_t spineIdx = size_t(-1);
  size_t spine1Idx = size_t(-1);
  size_t spine2Idx = size_t(-1);
  size_t neckIdx = size_t(-1);
  size_t headIdx = size_t(-1);
  size_t clavicleL = size_t(-1), clavicleR = size_t(-1);
  size_t upperArmL = size_t(-1), upperArmR = size_t(-1);
  size_t thighL = size_t(-1), thighR = size_t(-1);
  size_t thighTwistL = size_t(-1), thighTwistR = size_t(-1);
  size_t thighTwist1L = size_t(-1), thighTwist1R = size_t(-1);
  size_t calfL = size_t(-1), calfR = size_t(-1);
  size_t footL = size_t(-1), footR = size_t(-1);
  std::vector<size_t> bustL, bustR;
  std::vector<size_t> gluteL, gluteR;
  // Computed longitudinal axis index (0=X,1=Y,2=Z) per bone
  int spineAxis = 0, spine1Axis = 0, spine2Axis = 0;
  int pelvisAxis = 0, thighAxis = 0, calfAxis = 0, clavAxisL = 0, clavAxisR = 0;
  // Leg length: the lifted bone and, per side, the bones below it down to the foot
  size_t legLiftIdx = size_t(-1);
  std::array<std::vector<size_t>, 2> legChains;
  // Pre-resolved active plan for current config revision
  uint64_t planRevision = 0;
  std::vector<std::pair<size_t, BoneDelta>> plan;
  float legLength = 1.f;                  // Active leg length; 1 = feet need no correction
  float legPartLength = 1.f;              // Share of it carried by Thigh and by Calf
};

// Leg-length foot correction currently written to one bone, on top of whatever the plan wrote.
struct LegFitWrite {
  Ref transform;
  void* ptr = nullptr;
  bool position = false;                  // false: rotation
  std::array<float, 3> basePos{0.f, 0.f, 0.f}, appliedPos{0.f, 0.f, 0.f};
  Rotation baseRot{0.f, 0.f, 0.f, 1.f}, appliedRot{0.f, 0.f, 0.f, 1.f};
};

std::unordered_map<void*, CachedRig> rigs;
std::vector<LegFitWrite> legFitWrites;
std::unordered_map<void*, void*> ikSolverRigs;  // BipedIK -> rig root (null: not one of ours)
bool anyLegFit = false;
std::unordered_map<void*, TrackedBone> tracked;
uint64_t catalogGeneration = 0;
uint64_t lastStudioRev = 0;
uint64_t lastIniRev = 0;
uint64_t lastOwnerRev = ~uint64_t(0);
uint64_t lastCloneRev = ~uint64_t(0);
uint64_t lastSceneRev = ~uint64_t(0);
uint64_t autoScanOwnerRev = ~uint64_t(0);
ULONGLONG autoScanAt = 0;
uint64_t combinedPlanRev = 1;
uint64_t lastLoggedPlanRev = 0;
bool lastHidden = false;
bool anyActivePlan = false;
bool methodsReady = false;
EiemBodySculpt::Config cachedConfig;

struct LocalApi {
  void *getPos = nullptr, *getRot = nullptr, *getScale = nullptr;
  void *setPos = nullptr, *setRot = nullptr, *setScale = nullptr;
  void *parent = nullptr;
} api;

bool EnsureApi() noexcept {
  if (methodsReady) return true;
  try {
    auto transform = RuntimeShapes::api.transformClass;
    if (!transform) return false;
    LocalApi next;
    next.getPos = Exact(transform, "get_localPosition", {}, "UnityEngine.Vector3", false);
    next.getRot = Exact(transform, "get_localRotation", {}, "UnityEngine.Quaternion", false);
    next.getScale = Exact(transform, "get_localScale", {}, "UnityEngine.Vector3", false);
    next.setPos = Exact(transform, "set_localPosition", {"UnityEngine.Vector3"}, "System.Void", false);
    next.setRot = Exact(transform, "set_localRotation", {"UnityEngine.Quaternion"}, "System.Void", false);
    next.setScale = Exact(transform, "set_localScale", {"UnityEngine.Vector3"}, "System.Void", false);
    next.parent = Exact(transform, "get_parent", {}, "UnityEngine.Transform", false);
    if (!next.getPos || !next.getRot || !next.getScale || !next.setPos || !next.setRot || !next.setScale || !next.parent)
      return false;
    api = next;
    methodsReady = true;
    return true;
  } catch (...) {
    return false;
  }
}

inline bool SameVec3(const std::array<float, 3>& a, const std::array<float, 3>& b, float eps = 1e-4f) {
  return std::fabs(a[0] - b[0]) <= eps && std::fabs(a[1] - b[1]) <= eps && std::fabs(a[2] - b[2]) <= eps;
}

inline Rotation EulerDegToQuat(const std::array<float, 3>& deg) {
  constexpr float kHalfRad = 0.00872664626f;
  const float x = deg[0] * kHalfRad, y = deg[1] * kHalfRad, z = deg[2] * kHalfRad;
  const Rotation qx{std::sin(x), 0.f, 0.f, std::cos(x)};
  const Rotation qy{0.f, std::sin(y), 0.f, std::cos(y)};
  const Rotation qz{0.f, 0.f, std::sin(z), std::cos(z)};
  return EiemAuthorBoneAnimation::Multiply(EiemAuthorBoneAnimation::Multiply(qy, qx), qz);
}

inline std::array<float, 3> RootDeltaToParentLocal(void* rootT, void* parentT,
                                                   const std::array<float, 3>& rootDelta) {
  if (!Alive(rootT) || !Alive(parentT) || !RuntimeShapes::api.localToWorld || !RuntimeShapes::api.worldToLocal)
    return rootDelta;
  try {
    const auto r2w = Scalar<std::array<float, 16>>(RuntimeShapes::api.localToWorld, rootT);
    const auto w2p = Scalar<std::array<float, 16>>(RuntimeShapes::api.worldToLocal, parentT);
    // Unity Matrix4x4 is column-major: m[col*4 + row]
    auto mulDir = [](const std::array<float, 16>& m, const std::array<float, 3>& v) -> std::array<float, 3> {
      return {
        m[0] * v[0] + m[4] * v[1] + m[8] * v[2],
        m[1] * v[0] + m[5] * v[1] + m[9] * v[2],
        m[2] * v[0] + m[6] * v[1] + m[10] * v[2]
      };
    };
    const auto worldDir = mulDir(r2w, rootDelta);
    const auto localDir = mulDir(w2p, worldDir);
    for (float c : localDir) if (!std::isfinite(c) || std::fabs(c) > 20.f) return rootDelta;
    return localDir;
  } catch (...) {
    return rootDelta;
  }
}

inline int DetectLongAxis(const CachedRig& rig, size_t boneIdx, size_t childIdx, int fallbackAxis = 0) {
  if (boneIdx >= rig.nodes.size() || childIdx >= rig.nodes.size()) return fallbackAxis;
  try {
    auto childT = rig.nodes[childIdx].transform.Get();
    if (!Alive(childT)) return fallbackAxis;
    const auto p = Scalar<std::array<float, 3>>(api.getPos, childT);
    const float ax = std::fabs(p[0]), ay = std::fabs(p[1]), az = std::fabs(p[2]);
    const float mx = std::max({ax, ay, az});
    if (mx < 1e-4f) return fallbackAxis; // Zero offset (e.g. Spine at Pelvis origin): never return wrong axis!
    if (ax >= ay && ax >= az) return 0;
    if (ay >= ax && ay >= az) return 1;
    return 2;
  } catch (...) {
    return fallbackAxis;
  }
}

inline bool IsSideLeft(const std::string& low) {
  return low.find("_l_") != std::string::npos || low.rfind("l_", 0) == 0 ||
         (low.size() >= 2 && low.compare(low.size() - 2, 2, "_l") == 0) ||
         low.find("left") != std::string::npos || low.find("lthigh") != std::string::npos;
}

inline bool IsSideRight(const std::string& low) {
  return low.find("_r_") != std::string::npos || low.rfind("r_", 0) == 0 ||
         (low.size() >= 2 && low.compare(low.size() - 2, 2, "_r") == 0) ||
         low.find("right") != std::string::npos || low.find("rthigh") != std::string::npos;
}

inline std::string ClassifySemanticBone(const std::string& lowName, const std::string& lowParent) {
  // Known Endfield breast bone patterns (verified against EFF-Functions/mod.ini & live dumps)
  const bool isBust =
      (lowName.find("xiong_") != std::string::npos) ||
      (lowName.find("breast") != std::string::npos) ||
      (lowName.find("boob") != std::string::npos) ||
      (lowName.find("chest_l") != std::string::npos) ||
      (lowName.find("chest_r") != std::string::npos);
  if (isBust) {
    const bool isRootBreast =
        lowParent == "bip001_spine2" || lowParent == "bip001_spine1" ||
        lowName.find("_0_skin") != std::string::npos ||
        lowName.find("_01_jnt") != std::string::npos ||
        lowName.find("base") != std::string::npos;
    if (isRootBreast) {
      if (IsSideLeft(lowName)) return "bust_L";
      if (IsSideRight(lowName)) return "bust_R";
    }
  }
  // Known Endfield glute bone patterns — STRICTLY under Thigh / ThighTwist / Pelvis!
  // Never match Calf_ty_minus / Foot_ty_minus / UpperArm_ty_minus / Forearm_ty_minus / Hand_ty_minus!
  const bool parentIsHipOrThigh =
      lowParent == "bip001_l_thigh" || lowParent == "bip001_r_thigh" ||
      lowParent == "bip001_lthightwist" || lowParent == "bip001_rthightwist" ||
      lowParent == "bip001_l_thightwist" || lowParent == "bip001_r_thightwist" ||
      lowParent == "bip001_pelvis";
  const bool isGlute =
      (parentIsHipOrThigh && (lowName.find("ty_minus") != std::string::npos ||
                              lowName.find("corrective_hip") != std::string::npos)) ||
      (lowName.find("butt") != std::string::npos) ||
      (lowName.find("glute") != std::string::npos) ||
      (lowName.find("tun_") != std::string::npos);
  if (isGlute) {
    if (IsSideLeft(lowName) || lowParent == "bip001_l_thigh" || lowParent == "bip001_lthightwist") return "glute_L";
    if (IsSideRight(lowName) || lowParent == "bip001_r_thigh" || lowParent == "bip001_rthightwist") return "glute_R";
  }
  if (lowName == "root") return "root_container";
  if (lowName == "bip001") return "root";
  if (lowName == "bip001_pelvis") return "pelvis";
  if (lowName == "bip001_spine") return "spine";
  if (lowName == "bip001_spine1") return "spine1";
  if (lowName == "bip001_spine2") return "spine2";
  if (lowName == "bip001_neck") return "neck";
  if (lowName == "bip001_head") return "head";
  if (lowName == "bip001_l_clavicle") return "clavicle_L";
  if (lowName == "bip001_r_clavicle") return "clavicle_R";
  if (lowName == "bip001_l_upperarm") return "upperArm_L";
  if (lowName == "bip001_r_upperarm") return "upperArm_R";
  if (lowName == "bip001_l_thigh") return "thigh_L";
  if (lowName == "bip001_r_thigh") return "thigh_R";
  if (lowName == "bip001_lthightwist" || lowName == "bip001_l_thightwist" || lowName == "bip001_l_thigh_sp_twist_0") return "thighTwist_L";
  if (lowName == "bip001_rthightwist" || lowName == "bip001_r_thightwist" || lowName == "bip001_r_thigh_sp_twist_0") return "thighTwist_R";
  if (lowName == "bip001_lthightwist1" || lowName == "bip001_l_thightwist1") return "thighTwist1_L";
  if (lowName == "bip001_rthightwist1" || lowName == "bip001_r_thightwist1") return "thighTwist1_R";
  if (lowName == "bip001_l_calf") return "calf_L";
  if (lowName == "bip001_r_calf") return "calf_R";
  if (lowName == "bip001_l_foot") return "foot_L";
  if (lowName == "bip001_r_foot") return "foot_R";
  return {};
}

bool IsRigVisibleOnScreen(void* root) {
  if (!Alive(root)) return false;
  try {
    if (RuntimeShapes::api.activeInHierarchy && !Scalar<unsigned char>(RuntimeShapes::api.activeInHierarchy, root))
      return false;
    if (RuntimeGameBones::api.skinType.Get()) {
      unsigned char inactive = 0;
      void* args[] = {RuntimeGameBones::api.skinType.Get(), &inactive};
      auto skins = Ref::Make(Call(FullResourceReload::api.components, root, args), false);
      for (auto skin : FullResourceReload::ReferenceArray(skins.Get())) {
        if (Alive(skin) && RuntimeShapes::ActualEnabled(skin) && RuntimeShapes::RendererRendered(skin)) return true;
      }
    }
  } catch (...) {}
  return false;
}

// Bones from `lift` (exclusive) down to `foot`; empty unless they end in Thigh, Calf, Foot.
std::vector<size_t> LegChain(const CachedRig& rig, size_t lift, size_t thigh, size_t calf, size_t foot) {
  std::vector<size_t> chain;
  if (lift >= rig.nodes.size() || foot >= rig.nodes.size()) return chain;
  for (size_t idx = foot; idx != lift;) {
    chain.push_back(idx);
    auto parent = rig.ptrToIndex.find(rig.nodes[idx].parentPtr);
    if (parent == rig.ptrToIndex.end() || chain.size() == EiemLegFit::kMaxLegJoints) return {};
    idx = parent->second;
  }
  std::reverse(chain.begin(), chain.end());
  const size_t n = chain.size();
  if (n < 3 || chain[n - 2] != calf || chain[n - 3] != thigh) return {};
  return chain;
}

CachedRig BuildRig(void* root, const std::string& character, bool isPreview) {
  namespace R = FullResourceReload;
  CachedRig rig;
  rig.root = Ref::Make(root, true);
  rig.character = character;
  rig.isPreview = isPreview;
  auto rootT = Call(R::api.goTransform, root);
  if (!Alive(rootT)) return rig;
  rig.rootTransform = Ref::Make(rootT, true);

  std::set<void*> skinnedSet;
  try {
    if (RuntimeGameBones::api.skinType.Get()) {
      unsigned char inactive = 1;
      void* args[] = {RuntimeGameBones::api.skinType.Get(), &inactive};
      auto skins = Ref::Make(Call(R::api.components, root, args), false);
      for (auto skin : R::ReferenceArray(skins.Get())) {
        if (!Alive(skin)) continue;
        auto bonesArr = Ref::Make(Call(RuntimeShapes::api.bones, skin), false);
        if (!bonesArr.Get()) continue;
        for (auto b : R::ReferenceArray(bonesArr.Get())) {
          if (Alive(b)) skinnedSet.insert(b);
        }
      }
    }
  } catch (...) {}

  struct StackItem { void* t; void* parent; std::string parentName; std::string relPath; };
  std::vector<StackItem> queue;
  queue.reserve(256);
  const auto rootName = String(Call(RuntimeShapes::api.name, rootT));
  const int rootChildren = Scalar<int>(R::api.childCount, rootT);
  for (int i = 0; i < rootChildren; ++i) {
    void* a[] = {&i};
    auto ch = Call(R::api.getChild, rootT, a);
    if (!Alive(ch)) continue;
    auto cn = String(Call(RuntimeShapes::api.name, ch));
    queue.push_back({ch, rootT, rootName, cn});
  }

  for (size_t qi = 0; qi < queue.size() && rig.nodes.size() < 2048; ++qi) {
    auto item = queue[qi];
    if (!Alive(item.t)) continue;
    const auto name = String(Call(RuntimeShapes::api.name, item.t));
    const auto low = EiemGlobalMaterials::LowerAscii(name);
    const auto lowParent = EiemGlobalMaterials::LowerAscii(item.parentName);
    const size_t idx = rig.nodes.size();
    BoneNode node;
    node.transform = Ref::Make(item.t, true);
    node.name = name;
    node.lowerName = low;
    node.parentName = item.parentName;
    node.relPath = item.relPath;
    node.parentPtr = item.parent;
    node.skinned = skinnedSet.count(item.t) != 0;
    rig.ptrToIndex[item.t] = idx;
    rig.byLowerName[low].push_back(idx);
    rig.byRelPath.try_emplace(item.relPath, idx);
    rig.nodes.push_back(std::move(node));

    const auto sem = ClassifySemanticBone(low, lowParent);
    if (sem == "root_container" && rig.rootScaleIdx == size_t(-1)) rig.rootScaleIdx = idx;
    else if (sem == "root" && rig.bipRootIdx == size_t(-1)) rig.bipRootIdx = idx;
    else if (sem == "pelvis" && rig.pelvisIdx == size_t(-1)) rig.pelvisIdx = idx;
    else if (sem == "spine" && rig.spineIdx == size_t(-1)) rig.spineIdx = idx;
    else if (sem == "spine1" && rig.spine1Idx == size_t(-1)) rig.spine1Idx = idx;
    else if (sem == "spine2" && rig.spine2Idx == size_t(-1)) rig.spine2Idx = idx;
    else if (sem == "neck" && rig.neckIdx == size_t(-1)) rig.neckIdx = idx;
    else if (sem == "head" && rig.headIdx == size_t(-1)) rig.headIdx = idx;
    else if (sem == "clavicle_L" && rig.clavicleL == size_t(-1)) rig.clavicleL = idx;
    else if (sem == "clavicle_R" && rig.clavicleR == size_t(-1)) rig.clavicleR = idx;
    else if (sem == "upperArm_L" && rig.upperArmL == size_t(-1)) rig.upperArmL = idx;
    else if (sem == "upperArm_R" && rig.upperArmR == size_t(-1)) rig.upperArmR = idx;
    else if (sem == "thigh_L" && rig.thighL == size_t(-1)) rig.thighL = idx;
    else if (sem == "thigh_R" && rig.thighR == size_t(-1)) rig.thighR = idx;
    else if (sem == "thighTwist_L" && rig.thighTwistL == size_t(-1)) rig.thighTwistL = idx;
    else if (sem == "thighTwist_R" && rig.thighTwistR == size_t(-1)) rig.thighTwistR = idx;
    else if (sem == "thighTwist1_L" && rig.thighTwist1L == size_t(-1)) rig.thighTwist1L = idx;
    else if (sem == "thighTwist1_R" && rig.thighTwist1R == size_t(-1)) rig.thighTwist1R = idx;
    else if (sem == "calf_L" && rig.calfL == size_t(-1)) rig.calfL = idx;
    else if (sem == "calf_R" && rig.calfR == size_t(-1)) rig.calfR = idx;
    else if (sem == "foot_L" && rig.footL == size_t(-1)) rig.footL = idx;
    else if (sem == "foot_R" && rig.footR == size_t(-1)) rig.footR = idx;
    else if (sem == "bust_L") rig.bustL.push_back(idx);
    else if (sem == "bust_R") rig.bustR.push_back(idx);
    else if (sem == "glute_L") rig.gluteL.push_back(idx);
    else if (sem == "glute_R") rig.gluteR.push_back(idx);

    const int cc = Scalar<int>(R::api.childCount, item.t);
    for (int c = 0; c < cc; ++c) {
      void* ca[] = {&c};
      auto child = Call(R::api.getChild, item.t, ca);
      if (!Alive(child)) continue;
      auto childName = String(Call(RuntimeShapes::api.name, child));
      queue.push_back({child, item.t, name, item.relPath + "/" + childName});
    }
  }

  // Prefer the static "Root" transform (parent of Bip001, anchored at y=0, never animated!)
  if (rig.rootScaleIdx == size_t(-1) && rig.bipRootIdx != size_t(-1)) {
    auto pit = rig.ptrToIndex.find(rig.nodes[rig.bipRootIdx].parentPtr);
    if (pit != rig.ptrToIndex.end()) rig.rootScaleIdx = pit->second;
    else rig.rootScaleIdx = rig.bipRootIdx;
  }
  if (rig.rootScaleIdx == size_t(-1) && rig.pelvisIdx != size_t(-1)) {
    auto pit = rig.ptrToIndex.find(rig.nodes[rig.pelvisIdx].parentPtr);
    if (pit != rig.ptrToIndex.end()) rig.rootScaleIdx = pit->second;
  }

  // Detect exact longitudinal axis per bone individually (fallback 0 = Bip001 X-axis)
  rig.spineAxis = DetectLongAxis(rig, rig.spineIdx, rig.spine1Idx, 0);
  rig.spine1Axis = DetectLongAxis(rig, rig.spine1Idx, rig.spine2Idx, rig.spineAxis);
  rig.spine2Axis = DetectLongAxis(rig, rig.spine2Idx, rig.neckIdx, rig.spine1Axis);
  rig.pelvisAxis = DetectLongAxis(rig, rig.pelvisIdx, rig.spineIdx, rig.spineAxis);
  rig.thighAxis = DetectLongAxis(rig, rig.thighL, rig.calfL, 0);
  rig.calfAxis = DetectLongAxis(rig, rig.calfL, rig.footL, rig.thighAxis);
  rig.clavAxisL = DetectLongAxis(rig, rig.clavicleL, rig.upperArmL, 0);
  rig.clavAxisR = DetectLongAxis(rig, rig.clavicleR, rig.upperArmR, 0);
  // Lift the Pelvis; on a rig whose thighs hang beside it instead of below it, lift their common Bip001.
  for (size_t lift : {rig.pelvisIdx, rig.bipRootIdx}) {
    rig.legChains = {LegChain(rig, lift, rig.thighL, rig.calfL, rig.footL),
                     LegChain(rig, lift, rig.thighR, rig.calfR, rig.footR)};
    if (rig.legChains[0].empty() && rig.legChains[1].empty()) continue;
    rig.legLiftIdx = lift;
    break;
  }
  return rig;
}

std::vector<size_t> MatchSelector(const CachedRig& rig, const std::string& selector) {
  std::vector<size_t> out;
  if (selector.empty()) return out;
  if (selector.rfind("**/", 0) == 0) {
    const auto tail = selector.substr(3);
    const auto slash = tail.rfind('/');
    const auto leafLow = EiemGlobalMaterials::LowerAscii(slash == tail.npos ? tail : tail.substr(slash + 1));
    auto it = rig.byLowerName.find(leafLow);
    if (it == rig.byLowerName.end()) return out;
    if (slash == tail.npos) return it->second;
    const auto suffixLow = "/" + EiemGlobalMaterials::LowerAscii(tail);
    const auto tailLow = EiemGlobalMaterials::LowerAscii(tail);
    for (size_t idx : it->second) {
      const auto pLow = EiemGlobalMaterials::LowerAscii(rig.nodes[idx].relPath);
      if (pLow == tailLow ||
          (pLow.size() > suffixLow.size() && pLow.compare(pLow.size() - suffixLow.size(), suffixLow.size(), suffixLow) == 0)) {
        out.push_back(idx);
      }
    }
    return out;
  }
  auto exact = rig.byRelPath.find(selector);
  if (exact != rig.byRelPath.end()) {
    out.push_back(exact->second);
    return out;
  }
  if (selector.find('/') == std::string::npos) {
    auto it = rig.byLowerName.find(EiemGlobalMaterials::LowerAscii(selector));
    if (it != rig.byLowerName.end()) return it->second;
  }
  return out;
}

void CompileRigPlan(CachedRig& rig) {
  using EiemGlobalMaterials::Nearly;
  rig.plan.clear();
  rig.planRevision = combinedPlanRev;
  rig.legLength = rig.legPartLength = 1.f;

  std::map<size_t, BoneDelta> acc;
  auto addScale = [&](size_t idx, float sx, float sy, float sz, bool counter = false) {
    if (idx >= rig.nodes.size()) return;
    auto& d = acc[idx];
    d.scaleMul[0] *= sx;
    d.scaleMul[1] *= sy;
    d.scaleMul[2] *= sz;
    d.counterScaleChildren = d.counterScaleChildren || counter;
  };
  auto addGirthScale = [&](size_t idx, int longAxis, float girth, float length, bool counter = false) {
    if (idx >= rig.nodes.size()) return;
    std::array<float, 3> s{girth, girth, girth};
    s[size_t(std::clamp(longAxis, 0, 2))] = length;
    addScale(idx, s[0], s[1], s[2], counter);
  };
  auto addRootPos = [&](size_t idx, const std::array<float, 3>& rootDelta) {
    if (idx >= rig.nodes.size()) return;
    if (Nearly(rootDelta[0], 0.f) && Nearly(rootDelta[1], 0.f) && Nearly(rootDelta[2], 0.f)) return;
    auto local = RootDeltaToParentLocal(rig.rootTransform.Get(), rig.nodes[idx].parentPtr, rootDelta);
    auto& d = acc[idx];
    d.posAdd[0] += local[0];
    d.posAdd[1] += local[1];
    d.posAdd[2] += local[2];
  };

  // 1. Apply INI rules (lowest priority, global or char-matched)
  for (const auto& r : RuntimeControls::boneSculptRules) {
    if (!r.character.empty() && r.character != rig.character) continue;
    for (const auto& path : r.paths) {
      for (size_t idx : MatchSelector(rig, path)) {
        auto& d = acc[idx];
        for (size_t a = 0; a < 3; ++a) {
          d.scaleMul[a] *= r.scale[a];
          d.posAdd[a] += r.posOffset[a];
          d.rotEulerDeg[a] += r.rotEuler[a];
        }
        d.counterScaleChildren = d.counterScaleChildren || r.counterScaleChildren;
      }
    }
  }

  // 2. Apply Studio Profile (per-character overrides global cleanly)
  if (cachedConfig.masterEnabled) {
    const EiemBodySculpt::Profile* prof = nullptr;
    if (!rig.character.empty()) {
      auto it = cachedConfig.perChar.find(rig.character);
      if (it != cachedConfig.perChar.end() && it->second.HasAnyActive()) prof = &it->second;
    }
    if (!prof && cachedConfig.global.HasAnyActive()) prof = &cachedConfig.global;

    if (prof) {
      const auto& q = prof->quick;
      if (q.enabled) {
        // Height (uniform on static Root container so feet stay anchored at y=0 and Animator never fights it!)
        if (!Nearly(q.heightScale, 1.f) && rig.rootScaleIdx != size_t(-1)) {
          addScale(rig.rootScaleIdx, q.heightScale, q.heightScale, q.heightScale, false);
        }
        // Head
        if (!Nearly(q.headScale, 1.f) && rig.headIdx != size_t(-1)) {
          addScale(rig.headIdx, q.headScale, q.headScale, q.headScale, false);
        }
        // Shoulder width: scale Clavicle length + counter-scale UpperArm so shoulders visibly widen/narrow!
        if (!Nearly(q.shoulderWidth, 1.f)) {
          const float invSh = 1.f / std::max(0.4f, q.shoulderWidth);
          if (rig.clavicleL != size_t(-1)) {
            addGirthScale(rig.clavicleL, rig.clavAxisL, 1.f, q.shoulderWidth, false);
            if (q.counterScaleChildren && rig.upperArmL != size_t(-1))
              addGirthScale(rig.upperArmL, rig.clavAxisL, 1.f, invSh, false);
          }
          if (rig.clavicleR != size_t(-1)) {
            addGirthScale(rig.clavicleR, rig.clavAxisR, 1.f, q.shoulderWidth, false);
            if (q.counterScaleChildren && rig.upperArmR != size_t(-1))
              addGirthScale(rig.upperArmR, rig.clavAxisR, 1.f, invSh, false);
          }
        }
        // Bust scale + position (Unity LH: +X is character Right, -X is character Left, +Y Up, +Z Forward)
        if (!Nearly(q.bustScale, 1.f) || !Nearly(q.bustDepth, 0.f) ||
            !Nearly(q.bustSpacing, 0.f) || !Nearly(q.bustHeight, 0.f)) {
          for (size_t idx : rig.bustL) {
            if (!Nearly(q.bustScale, 1.f)) addScale(idx, q.bustScale, q.bustScale, q.bustScale, false);
            addRootPos(idx, {-q.bustSpacing, q.bustHeight, q.bustDepth});
          }
          for (size_t idx : rig.bustR) {
            if (!Nearly(q.bustScale, 1.f)) addScale(idx, q.bustScale, q.bustScale, q.bustScale, false);
            addRootPos(idx, {q.bustSpacing, q.bustHeight, q.bustDepth});
          }
        }
        // Waist slimming: apply full waistScale on Spine (inheriting cleanly across Spine+Spine1),
        // and counter-scale Spine2 so chest, shoulders, arms and head remain 100% undistorted!
        if (!Nearly(q.waistScale, 1.f)) {
          if (rig.spineIdx != size_t(-1)) {
            addGirthScale(rig.spineIdx, rig.spineAxis, q.waistScale, 1.f, false);
          } else if (rig.spine1Idx != size_t(-1)) {
            addGirthScale(rig.spine1Idx, rig.spine1Axis, q.waistScale, 1.f, false);
          }
          if (q.counterScaleChildren && rig.spine2Idx != size_t(-1)) {
            const float inv = 1.f / std::max(0.25f, q.waistScale);
            addGirthScale(rig.spine2Idx, rig.spine2Axis, inv, 1.f, false);
          }
        }
        // Hip width: scale Pelvis cross-section, counter-scale ONLY Spine (keep upper torso normal)
        // and gently compensate Calf so hips & upper thighs widen naturally instead of canceling out!
        if (!Nearly(q.hipWidth, 1.f) && rig.pelvisIdx != size_t(-1)) {
          addGirthScale(rig.pelvisIdx, rig.pelvisAxis, q.hipWidth, 1.f, false);
          if (q.counterScaleChildren) {
            const float inv = 1.f / std::max(0.25f, q.hipWidth);
            if (rig.spineIdx != size_t(-1)) addGirthScale(rig.spineIdx, rig.spineAxis, inv, 1.f, false);
            // Keep upper thighs partially widened for smooth hip silhouette, restore knees/calves to 1.0x
            const float thighKeep = std::sqrt(std::max(0.25f, q.hipWidth));
            const float invThigh = thighKeep / std::max(0.25f, q.hipWidth);
            const float invCalf = 1.f / thighKeep;
            if (rig.thighL != size_t(-1)) addGirthScale(rig.thighL, rig.thighAxis, invThigh, 1.f, false);
            if (rig.thighR != size_t(-1)) addGirthScale(rig.thighR, rig.thighAxis, invThigh, 1.f, false);
            if (rig.calfL != size_t(-1)) addGirthScale(rig.calfL, rig.calfAxis, invCalf, 1.f, false);
            if (rig.calfR != size_t(-1)) addGirthScale(rig.calfR, rig.calfAxis, invCalf, 1.f, false);
          }
        }
        // Glutes: drive dedicated Thigh_ty_minus corrective butt bones if present, PLUS
        // automatic Pelvis + upper ThighTwist buttock sculpting when character (like endminf) has no ty_minus!
        if (!Nearly(q.gluteScale, 1.f) || !Nearly(q.gluteDepth, 0.f)) {
          const bool hasDedicatedGlutes = !rig.gluteL.empty() || !rig.gluteR.empty();
          for (size_t idx : rig.gluteL) {
            if (!Nearly(q.gluteScale, 1.f)) addScale(idx, q.gluteScale, q.gluteScale, q.gluteScale, false);
            addRootPos(idx, {0.f, 0.f, -q.gluteDepth});
          }
          for (size_t idx : rig.gluteR) {
            if (!Nearly(q.gluteScale, 1.f)) addScale(idx, q.gluteScale, q.gluteScale, q.gluteScale, false);
            addRootPos(idx, {0.f, 0.f, -q.gluteDepth});
          }
          // Subtle boost on characters with ty_minus, strong direct fallback on characters without ty_minus (e.g. endminf)
          if (!Nearly(q.gluteScale, 1.f)) {
            const float blend = hasDedicatedGlutes ? 0.28f : 0.72f;
            const float pelvMul = 1.f + (q.gluteScale - 1.f) * blend;
            const float twistMul = 1.f + (q.gluteScale - 1.f) * (hasDedicatedGlutes ? 0.18f : 0.45f);
            if (rig.pelvisIdx != size_t(-1)) {
              addGirthScale(rig.pelvisIdx, rig.pelvisAxis, pelvMul, 1.f, false);
              if (q.counterScaleChildren) {
                const float invP = 1.f / std::max(0.25f, pelvMul);
                if (rig.spineIdx != size_t(-1)) addGirthScale(rig.spineIdx, rig.spineAxis, invP, 1.f, false);
                if (rig.thighL != size_t(-1)) addGirthScale(rig.thighL, rig.thighAxis, invP, 1.f, false);
                if (rig.thighR != size_t(-1)) addGirthScale(rig.thighR, rig.thighAxis, invP, 1.f, false);
              }
            }
            if (rig.thighTwistL != size_t(-1)) {
              addGirthScale(rig.thighTwistL, rig.thighAxis, twistMul, 1.f, false);
              if (q.counterScaleChildren && rig.thighTwist1L != size_t(-1))
                addGirthScale(rig.thighTwist1L, rig.thighAxis, 1.f / std::max(0.25f, twistMul), 1.f, false);
            }
            if (rig.thighTwistR != size_t(-1)) {
              addGirthScale(rig.thighTwistR, rig.thighAxis, twistMul, 1.f, false);
              if (q.counterScaleChildren && rig.thighTwist1R != size_t(-1))
                addGirthScale(rig.thighTwist1R, rig.thighAxis, 1.f / std::max(0.25f, twistMul), 1.f, false);
            }
          }
          if (!hasDedicatedGlutes && !Nearly(q.gluteDepth, 0.f)) {
            if (rig.thighTwistL != size_t(-1)) addRootPos(rig.thighTwistL, {0.f, 0.f, -q.gluteDepth * 0.6f});
            if (rig.thighTwistR != size_t(-1)) addRootPos(rig.thighTwistR, {0.f, 0.f, -q.gluteDepth * 0.6f});
          }
        }
        // Thigh girth & leg length
        const float thighLen = std::sqrt(std::max(0.25f, q.legLength));
        const float calfLen = thighLen;
        if (!Nearly(q.thighGirth, 1.f) || !Nearly(q.legLength, 1.f)) {
          if (rig.thighL != size_t(-1)) addGirthScale(rig.thighL, rig.thighAxis, q.thighGirth, thighLen, false);
          if (rig.thighR != size_t(-1)) addGirthScale(rig.thighR, rig.thighAxis, q.thighGirth, thighLen, false);
          if (q.counterScaleChildren && !Nearly(q.thighGirth, 1.f)) {
            const float invT = 1.f / std::max(0.25f, q.thighGirth);
            if (rig.calfL != size_t(-1)) addGirthScale(rig.calfL, rig.calfAxis, invT, 1.f, false);
            if (rig.calfR != size_t(-1)) addGirthScale(rig.calfR, rig.calfAxis, invT, 1.f, false);
          }
        }
        // Calf girth & leg length. Where the feet end up depends on the pose, so ApplyLegFit() lifts the
        // Pelvis and re-plants the feet every frame; a fixed lift here floats on every bent knee.
        if (!Nearly(q.calfGirth, 1.f) || !Nearly(q.legLength, 1.f)) {
          if (rig.calfL != size_t(-1)) addGirthScale(rig.calfL, rig.calfAxis, q.calfGirth, calfLen, false);
          if (rig.calfR != size_t(-1)) addGirthScale(rig.calfR, rig.calfAxis, q.calfGirth, calfLen, false);
          if (q.counterScaleChildren && (!Nearly(q.calfGirth, 1.f) || !Nearly(q.legLength, 1.f))) {
            const float invC = 1.f / std::max(0.25f, q.calfGirth);
            const float invL = 1.f / std::max(0.25f, q.legLength);
            if (rig.footL != size_t(-1)) addGirthScale(rig.footL, rig.calfAxis, invC, invL, false);
            if (rig.footR != size_t(-1)) addGirthScale(rig.footR, rig.calfAxis, invC, invL, false);
          }
          if (!Nearly(q.legLength, 1.f)) {
            rig.legLength = q.legLength;
            rig.legPartLength = thighLen;
            if (rig.legLiftIdx == size_t(-1)) {
              static unsigned gaps = 0;
              if (gaps++ < 5) Log("[BODY-SCULPT-GAP] legfit char=%s reason=no Pelvis/Thigh/Calf/Foot chain", rig.character.c_str());
            }
          }
        }
      }

      // Custom arbitrary bone rules
      for (const auto& c : prof->custom) {
        if (!c.enabled || c.bonePath.empty() || c.IsNeutral()) continue;
        for (size_t idx : MatchSelector(rig, c.bonePath)) {
          auto& d = acc[idx];
          for (size_t a = 0; a < 3; ++a) {
            d.scaleMul[a] *= c.scale[a];
            d.posAdd[a] += c.posOffset[a];
            d.rotEulerDeg[a] += c.rotEuler[a];
          }
          d.counterScaleChildren = d.counterScaleChildren || c.counterScaleChildren;
        }
      }
    }
  }

  // Optional generic counter-scale for any custom bone that checked counterScaleChildren
  std::vector<std::pair<size_t, std::array<float, 3>>> extraCounters;
  for (const auto& [idx, d] : acc) {
    if (!d.counterScaleChildren) continue;
    if (Nearly(d.scaleMul[0], 1.f) && Nearly(d.scaleMul[1], 1.f) && Nearly(d.scaleMul[2], 1.f)) continue;
    auto bonePtr = rig.nodes[idx].transform.Get();
    if (!bonePtr) continue;
    std::array<float, 3> inv{
      1.f / std::clamp(d.scaleMul[0], 0.1f, 5.f),
      1.f / std::clamp(d.scaleMul[1], 0.1f, 5.f),
      1.f / std::clamp(d.scaleMul[2], 0.1f, 5.f)
    };
    for (size_t ci = 0; ci < rig.nodes.size(); ++ci) {
      if (rig.nodes[ci].parentPtr == bonePtr && !acc.count(ci)) {
        extraCounters.emplace_back(ci, inv);
      }
    }
  }
  for (const auto& [ci, inv] : extraCounters) {
    addScale(ci, inv[0], inv[1], inv[2], false);
  }

  for (auto& [idx, d] : acc) {
    if (!d.IsNeutral()) rig.plan.emplace_back(idx, d);
  }
}

void RestoreBone(void* t, TrackedBone& tb, bool posOnly = false) noexcept {
  try {
    if (!Alive(t)) return;
    if (tb.wrotePos) {
      const auto curP = Scalar<std::array<float, 3>>(api.getPos, t);
      if (SameVec3(curP, tb.appliedPos, 5e-4f)) {
        auto p = tb.basePos;
        void* a[] = {p.data()};
        Call(api.setPos, t, a);
      }
      tb.wrotePos = false;
    }
    if (posOnly) return;
    if (tb.wroteRot) {
      const auto curR = Scalar<Rotation>(api.getRot, t);
      if (SameRotationEx(curR, tb.appliedRot)) {
        auto r = tb.baseRot;
        void* a[] = {r.data()};
        Call(api.setRot, t, a);
      }
      tb.wroteRot = false;
    }
    if (tb.wroteScale) {
      const auto curS = Scalar<std::array<float, 3>>(api.getScale, t);
      if (SameVec3(curS, tb.appliedScale, 5e-4f)) {
        auto s = tb.baseScale;
        void* a[] = {s.data()};
        Call(api.setScale, t, a);
      }
      tb.wroteScale = false;
    }
  } catch (...) {}
}

// Take the foot correction off again, leaving exactly what the plan (or a later writer) put there.
void ReleaseLegFit() noexcept {
  if (legFitWrites.empty() || !methodsReady || !OnMainThreadEx()) return;
  for (auto it = legFitWrites.rbegin(); it != legFitWrites.rend(); ++it) {
    try {
      void* t = it->transform.Get();
      if (t != it->ptr || !Alive(t)) continue;
      if (it->position) {
        if (!SameVec3(Scalar<std::array<float, 3>>(api.getPos, t), it->appliedPos, 1e-5f)) continue;
        void* a[] = {it->basePos.data()};
        Call(api.setPos, t, a);
      } else {
        if (!SameRotationEx(Scalar<Rotation>(api.getRot, t), it->appliedRot)) continue;
        void* a[] = {it->baseRot.data()};
        Call(api.setRot, t, a);
      }
    } catch (...) {}
  }
  legFitWrites.clear();
}

void RestoreAll() noexcept {
  ReleaseLegFit();
  if (!methodsReady) { tracked.clear(); return; }
  for (auto& [ptr, tb] : tracked) {
    if (tb.transform.Get() == ptr) RestoreBone(ptr, tb, false);
  }
  tracked.clear();
}

// Scale is multiplicative over the native/animated baseline.
void ApplyBoneScale(void* t, TrackedBone& tb, const std::array<float, 3>& scaleMul) {
  const auto curS = Scalar<std::array<float, 3>>(api.getScale, t);
  if (!tb.wroteScale || !SameVec3(curS, tb.appliedScale, 5e-4f)) tb.baseScale = curS;
  std::array<float, 3> targetS{
    std::clamp(tb.baseScale[0] * scaleMul[0], 0.05f, 5.f),
    std::clamp(tb.baseScale[1] * scaleMul[1], 0.05f, 5.f),
    std::clamp(tb.baseScale[2] * scaleMul[2], 0.05f, 5.f)
  };
  if (!SameVec3(curS, targetS, 1e-5f)) {
    void* a[] = {targetS.data()};
    Call(api.setScale, t, a);
  }
  tb.appliedScale = targetS;
  tb.wroteScale = true;
}

// Runs after the plan has been written: the bones hold the game's pose with our leg scale on it.
void ApplyLegFit(CachedRig& rig) {
  if (EiemGlobalMaterials::Nearly(rig.legLength, 1.f) || rig.legLiftIdx >= rig.nodes.size()) return;
  const auto& lift = rig.nodes[rig.legLiftIdx];
  void* liftT = lift.transform.Get();
  void* rootT = rig.rootTransform.Get();
  if (!Alive(liftT) || !Alive(rootT) || !Alive(lift.parentPtr) || !RuntimeShapes::api.localToWorld) return;

  const auto readJoint = [&](void* t) {
    EiemLegFit::Joint j;
    j.pos = Scalar<std::array<float, 3>>(api.getPos, t);
    j.rot = Scalar<Rotation>(api.getRot, t);
    j.scale = j.refScale = Scalar<std::array<float, 3>>(api.getScale, t);
    return j;
  };
  const auto rootWorld = Scalar<EiemMath3D::Mat4>(RuntimeShapes::api.localToWorld, rootT);
  EiemLegFit::Input in;
  in.parentToWorld = Scalar<EiemMath3D::Mat4>(RuntimeShapes::api.localToWorld, lift.parentPtr);
  in.up = EiemMath3D::NormalizeVec({rootWorld.At(0, 1), rootWorld.At(1, 1), rootWorld.At(2, 1)});
  in.right = EiemMath3D::NormalizeVec({rootWorld.At(0, 0), rootWorld.At(1, 0), rootWorld.At(2, 0)}, {1.f, 0.f, 0.f});
  in.longer = rig.legLength > 1.f;
  in.hip = readJoint(liftT);
  for (size_t side = 0; side < 2; ++side) {
    const auto& chain = rig.legChains[side];
    auto& leg = in.legs[side];
    for (size_t idx : chain) {
      void* t = rig.nodes[idx].transform.Get();
      if (!Alive(t)) { leg.count = 0; break; }
      leg.joints[leg.count++] = readJoint(t);
    }
    if (leg.count < 3) continue;
    // The reference is this same body without the leg length change.
    leg.joints[leg.count - 3].refScale[size_t(std::clamp(rig.thighAxis, 0, 2))] /= rig.legPartLength;
    leg.joints[leg.count - 2].refScale[size_t(std::clamp(rig.calfAxis, 0, 2))] /= rig.legPartLength;
  }

  const auto fit = EiemLegFit::Solve(in);
  if (!fit.valid) return;
  // Remember what Unity reports back, not what was sent, so releasing always recognises our own value.
  const auto writeRot = [&](const BoneNode& node, const Rotation& before, const Rotation& after) {
    if (SameRotationEx(before, after)) return;
    LegFitWrite w;
    w.transform = node.transform;
    void* t = w.ptr = node.transform.Get();
    w.baseRot = before;
    w.appliedRot = after;
    void* a[] = {w.appliedRot.data()};
    Call(api.setRot, t, a);
    w.appliedRot = Scalar<Rotation>(api.getRot, t);
    legFitWrites.push_back(std::move(w));
  };
  if (!SameVec3(in.hip.pos, fit.hipPos, 1e-5f)) {
    LegFitWrite w;
    w.transform = lift.transform;
    w.ptr = liftT;
    w.position = true;
    w.basePos = in.hip.pos;
    w.appliedPos = fit.hipPos;
    void* a[] = {w.appliedPos.data()};
    Call(api.setPos, liftT, a);
    w.appliedPos = Scalar<std::array<float, 3>>(api.getPos, liftT);
    legFitWrites.push_back(std::move(w));
  }
  for (size_t side = 0; side < 2; ++side) {
    if (!fit.legs[side].valid) continue;
    const auto& leg = in.legs[side];
    const auto& chain = rig.legChains[side];
    const std::array<Rotation, 3> solved{fit.legs[side].thighRot, fit.legs[side].calfRot, fit.legs[side].footRot};
    for (size_t i = 0; i < 3; ++i) {
      const size_t at = leg.count - 3 + i;
      writeRot(rig.nodes[chain[at]], leg.joints[at].rot, solved[i]);
    }
  }
}

bool anyWrotePos = false;
void ApplyActivePlans() noexcept {
  ReleaseLegFit();
  if (!methodsReady || !anyActivePlan || lastHidden || rigs.empty()) return;
  try {
    using EiemGlobalMaterials::Nearly;
    anyLegFit = false;
    for (auto& [ptr, tb] : tracked) tb.activeThisPass = false;

    size_t appliedRigs = 0, appliedBones = 0;
    for (auto& [rootPtr, rig] : rigs) {
      if (!Alive(rootPtr) || rig.nodes.empty()) continue;
      if (rig.planRevision != combinedPlanRev) CompileRigPlan(rig);
      if (rig.plan.empty()) continue;
      ++appliedRigs;
      for (const auto& [nodeIdx, delta] : rig.plan) {
        if (nodeIdx >= rig.nodes.size()) continue;
        void* t = rig.nodes[nodeIdx].transform.Get();
        if (!Alive(t)) continue;
        ++appliedBones;
        auto it = tracked.find(t);
        if (it == tracked.end()) it = tracked.emplace(t, TrackedBone{Ref::Make(t, true)}).first;
        auto& tb = it->second;
        if (tb.transform.Get() != t) tb = TrackedBone{Ref::Make(t, true)};
        tb.activeThisPass = true;

        // 1. Scale (multiplicative over native/animated baseline)
        const bool wantScale = !Nearly(delta.scaleMul[0], 1.f) || !Nearly(delta.scaleMul[1], 1.f) || !Nearly(delta.scaleMul[2], 1.f);
        if (wantScale) {
          ApplyBoneScale(t, tb, delta.scaleMul);
        } else if (tb.wroteScale) {
          const auto curS = Scalar<std::array<float, 3>>(api.getScale, t);
          if (SameVec3(curS, tb.appliedScale, 5e-4f)) {
            auto s = tb.baseScale;
            void* a[] = {s.data()};
            Call(api.setScale, t, a);
          }
          tb.wroteScale = false;
        }

        // 2. Position (additive over native/animated baseline)
        const bool wantPos = !Nearly(delta.posAdd[0], 0.f) || !Nearly(delta.posAdd[1], 0.f) || !Nearly(delta.posAdd[2], 0.f);
        if (wantPos) {
          const auto curP = Scalar<std::array<float, 3>>(api.getPos, t);
          if (!tb.wrotePos || !SameVec3(curP, tb.appliedPos, 5e-4f)) tb.basePos = curP;
          std::array<float, 3> targetP{
            tb.basePos[0] + delta.posAdd[0],
            tb.basePos[1] + delta.posAdd[1],
            tb.basePos[2] + delta.posAdd[2]
          };
          if (!SameVec3(curP, targetP, 1e-5f)) {
            void* a[] = {targetP.data()};
            Call(api.setPos, t, a);
          }
          tb.appliedPos = targetP;
          tb.wrotePos = true;
        } else if (tb.wrotePos) {
          const auto curP = Scalar<std::array<float, 3>>(api.getPos, t);
          if (SameVec3(curP, tb.appliedPos, 5e-4f)) {
            auto p = tb.basePos;
            void* a[] = {p.data()};
            Call(api.setPos, t, a);
          }
          tb.wrotePos = false;
        }

        // 3. Rotation (additive Euler composed on right of native/animated baseline)
        const bool wantRot = !Nearly(delta.rotEulerDeg[0], 0.f) || !Nearly(delta.rotEulerDeg[1], 0.f) || !Nearly(delta.rotEulerDeg[2], 0.f);
        if (wantRot) {
          const auto curR = Scalar<Rotation>(api.getRot, t);
          if (!tb.wroteRot || !SameRotationEx(curR, tb.appliedRot)) tb.baseRot = curR;
          auto targetR = EiemAuthorBoneAnimation::Normalize(
              EiemAuthorBoneAnimation::Multiply(tb.baseRot, EulerDegToQuat(delta.rotEulerDeg)));
          if (!SameRotationEx(curR, targetR)) {
            void* a[] = {targetR.data()};
            Call(api.setRot, t, a);
          }
          tb.appliedRot = targetR;
          tb.wroteRot = true;
        } else if (tb.wroteRot) {
          const auto curR = Scalar<Rotation>(api.getRot, t);
          if (SameRotationEx(curR, tb.appliedRot)) {
            auto r = tb.baseRot;
            void* a[] = {r.data()};
            Call(api.setRot, t, a);
          }
          tb.wroteRot = false;
        }
      }
      if (!Nearly(rig.legLength, 1.f) && rig.legLiftIdx != size_t(-1)) {
        anyLegFit = true;
        ApplyLegFit(rig);
      }
    }

    bool hasPos = false;
    for (auto it = tracked.begin(); it != tracked.end();) {
      if (!it->second.activeThisPass) {
        if (it->second.transform.Get() == it->first) RestoreBone(it->first, it->second, false);
        it = tracked.erase(it);
      } else {
        if (it->second.wrotePos) hasPos = true;
        ++it;
      }
    }
    anyWrotePos = hasPos;

    if (lastLoggedPlanRev != combinedPlanRev) {
      lastLoggedPlanRev = combinedPlanRev;
      Log("[BODY-SCULPT-APPLY] rigs=%zu bones=%zu tracked=%zu", appliedRigs, appliedBones, tracked.size());
    }
  } catch (const std::exception& e) {
    static unsigned failures = 0;
    if (failures++ < 5) Log("[BODY-SCULPT-GAP] apply=%s", e.what());
  }
}

// Called right BEFORE ClothUpdate so cloth solvers never accumulate our localPosition offsets
void BeforeCloth() noexcept {
  ReleaseLegFit();
  if (!methodsReady || !anyWrotePos || tracked.empty() || !RuntimeShapes::enabled) return;
  if (!OnMainThreadEx()) return;
  for (auto& [ptr, tb] : tracked) {
    if (!tb.wrotePos) continue;
    if (tb.transform.Get() == ptr) RestoreBone(ptr, tb, true);
  }
}

CachedRig* RigOfSolver(void* solver) {
  auto known = ikSolverRigs.find(solver);
  if (known == ikSolverRigs.end()) {
    namespace R = FullResourceReload;
    void* root = nullptr;
    auto go = R::api.componentGo ? Call(R::api.componentGo, solver) : nullptr;
    auto solverT = Alive(go) ? Call(R::api.goTransform, go) : nullptr;
    // The solver sits on the model root, or a few levels to either side of it.
    const auto climbs = [&](void* from, void* to) {
      for (int depth = 0; depth < 12 && Alive(from); ++depth) {
        if (from == to) return true;
        from = Call(api.parent, from);
      }
      return false;
    };
    if (Alive(solverT)) {
      for (const auto& [rootPtr, rig] : rigs) {
        auto rootT = rig.rootTransform.Get();
        if (!Alive(rootT) || (!climbs(solverT, rootT) && !climbs(rootT, solverT))) continue;
        root = rootPtr;
        break;
      }
    }
    known = ikSolverRigs.emplace(solver, root).first;
  }
  if (!known->second) return nullptr;
  auto rig = rigs.find(known->second);
  return rig != rigs.end() && Alive(rig->first) ? &rig->second : nullptr;
}

template <class Fn> void ForLegBones(const CachedRig& rig, Fn&& fn) {
  fn(rig.legLiftIdx);
  for (const auto& chain : rig.legChains) for (size_t idx : chain) fn(idx);
}

// Called right BEFORE the game's BipedIK. Our leg scale is still on the bones from the last frame; with
// it the foot IK would already bend the longer legs onto the ground, and the lift would then come on top.
bool BeforeIk(void* solver) noexcept {
  if (!anyLegFit || !methodsReady || !solver || !OnMainThreadEx()) return false;
  try {
    auto rig = RigOfSolver(solver);
    if (!rig || EiemGlobalMaterials::Nearly(rig->legLength, 1.f) || rig->legLiftIdx == size_t(-1)) return false;
    ReleaseLegFit();
    ForLegBones(*rig, [&](size_t idx) {
      void* t = rig->nodes[idx].transform.Get();
      auto it = tracked.find(t);
      if (it != tracked.end() && it->second.transform.Get() == t) RestoreBone(t, it->second, false);
    });
    return true;
  } catch (...) {
    return false;
  }
}

// Put the scale straight back so cloth and its colliders keep seeing the sculpted legs, as before.
void AfterIk(void* solver) noexcept {
  if (!anyLegFit || !methodsReady || !anyActivePlan || lastHidden) return;
  try {
    auto rig = RigOfSolver(solver);
    if (!rig) return;
    ForLegBones(*rig, [&](size_t idx) {
      void* t = rig->nodes[idx].transform.Get();
      auto it = tracked.find(t);
      if (!Alive(t) || it == tracked.end()) return;
      for (const auto& [planIdx, delta] : rig->plan)
        if (planIdx == idx) ApplyBoneScale(t, it->second, delta.scaleMul);
    });
  } catch (...) {}
}

// Called right BEFORE MagicaCloth. Since v2.0.37 upstream waits for BeyondDynamicBone's async solve here
// only for guarded preview hosts; without the wait its late transform writes could land after
// AfterCloth() and undo the sculpt on simulated bones.
void BeforeMagicaCloth() noexcept {
  BeforeCloth();
  if (!methodsReady || !anyActivePlan || lastHidden || rigs.empty() || !OnMainThreadEx()) return;
  RuntimeGlobalCloth::CompleteMasterJob();
}

// Called right AFTER ClothUpdate / MagicaCloth so sculpted position/scale/rot ALWAYS survive cloth writes!
void AfterCloth() noexcept {
  if (!methodsReady || !anyActivePlan || lastHidden || !RuntimeShapes::enabled) return;
  if (!OnMainThreadEx()) return;
  static LARGE_INTEGER qFreq{}; if(!qFreq.QuadPart)QueryPerformanceFrequency(&qFreq);
  LARGE_INTEGER t0{},t1{}; QueryPerformanceCounter(&t0);
  ApplyActivePlans();
  QueryPerformanceCounter(&t1);
  static double msSum=0; static unsigned calls=0;
  msSum += double(t1.QuadPart-t0.QuadPart)*1000.0/double(qFreq.QuadPart);
  if(++calls>=1000){
    if(settings.DetailedDiagnostics())
      Log("[EFF-PERF-AFTERCLOTH] calls=1000 totalMs=%.1f avgMs=%.4f",msSum,msSum/1000.0);
    msSum=0; calls=0;
  }
}

void RefreshLiveRigs(bool includeSceneScan = false, std::vector<std::string>* unresolvedOut = nullptr, bool forceSceneScan = false) {
  namespace R = FullResourceReload;
  if (includeSceneScan) RuntimeCharacterScanner::ScanSceneAnimators(forceSceneScan, unresolvedOut);
  else RuntimeCharacterScanner::PruneSceneOwners();

  struct OwnerMeta { Ref root; std::string character; bool isPreview = false; };
  std::unordered_map<void*, OwnerMeta> live;

  const auto add = [&](const Ref& ref, const std::string& path, bool preview) {
    auto root = ref.Get();
    if (!RuntimeCharacterScanner::IsRootActive(root) || RuntimeCharacterScanner::IsNpcPath(path)) return;
    std::string ch = RuntimeCharacterScanner::ResolveCharacterCodeDeep(root, path, false);
    if (ch.empty() || RuntimeCharacterScanner::IsExcludedNpc(root, path, ch)) return;
    auto it = live.find(root);
    if (it == live.end()) live.emplace(root, OwnerMeta{ref, std::move(ch), preview});
    else it->second.isPreview = it->second.isPreview || preview;
  };
  for (const auto& [k, part] : R::liveParts) if (part.part.Get()) add(part.root, part.path, false);
  for (const auto& [k, model] : R::liveUIModels) if (model.loader.Get()) add(model.root, model.path, true);
  for (const auto& [k, clone] : R::liveControlledClones) add(clone.root, clone.path, false);
  for (const auto& [k, clone] : R::liveMaterialClones) add(clone.root, clone.path, false);
  for (const auto& [k, perf] : RuntimeGlobalCloth::performance) add(perf.root, perf.path, false);
  for (const auto& [k, animRef] : RuntimeGlobalCloth::timelineActors) {
    auto anim = animRef.Get();
    if (Alive(anim) && R::api.componentGo) {
      auto go = Call(R::api.componentGo, anim);
      if (Alive(go)) add(Ref::Make(go, true), {}, false);
    }
  }
  for (const auto& [k, so] : RuntimeCharacterScanner::sceneOwners) {
    if (RuntimeCharacterScanner::IsRootActive(so.root.Get()) && !so.character.empty() &&
        !RuntimeCharacterScanner::IsExcludedNpc(so.root.Get(), {}, so.character)) {
      auto it = live.find(so.root.Get());
      if (it == live.end()) live.emplace(so.root.Get(), OwnerMeta{so.root, so.character, so.isPreview});
      else it->second.isPreview = it->second.isPreview || so.isPreview;
    }
  }

  for (auto it = rigs.begin(); it != rigs.end();) {
    if (!live.count(it->first) || it->second.root.Get() != it->first || !Alive(it->first)) {
      it = rigs.erase(it);
      ikSolverRigs.clear();
    } else {
      ++it;
    }
  }
  for (const auto& [rootPtr, meta] : live) {
    auto it = rigs.find(rootPtr);
    if (it == rigs.end() || it->second.character != meta.character) {
      rigs.insert_or_assign(rootPtr, BuildRig(rootPtr, meta.character, meta.isPreview));
      ikSolverRigs.clear();
    }
  }
}

void ScanLiveBones(bool manual = true) noexcept {
  if (!EnsureApi()) return;
  try {
    std::vector<std::string> unresolved;
    RefreshLiveRigs(true, &unresolved, manual);
    auto catalog = std::make_shared<EiemBodySculpt::BoneCatalog>();
    catalog->generation = ++catalogGeneration;
    std::set<std::string> dumpedChars;

    for (const auto& [rootPtr, rig] : rigs) {
      if (!Alive(rootPtr) || rig.nodes.empty()) continue;
      EiemBodySculpt::CharacterBones cb;
      cb.character = rig.character;
      cb.rootName = Alive(rig.rootTransform.Get()) ? String(Call(RuntimeShapes::api.name, rig.rootTransform.Get())) : std::string();
      cb.isPreview = rig.isPreview;
      cb.isVisible = IsRigVisibleOnScreen(rootPtr);
      cb.totalBones = rig.nodes.size();
      cb.bustBones = rig.bustL.size() + rig.bustR.size();
      cb.gluteBones = rig.gluteL.size() + rig.gluteR.size();
      cb.hasWaist = (rig.spineIdx != size_t(-1) || rig.spine1Idx != size_t(-1));
      cb.hasLegs = (rig.thighL != size_t(-1) && rig.calfL != size_t(-1));
      cb.spineAxis = rig.spineAxis;
      cb.thighAxis = rig.thighAxis;
      cb.calfAxis = rig.calfAxis;
      cb.bones.reserve(rig.nodes.size());
      for (const auto& n : rig.nodes) {
        auto t = n.transform.Get();
        if (!Alive(t)) continue;
        EiemBodySculpt::ProbedBone pb;
        pb.name = n.name;
        pb.relPath = n.relPath;
        pb.parentName = n.parentName;
        pb.semanticTag = ClassifySemanticBone(n.lowerName, EiemGlobalMaterials::LowerAscii(n.parentName));
        pb.skinned = n.skinned;
        try {
          pb.localPos = Scalar<std::array<float, 3>>(api.getPos, t);
          pb.localScale = Scalar<std::array<float, 3>>(api.getScale, t);
        } catch (...) {}
        cb.bones.push_back(std::move(pb));
      }
      catalog->characters.push_back(std::move(cb));
    }

    // Sort rigs so the currently visible / preview character with bust/glute bones appears FIRST!
    std::stable_sort(catalog->characters.begin(), catalog->characters.end(),
      [](const EiemBodySculpt::CharacterBones& a, const EiemBodySculpt::CharacterBones& b) {
        if (a.isPreview != b.isPreview) return a.isPreview;
        if (a.isVisible != b.isVisible) return a.isVisible;
        if ((a.bustBones > 0) != (b.bustBones > 0)) return a.bustBones > 0;
        return a.character < b.character;
      });
    std::set<std::string> seenChar;
    for (const auto& c : catalog->characters) {
      if (seenChar.insert(c.character).second) catalog->detectedCharacters.push_back(c.character);
    }

    const auto cfgPath = RuntimeControls::panel.bodySculpt.configPath;
    if (manual && !cfgPath.empty()) {
      try {
        std::ofstream dump(cfgPath.parent_path() / "eff_bones_dump.txt", std::ios::binary | std::ios::trunc);
        if (dump) {
          for (const auto& c : catalog->characters) {
            if (!dumpedChars.insert(c.character + (c.isPreview ? "@ui" : "@world")).second) continue;
            dump << "=== " << c.character << (c.isPreview ? " [Preview]" : " [World]")
                 << (c.isVisible ? " [Visible]" : "")
                 << " root=" << c.rootName << " bones=" << c.totalBones
                 << " bust=" << c.bustBones << " glute=" << c.gluteBones
                 << " axes(S/T/C)=" << c.spineAxis << "/" << c.thighAxis << "/" << c.calfAxis << " ===\n";
            for (const auto& b : c.bones) {
              if (!b.skinned && b.semanticTag.empty()) continue;
              dump << "  " << (b.semanticTag.empty() ? "" : "[" + b.semanticTag + "] ")
                   << b.relPath
                   << "  pos=(" << b.localPos[0] << "," << b.localPos[1] << "," << b.localPos[2] << ")"
                   << "  scale=(" << b.localScale[0] << "," << b.localScale[1] << "," << b.localScale[2] << ")\n";
            }
          }
        }
      } catch (...) {}
    }

    if (manual || settings.DetailedDiagnostics()) {
      Log("[BODY-SCULPT-SCAN] rigs=%zu chars=%zu first=%s", catalog->characters.size(), catalog->detectedCharacters.size(),
          catalog->detectedCharacters.empty() ? "<none>" : catalog->detectedCharacters.front().c_str());
    }
    RuntimeControls::panel.bodySculpt.PublishCatalog(std::move(catalog));
  } catch (const std::exception& e) {
    Log("[BODY-SCULPT-SCAN-GAP] reason=%s", e.what());
  }
}

void Frame() noexcept {
  if (!RuntimeShapes::enabled || !RuntimeShapes::Main()) return;
  if (!EnsureApi()) return;
  try {
    static ULONGLONG lastAutoScanTick = 0;
    if (RuntimeControls::panel.bodySculpt.scanRequested.exchange(false, std::memory_order_acq_rel)) {
      ScanLiveBones(true);
      autoScanOwnerRev = RuntimeCharacterScanner::CharOwnerRevision() + RuntimeCharacterScanner::sceneOwnerRevision;
      autoScanAt = 0;
      lastAutoScanTick = GetTickCount64();
    } else if (RuntimeControls::panel.open.load(std::memory_order_relaxed)) {
      const uint64_t curRev = RuntimeCharacterScanner::CharOwnerRevision() + RuntimeCharacterScanner::sceneOwnerRevision;
      const ULONGLONG nowTick = GetTickCount64();
      if (autoScanOwnerRev != curRev) {
        autoScanOwnerRev = curRev;
        const ULONGLONG earliest = lastAutoScanTick ? (lastAutoScanTick + 4000) : 0;
        autoScanAt = std::max(nowTick + 1000, earliest);
      }
      if (autoScanAt && nowTick >= autoScanAt) {
        autoScanAt = 0;
        lastAutoScanTick = nowTick;
        ScanLiveBones(false);
      }
    }

    const bool hidden = !active.load(std::memory_order_relaxed) ||
                        RuntimeControls::panel.modsHidden.load() ||
                        RuntimeControls::panel.stopping.load();
    const uint64_t studioRev = RuntimeControls::panel.bodySculpt.revision.load(std::memory_order_acquire);
    const bool configChanged = (studioRev != lastStudioRev) || (RuntimeControls::boneSculptRuleRevision != lastIniRev) || (hidden != lastHidden);
    if (configChanged) {
      lastStudioRev = studioRev;
      lastIniRev = RuntimeControls::boneSculptRuleRevision;
      lastHidden = hidden;
      cachedConfig = RuntimeControls::panel.bodySculpt.ReadConfig();
      ++combinedPlanRev;
    }

    anyActivePlan = !hidden && !RuntimeControls::boneSculptRules.empty();
    if (!hidden && !anyActivePlan && cachedConfig.masterEnabled) {
      anyActivePlan = cachedConfig.global.HasAnyActive();
      if (!anyActivePlan) {
        for (const auto& [cid, prof] : cachedConfig.perChar) {
          if (prof.HasAnyActive()) { anyActivePlan = true; break; }
        }
      }
    }

    if (!anyActivePlan) {
      anyLegFit = false;
      if (!tracked.empty()) {
        RestoreAll();
        Log("[BODY-SCULPT-RESTORE] all=1");
      }
      return;
    }

    namespace R = FullResourceReload;
    const bool ownersChanged = lastOwnerRev != RuntimeCharacterScanner::CharOwnerRevision() || lastCloneRev != R::materialCloneRevision ||
                               lastSceneRev != RuntimeCharacterScanner::sceneOwnerRevision;
    if (ownersChanged || rigs.empty()) {
      lastOwnerRev = RuntimeCharacterScanner::CharOwnerRevision();
      lastCloneRev = R::materialCloneRevision;
      lastSceneRev = RuntimeCharacterScanner::sceneOwnerRevision;
      RefreshLiveRigs(false);
    }

    ApplyActivePlans();
  } catch (const std::exception& e) {
    static unsigned failures = 0;
    if (failures++ < 5) Log("[BODY-SCULPT-GAP] frame=%s", e.what());
  }
}

} // namespace RuntimeBodySculpt
}  // namespace Entry
