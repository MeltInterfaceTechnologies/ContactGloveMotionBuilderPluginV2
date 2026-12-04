#include "cgmb/HandPose.h"

#include <cmath>

namespace cgmb {
namespace {

constexpr std::array<int, kNodeCount> kParents = {
    kNoParent,
    0, 1, 2, 3,
    0, 5, 6, 7, 8,
    0, 10, 11, 12, 13,
    0, 15, 16, 17, 18,
    0, 20, 21, 22, 23,
};

constexpr std::array<const char*, kNodeCount> kNodeNames = {
    "Wrist",
    "ThumbCMC", "ThumbMCP", "ThumbIP", "ThumbTip",
    "IndexCMC", "IndexMCP", "IndexPIP", "IndexDIP", "IndexTip",
    "MiddleCMC", "MiddleMCP", "MiddlePIP", "MiddleDIP", "MiddleTip",
    "RingCMC", "RingMCP", "RingPIP", "RingDIP", "RingTip",
    "LittleCMC", "LittleMCP", "LittlePIP", "LittleDIP", "LittleTip",
};

// Right hand, meters: +X toward the wrist, +Y toward the back of the hand,
// +Z from the little finger toward the thumb.
constexpr std::array<std::array<double, 3>, kNodeCount> kRightNeutralPositions = {{
    {0.0, 0.0, 0.0},
    {-0.020, -0.010, 0.025}, {-0.045, -0.012, 0.040}, {-0.070, -0.012, 0.050}, {-0.090, -0.012, 0.057},
    {-0.020, 0.0, 0.012}, {-0.090, 0.0, 0.022}, {-0.130, 0.0, 0.024}, {-0.155, 0.0, 0.025}, {-0.175, 0.0, 0.026},
    {-0.020, 0.0, 0.003}, {-0.092, 0.0, 0.003}, {-0.137, 0.0, 0.003}, {-0.165, 0.0, 0.003}, {-0.187, 0.0, 0.003},
    {-0.020, 0.0, -0.008}, {-0.087, 0.0, -0.016}, {-0.127, 0.0, -0.018}, {-0.153, 0.0, -0.019}, {-0.173, 0.0, -0.020},
    {-0.020, 0.0, -0.018}, {-0.080, 0.0, -0.033}, {-0.110, 0.0, -0.037}, {-0.130, 0.0, -0.039}, {-0.148, 0.0, -0.041},
}};

Vec3d ToVec3d(const ContactGloveSDKv2::Vec3& v) {
    return {v.x, v.y, v.z};
}

Quatd ToQuatd(const ContactGloveSDKv2::Quaternion& q) {
    return {q.x, q.y, q.z, q.w};
}

Vec3d Sub(const Vec3d& a, const Vec3d& b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

Vec3d Add(const Vec3d& a, const Vec3d& b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

Vec3d Scale(const Vec3d& v, double s) {
    return {v.x * s, v.y * s, v.z * s};
}

Vec3d Cross(const Vec3d& a, const Vec3d& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

} // namespace

const std::array<int, kNodeCount>& NodeParents() {
    return kParents;
}

bool NodeHasRotation(std::size_t node) {
    if (node == 0 || node >= kNodeCount) return false;
    // Tips are the last node of each finger chain: 4, 9, 14, 19, 24.
    return (node + 1) % 5 != 0;
}

const char* NodeName(std::size_t node) {
    return node < kNodeCount ? kNodeNames[node] : "";
}

const char* HandSideName(HandSide side) {
    return side == HandSide::Left ? "Left" : "Right";
}

std::string NodeModelName(HandSide side, std::size_t node) {
    return std::string(HandSideName(side)) + NodeName(node);
}

Quatd Multiply(const Quatd& a, const Quatd& b) {
    return {
        a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
        a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
        a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
        a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
    };
}

Quatd Conjugate(const Quatd& q) {
    return {-q.x, -q.y, -q.z, q.w};
}

Quatd Normalize(const Quatd& q) {
    const double n = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (!(n > 0.0) || !std::isfinite(n)) return Quatd{};
    return {q.x / n, q.y / n, q.z / n, q.w / n};
}

Vec3d Rotate(const Quatd& q, const Vec3d& v) {
    const Vec3d u{q.x, q.y, q.z};
    const Vec3d t = Scale(Cross(u, v), 2.0);
    return Add(Add(v, Scale(t, q.w)), Cross(u, t));
}

HandPose ComputeLocalPose(const SkeletonTransforms& transforms, double unitScale) {
    HandPose pose{};
    std::array<Quatd, kNodeCount> global{};

    pose[0].translation = Scale(ToVec3d(transforms[0].position), unitScale);
    for (std::size_t node = 1; node < kNodeCount; ++node) {
        const auto parent = static_cast<std::size_t>(kParents[node]);
        const Quatd local =
            NodeHasRotation(node) ? Normalize(ToQuatd(transforms[node].rotation)) : Quatd{};
        global[node] = Multiply(global[parent], local);

        const Vec3d offset =
            Sub(ToVec3d(transforms[node].position), ToVec3d(transforms[parent].position));
        pose[node].translation = Scale(Rotate(Conjugate(global[parent]), offset), unitScale);
        pose[node].rotation = local;
    }
    return pose;
}

std::array<Vec3d, kNodeCount> ForwardKinematicsPositions(const HandPose& pose) {
    std::array<Vec3d, kNodeCount> positions{};
    std::array<Quatd, kNodeCount> global{};
    positions[0] = pose[0].translation;
    global[0] = pose[0].rotation;
    for (std::size_t node = 1; node < kNodeCount; ++node) {
        const auto parent = static_cast<std::size_t>(kParents[node]);
        positions[node] = Add(positions[parent], Rotate(global[parent], pose[node].translation));
        global[node] = Multiply(global[parent], pose[node].rotation);
    }
    return positions;
}

SkeletonTransforms DefaultSkeleton(HandSide side) {
    const float zSign = side == HandSide::Left ? -1.0f : 1.0f;
    SkeletonTransforms transforms{};
    for (std::size_t node = 0; node < kNodeCount; ++node) {
        const auto& p = kRightNeutralPositions[node];
        transforms[node].position = {static_cast<float>(p[0]), static_cast<float>(p[1]),
                                     static_cast<float>(p[2]) * zSign};
    }
    return transforms;
}

HandPose DefaultPose(HandSide side, double unitScale) {
    return ComputeLocalPose(DefaultSkeleton(side), unitScale);
}

} // namespace cgmb
