#pragma once
#include "eiem_math_3d.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

// Keeps the feet where the game put them when Body Sculpt changes leg length.
//
// The longitudinal Thigh / Calf scale moves the feet by an amount that depends on the pose: the
// full length change on a straight leg, much less on a bent one (stairs, crouch), nothing vertical
// on a leg that lies flat. So the hip lift is measured from the live pose every time, and each leg
// is then re-bent (hinge + swing) so its foot lands exactly on the unsculpted foot position. One
// lift alone cannot satisfy two feet standing on different steps.
//
// Zero Unity/Windows dependencies; deterministic and allocation-free.
namespace EiemLegFit {

using EiemMath3D::Add;
using EiemMath3D::Cross;
using EiemMath3D::Dot;
using EiemMath3D::Length;
using EiemMath3D::Mat4;
using EiemMath3D::MulMat4;
using EiemMath3D::NormalizeVec;
using EiemMath3D::Orthogonal;
using EiemMath3D::Quat;
using EiemMath3D::QuatConj;
using EiemMath3D::QuatMul;
using EiemMath3D::QuatNormalize;
using EiemMath3D::QuatRotate;
using EiemMath3D::Scale;
using EiemMath3D::Sub;
using EiemMath3D::Vec3;

// Local transform of one bone. `scale` is what the bone has now, `refScale` is what it would have
// if leg length were untouched. Position and rotation are common to both.
struct Joint {
  Vec3 pos{0.f, 0.f, 0.f};
  Quat rot{0.f, 0.f, 0.f, 1.f};
  Vec3 refScale{1.f, 1.f, 1.f};
  Vec3 scale{1.f, 1.f, 1.f};
};

inline constexpr size_t kMaxLegJoints = 8;

// Bones below the lifted bone down to the foot. The last three are always Thigh, Calf, Foot.
struct Leg {
  std::array<Joint, kMaxLegJoints> joints{};
  size_t count = 0;
};

struct Input {
  Mat4 parentToWorld = EiemMath3D::IdentityMat4();  // Parent of the lifted bone
  Vec3 up{0.f, 1.f, 0.f};     // Character up, world space, unit length
  Vec3 right{1.f, 0.f, 0.f};  // Character right, world space, unit length
  Joint hip;                  // Lifted bone (Pelvis)
  std::array<Leg, 2> legs{};
  bool longer = true;         // Leg length above or below 1
};

struct LegResult {
  bool valid = false;
  Quat thighRot{0.f, 0.f, 0.f, 1.f};
  Quat calfRot{0.f, 0.f, 0.f, 1.f};
  Quat footRot{0.f, 0.f, 0.f, 1.f};
};

struct Result {
  bool valid = false;
  float lift = 0.f;                // World metres along `up`
  Vec3 hipPos{0.f, 0.f, 0.f};      // New local position of the lifted bone
  std::array<LegResult, 2> legs{};
};

namespace Detail {

inline Vec3 MulVec(const Vec3& a, const Vec3& b) noexcept { return {a[0] * b[0], a[1] * b[1], a[2] * b[2]}; }

inline Vec3 Point(const Mat4& m, const Vec3& p) noexcept {
  return {m.At(0, 0) * p[0] + m.At(0, 1) * p[1] + m.At(0, 2) * p[2] + m.At(0, 3),
          m.At(1, 0) * p[0] + m.At(1, 1) * p[1] + m.At(1, 2) * p[2] + m.At(1, 3),
          m.At(2, 0) * p[0] + m.At(2, 1) * p[1] + m.At(2, 2) * p[2] + m.At(2, 3)};
}
inline Vec3 Direction(const Mat4& m, const Vec3& v) noexcept {
  return {m.At(0, 0) * v[0] + m.At(0, 1) * v[1] + m.At(0, 2) * v[2],
          m.At(1, 0) * v[0] + m.At(1, 1) * v[1] + m.At(1, 2) * v[2],
          m.At(2, 0) * v[0] + m.At(2, 1) * v[1] + m.At(2, 2) * v[2]};
}
inline Mat4 LocalMatrix(const Joint& j, bool reference) noexcept {
  const Vec3& s = reference ? j.refScale : j.scale;
  return EiemMath3D::TrsToMat4({j.pos[0], j.pos[1], j.pos[2], j.rot[0], j.rot[1], j.rot[2], j.rot[3], s[0], s[1], s[2]});
}
inline float SmoothStep(float lo, float hi, float v) noexcept {
  const float t = std::clamp((v - lo) / (hi - lo), 0.f, 1.f);
  return t * t * (3.f - 2.f * t);
}
// Unlike QuatFromTo this never rounds a small angle to identity: over a leg's length that rounding
// is about a millimetre and would show as foot jitter.
inline Quat Swing(const Vec3& fromRaw, const Vec3& toRaw) noexcept {
  const Vec3 from = NormalizeVec(fromRaw), to = NormalizeVec(toRaw);
  const float d = Dot(from, to);
  if (d < -0.9999f) return EiemMath3D::QuatAxisAngle(Orthogonal(from), EiemMath3D::kPi);
  const Vec3 c = Cross(from, to);
  return QuatNormalize({c[0], c[1], c[2], 1.f + d});
}
inline bool Finite(const Vec3& v) noexcept { return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]); }

