#pragma once

#include "cgmb/GloveSelection.h"
#include "cgmb/HandPose.h"

#include <contactglove/ContactGloveSDKv2.hpp>

#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace cgmb {

enum class SkeletonSource { Retargeted, Raw };

struct HostSettings {
    std::string ipAddress = "127.0.0.1";
    uint32_t port = 25791;        // DivingStation DSP v2 receive port.
    uint32_t receivePort = 25788; // Local port the SDK listens on.
    SkeletonSource skeletonSource = SkeletonSource::Retargeted;
};

struct HandFrame {
    GloveInfo glove;
    bool hasSkeleton = false;
    ContactGloveSDKv2::SkeletonData skeleton;
    std::string profileName;
};

// Thread-safe wrapper around ContactGloveSDKv2::SDK for polling one host.
class GloveSource {
public:
    GloveSource();
    ~GloveSource();
    GloveSource(const GloveSource&) = delete;
    GloveSource& operator=(const GloveSource&) = delete;

    ContactGloveSDKv2::SDKReturnCode Start(const HostSettings& host);
    void Stop();
    bool IsRunning() const;

    std::vector<GloveInfo> ListGloves() const;

    // Latest data of the glove selected for the hand; std::nullopt when no glove matches.
    std::optional<HandFrame> PollHand(HandSide side, const std::string& requestedId) const;

private:
    struct ProfileCache;
    std::vector<GloveInfo> ListGlovesLocked() const;
    std::string GetProfileNameLocked(const std::string& uuid) const;

    mutable std::mutex mutex_;
    std::unique_ptr<ContactGloveSDKv2::SDK> sdk_;
    HostSettings host_;
    std::shared_ptr<ProfileCache> profiles_;
};

enum class HandStatus {
    NoGlove,            // No glove is assigned or reported for the hand.
    WaitingForSkeleton, // The glove is known but no HandSkeleton has been received.
    Tracking,           // The latest frame is tracked and applied.
    NotTracked,         // The latest frame reported IkFailed/NotAttempted; last pose is held.
    Stale,              // No new frame within kStaleAfter; last pose is held.
};

const char* HandStatusText(HandStatus status);

// Keeps the last applied pose of a hand slot and its status. Not thread-safe.
class HandPoseCache {
public:
    using Clock = std::chrono::steady_clock;
    static constexpr std::chrono::milliseconds kStaleAfter{1000};

    explicit HandPoseCache(HandSide side, double unitScale = kMetersToCentimeters);

    // Applies a polled frame. Returns true when Pose() changed.
    bool Update(const std::optional<HandFrame>& frame, Clock::time_point now);

    HandSide Side() const { return side_; }
    const HandPose& Pose() const { return pose_; }
    HandStatus Status() const { return status_; }
    const GloveInfo& Glove() const { return glove_; }
    ContactGloveSDKv2::TrackingState LastTrackingState() const { return lastTrackingState_; }
    const std::string& ProfileUuid() const { return profileUuid_; }
    const std::string& ProfileName() const { return profileName_; }

private:
    HandSide side_;
    double unitScale_;
    HandPose pose_;
    HandStatus status_ = HandStatus::NoGlove;
    GloveInfo glove_;
    ContactGloveSDKv2::TrackingState lastTrackingState_ =
        ContactGloveSDKv2::TrackingState::NotAttempted;
    std::string profileUuid_;
    std::string profileName_;
    ContactGloveSDKv2::Timestamp lastGeneratedAt_ = 0;
    bool hasFrame_ = false;
    Clock::time_point lastFrameTime_{};
};

} // namespace cgmb
