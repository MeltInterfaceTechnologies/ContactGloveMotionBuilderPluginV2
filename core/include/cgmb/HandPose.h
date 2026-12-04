#pragma once

#include <contactglove/ContactGloveSDKv2.hpp>

#include <array>
#include <cstddef>
#include <string>

namespace cgmb {

enum class HandSide { Left, Right };

constexpr std::size_t kNodeCount = ContactGloveSDKv2::SKELETON_NODE_COUNT;
constexpr int kNoParent = -1;

// SDK positions are meters; MotionBuilder works in centimeters.
constexpr double kMetersToCentimeters = 100.0;

struct Vec3d {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

// Component order matches FBQuaternion (x, y, z, w).
struct Quatd {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
    double w = 1.0;
};

struct NodeLocalTransform {
    Vec3d translation; // Relative to the parent node frame, in output units.
    Quatd rotation;    // Relative to the parent node frame.
};

using HandPose = std::array<NodeLocalTransform, kNodeCount>;
using SkeletonTransforms = std::array<ContactGloveSDKv2::Transform, kNodeCount>;

// Parent node index of each DSP v2 skeleton node (kNoParent for the wrist).
const std::array<int, kNodeCount>& NodeParents();

// Whether DSP v2 sends a local rotation for the node. Wrist and tips have none.
bool NodeHasRotation(std::size_t node);

// Node name without hand prefix, e.g. "Wrist", "ThumbCMC", "IndexTip".
const char* NodeName(std::size_t node);

const char* HandSideName(HandSide side);

// Model name used in MotionBuilder, e.g. "LeftIndexPIP".
std::string NodeModelName(HandSide side, std::size_t node);

Quatd Multiply(const Quatd& a, const Quatd& b);
Quatd Conjugate(const Quatd& q);
Quatd Normalize(const Quatd& q);
Vec3d Rotate(const Quatd& q, const Vec3d& v);

// Converts a DSP v2 skeleton into parent-local transforms for a MotionBuilder hierarchy.
//
// DSP v2 sends wrist-rooted model-space positions (meters) and parent-local rotations for
// 19 nodes. Node orientations are composed from an identity wrist; each translation is
// the parent-to-child offset expressed in the parent's composed frame, so forward
// kinematics reproduces the received positions exactly.
HandPose ComputeLocalPose(const SkeletonTransforms& transforms,
                          double unitScale = kMetersToCentimeters);

// Model-space positions (output units) obtained by forward kinematics of a local pose.
std::array<Vec3d, kNodeCount> ForwardKinematicsPositions(const HandPose& pose);

// Approximate neutral hand in the DSP v2 hand model frame, used before data arrives.
SkeletonTransforms DefaultSkeleton(HandSide side);
HandPose DefaultPose(HandSide side, double unitScale = kMetersToCentimeters);

} // namespace cgmb
