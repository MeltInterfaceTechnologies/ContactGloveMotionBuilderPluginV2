#include "ContactGloveDevice.h"

#include <chrono>
#include <cmath>
#include <optional>
#include <utility>

#define CGMB_DEVICE_LABEL "ContactGlove v2"
#define CGMB_DEVICE_DESC "ContactGlove3 hand skeleton (DivingStation Protocol v2)"

using cgmb::HandSide;

std::filesystem::path CgmbResourcePath(const char* fileName)
{
    std::filesystem::path path = FBSystem().TheOne().GetPluginPath().AsString();
    path /= CGMB_RESOURCE_DIR_NAME;
    path /= fileName;
    return path;
}

FBDeviceImplementation(CGMB_DEVICE_CLASSNAME);
FBRegisterDevice(CGMB_DEVICE_CLASSSTR,
    CGMB_DEVICE_CLASSNAME,
    CGMB_DEVICE_LABEL,
    CGMB_DEVICE_DESC,
    CgmbResourcePath(CGMB_ICON_FILENAME).string().c_str());

namespace {

// MotionBuilder scene units are centimeters, like the default hand pose.
constexpr double kGeneratedWristOffsetCm = 25.0;
constexpr double kGeneratedWristYawDegrees = 90.0;

constexpr const char* kFieldHostAddress = "CGMB_HostAddress";
constexpr const char* kFieldHostPort = "CGMB_HostPort";
constexpr const char* kFieldReceivePort = "CGMB_ReceivePort";
constexpr const char* kFieldSkeletonSource = "CGMB_SkeletonSource";
constexpr const char* kFieldLeftGlove = "CGMB_LeftGlove";
constexpr const char* kFieldRightGlove = "CGMB_RightGlove";
constexpr std::array<const char*, 2> kWristTranslationFields{
    "CGMB_LeftWristStaticTranslation", "CGMB_RightWristStaticTranslation"};
constexpr std::array<const char*, 2> kWristRotationFields{
    "CGMB_LeftWristStaticRotation", "CGMB_RightWristStaticRotation"};

FBQuaternion ToFBQuaternion(const cgmb::Quatd& q)
{
    return FBQuaternion(q.x, q.y, q.z, q.w);
}

FBRVector ToFBRotation(const cgmb::Quatd& q)
{
    FBRVector rotation;
    FBQuaternionToRotation(rotation, ToFBQuaternion(q));
    return rotation;
}

void WriteString(FBFbxObject* fbx, const char* field, const std::string& value)
{
    fbx->FieldWriteBegin(field);
    fbx->FieldWriteC(value.c_str());
    fbx->FieldWriteEnd();
}

void WriteInt(FBFbxObject* fbx, const char* field, int value)
{
    fbx->FieldWriteBegin(field);
    fbx->FieldWriteI(value);
    fbx->FieldWriteEnd();
}

std::optional<std::string> ReadString(FBFbxObject* fbx, const char* field)
{
    if (!fbx->FieldReadBegin(field)) return std::nullopt;
    const char* value = fbx->FieldReadC();
    std::string result = value ? value : "";
    fbx->FieldReadEnd();
    return result;
}

std::optional<int> ReadInt(FBFbxObject* fbx, const char* field)
{
    if (!fbx->FieldReadBegin(field)) return std::nullopt;
    const int value = fbx->FieldReadI();
    fbx->FieldReadEnd();
    return value;
}

void StoreStaticWristVector(FBFbxObject* fbx, const char* field, FBModel* wrist,
                           FBPropertyAnimatableVector3d& property, FBModelTransformationType type)
{
    if (property.IsAnimated() || property.GetSrcCount() != 0) return;
    FBVector3d value;
    wrist->GetVector(value, type, false);
    if (!std::isfinite(value[0]) || !std::isfinite(value[1]) || !std::isfinite(value[2])) return;
    fbx->FieldWriteBegin(field);
    for (int axis = 0; axis < 3; ++axis) fbx->FieldWriteD(value[axis]);
    fbx->FieldWriteEnd();
}

std::optional<FBVector3d> ReadWristVector(FBFbxObject* fbx, const char* field)
{
    if (!fbx->FieldReadBegin(field)) return std::nullopt;
    FBVector3d value;
    for (int axis = 0; axis < 3; ++axis) value[axis] = fbx->FieldReadD();
    fbx->FieldReadEnd();
    if (!std::isfinite(value[0]) || !std::isfinite(value[1]) || !std::isfinite(value[2]))
        return std::nullopt;
    return value;
}

void RestoreStaticWristVector(FBModel* wrist, FBPropertyAnimatableVector3d& property,
                              FBModelTransformationType type, const std::optional<FBVector3d>& value)
{
    if (value && !property.IsAnimated() && property.GetSrcCount() == 0)
        wrist->SetVector(*value, type, false);
}

} // namespace

