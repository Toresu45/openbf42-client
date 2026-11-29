// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "network_ghost.hpp"
namespace bf::net {
struct SimpleObjectBaselineReferences140 {
    // BaseLineData offsets0,+0x0c,+0x24; angular is not the next vector.
    std::array<float,3> position{},linearVelocity{},angularVelocity{};
};
struct SimpleObjectWireContext140 {
    std::array<float,3> compressionOrigin{};
    // Derived from this object's actual PhysicsNode and Armor interfaces.
    bool mobile=false,fullPrecision=false;
    // The Armor getter's float is truncated toward zero by the original
    // conversion; do not reuse init()'s separate ceil(current HP) path.
    std::optional<uint32_t> maximumHitpoints;
    // Original BaseLineData entry supplies only these three references.
    // The caller advances that entry by100 shorts after a successful decode.
    std::optional<SimpleObjectBaselineReferences140> baseline;
};
struct SimpleObjectNetworkUpdate140 {
    uint16_t mask=0;
    std::optional<std::array<float,3>> position,linearVelocity,linearAcceleration,
        angularVelocity,angularAcceleration,friction,rotationalFriction;
    std::optional<std::array<float,4>> orientation;
    std::optional<bool> sleeping; // isSleeping: true applies setSleepiness(-1).
    std::optional<uint32_t> hitpoints;
    std::optional<uint8_t> objectField102;
};
// SimpleObjectNetworkable::setNetUpdate, Linux0x8236d00. Decodes this concrete
// component only, transactionally; does not fabricate a descriptor, baseline,
// actor, or prediction state to get around incomplete world construction.
SimpleObjectNetworkUpdate140 readSimpleObjectNetworkUpdate140(NetworkBitReader&,
    const SimpleObjectWireContext140&);
}
