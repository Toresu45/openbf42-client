// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>

namespace bf {
// Observations only. The producers never write a file or wait for a disk flush.
struct MovementCorrection {
    uint32_t frame{},ack{},pending{},replayed{},id{};
    const char* path="other";
    std::string station,vehicle;
    std::array<float,3> position{},shift{};
    float speed=-1,immersion=-1;
    int soldierState=-1;
    double displacement{},aimDegrees{},authorityError=-1;
    bool repeatedAck{},firstControl{},alive{},prediction{};
    std::optional<std::array<float,3>> predictedAckVelocity,serverAckVelocity;
};
struct PeerMovementStep {
    uint32_t id{};
    double metres{},sampleAgeMs{};
    bool soldier{};
    std::string object;
    uint32_t interpolationMs{},extrapolationMs{};
};
class OnlineMovementLog {
    struct Impl;
    std::unique_ptr<Impl> impl_;
    explicit OnlineMovementLog(std::unique_ptr<Impl>);
public:
    // Failure to record must never prevent joining or change simulation.
    static std::shared_ptr<OnlineMovementLog> open(const std::filesystem::path& directory,
        uint32_t build,const std::string& mod,const std::string& map) noexcept;
    ~OnlineMovementLog();
    static int64_t nowUs() noexcept;
    void datagram(int64_t now);
    void transport(uint32_t receiveGaps,uint32_t sendLoss,uint32_t sendStalls);
    void pong(uint32_t milliseconds);
    void batch(uint32_t frame,int64_t receivedUs);
    void correction(const MovementCorrection&);
    void peerStep(const PeerMovementStep&);
    void draw(double seconds,int ticks,bool focused);
    void mark();
    void finish();
    bool recording()const noexcept;
};
}
