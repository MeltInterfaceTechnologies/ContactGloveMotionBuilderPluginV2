// Connects to DivingStation like the MotionBuilder device and prints what each hand slot
// would apply. Useful to check DSP v2 data without MotionBuilder.

#include "cgmb/GloveSource.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>

namespace {

struct Options {
    cgmb::HostSettings host;
    double durationSeconds = 0.0; // 0 = run until interrupted.
    bool printPose = false;
    bool untilTracking = false;
};

void PrintUsage() {
    std::fprintf(stderr,
                 "usage: cgmb_probe [--host IP] [--port N] [--receive-port N]\n"
                 "                  [--duration SEC] [--raw] [--print-pose] [--until-tracking]\n");
}

bool ParseOptions(int argc, char** argv, Options& options) {
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        const bool hasValue = i + 1 < argc;
        if (arg == "--host" && hasValue) {
            options.host.ipAddress = argv[++i];
        } else if (arg == "--port" && hasValue) {
            options.host.port = static_cast<uint32_t>(std::strtoul(argv[++i], nullptr, 10));
        } else if (arg == "--receive-port" && hasValue) {
            options.host.receivePort =
                static_cast<uint32_t>(std::strtoul(argv[++i], nullptr, 10));
        } else if (arg == "--duration" && hasValue) {
            options.durationSeconds = std::strtod(argv[++i], nullptr);
        } else if (arg == "--raw") {
            options.host.skeletonSource = cgmb::SkeletonSource::Raw;
        } else if (arg == "--print-pose") {
            options.printPose = true;
        } else if (arg == "--until-tracking") {
            options.untilTracking = true;
            options.printPose = true;
        } else {
            return false;
        }
    }
    return true;
}

void PrintJsonString(const std::string& value) {
    std::putchar('"');
    for (unsigned char c : value) {
        if (c == '"' || c == '\\') {
            std::putchar('\\');
            std::putchar(c);
        } else if (c < 0x20) {
            std::printf("\\u%04x", static_cast<unsigned>(c));
        } else {
            std::putchar(c);
        }
    }
    std::putchar('"');
}

void PrintHand(const cgmb::HandPoseCache& hand, bool includePose) {
    std::printf("{\"side\":\"%s\",\"status\":\"%s\",\"tracking\":%u,\"glove\":",
                cgmb::HandSideName(hand.Side()), cgmb::HandStatusText(hand.Status()),
                static_cast<unsigned>(hand.LastTrackingState()));
    PrintJsonString(hand.Glove().id);
    std::printf(",\"name\":");
    PrintJsonString(hand.Glove().name);
    std::printf(",\"profileUuid\":");
    PrintJsonString(hand.ProfileUuid());
    std::printf(",\"profileName\":");
    PrintJsonString(hand.ProfileName());
    if (includePose) {
        std::printf(",\"t\":[");
        for (std::size_t i = 0; i < cgmb::kNodeCount; ++i) {
            const auto& t = hand.Pose()[i].translation;
            std::printf("%s[%.6f,%.6f,%.6f]", i ? "," : "", t.x, t.y, t.z);
        }
        std::printf("],\"r\":[");
        for (std::size_t i = 0; i < cgmb::kNodeCount; ++i) {
            const auto& r = hand.Pose()[i].rotation;
            std::printf("%s[%.6f,%.6f,%.6f,%.6f]", i ? "," : "", r.x, r.y, r.z, r.w);
        }
        std::printf("]");
    }
    std::printf("}\n");
    std::fflush(stdout);
}

} // namespace

int main(int argc, char** argv) {
    Options options;
    if (!ParseOptions(argc, argv, options)) {
        PrintUsage();
        return 2;
    }

    cgmb::GloveSource source;
    const auto result = source.Start(options.host);
    if (result != ContactGloveSDKv2::SDKReturnCode::Success) {
        std::fprintf(stderr, "ConnectToHost failed: %u\n", static_cast<unsigned>(result));
        return 1;
    }

    cgmb::HandPoseCache hands[] = {cgmb::HandPoseCache(cgmb::HandSide::Left),
                                   cgmb::HandPoseCache(cgmb::HandSide::Right)};
    cgmb::HandStatus lastStatus[] = {cgmb::HandStatus::NoGlove, cgmb::HandStatus::NoGlove};
    bool printed[] = {false, false};
    std::string lastProfileName[2];
    std::string lastProfileUuid[2];

    const auto start = std::chrono::steady_clock::now();
    for (;;) {
        const auto now = std::chrono::steady_clock::now();
        bool allTracking = true;
        for (int i = 0; i < 2; ++i) {
            auto& hand = hands[i];
            const bool changed = hand.Update(source.PollHand(hand.Side(), ""), now);
            if (!printed[i] || hand.Status() != lastStatus[i] || (changed && options.printPose) ||
                hand.ProfileName() != lastProfileName[i] || hand.ProfileUuid() != lastProfileUuid[i]) {
                PrintHand(hand, options.printPose);
                printed[i] = true;
                lastStatus[i] = hand.Status();
                lastProfileName[i] = hand.ProfileName();
                lastProfileUuid[i] = hand.ProfileUuid();
            }
            allTracking = allTracking && hand.Status() == cgmb::HandStatus::Tracking;
        }
        if (options.untilTracking && allTracking) return 0;
        if (options.durationSeconds > 0.0 &&
            std::chrono::duration<double>(now - start).count() > options.durationSeconds)
            return options.untilTracking ? 1 : 0;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}
