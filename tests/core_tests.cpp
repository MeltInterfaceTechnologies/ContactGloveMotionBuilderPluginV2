#include "cgmb/GloveSelection.h"
#include "cgmb/GloveSource.h"
#include "cgmb/HandPose.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

using namespace cgmb;
using ContactGloveSDKv2::DeviceConnectedState;
using ContactGloveSDKv2::SkeletonDataType;
using ContactGloveSDKv2::TrackingState;

namespace {

int g_failures = 0;

void Check(bool condition, const char* expression, const char* file, int line) {
    if (condition) return;
    ++g_failures;
    std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", file, line, expression);
}

#define CHECK(expr) Check((expr), #expr, __FILE__, __LINE__)

bool Near(double a, double b, double tolerance = 1e-6) {
    return std::fabs(a - b) <= tolerance;
}

bool NearVec(const Vec3d& a, const Vec3d& b, double tolerance = 1e-6) {
    return Near(a.x, b.x, tolerance) && Near(a.y, b.y, tolerance) && Near(a.z, b.z, tolerance);
}

bool SameRotation(const Quatd& a, const Quatd& b, double tolerance = 1e-6) {
    const double dot = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    return Near(std::fabs(dot), 1.0, tolerance);
}

ContactGloveSDKv2::Quaternion AxisAngle(double ax, double ay, double az, double degrees) {
    const double half = degrees * 3.14159265358979323846 / 360.0;
    const double n = std::sqrt(ax * ax + ay * ay + az * az);
    const double s = std::sin(half) / n;
    return {static_cast<float>(std::cos(half)), static_cast<float>(ax * s),
            static_cast<float>(ay * s), static_cast<float>(az * s)};
}

// Deterministic pseudo-random skeleton with non-trivial rotations on every rotated node.
SkeletonTransforms RandomSkeleton(uint32_t seed) {
    auto next = [&seed]() {
        seed = seed * 1664525u + 1013904223u;
        return static_cast<double>(seed >> 8) / static_cast<double>(1u << 24) * 2.0 - 1.0;
    };
    SkeletonTransforms transforms = DefaultSkeleton(HandSide::Right);
    for (std::size_t node = 0; node < kNodeCount; ++node) {
        auto& p = transforms[node].position;
        p.x += static_cast<float>(next() * 0.01);
        p.y += static_cast<float>(next() * 0.01);
        p.z += static_cast<float>(next() * 0.01);
        if (NodeHasRotation(node))
            transforms[node].rotation = AxisAngle(next(), next(), next() + 1.5, next() * 80.0);
    }
    return transforms;
}

void TestTopologyMatchesSdk() {
    CHECK(NodeParents()[0] == kNoParent);
    int rotated = 0;
    for (std::size_t node = 1; node < kNodeCount; ++node) {
        CHECK(NodeParents()[node] >= 0 && static_cast<std::size_t>(NodeParents()[node]) < node);
        if (NodeHasRotation(node)) ++rotated;
    }
    CHECK(rotated == 19);
    const std::vector<std::size_t> expected = {1, 2, 3, 5, 6, 7, 8, 10, 11, 12,
                                               13, 15, 16, 17, 18, 20, 21, 22, 23};
    for (auto node : expected) CHECK(NodeHasRotation(node));
    CHECK(!NodeHasRotation(0));
    CHECK(!NodeHasRotation(4));
    CHECK(!NodeHasRotation(24));

    CHECK(std::string(NodeName(static_cast<std::size_t>(SkeletonDataType::SkeletonIndexPIP))) ==
          "IndexPIP");
    CHECK(std::string(NodeName(static_cast<std::size_t>(SkeletonDataType::SkeletonLittleTip))) ==
          "LittleTip");
    CHECK(NodeModelName(HandSide::Left, 7) == "LeftIndexPIP");
    CHECK(NodeModelName(HandSide::Right, 0) == "RightWrist");
}

void TestIdentityRotationsGiveScaledOffsets() {
    const auto skeleton = DefaultSkeleton(HandSide::Right);
    const auto pose = ComputeLocalPose(skeleton);
    for (std::size_t node = 1; node < kNodeCount; ++node) {
        const auto& p = skeleton[node].position;
        const auto& q = skeleton[static_cast<std::size_t>(NodeParents()[node])].position;
        CHECK(NearVec(pose[node].translation,
                      {(p.x - q.x) * 100.0, (p.y - q.y) * 100.0, (p.z - q.z) * 100.0}, 1e-4));
        CHECK(SameRotation(pose[node].rotation, Quatd{}));
    }
}

void TestParentRotationIsRemovedFromChildOffset() {
    SkeletonTransforms skeleton{};
    skeleton[1].position = {-0.02f, 0.0f, 0.02f};
    skeleton[1].rotation = AxisAngle(0, 0, 1, 90.0);
    skeleton[2].position = {-0.03f, 0.0f, 0.02f};
    const auto pose = ComputeLocalPose(skeleton);
    // The 1 cm offset along -X becomes +Y in a frame rotated 90 degrees about Z.
    CHECK(NearVec(pose[2].translation, {0.0, 1.0, 0.0}, 1e-5));
    CHECK(NearVec(pose[1].translation, {-2.0, 0.0, 2.0}, 1e-5));
}

void TestForwardKinematicsReproducesPositions() {
    for (uint32_t seed = 1; seed <= 20; ++seed) {
        const auto skeleton = RandomSkeleton(seed);
        const auto pose = ComputeLocalPose(skeleton);
        const auto positions = ForwardKinematicsPositions(pose);
        for (std::size_t node = 0; node < kNodeCount; ++node) {
            const auto& p = skeleton[node].position;
            CHECK(NearVec(positions[node], {p.x * 100.0, p.y * 100.0, p.z * 100.0}, 1e-4));
            if (NodeHasRotation(node)) {
                const auto& r = skeleton[node].rotation;
                CHECK(SameRotation(pose[node].rotation, Normalize({r.x, r.y, r.z, r.w}), 1e-6));
            }
        }
    }
}

void TestWristAndTipRotationsAreIgnored() {
    auto skeleton = DefaultSkeleton(HandSide::Left);
    skeleton[0].rotation = AxisAngle(1, 0, 0, 45.0);
    skeleton[9].rotation = AxisAngle(0, 1, 0, 30.0);
    const auto pose = ComputeLocalPose(skeleton);
    CHECK(SameRotation(pose[0].rotation, Quatd{}));
    CHECK(SameRotation(pose[9].rotation, Quatd{}));
}

void TestQuaternionHelpers() {
    CHECK(SameRotation(Normalize({0, 0, 0, 0}), Quatd{}));
    const Quatd q = Normalize({0.0, 0.0, 2.0, 2.0});
    CHECK(NearVec(Rotate(q, {1, 0, 0}), {0, 1, 0}));
    CHECK(NearVec(Rotate(Multiply(q, Conjugate(q)), {0.3, -0.2, 0.7}), {0.3, -0.2, 0.7}));
}

void TestDefaultSkeletonMirrorsZ() {
    const auto left = DefaultSkeleton(HandSide::Left);
    const auto right = DefaultSkeleton(HandSide::Right);
    for (std::size_t node = 0; node < kNodeCount; ++node) {
        CHECK(left[node].position.x == right[node].position.x);
        CHECK(left[node].position.y == right[node].position.y);
        CHECK(left[node].position.z == -right[node].position.z);
    }
    // Right thumb is on +Z, middle finger extends along -X.
    CHECK(right[4].position.z > 0.0f);
    CHECK(right[14].position.x < -0.1f);
}

GloveInfo MakeGlove(const std::string& id, bool isLeft, DeviceConnectedState state) {
    GloveInfo glove;
    glove.id = id;
    glove.isLeft = isLeft;
    glove.connectedState = state;
    return glove;
}

void TestGloveSelection() {
    const std::vector<GloveInfo> gloves = {
        MakeGlove("R-2", false, DeviceConnectedState::Connected),
        MakeGlove("L-2", true, DeviceConnectedState::Connected),
        MakeGlove("L-1", true, DeviceConnectedState::Pairing),
        MakeGlove("R-1", false, DeviceConnectedState::Connected),
    };
    CHECK(SelectGlove(gloves, HandSide::Left, "")->id == "L-2");
    CHECK(SelectGlove(gloves, HandSide::Right, "")->id == "R-1");
    CHECK(SelectGlove(gloves, HandSide::Left, "L-1")->id == "L-1");
    CHECK(!SelectGlove(gloves, HandSide::Left, "missing"));
    CHECK(!SelectGlove({}, HandSide::Right, ""));

    const auto left = GlovesForSide(gloves, HandSide::Left);
    CHECK(left.size() == 2 && left[0].id == "L-2" && left[1].id == "L-1");
}

HandFrame MakeFrame(const std::string& id, ContactGloveSDKv2::Timestamp generatedAt,
                    TrackingState state, float indexTipX) {
    HandFrame frame;
    frame.glove = MakeGlove(id, false, DeviceConnectedState::Connected);
    frame.hasSkeleton = true;
    frame.skeleton.id = id;
    frame.skeleton.generatedAt = generatedAt;
    frame.skeleton.trackingState = state;
    frame.skeleton.transforms = DefaultSkeleton(HandSide::Right);
    frame.skeleton.transforms[9].position.x = indexTipX;
    return frame;
}

void TestHandPoseCache() {
    using Clock = HandPoseCache::Clock;
    const auto t0 = Clock::now();
    HandPoseCache cache(HandSide::Right);
    const auto defaultTip = cache.Pose()[9].translation;

    CHECK(!cache.Update(std::nullopt, t0));
    CHECK(cache.Status() == HandStatus::NoGlove);

    HandFrame waiting;
    waiting.glove = MakeGlove("R-1", false, DeviceConnectedState::Connected);
    CHECK(!cache.Update(waiting, t0));
    CHECK(cache.Status() == HandStatus::WaitingForSkeleton);

    CHECK(cache.Update(MakeFrame("R-1", 100, TrackingState::Tracked, -0.20f), t0));
    CHECK(cache.Status() == HandStatus::Tracking);
    const auto trackedTip = cache.Pose()[9].translation;
    CHECK(!NearVec(trackedTip, defaultTip));

    // Same frame again: no change, not stale yet.
    CHECK(!cache.Update(MakeFrame("R-1", 100, TrackingState::Tracked, -0.20f),
                        t0 + std::chrono::milliseconds(500)));
    CHECK(cache.Status() == HandStatus::Tracking);

    // IK failure keeps the last applied pose.
    CHECK(!cache.Update(MakeFrame("R-1", 200, TrackingState::IkFailed, -0.10f),
                        t0 + std::chrono::milliseconds(600)));
    CHECK(cache.Status() == HandStatus::NotTracked);
    CHECK(cache.LastTrackingState() == TrackingState::IkFailed);
    CHECK(NearVec(cache.Pose()[9].translation, trackedTip));

    // No new frame for longer than kStaleAfter.
    CHECK(!cache.Update(MakeFrame("R-1", 200, TrackingState::IkFailed, -0.10f),
                        t0 + std::chrono::milliseconds(1700)));
    CHECK(cache.Status() == HandStatus::Stale);

    // Switching gloves applies the new glove's frame even with the same timestamp.
    CHECK(cache.Update(MakeFrame("R-2", 200, TrackingState::Tracked, -0.18f),
                       t0 + std::chrono::milliseconds(1800)));
    CHECK(cache.Glove().id == "R-2");
    CHECK(cache.Status() == HandStatus::Tracking);
}

void TestProfileMetadataUpdatesWithoutPoseChange() {
    const auto t0 = HandPoseCache::Clock::now();
    HandPoseCache cache(HandSide::Right);
    auto frame = MakeFrame("R-1", 100, TrackingState::Tracked, -0.20f);
    frame.skeleton.profileUuid = "0f8b6a52-3c1d-4e0a-9b7e-5d2c1a4f6e01";
    CHECK(cache.Update(frame, t0));
    CHECK(cache.ProfileUuid() == frame.skeleton.profileUuid);
    CHECK(cache.ProfileName().empty());

    frame.profileName = "Studio profile";
    CHECK(!cache.Update(frame, t0 + std::chrono::milliseconds(20)));
    CHECK(cache.ProfileName() == "Studio profile");
    CHECK(cache.Status() == HandStatus::Tracking);

    frame.glove = MakeGlove("R-2", false, DeviceConnectedState::Connected);
    frame.hasSkeleton = false;
    CHECK(!cache.Update(frame, t0 + std::chrono::milliseconds(40)));
    CHECK(cache.ProfileUuid().empty());
    CHECK(cache.ProfileName().empty());
}

} // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"TopologyMatchesSdk", TestTopologyMatchesSdk},
        {"IdentityRotationsGiveScaledOffsets", TestIdentityRotationsGiveScaledOffsets},
        {"ParentRotationIsRemovedFromChildOffset", TestParentRotationIsRemovedFromChildOffset},
        {"ForwardKinematicsReproducesPositions", TestForwardKinematicsReproducesPositions},
        {"WristAndTipRotationsAreIgnored", TestWristAndTipRotationsAreIgnored},
        {"QuaternionHelpers", TestQuaternionHelpers},
        {"DefaultSkeletonMirrorsZ", TestDefaultSkeletonMirrorsZ},
        {"GloveSelection", TestGloveSelection},
        {"HandPoseCache", TestHandPoseCache},
        {"ProfileMetadataUpdatesWithoutPoseChange", TestProfileMetadataUpdatesWithoutPoseChange},
    };
    for (const auto& test : tests) {
        const int before = g_failures;
        test.second();
        std::printf("[%s] %s\n", g_failures == before ? "PASS" : "FAIL", test.first);
    }
    return g_failures == 0 ? 0 : 1;
}