// Knee hinge in the thigh's own space. `upper` runs hip to knee and `lower` knee to ankle.
struct Knee {
  Vec3 upper{}, thighScale{};
  Vec3 along{}, across{}, side{};  // `lower` split into parts parallel, perpendicular and normal to the hinge
  Vec3 axis{};
  float straight = 0.f;            // Hinge angle that extends the leg the most (0 = current pose)
  float reach = 0.f;               // Hip to ankle distance at that angle

  Vec3 Ankle(float angle) const noexcept {
    const Vec3 lower = Add(along, Add(Scale(across, std::cos(angle)), Scale(side, std::sin(angle))));
    return MulVec(thighScale, Add(upper, lower));
  }
};

inline Knee MakeKnee(const Vec3& upper, const Vec3& lower, const Vec3& thighScale, const Vec3& hingeHint) noexcept {
  Knee k;
  k.upper = upper;
  k.thighScale = thighScale;
  const Vec3 dir = NormalizeVec(upper);
  const Vec3 hint = NormalizeVec(Sub(hingeHint, Scale(dir, Dot(hingeHint, dir))), Orthogonal(dir));
  // The bend plane is undefined on a straight leg and flips on a slightly over-extended one, so
  // lean on the character's own left-right axis there. It fades out once the knee is clearly bent.
  const Vec3 bend = Cross(dir, NormalizeVec(lower));
  const float hintWeight = 0.15f * (1.f - SmoothStep(0.1f, 0.35f, Length(bend)));
  k.axis = NormalizeVec(Add(bend, Scale(hint, hintWeight)), hint);
  k.along = Scale(k.axis, Dot(k.axis, lower));
  k.across = Sub(lower, k.along);
  k.side = Cross(k.axis, lower);
  k.straight = std::atan2(Dot(upper, k.side), Dot(upper, k.across));
  k.reach = Length(k.Ankle(k.straight));
  return k;
}

// Hinge angle whose hip to ankle distance is `distance`. Positive angles flex the knee.
inline float SolveKnee(const Knee& k, float distance) noexcept {
  if (distance >= k.reach) return k.straight;
  float lo = k.straight, hi = k.straight + 2.7f;
  if (distance <= Length(k.Ankle(hi))) return hi;
  for (int i = 0; i < 32; ++i) {
    const float mid = 0.5f * (lo + hi);
    (Length(k.Ankle(mid)) > distance ? lo : hi) = mid;
  }
  return 0.5f * (lo + hi);
}

}  // namespace Detail

