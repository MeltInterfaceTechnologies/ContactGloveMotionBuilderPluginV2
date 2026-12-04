#pragma once

#include "cgmb/HandPose.h"

#include <contactglove/ContactGloveSDKv2.hpp>

#include <optional>
#include <string>
#include <vector>

namespace cgmb {

struct GloveInfo {
    std::string id;
    std::string name;
    bool isLeft = false;
    ContactGloveSDKv2::DeviceConnectedState connectedState =
        ContactGloveSDKv2::DeviceConnectedState::Unknown;
    ContactGloveSDKv2::DeviceColor color = ContactGloveSDKv2::DeviceColor::Achromatic;
    int batteryPercentage = -1;
};

GloveInfo ToGloveInfo(const ContactGloveSDKv2::GloveData& data);

// Gloves for one hand, connected gloves first, then by id.
std::vector<GloveInfo> GlovesForSide(const std::vector<GloveInfo>& gloves, HandSide side);

// Picks the glove that drives a hand slot. An explicit requestedId is used only while that
// glove is reported; an empty requestedId selects the first entry of GlovesForSide().
std::optional<GloveInfo> SelectGlove(const std::vector<GloveInfo>& gloves, HandSide side,
                                     const std::string& requestedId);

} // namespace cgmb
