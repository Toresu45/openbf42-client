// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "network_bitstream.hpp"
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace bf::net {
float readNetworkSignedNormalized(NetworkBitReader&,unsigned width);
struct NetworkGhostPayload {
    std::vector<uint8_t> bytes;
    size_t bitCount{};
    NetworkBitReader reader()const{return NetworkBitReader(bytes.data(),bytes.size(),bitCount);}
};
struct NetworkGhostControl {
    int32_t inputSequence{};
    bool feedbackFlag{};
    std::array<float,3> compressionOrigin{};
    uint16_t networkId{};
    bool delta{};
    uint8_t baselineIndex{};
    // Still requires the object's actual descriptor/component sequence and
    // control prediction consumer. Retention is not baseline application.
    NetworkGhostPayload state;
};
struct NetworkGhostRecord {
    enum class Action:uint8_t {None=0,Update=1,Deactivate=3};
    Action action{};
    uint16_t networkId{};
    bool initial{};
    NetworkGhostPayload state;
};
struct NetworkGhostBatch {
    uint32_t simulationFrame{};
    std::optional<NetworkGhostControl> control;
    std::vector<NetworkGhostRecord> records;
    size_t bitCount{};
    int64_t localDeliveryUs{}; // Local worker timestamp only. Never serialized.
    std::array<float,3> compressionOrigin()const {
        return control?control->compressionOrigin:std::array<float,3>{};
    }
};
// Reads the exact original ghost stream after ClientConnection's stream mask.
// All length-delimited bodies are retained; unknown component data is never
// interpreted or silently treated as applied. Advances only on complete success.
NetworkGhostBatch readNetworkGhostStream(NetworkBitReader&);

// Shared original primitives. Precision and reference vector must come from
// the correct registered component/baseline; neither is inferred from a model.
std::array<float,3> readNetworkCompressedVector(NetworkBitReader&,
    const std::array<float,3>& reference,float precision);
std::array<float,3> readNetworkHighCompressedVector(NetworkBitReader&,
    const std::array<float,3>& reference,float precision);
std::array<float,4> readNetworkUnitQuaternion(NetworkBitReader&,unsigned componentBits);
struct NetworkFreeCameraUpdate {
    uint8_t mask{};
    std::optional<std::array<float,3>> position;
    std::optional<std::array<float,4>> orientation; // XYZW
    std::optional<int32_t> cameraValue; // Original camera +0x170; semantics not renamed.
    std::optional<bool> cameraFlag;
};
// Complete FreeCamera component wire reader. Does not select a component by
// guessed ID, apply prediction, or update its original 16-sample interpolation.
NetworkFreeCameraUpdate readNetworkFreeCameraUpdate(NetworkBitReader&,
    const std::array<float,3>& compressionOrigin);
} // namespace bf::net