inline Result Solve(const Input& in) noexcept {
  using namespace Detail;
  Result out;
  Mat4 worldToParent;
  if (!EiemMath3D::InvertAffineMat4(in.parentToWorld, worldToParent)) return out;
  const Vec3 upParent = Direction(worldToParent, in.up);  // One world metre of lift
  const auto height = [&](const Vec3& p) { return Dot(in.up, Direction(in.parentToWorld, p)); };

  struct State {
    bool valid = false;
    Vec3 refFoot{}, foot{};      // In the lifted bone's parent space, before the lift
    Mat4 toThigh{};              // Parent space -> space the thigh is positioned in, before the lift
    Vec3 upThigh{};              // One world metre of lift in that space
    Knee knee;
    float drop = 0.f;            // How far leg length alone moved the foot down, metres
    float pin = 0.f;             // 1 = standing-like leg, 0 = leg lying flat
    float stretch = 0.f;         // Length change of the fully straight leg, metres
  };
  std::array<State, 2> states{};

  for (size_t side = 0; side < 2; ++side) {
    const Leg& leg = in.legs[side];
    State& s = states[side];
    if (leg.count < 3 || leg.count > kMaxLegJoints) continue;
    const Joint& thigh = leg.joints[leg.count - 3];
    const Joint& calf = leg.joints[leg.count - 2];
    const Joint& foot = leg.joints[leg.count - 1];
    Mat4 refBase = LocalMatrix(in.hip, true), base = LocalMatrix(in.hip, false);
    for (size_t i = 0; i + 3 < leg.count; ++i) {
      refBase = MulMat4(refBase, LocalMatrix(leg.joints[i], true));
      base = MulMat4(base, LocalMatrix(leg.joints[i], false));
    }
    if (!EiemMath3D::InvertAffineMat4(base, s.toThigh)) continue;
    const auto footPoint = [&](const Mat4& root, bool reference) {
      return Point(MulMat4(root, MulMat4(LocalMatrix(thigh, reference), LocalMatrix(calf, reference))), foot.pos);
    };
    s.refFoot = footPoint(refBase, true);
    s.foot = footPoint(base, false);
    if (!Finite(s.refFoot) || !Finite(s.foot)) continue;
    s.upThigh = Direction(s.toThigh, upParent);
    const float upLen = Length(s.upThigh);
    if (!(upLen > 1e-5f) || !(Length(calf.pos) > 1e-4f) || !(Length(foot.pos) > 1e-4f)) continue;

    const Vec3 hint = QuatRotate(QuatConj(QuatNormalize(thigh.rot)),
                                 Direction(s.toThigh, Direction(worldToParent, in.right)));
    const Quat calfRot = QuatNormalize(calf.rot);
    s.knee = MakeKnee(calf.pos, QuatRotate(calfRot, MulVec(calf.scale, foot.pos)), thigh.scale, hint);
    const Knee ref = MakeKnee(calf.pos, QuatRotate(calfRot, MulVec(calf.refScale, foot.pos)), thigh.refScale, hint);
    s.stretch = std::fabs(s.knee.reach - ref.reach) / upLen;
    s.drop = height(s.refFoot) - height(s.foot);
    const Vec3 legDir = NormalizeVec(Direction(in.parentToWorld, Sub(s.refFoot, Point(refBase, thigh.pos))));
    s.pin = SmoothStep(0.35f, 0.65f, -Dot(legDir, in.up));
    s.valid = true;
  }
  if (!states[0].valid && !states[1].valid) return out;

  // The lower foot carries the body, so its leg keeps the animated knee angle. Blending over a few
  // centimetres of height keeps the lift continuous while a walk hands over from foot to foot.
  float lift = 0.f, limit = 0.f;
  if (states[0].valid && states[1].valid) {
    const float gap = height(states[1].refFoot) - height(states[0].refFoot);
    const float w0 = 1.f / (1.f + std::exp(std::clamp(-gap / 0.03f, -40.f, 40.f)));
    lift = states[0].drop * w0 + states[1].drop * (1.f - w0);
    limit = (std::max)(states[0].stretch, states[1].stretch);
  } else {
    const State& s = states[0].valid ? states[0] : states[1];
    lift = s.drop;
    limit = s.stretch;
  }
  // Never lift so far that a standing leg can no longer reach its foothold.
  for (const State& s : states) {
    if (!s.valid || !(s.pin > 0.f)) continue;
    const Leg& leg = in.legs[&s - states.data()];
    const Vec3 toFoot = Sub(Point(s.toThigh, s.refFoot), leg.joints[leg.count - 3].pos);
    const float a = Dot(s.upThigh, s.upThigh), b = Dot(toFoot, s.upThigh);
    const float reach = s.knee.reach * 0.9999f;
    const float disc = b * b - a * (Dot(toFoot, toFoot) - reach * reach);
    const float highest = (b + std::sqrt((std::max)(0.f, disc))) / a;
    if (lift > highest) lift += (highest - lift) * s.pin;
  }
  lift = in.longer ? std::clamp(lift, 0.f, limit) : std::clamp(lift, -limit, 0.f);
  if (!std::isfinite(lift)) return out;

  out.lift = lift;
  out.hipPos = Add(in.hip.pos, Scale(upParent, lift));
  for (size_t side = 0; side < 2; ++side) {
    const State& s = states[side];
    if (!s.valid) continue;
    const Leg& leg = in.legs[side];
    const Joint& thigh = leg.joints[leg.count - 3];
    const Joint& calf = leg.joints[leg.count - 2];
    const Joint& foot = leg.joints[leg.count - 1];
    const Vec3 lifted = Add(s.foot, Scale(upParent, lift));
    const Vec3 target = Add(lifted, Scale(Sub(s.refFoot, lifted), s.pin));
    // Moving the hip up is the same as moving the target down in the thigh's space.
    const Vec3 toTarget = Sub(Sub(Point(s.toThigh, target), Scale(s.upThigh, lift)), thigh.pos);
    const Quat thighRot = QuatNormalize(thigh.rot), calfRot = QuatNormalize(calf.rot);
    const float angle = SolveKnee(s.knee, Length(toTarget));
    LegResult r;
    r.calfRot = QuatMul(EiemMath3D::QuatAxisAngle(s.knee.axis, angle), calfRot);
    r.thighRot = QuatMul(Swing(QuatRotate(thighRot, s.knee.Ankle(angle)), toTarget), thighRot);
    // The sole keeps the angle the animation / ground IK gave it.
    r.footRot = QuatMul(QuatConj(QuatMul(r.thighRot, r.calfRot)),
                        QuatMul(QuatMul(thighRot, calfRot), QuatNormalize(foot.rot)));
    r.valid = true;
    out.legs[side] = r;
  }
  out.valid = Finite(out.hipPos);
  return out;
}

}  // namespace EiemLegFit
