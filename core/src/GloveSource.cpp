#include "cgmb/GloveSource.h"

#include <algorithm>
#include <deque>
#include <iterator>
#include <limits>

namespace cgmb {

using ContactGloveSDKv2::SDKReturnCode;

// Profile replies arrive on the SDK's receive thread. This lock stays separate
// from GloveSource::mutex_: SDK disconnect can wait for that thread to exit.
struct GloveSource::ProfileCache {
    using Clock = std::chrono::steady_clock;
    struct Entry {
        std::string uuid;
        int32_t requestId = 0;
        Clock::time_point requestedAt{};
        bool resolved = false;
        std::string name;
    };

    std::mutex mutex;
    std::deque<Entry> entries;
    int32_t nextRequestId = 1;
    Clock::time_point nextRequestAt{};

    void Store(const ContactGloveSDKv2::RetargetProfileInfo& reply) {
        std::lock_guard<std::mutex> lock(mutex);
        for (auto& entry : entries) {
            if (entry.resolved || entry.requestId != reply.requestId || entry.uuid != reply.profileUuid ||
                (reply.status != 0 && reply.status != 1)) continue;
            entry.resolved = true;
            entry.name = reply.status == 0 ? reply.name : "";
            return;
        }
    }
};

GloveSource::GloveSource() = default;

GloveSource::~GloveSource() {
    Stop();
}

SDKReturnCode GloveSource::Start(const HostSettings& host) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (sdk_) {
        ContactGloveSDKv2::Host previous{"DivingStation", host_.ipAddress, host_.port,
                                         host_.receivePort, 0};
        sdk_->Disconnect(previous);
        sdk_.reset();
        profiles_.reset();
    }

    auto sdk = std::make_unique<ContactGloveSDKv2::SDK>();
    const auto profiles = std::make_shared<ProfileCache>();
    sdk->RegisterCallbackForRetargetProfileInfoStream(
        [profiles](const ContactGloveSDKv2::RetargetProfileInfo& reply) { profiles->Store(reply); });
    const ContactGloveSDKv2::Host target{"DivingStation", host.ipAddress, host.port,
                                         host.receivePort, 0};
    const SDKReturnCode result = sdk->ConnectToHost(target);
    if (result != SDKReturnCode::Success) return result;

    host_ = host;
    sdk_ = std::move(sdk);
    profiles_ = profiles;
    return SDKReturnCode::Success;
}

void GloveSource::Stop() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!sdk_) return;
    const ContactGloveSDKv2::Host target{"DivingStation", host_.ipAddress, host_.port,
                                         host_.receivePort, 0};
    sdk_->Disconnect(target);
    sdk_.reset();
    profiles_.reset();
}

bool GloveSource::IsRunning() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return sdk_ != nullptr;
}

std::vector<GloveInfo> GloveSource::ListGloves() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return ListGlovesLocked();
}

std::vector<GloveInfo> GloveSource::ListGlovesLocked() const {
    std::vector<GloveInfo> gloves;
    if (!sdk_) return gloves;

    uint32_t count = 0;
    if (sdk_->GetNumberofAvailableGloves(&count) != SDKReturnCode::Success || count == 0)
        return gloves;

    std::vector<ContactGloveSDKv2::GloveId> ids(count);
    if (sdk_->GetIdsOfAvailableGloves(ids.data(), count) != SDKReturnCode::Success)
        return gloves;

    for (const auto& id : ids) {
        if (id.empty()) continue;
        ContactGloveSDKv2::GloveData data;
        if (sdk_->GetDataForGlove(id, &data) == SDKReturnCode::Success)
            gloves.push_back(ToGloveInfo(data));
    }
    return gloves;
}