std::size_t ContactGloveV2Device::SideIndex(HandSide side)
{
    return side == HandSide::Left ? 0 : 1;
}

bool ContactGloveV2Device::FBCreate()
{
    ParentClass::FBCreate();

    rootTemplate = new FBModelTemplate(CGMB_MODEL_PREFIX, "ContactGloveV2_Root", kFBModelTemplateRoot);
    ModelTemplate.Children.Add(rootTemplate);
    CreateHandTemplate(HandSide::Left);
    CreateHandTemplate(HandSide::Right);
    FBSystem().Scene->OnChange.Add(this, (FBCallback)&ContactGloveV2Device::EventSceneChange);
    FBSystem().TheOne().OnUIIdle.Add(this, (FBCallback)&ContactGloveV2Device::EventUIIdle);
    return true;
}

void ContactGloveV2Device::FBDestroy()
{
    FBSystem().Scene->OnChange.Remove(this, (FBCallback)&ContactGloveV2Device::EventSceneChange);
    FBSystem().TheOne().OnUIIdle.Remove(this, (FBCallback)&ContactGloveV2Device::EventUIIdle);
    source.Stop();
    if (rootTemplate != nullptr)
    {
        rootTemplate->Children.RemoveAll();
    }
    ModelTemplate.Children.RemoveAll();
    ParentClass::FBDestroy();
}

void ContactGloveV2Device::CreateHandTemplate(HandSide side)
{
    const auto sideIndex = SideIndex(side);
    const auto defaultPose = cgmb::DefaultPose(side);
    const auto& parents = cgmb::NodeParents();
    std::array<FBModelTemplate*, cgmb::kNodeCount> models{};

    for (std::size_t node = 0; node < cgmb::kNodeCount; ++node)
    {
        const std::string name = cgmb::NodeModelName(side, node);
        auto* model = new FBModelTemplate(CGMB_MODEL_PREFIX, name.c_str(), kFBModelTemplateSkeleton);
        if (node == 0)
        {
            // Leave the wrist template's transform unset. MotionBuilder also
            // uses the template when it binds a wrist restored from FBX.
            wristTemplates[sideIndex] = model;
        }
        else
        {
            const auto& t = defaultPose[node].translation;
            model->DefaultTranslation = FBVector3d(t.x, t.y, t.z);
            model->DefaultRotation = ToFBRotation(defaultPose[node].rotation);
            const int userId = static_cast<int>(sideIndex * 100 + node * 2);
            auto* translation = AnimationNodeOutCreate(userId, (name + "_Translation").c_str(),
                ANIMATIONNODE_TYPE_LOCAL_TRANSLATION);
            model->Bindings.Add(translation);
            channels[sideIndex].translation[node] = translation;

            if (cgmb::NodeHasRotation(node))
            {
                auto* rotation = AnimationNodeOutCreate(userId + 1, (name + "_Rotation").c_str(),
                    ANIMATIONNODE_TYPE_LOCAL_ROTATION);
                model->Bindings.Add(rotation);
                channels[sideIndex].rotation[node] = rotation;
            }
        }

        FBModelTemplate* parent = node == 0 ? rootTemplate : models[static_cast<std::size_t>(parents[node])];
        parent->Children.Add(model);
        models[node] = model;
    }
}

