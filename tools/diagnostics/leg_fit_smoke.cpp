// Body Sculpt leg length: feet must stay where the game put them, in any pose (EFF-EX issue 1).
#include "../../src/eiem_leg_fit.h"
#include <cstdio>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace EiemMath3D;
using EiemLegFit::Joint;

namespace {
constexpr float kThigh = 0.42f, kCalf = 0.40f, kHalfHip = 0.09f, kDeg = kPi / 180.f;

void Require(bool cond, const std::string& msg) {
  if (!cond) throw std::runtime_error(msg);
}

struct Foot { float y, z; };  // Ankle in root space: height and forward offset
struct Body {
  Mat4 root = IdentityMat4();
  float hipY = 0.88f;
  std::array<Foot, 2> feet{{{0.08f, 0.f}, {0.08f, 0.f}}};
  float hipWidth = 1.f;
  bool counterScale = true;
};

Mat4 Local(const Vec3& p, const Quat& q, const Vec3& s) {
  return TrsToMat4({p[0], p[1], p[2], q[0], q[1], q[2], q[3], s[0], s[1], s[2]});
}

// Biped style bones: local X runs down the leg. Knees bend forward (+Z).
EiemLegFit::Input Pose(const Body& body, float legLength) {
  EiemLegFit::Input in;
  in.parentToWorld = body.root;
  in.up = NormalizeVec({body.root.At(0, 1), body.root.At(1, 1), body.root.At(2, 1)});
  in.right = NormalizeVec({body.root.At(0, 0), body.root.At(1, 0), body.root.At(2, 0)});
  in.longer = legLength > 1.f;
  // Pelvis X points up the spine, as on the game's Bip001 rigs.
  const Quat pelvis = QuatFromTo({1.f, 0.f, 0.f}, {0.f, 1.f, 0.f});
  in.hip.pos = {0.f, body.hipY, 0.f};
  in.hip.rot = pelvis;
  in.hip.refScale = in.hip.scale = {1.f, body.hipWidth, body.hipWidth};
  const float part = std::sqrt(legLength);
  for (size_t side = 0; side < 2; ++side) {
    const float dy = body.feet[side].y - body.hipY, dz = body.feet[side].z;
    const float d = std::sqrt(dy * dy + dz * dz);
    Require(d < kThigh + kCalf, "test pose is out of reach");
    const float hip = std::acos((kThigh * kThigh + d * d - kCalf * kCalf) / (2.f * kThigh * d));
    const float knee = kPi - std::acos((kThigh * kThigh + kCalf * kCalf - d * d) / (2.f * kThigh * kCalf));
    // Leg pitch: 0 = straight down, positive = forward.
    const float pitch = std::atan2(dz, -dy) + hip;
    const Quat down = QuatFromTo({1.f, 0.f, 0.f}, {0.f, -1.f, 0.f});
    const Quat thighWorld = QuatMul(QuatAxisAngle({1.f, 0.f, 0.f}, -pitch), down);
    const Quat calfWorld = QuatMul(QuatAxisAngle({1.f, 0.f, 0.f}, -(pitch - knee)), down);
    auto& leg = in.legs[side];
    leg.count = 3;
    leg.joints[0].pos = QuatRotate(QuatConj(pelvis), {side ? kHalfHip : -kHalfHip, 0.f, 0.f});
    leg.joints[0].rot = QuatMul(QuatConj(pelvis), thighWorld);
    leg.joints[0].scale = {part, 1.f, 1.f};
    leg.joints[1].pos = {kThigh, 0.f, 0.f};
    leg.joints[1].rot = QuatMul(QuatConj(thighWorld), calfWorld);
    leg.joints[1].scale = {part, 1.f, 1.f};
    leg.joints[2].pos = {kCalf, 0.f, 0.f};
    leg.joints[2].rot = QuatMul(QuatConj(calfWorld), down);  // Sole flat on the ground
    leg.joints[2].scale = {body.counterScale ? 1.f / legLength : 1.f, 1.f, 1.f};
  }
  return in;
}

struct Side { Vec3 hip, knee, ankle; Quat sole; };

// Forward kinematics straight from the local transforms, the way Unity composes them.
Side Place(const EiemLegFit::Input& in, size_t side, bool reference, const EiemLegFit::Result* fit) {
  const auto& leg = in.legs[side];
  const auto pick = [&](const Joint& j) { return reference ? j.refScale : j.scale; };
  std::array<Quat, 3> rot{leg.joints[0].rot, leg.joints[1].rot, leg.joints[2].rot};
  if (fit) rot = {fit->legs[side].thighRot, fit->legs[side].calfRot, fit->legs[side].footRot};
  Mat4 m = MulMat4(in.parentToWorld, Local(fit ? fit->hipPos : in.hip.pos, in.hip.rot, pick(in.hip)));
  Side out;
  m = MulMat4(m, Local(leg.joints[0].pos, rot[0], pick(leg.joints[0])));
  out.hip = Mat4Pos(m);
  m = MulMat4(m, Local(leg.joints[1].pos, rot[1], pick(leg.joints[1])));
  out.knee = Mat4Pos(m);
  m = MulMat4(m, Local(leg.joints[2].pos, rot[2], pick(leg.joints[2])));
  out.ankle = Mat4Pos(m);
  out.sole = QuatMul(QuatMul(rot[0], rot[1]), rot[2]);
  return out;
}

float AngleBetween(const Quat& a, const Quat& b) {
  const Quat d = QuatMul(QuatConj(a), b);
  return 2.f * std::atan2(std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), std::fabs(d[3]));
}

