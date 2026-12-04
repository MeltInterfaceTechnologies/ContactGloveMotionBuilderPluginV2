#pragma once

#include <fbsdk/fbsdk.h>

#include "cgmb/GloveSource.h"
#include "cgmb/HandPose.h"

#include <array>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

#define CGMB_DEVICE_CLASSNAME ContactGloveV2Device
#define CGMB_DEVICE_CLASSSTR "ContactGloveV2Device"
#define CGMB_MODEL_PREFIX "ContactGloveV2"
#define CGMB_ICON_FILENAME "ContactGloveIcon.png"

// Path of a file in <plugins>/ContactGloveMotionBuilderV2.
std::filesystem::path CgmbResourcePath(const char* fileName);

struct HandSlotStatus {
    cgmb::HandStatus status = cgmb::HandStatus::NoGlove;
    cgmb::GloveInfo glove;
    std::string requestedGloveId; // Empty = automatic selection.
    std::string profileUuid;
    std::string profileName;
};

// MotionBuilder device that drives a left and a right 25-node hand skeleton from
// DivingStation Protocol v2 through the static ContactGlove C++ SDK v2.
class ContactGloveV2Device : public FBDevice
{
    FBDeviceDeclare(ContactGloveV2Device, FBDevice);

public:
    bool FBCreate() override;
    void FBDestroy() override;

    bool DeviceOperation(kDeviceOperations pOperation) override;
    void DeviceIONotify(kDeviceIOs pAction, FBDeviceNotifyInfo& pDeviceNotifyInfo) override;
    bool AnimationNodeNotify(FBAnimationNode* pAnimationNode, FBEvaluateInfo* pEvaluateInfo) override;

    bool FbxStore(FBFbxObject* pFbxObject, kFbxObjectStore pStoreWhat) override;
    bool FbxRetrieve(FBFbxObject* pFbxObject, kFbxObjectStore pStoreWhat) override;

    // Host settings take effect on the next start (device online).
    cgmb::HostSettings GetHostSettings() const;
    void SetHostSettings(const cgmb::HostSettings& settings);

    std::string GetRequestedGlove(cgmb::HandSide side) const;
    void SetRequestedGlove(cgmb::HandSide side, const std::string& gloveId);

    std::vector<cgmb::GloveInfo> ListGloves() const;
    HandSlotStatus GetHandStatus(cgmb::HandSide side) const;

private:
    struct HandChannels {
        std::array<FBAnimationNode*, cgmb::kNodeCount> translation{};
        std::array<FBAnimationNode*, cgmb::kNodeCount> rotation{};
    };

    static std::size_t SideIndex(cgmb::HandSide side);

    void CreateHandTemplate(cgmb::HandSide side);
    void EventSceneChange(HISender sender, HKEvent event);
    void EventUIIdle(HISender sender, HKEvent event);
    bool Start();
    bool Stop();
    bool PollHands();
    void RecordHands(FBTime& time);
    void WriteHands(FBEvaluateInfo* pEvaluateInfo);

    FBModelTemplate* rootTemplate = nullptr;
    std::array<FBModelTemplate*, 2> wristTemplates{};
    std::unordered_set<FBComponent*> attachedModels; // Identity only, for one UI turn.
    bool preserveRestoredWristLayout = false;
    std::array<std::optional<FBVector3d>, 2> restoredWristTranslations{};
    std::array<std::optional<FBVector3d>, 2> restoredWristRotations{};
    std::array<HandChannels, 2> channels{};
    cgmb::GloveSource source;
    FBPlayerControl playerControl;

    mutable std::mutex stateMutex; // Guards the members below.
    cgmb::HostSettings hostSettings;
    std::array<std::string, 2> requestedGlove{};
    std::array<cgmb::HandPoseCache, 2> hands{
        {cgmb::HandPoseCache(cgmb::HandSide::Left), cgmb::HandPoseCache(cgmb::HandSide::Right)}};
};