void ContactGloveV2Device::EventSceneChange(HISender, HKEvent event)
{
    FBEventSceneChange change(event);
    switch (change.Type)
    {
    case kFBSceneChangeLoadBegin:
    case kFBSceneChangeLoadEnd:
    case kFBSceneChangeClearBegin:
    case kFBSceneChangeClearEnd:
    case kFBSceneChangeMergeTransactionBegin:
    case kFBSceneChangeMergeTransactionEnd:
        attachedModels.clear();
        break;
    case kFBSceneChangeAttach:
    {
        FBComponent* component = change.ChildComponent;
        if (component && FBIS(component, FBModel)
            && !component->GetObjectStatus(kFBStatusRetrieving)
            && !component->GetObjectStatus(kFBStatusMerging))
            attachedModels.insert(static_cast<FBModel*>(component));
        break;
    }
    case kFBSceneChangeDetach:
    case kFBSceneChangeDestroy:
    {
        FBComponent* component = change.ChildComponent;
        attachedModels.erase(component);
        break;
    }
    default:
        break;
    }
}

void ContactGloveV2Device::EventUIIdle(HISender, HKEvent)
{
    // Consume this UI turn's attachments even if they do not form a binding.
    // Selecting a hierarchy already in the scene must not count as creation.
    auto newlyAttached = std::move(attachedModels);
    attachedModels.clear();
    if (GetObjectStatus(kFBStatusRetrieving) || GetObjectStatus(kFBStatusMerging)) return;

    FBModel* root = ModelBindingRoot;
    if (root == nullptr)
    {
        preserveRestoredWristLayout = false;
        restoredWristTranslations = {};
        restoredWristRotations = {};
        return;
    }
    if (root->GetObjectStatus(kFBStatusRetrieving) || root->GetObjectStatus(kFBStatusMerging))
        return;
    if (root != static_cast<FBModel*>(rootTemplate->Model)) return;

    FBModel* left = wristTemplates[0]->Model;
    FBModel* right = wristTemplates[1]->Model;
    if (left == nullptr || right == nullptr
        || !FBIS(left, FBModelSkeleton) || !FBIS(right, FBModelSkeleton))
        return;
    if (static_cast<FBModel*>(left->Parent) != root || static_cast<FBModel*>(right->Parent) != root)
        return;
    if (left->GetObjectStatus(kFBStatusRetrieving) || left->GetObjectStatus(kFBStatusMerging)
        || right->GetObjectStatus(kFBStatusRetrieving) || right->GetObjectStatus(kFBStatusMerging))
        return;

    if (preserveRestoredWristLayout)
    {
        // MotionBuilder can reset unkeyed transforms when reopening a device
        // skeleton. Restore only the static channels captured with this device;
        // authored curves and connected properties remain under host control.
        preserveRestoredWristLayout = false;
        const std::array<FBModel*, 2> wrists{left, right};
        for (std::size_t side = 0; side < wrists.size(); ++side)
        {
            auto* wrist = wrists[side];
            RestoreStaticWristVector(wrist, wrist->Translation, kModelTranslation,
                                     restoredWristTranslations[side]);
            RestoreStaticWristVector(wrist, wrist->Rotation, kModelRotation,
                                     restoredWristRotations[side]);
        }
        restoredWristTranslations = {};
        restoredWristRotations = {};
        return;
    }

    // Model Binding > Create adds all three objects before returning to UI idle.
    // A root identity match alone only says what is bound, not how it was made.
    if (newlyAttached.count(root) == 0 || newlyAttached.count(left) == 0
        || newlyAttached.count(right) == 0)
        return;

    // Use local transforms so the placement is relative to the common root.
    left->SetVector(FBVector3d(kGeneratedWristOffsetCm, 0.0, 0.0), kModelTranslation, false);
    right->SetVector(FBVector3d(-kGeneratedWristOffsetCm, 0.0, 0.0), kModelTranslation, false);
    const FBVector3d yaw(0.0, kGeneratedWristYawDegrees, 0.0);
    left->SetVector(yaw, kModelRotation, false);
    right->SetVector(yaw, kModelRotation, false);
    static_cast<FBModelSkeleton*>(left)->DrawLink = false;
    static_cast<FBModelSkeleton*>(right)->DrawLink = false;
}

bool ContactGloveV2Device::DeviceOperation(kDeviceOperations pOperation)
{
    switch (pOperation)
    {
    case kOpInit:
        CommType = kFBCommTypeNetworkUDP;
        SamplingMode = kFBAutoFrequency;
        return true;
    case kOpStart:
        return Start();
    case kOpStop:
        return Stop();
    case kOpReset:
        Stop();
        return Start();
    case kOpDone:
        return Stop();
    default:
        break;
    }
    return ParentClass::DeviceOperation(pOperation);
}