// v1.2 lifted the pelvis by (L - 1) * full leg length whatever the pose.
float OldFloat(const EiemLegFit::Input& in, size_t side, float legLength) {
  const float lift = (legLength - 1.f) * (kThigh + kCalf);
  return Place(in, side, false, nullptr).ankle[1] + lift - Place(in, side, true, nullptr).ankle[1];
}

void CheckPlanted(const std::string& name, const Body& body, float legLength, bool print = false) {
  const auto in = Pose(body, legLength);
  const auto fit = EiemLegFit::Solve(in);
  Require(fit.valid && fit.legs[0].valid && fit.legs[1].valid, name + ": no solution");
  float worst = 0.f;
  for (size_t side = 0; side < 2; ++side) {
    const auto want = Place(in, side, true, nullptr), got = Place(in, side, false, &fit);
    worst = (std::max)(worst, Length(Sub(want.ankle, got.ankle)));
    Require(AngleBetween(want.sole, got.sole) < 2e-3f, name + ": sole angle changed");
    const Vec3 fwd = NormalizeVec({body.root.At(0, 2), body.root.At(1, 2), body.root.At(2, 2)});
    const Vec3 line = NormalizeVec(Sub(got.ankle, got.hip)), toKnee = Sub(got.knee, got.hip);
    const Vec3 bend = Sub(toKnee, Scale(line, Dot(toKnee, line)));
    Require(Dot(bend, fwd) > -2e-3f, name + ": knee bends backwards");
  }
  if (print)
    std::printf("  %-22s L=%.2f  old float L/R = %+6.1f / %+6.1f mm   new error = %.2f mm   lift = %+.1f mm\n",
                name.c_str(), legLength, OldFloat(in, 0, legLength) * 1000.f, OldFloat(in, 1, legLength) * 1000.f,
                worst * 1000.f, fit.lift * 1000.f);
  Require(worst < 1e-3f, name + ": foot is off by " + std::to_string(worst * 1000.f) + " mm");
}

Body Stairs() { Body b; b.hipY = 0.83f; b.feet = {{{0.08f, -0.05f}, {0.28f, 0.22f}}}; return b; }
Body Crouch() { Body b; b.hipY = 0.55f; b.feet = {{{0.08f, 0.10f}, {0.08f, -0.05f}}}; return b; }
}  // namespace