std::optional<HandFrame> GloveSource::PollHand(HandSide side,
                                               const std::string& requestedId) const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!sdk_) return std::nullopt;

    const auto glove = SelectGlove(ListGlovesLocked(), side, requestedId);
    if (!glove) return std::nullopt;

    HandFrame frame;
    frame.glove = *glove;
    if (host_.skeletonSource == SkeletonSource::Raw) {
        ContactGloveSDKv2::RawSkeletonData raw;
        frame.hasSkeleton =
            sdk_->GetRawSkeletonDataForGlove(glove->id, &raw) == SDKReturnCode::Success;
        if (frame.hasSkeleton) {
            frame.skeleton.id = raw.id;
            frame.skeleton.isLeft = raw.isLeft;
            frame.skeleton.generatedAt = raw.generatedAt;
            frame.skeleton.trackingState = raw.trackingState;
            frame.skeleton.transforms = raw.transforms;
        }
    } else {
        frame.hasSkeleton =
            sdk_->GetSkeletonDataForGlove(glove->id, &frame.skeleton) == SDKReturnCode::Success;
        if (frame.hasSkeleton)
            frame.profileName = GetProfileNameLocked(frame.skeleton.profileUuid);
    }
    return frame;
}

std::string GloveSource::GetProfileNameLocked(const std::string& uuid) const {
    if (uuid.empty() || !profiles_) return {};
    int32_t requestId;
    const auto now = ProfileCache::Clock::now();
    {
        std::lock_guard<std::mutex> lock(profiles_->mutex);
        auto& entries = profiles_->entries;
        auto item = std::find_if(entries.begin(), entries.end(),
            [&](const auto& entry) { return entry.uuid == uuid; });
        if (item == entries.end()) {
            // Bound the per-connection display metadata, even if a source rotates UUIDs.
            if (entries.size() == 32) entries.pop_front();
            entries.push_back(ProfileCache::Entry{uuid, 0, {}, false, {}});
            item = std::prev(entries.end());
        }
        if (item->resolved) return item->name;
        if (item->requestId && now - item->requestedAt < std::chrono::seconds(2)) return {};
        // Limit aggregate queries even when incoming frames keep changing profiles.
        if (now < profiles_->nextRequestAt) return {};
        profiles_->nextRequestAt = now + std::chrono::milliseconds(100);
        requestId = profiles_->nextRequestId;
        profiles_->nextRequestId =
            requestId == std::numeric_limits<int32_t>::max() ? 1 : requestId + 1;
        item->requestId = requestId;
        item->requestedAt = now;
    }
    // Never hold the callback's mutex while invoking the SDK.
    sdk_->RequestRetargetProfileInfo(uuid, requestId);
    return {};
}

const char* HandStatusText(HandStatus status) {
    switch (status) {
    case HandStatus::NoGlove: return "No glove";
    case HandStatus::WaitingForSkeleton: return "Waiting for skeleton";
    case HandStatus::Tracking: return "Tracking";
    case HandStatus::NotTracked: return "Not tracked (holding last pose)";
    case HandStatus::Stale: return "No data (holding last pose)";
    }
    return "";
}

HandPoseCache::HandPoseCache(HandSide side, double unitScale)
    : side_(side), unitScale_(unitScale), pose_(DefaultPose(side, unitScale)) {}

bool HandPoseCache::Update(const std::optional<HandFrame>& frame, Clock::time_point now) {
    if (!frame) {
        status_ = HandStatus::NoGlove;
        glove_ = GloveInfo{};
        hasFrame_ = false;
        profileUuid_.clear();
        profileName_.clear();
        return false;
    }

    if (frame->glove.id != glove_.id) hasFrame_ = false;
    glove_ = frame->glove;

    if (!frame->hasSkeleton) {
        status_ = HandStatus::WaitingForSkeleton;
        hasFrame_ = false;
        profileUuid_.clear();
        profileName_.clear();
        return false;
    }

    const auto& skeleton = frame->skeleton;
    profileUuid_ = skeleton.profileUuid;
    profileName_ = frame->profileName;
    if (!hasFrame_ || skeleton.generatedAt != lastGeneratedAt_) {
        hasFrame_ = true;
        lastGeneratedAt_ = skeleton.generatedAt;
        lastFrameTime_ = now;
        lastTrackingState_ = skeleton.trackingState;
        if (skeleton.trackingState == ContactGloveSDKv2::TrackingState::Tracked) {
            pose_ = ComputeLocalPose(skeleton.transforms, unitScale_);
            status_ = HandStatus::Tracking;
            return true;
        }
        status_ = HandStatus::NotTracked;
        return false;
    }

    if (now - lastFrameTime_ > kStaleAfter) status_ = HandStatus::Stale;
    return false;
}

} // namespace cgmb