bool ContactGloveV2Device::Start()
{
    const auto host = GetHostSettings();
    const auto result = source.Start(host);
    if (result != ContactGloveSDKv2::SDKReturnCode::Success)
    {
        Information = "Could not open the receive port";
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        for (auto& hand : hands) hand = cgmb::HandPoseCache(hand.Side());
    }
    const std::string info = "DivingStation " + host.ipAddress + ":" + std::to_string(host.port);
    Information = info.c_str();
    return true;
}

bool ContactGloveV2Device::Stop()
{
    source.Stop();
    Information = "";
    return false;
}

bool ContactGloveV2Device::PollHands()
{
    std::array<std::string, 2> requested;
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        requested = requestedGlove;
    }

    // GloveSource has its own lock; keep it outside stateMutex.
    const std::array<std::optional<cgmb::HandFrame>, 2> frames = {
        source.PollHand(HandSide::Left, requested[0]),
        source.PollHand(HandSide::Right, requested[1]),
    };

    const auto now = cgmb::HandPoseCache::Clock::now();
    bool changed = false;
    std::lock_guard<std::mutex> lock(stateMutex);
    for (std::size_t i = 0; i < hands.size(); ++i)
    {
        changed = hands[i].Update(frames[i], now) || changed;
    }
    return changed;
}

void ContactGloveV2Device::DeviceIONotify(kDeviceIOs pAction, FBDeviceNotifyInfo& pDeviceNotifyInfo)
{
    switch (pAction)
    {
    case kIOStopModeRead:
    case kIOPlayModeRead:
        if (!Online) break;
        if (PollHands())
        {
            AckOneSampleReceived();
        }
        if (pAction == kIOPlayModeRead)
        {
            RecordHands(pDeviceNotifyInfo.GetLocalTime());
        }
        break;
    default:
        break;
    }
}

void ContactGloveV2Device::RecordHands(FBTime& time)
{
    if (playerControl.GetTransportMode() != kFBTransportPlay) return;

    std::lock_guard<std::mutex> lock(stateMutex);
    for (std::size_t side = 0; side < hands.size(); ++side)
    {
        const auto& pose = hands[side].Pose();
        for (std::size_t node = 1; node < cgmb::kNodeCount; ++node)
        {
            if (auto* translation = channels[side].translation[node])
            {
                if (auto* record = translation->GetAnimationToRecord())
                {
                    const auto& t = pose[node].translation;
                    double values[3] = {t.x, t.y, t.z};
                    record->KeyAdd(time, values);
                }
            }
            if (auto* rotation = channels[side].rotation[node])
            {
                if (auto* record = rotation->GetAnimationToRecord())
                {
                    FBRVector values = ToFBRotation(pose[node].rotation);
                    record->KeyAdd(time, values.mValue);
                }
            }
        }
    }
}

bool ContactGloveV2Device::AnimationNodeNotify(FBAnimationNode* pAnimationNode, FBEvaluateInfo* pEvaluateInfo)
{
    WriteHands(pEvaluateInfo);
    return ParentClass::AnimationNodeNotify(pAnimationNode, pEvaluateInfo);
}

void ContactGloveV2Device::WriteHands(FBEvaluateInfo* pEvaluateInfo)
{
    std::lock_guard<std::mutex> lock(stateMutex);
    for (std::size_t side = 0; side < hands.size(); ++side)
    {
        const auto& pose = hands[side].Pose();
        for (std::size_t node = 1; node < cgmb::kNodeCount; ++node)
        {
            if (auto* translation = channels[side].translation[node])
            {
                const auto& t = pose[node].translation;
                double values[3] = {t.x, t.y, t.z};
                translation->WriteData(values, pEvaluateInfo);
            }
            if (auto* rotation = channels[side].rotation[node])
            {
                FBRVector values = ToFBRotation(pose[node].rotation);
                rotation->WriteData(values.mValue, pEvaluateInfo);
            }
        }
    }
}

