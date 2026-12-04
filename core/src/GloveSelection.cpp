#include "cgmb/GloveSelection.h"

#include <algorithm>

namespace cgmb {

GloveInfo ToGloveInfo(const ContactGloveSDKv2::GloveData& data) {
    GloveInfo info;
    info.id = data.id;
    info.name = data.name;
    info.isLeft = data.isLeft;
    info.connectedState = data.connectedState;
    info.color = data.color;
    info.batteryPercentage = data.batteryPercentage;
    return info;
}

std::vector<GloveInfo> GlovesForSide(const std::vector<GloveInfo>& gloves, HandSide side) {
    const bool wantLeft = side == HandSide::Left;
    std::vector<GloveInfo> result;
    for (const auto& glove : gloves) {
        if (glove.isLeft == wantLeft) result.push_back(glove);
    }
    std::sort(result.begin(), result.end(), [](const GloveInfo& a, const GloveInfo& b) {
        const bool aConnected =
            a.connectedState == ContactGloveSDKv2::DeviceConnectedState::Connected;
        const bool bConnected =
            b.connectedState == ContactGloveSDKv2::DeviceConnectedState::Connected;
        if (aConnected != bConnected) return aConnected;
        return a.id < b.id;
    });
    return result;
}

std::optional<GloveInfo> SelectGlove(const std::vector<GloveInfo>& gloves, HandSide side,
                                     const std::string& requestedId) {
    if (!requestedId.empty()) {
        const auto it = std::find_if(gloves.begin(), gloves.end(),
                                     [&](const GloveInfo& g) { return g.id == requestedId; });
        if (it == gloves.end()) return std::nullopt;
        return *it;
    }
    const auto candidates = GlovesForSide(gloves, side);
    if (candidates.empty()) return std::nullopt;
    return candidates.front();
}

} // namespace cgmb
