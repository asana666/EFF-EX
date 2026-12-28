#pragma once
// Cross-TU contract for TU8 (src/eff_runtime_stage.cpp).
// Completely opaque to Stage internals (SlotInstance / SpawnedGamePrefab / slots
// never cross TU boundaries).
#include "entry_core_context.h"

namespace Entry {
namespace DemandLoadingProbe { struct InstalledGeneration; }
namespace GameAnimationCloth { struct Projection; }

namespace RuntimeStageGizmo {
void Install(void** assemblies, size_t count) noexcept;
}

namespace RuntimePointer {
struct FiredEvent {
  std::string packageId;
  std::string handleId;
  std::string handleName;
  bool isGlobal = false;
  EiemPointerInteract::InteractEventKind kind = EiemPointerInteract::InteractEventKind::Press;
  EiemControlProgram::InteractEventPayload payload{};
};
struct ScreenViewportCamera {
  void* camera = nullptr;
  int width = 0;
  int height = 0;
  std::array<float, 3> camPos{0.f, 0.f, 0.f};
  bool hasCamPos = false;
  bool isUiCamera = false;
};
#define EIEM_RUNTIME_POINTER_TYPES_DEFINED 1

void Frame(bool focused, double elapsed, int frame, std::vector<FiredEvent>& outEvents) noexcept;
void OwnerReleasing(void* rootGo) noexcept;
void ClearForHide() noexcept;
void Release() noexcept;
uint64_t Revision() noexcept;
uint64_t MouseRevision() noexcept;
uint64_t InteractRevision() noexcept;
size_t RootCacheCount() noexcept;
bool ActiveThisFrame() noexcept;
bool AnyInteractActive() noexcept;
bool CursorVisibleAndOverViewport() noexcept;
bool IsRayForUiCamera() noexcept;
void* ActiveInteractRoot() noexcept;
double ReadMouseField(EiemPointerInteract::MouseField field) noexcept;
double ReadInteractField(const std::string& handleName, EiemPointerInteract::InteractField field) noexcept;
double ReadToken(const std::string& token) noexcept;
double LookupCallback(void* user, const std::string& token) noexcept;
bool GetInteractState(const std::string& handleName, EiemPointerInteract::InteractState& out) noexcept;
bool GetCursorRay(std::array<float, 3>& outOrigin, std::array<float, 3>& outDir,
                  std::array<float, 3>& outCamPos, bool& outCursorVisible, bool& outOverViewport) noexcept;
bool ResolveActiveScreenCamera(ScreenViewportCamera& out) noexcept;
bool IsModelVisibleOnScreen(const ScreenViewportCamera& cam,
                            void* rootGo,
                            void* const* renderers,
                            size_t rendererCount,
                            void* fallbackRenderer) noexcept;
}  // namespace RuntimePointer

namespace RuntimeStage {
struct StageSurfaceRoot {
  UnityApi::Ref root;
  std::string source;      // "stage_game", "stage_author", "stage_squad"
  std::string entityType;  // "Character", "AuthorPrefab"
  std::string entityCode;
  bool isStageSpawn = false;
};
#define EIEM_STAGE_SURFACE_ROOT_DEFINED 1

extern uint64_t spawnRevision;
uint64_t NpcOverlayRevision() noexcept;
bool HasNpcModOverlay(void* rootGo) noexcept;

void InstallOptional(void** assemblies, size_t count) noexcept;
void ProcessAuthorBundleInput();
void OwnerReleasing(void* rootGo, bool skipSlots = false) noexcept;
void SafeDestroySpawnedObject(UnityApi::Ref& instance, bool retireRenderers,
                              const char* tag, const std::string& label) noexcept;

void CollectCachedSquadCharacters(std::set<std::string>& out);
void CollectActiveSquadShortCodes(std::array<std::string, 4>& out) noexcept;
void ForEachActiveSlotRoot(void (*cb)(void* ctx, void* root, const char* code), void* ctx) noexcept;
void ForEachSpawnedSlotClothSource(
    void (*cb)(void* ctx, const UnityApi::Ref& root, const UnityApi::Ref& animator, const std::string& stagePath),
    void* ctx);
void ForEachGameSpawnForReload(
    void (*cb)(void* ctx, uint64_t hash, void* instance, const std::string& logicalPath),
    void* ctx);
void ReleaseSpawnedForReloadIf(
    const DemandLoadingProbe::InstalledGeneration& candidate,
    bool (*gameAffected)(void* ctx, uint64_t hash, const std::string& logicalPath),
    void* ctx);

void SyncSlotsAndProfiles() noexcept;
void ApplyStagePosesAndContacts(int frame = 0) noexcept;
void UpdateFreeMove(double elapsed, bool focused) noexcept;
void PinStagePlacement() noexcept;
void YieldForStory() noexcept;
void YieldToGame() noexcept;
void OnStoryExit() noexcept;
bool UpdateSceneTransitionState() noexcept;
bool IsInLoadingOrTransition() noexcept;
uint64_t SceneTransitionRevision() noexcept;
bool HasAnyActiveUIModel() noexcept;
bool HasActiveUIModel() noexcept;
bool HasActiveUIPlayback(const std::string& packageId) noexcept;
bool HasStagePackage(const std::string& packageId) noexcept;
bool HasAnyStagePackage(const std::string& packageId) noexcept;
bool HasFollowingStage(const std::string& packageId) noexcept;
bool HasFollowingStage(EiemAnim::AnimSessionId sessionId) noexcept;
bool HasAnyActiveStage() noexcept;
bool HasLiveAnimators() noexcept;
bool HasActiveClothSlots() noexcept;
bool OwnsLiveAnimator(void* animator) noexcept;
bool IsRootStageActive(void* rootGo) noexcept;
bool IsRootDisplayActive(void* rootGo) noexcept;
bool IsAnimatorSpawned(void* animator) noexcept;
bool IsSpawningStandIn() noexcept;
const std::set<void*>* AnimatedBonesForRoot(void* rootGo) noexcept;
void InvalidateClothForAnimator(void* animator) noexcept;
void PrepareClothFrame(GameAnimationCloth::Projection& next, std::optional<bool>& project,
                       int frame, std::set<void*>& alreadyProjected) noexcept;
void PublishClothFrame(const GameAnimationCloth::Projection& next, int frame) noexcept;

bool ApplyTransformCommand(EiemAnim::AnimSessionId sessionId, EiemAnim::StageTransformOp op, double value) noexcept;
bool TransferStageAnchor(EiemAnim::AnimSessionId oldSession, EiemAnim::AnimSessionId newSession,
                         const std::string& newTlId) noexcept;
void ResetModeBindings(const std::string& pkgId) noexcept;
void CollectVisibleSceneLeadChoices(std::vector<std::string>& outSources) noexcept;
void CollectSurfaceRoots(std::unordered_map<void*, StageSurfaceRoot>& out) noexcept;
std::string ResolveWorldNpcCode(void* rootGo) noexcept;
bool ResolveCameraAnchor(EiemAnim::AnimSessionId sessionId, const std::string& packageId,
                         const std::string& space, float heightRef,
                         std::array<float, 3>& outPos, std::array<float, 4>& outRot,
                         float& outHeightScale, const std::string& preferredStage = {}) noexcept;
bool TryGetCameraTransform(std::array<float, 3>& outPos, std::array<float, 3>& outFwdFlat,
                           std::array<float, 3>& outRightFlat) noexcept;
bool TryGetSessionAnchorPos(EiemAnim::AnimSessionId sessionId, std::array<float, 3>& outPos) noexcept;
bool TryGetPackageNearestAnchorPos(const std::string& pkgId, const std::array<float, 3>& refPos,
                                   std::array<float, 3>& outPos) noexcept;

// EFF-EX: mod Part accessories (Global Bone Attachments source "part:<pkg>/<PartId>").
// AccessoryPart / AccessoryInstance stay opaque outside TU8 (src/eiem_entry_accessory_parts.h).
struct AccessoryPart;
struct AccessoryInstance;
#ifndef EIEM_ACCESSORY_MOUNT_DEFINED
#define EIEM_ACCESSORY_MOUNT_DEFINED 1
struct AccessoryMount {
  void* parent = nullptr;     // Transform the accessory GameObject is parented under (character root)
  void* ownerRoot = nullptr;  // character root GameObject (layer / rendering mask / visibility source)
  void* rootBone = nullptr;   // SkinnedMeshRenderer rootBone + skinningRoot
  std::vector<void*> bones;   // one target-character Transform per AccessoryBones() entry
  std::string name;
};
#endif
std::shared_ptr<AccessoryPart> RequestAccessoryPart(const std::string& package, const std::string& part) noexcept;
int PollAccessoryPart(AccessoryPart& part) noexcept;  // 1 ready, 0 pending, -1 failed
const std::vector<std::string>& AccessoryBones(const AccessoryPart& part) noexcept;
std::string AccessoryError(const AccessoryPart& part);
std::string AccessoryStage(const AccessoryPart& part);  // "mesh-disk", "mesh-bundle", "mesh-asset", "material", "ready"
uint64_t AccessoryGeneration(const AccessoryPart& part) noexcept;
std::shared_ptr<AccessoryInstance> MountAccessory(const std::shared_ptr<AccessoryPart>& part,
                                                  const AccessoryMount& mount, std::string& error) noexcept;
void UpdateAccessory(AccessoryInstance& inst, const std::array<float, 3>& pos,
                     const std::array<float, 3>& rotDeg, const std::array<float, 3>& scale) noexcept;
void DestroyAccessory(AccessoryInstance& inst) noexcept;
bool AccessoryAlive(const AccessoryInstance& inst) noexcept;
// True while a visible accessory made from one of this Mod's Parts is worn by any character.
bool AccessoryPackageVisible(const std::string& package) noexcept;
#ifndef EIEM_ACCESSORY_ALIGN_DEFINED
#define EIEM_ACCESSORY_ALIGN_DEFINED 1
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
#endif
void ListAccessoryParts(std::vector<std::string>& out, std::map<std::string, std::string>* labels = nullptr) noexcept;
AccessoryAlignResult AutoAlignAccessory(AccessoryInstance& inst,
                                        const AccessoryRigBones& rig,
                                        int zoneOverride = 0) noexcept;
bool AccessoryIsDualBreast(const AccessoryInstance& inst) noexcept;
}  // namespace RuntimeStage
}  // namespace Entry