bool ContactGloveV2Device::FbxStore(FBFbxObject* pFbxObject, kFbxObjectStore pStoreWhat)
{
    if (pStoreWhat & kAttributes)
    {
        const auto host = GetHostSettings();
        WriteString(pFbxObject, kFieldHostAddress, host.ipAddress);
        WriteInt(pFbxObject, kFieldHostPort, static_cast<int>(host.port));
        WriteInt(pFbxObject, kFieldReceivePort, static_cast<int>(host.receivePort));
        WriteInt(pFbxObject, kFieldSkeletonSource,
                 host.skeletonSource == cgmb::SkeletonSource::Raw ? 1 : 0);
        WriteString(pFbxObject, kFieldLeftGlove, GetRequestedGlove(HandSide::Left));
        WriteString(pFbxObject, kFieldRightGlove, GetRequestedGlove(HandSide::Right));
        FBModel* root = ModelBindingRoot;
        if (root != nullptr && root == static_cast<FBModel*>(rootTemplate->Model))
        {
            for (std::size_t side = 0; side < wristTemplates.size(); ++side)
            {
                FBModel* wrist = wristTemplates[side]->Model;
                if (wrist == nullptr || static_cast<FBModel*>(wrist->Parent) != root) continue;
                StoreStaticWristVector(pFbxObject, kWristTranslationFields[side], wrist,
                                       wrist->Translation, kModelTranslation);
                StoreStaticWristVector(pFbxObject, kWristRotationFields[side], wrist,
                                       wrist->Rotation, kModelRotation);
            }
        }
    }
    return true;
}

bool ContactGloveV2Device::FbxRetrieve(FBFbxObject* pFbxObject, kFbxObjectStore pStoreWhat)
{
    if (pStoreWhat & kAttributes)
    {
        // Do not apply the layout to the binding restored from this scene.
        preserveRestoredWristLayout = true;
        for (std::size_t side = 0; side < wristTemplates.size(); ++side)
        {
            restoredWristTranslations[side] = ReadWristVector(pFbxObject, kWristTranslationFields[side]);
            restoredWristRotations[side] = ReadWristVector(pFbxObject, kWristRotationFields[side]);
        }
        auto host = GetHostSettings();
        if (auto value = ReadString(pFbxObject, kFieldHostAddress)) host.ipAddress = *value;
        if (auto value = ReadInt(pFbxObject, kFieldHostPort)) host.port = static_cast<uint32_t>(*value);
        if (auto value = ReadInt(pFbxObject, kFieldReceivePort)) host.receivePort = static_cast<uint32_t>(*value);
        host.skeletonSource = ReadInt(pFbxObject, kFieldSkeletonSource) == 1
            ? cgmb::SkeletonSource::Raw : cgmb::SkeletonSource::Retargeted;
        SetHostSettings(host);
        if (auto value = ReadString(pFbxObject, kFieldLeftGlove)) SetRequestedGlove(HandSide::Left, *value);
        if (auto value = ReadString(pFbxObject, kFieldRightGlove)) SetRequestedGlove(HandSide::Right, *value);
    }
    return true;
}

cgmb::HostSettings ContactGloveV2Device::GetHostSettings() const
{
    std::lock_guard<std::mutex> lock(stateMutex);
    return hostSettings;
}

void ContactGloveV2Device::SetHostSettings(const cgmb::HostSettings& settings)
{
    std::lock_guard<std::mutex> lock(stateMutex);
    hostSettings = settings;
}

std::string ContactGloveV2Device::GetRequestedGlove(HandSide side) const
{
    std::lock_guard<std::mutex> lock(stateMutex);
    return requestedGlove[SideIndex(side)];
}

void ContactGloveV2Device::SetRequestedGlove(HandSide side, const std::string& gloveId)
{
    std::lock_guard<std::mutex> lock(stateMutex);
    requestedGlove[SideIndex(side)] = gloveId;
}

std::vector<cgmb::GloveInfo> ContactGloveV2Device::ListGloves() const
{
    return source.ListGloves();
}

HandSlotStatus ContactGloveV2Device::GetHandStatus(HandSide side) const
{
    std::lock_guard<std::mutex> lock(stateMutex);
    const auto& hand = hands[SideIndex(side)];
    HandSlotStatus status;
    status.status = hand.Status();
    status.glove = hand.Glove();
    status.profileUuid = hand.ProfileUuid();
    status.profileName = hand.ProfileName();
    status.requestedGloveId = requestedGlove[SideIndex(side)];
    return status;
}