int main() {
  try {
    std::puts("Planted poses:");
    for (float legLength : {0.85f, 1.06f, 1.15f, 1.25f}) {
      CheckPlanted("standing", Body{}, legLength, true);
      CheckPlanted("stairs", Stairs(), legLength, true);
      CheckPlanted("crouch", Crouch(), legLength, true);
    }

    // The report: it floats, more with a larger adjustment, and most of all on stairs.
    {
      const auto old = [](const Body& b, float l) {
        const auto in = Pose(b, l);
        return (std::max)(OldFloat(in, 0, l), OldFloat(in, 1, l));
      };
      Require(old(Body{}, 1.25f) > 0.02f && old(Body{}, 1.25f) > old(Body{}, 1.10f), "old standing float not reproduced");
      Require(old(Stairs(), 1.25f) > old(Body{}, 1.25f), "old stairs float not reproduced");
    }

    // Combined with other body settings, and turned / scaled / moved in the world.
    {
      Body b = Stairs();
      b.hipWidth = 1.2f;
      b.root = Local({12.f, 3.f, -40.f}, YawQuat(137.f), {1.3f, 1.3f, 1.3f});
      for (float l : {0.85f, 1.25f}) CheckPlanted("scaled + wide hips", b, l);
      b.counterScale = false;
      CheckPlanted("no counter scale", b, 1.25f);
    }

    // A walk up steps: planted throughout, and no jump when weight changes foot.
    for (float l : {0.85f, 1.25f}) {
      float lastLift = 0.f, worstStep = 0.f;
      constexpr int kSteps = 720;
      for (int i = 0; i <= kSteps; ++i) {
        const float t = 2.f * kPi * float(i) / kSteps;
        Body b;
        b.hipY = 0.80f + 0.02f * std::cos(2.f * t);
        b.feet[0] = {0.08f + 0.18f * (std::max)(0.f, std::sin(t)), 0.25f * std::cos(t)};
        b.feet[1] = {0.08f + 0.18f * (std::max)(0.f, -std::sin(t)), -0.25f * std::cos(t)};
        CheckPlanted("walk " + std::to_string(i), b, l);
        const float lift = EiemLegFit::Solve(Pose(b, l)).lift;
        if (i) worstStep = (std::max)(worstStep, std::fabs(lift - lastLift));
        lastLift = lift;
      }
      std::printf("  walk cycle             L=%.2f  largest lift change per 0.5 deg of phase = %.2f mm\n", l, worstStep * 1000.f);
      Require(worstStep < 2e-3f, "lift jumps during the walk cycle");
    }

    // Lying down: the body stays on the floor and the legs just extend.
    {
      Body b;
      b.root = Local({0.f, 0.15f, 0.f}, QuatAxisAngle({1.f, 0.f, 0.f}, -90.f * kDeg), {1.f, 1.f, 1.f});
      auto in = Pose(b, 1.25f);
      in.up = {0.f, 1.f, 0.f};  // Animator root stays upright, only the hips rotate
      in.right = {1.f, 0.f, 0.f};
      const auto fit = EiemLegFit::Solve(in);
      Require(fit.valid && std::fabs(fit.lift) < 0.02f, "lying body was lifted");
      for (size_t s = 0; s < 2; ++s)
        Require(Length(Sub(Place(in, s, false, nullptr).ankle, Place(in, s, false, &fit).ankle)) < 0.02f, "lying legs were re-bent");
    }

    // Upside down (roll, handstand): the hips must not be pushed into the ground.
    {
      Body b;
      b.root = Local({0.f, 1.f, 0.f}, QuatAxisAngle({1.f, 0.f, 0.f}, 180.f * kDeg), {1.f, 1.f, 1.f});
      auto in = Pose(b, 1.25f);
      in.up = {0.f, 1.f, 0.f};
      Require(EiemLegFit::Solve(in).lift == 0.f, "upside-down body was moved");
    }

    // A knee over-extended by the animation must still give way forward, not backward.
    {
      const Quat down = QuatFromTo({1.f, 0.f, 0.f}, {0.f, -1.f, 0.f});
      const Vec3 hinge = QuatRotate(QuatConj(down), {1.f, 0.f, 0.f});
      for (float deg : {-4.f, -1.f, 0.f, 1.f, 8.f}) {
        const Vec3 lower = QuatRotate(QuatAxisAngle(hinge, deg * kDeg), {kCalf, 0.f, 0.f});
        const auto knee = EiemLegFit::Detail::MakeKnee({kThigh, 0.f, 0.f}, lower, {1.f, 1.f, 1.f}, hinge);
        const Vec3 ankle = QuatRotate(down, knee.Ankle(EiemLegFit::Detail::SolveKnee(knee, 0.75f)));
        Require(std::fabs(Length(ankle) - 0.75f) < 1e-4f, "knee solve missed its distance");
        const Vec3 line = NormalizeVec(ankle), toKnee{0.f, -kThigh, 0.f};
        Require(Sub(toKnee, Scale(line, Dot(toKnee, line)))[2] > 0.05f, "over-extended knee gave way backwards");
      }
    }

    // Neutral length is a no-op, and a missing leg does not break the other one.
    {
      const auto in = Pose(Stairs(), 1.f);
      const auto fit = EiemLegFit::Solve(in);
      Require(fit.valid && std::fabs(fit.lift) < 1e-5f, "neutral length moved the hips");
      for (size_t s = 0; s < 2; ++s)
        Require(AngleBetween(fit.legs[s].thighRot, in.legs[s].joints[0].rot) < 2e-3f &&
                AngleBetween(fit.legs[s].calfRot, in.legs[s].joints[1].rot) < 2e-3f, "neutral length re-bent a leg");
      auto one = Pose(Body{}, 1.25f);
      one.legs[1].count = 0;
      const auto half = EiemLegFit::Solve(one);
      Require(half.valid && half.legs[0].valid && !half.legs[1].valid, "single leg");
      Require(Length(Sub(Place(one, 0, true, nullptr).ankle, Place(one, 0, false, &half).ankle)) < 1e-3f, "single leg foot");
      one.legs[0].count = 0;
      Require(!EiemLegFit::Solve(one).valid, "no legs must not report a solution");
    }

    std::puts("leg fit smoke passed");
    return 0;
  } catch (const std::exception& e) {
    std::cerr << "leg fit smoke FAILED: " << e.what() << "\n";
    return 1;
  }
}
