#pragma once
// EFF-EX: input/result types of RuntimeStage::AutoAlignAccessory. Shared by the cross-TU contract
// (entry_stage_api.h) and the implementation (eiem_entry_accessory_autoalign.h), so the monolithic
// build, which never includes entry_stage_api.h, sees the same definitions as the split build.
#include <array>
#include <string>

namespace Entry {
namespace RuntimeStage {
struct AccessoryRigBones {
  void* pelvis = nullptr;
  void* spine1 = nullptr;
  void* spine2 = nullptr;
  void* neck = nullptr;
  void* head = nullptr;
  void* bustL = nullptr;
  void* bustR = nullptr;
  void* thighL = nullptr;
  void* thighR = nullptr;
  void* calfL = nullptr;
  void* calfR = nullptr;
};
struct AccessoryAlignResult {
  bool ok = false;
  bool fallback = false;  // no landmark was measured: a default / skeleton estimate, never overwrite hand-tuned values
  bool usedBodyMesh = false;
  bool dualBreast = false;
  std::string zone;
  std::string note;
  std::array<float, 3> pos{0.f, 0.f, 0.f};
  std::array<float, 3> rot{0.f, 0.f, 0.f};
  std::array<float, 3> scale{1.f, 1.f, 1.f};
};
}  // namespace RuntimeStage
}  // namespace Entry
