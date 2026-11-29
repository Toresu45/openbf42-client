// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace bf::net {
struct EncodedLoginStartupEvent {
    std::vector<uint8_t> bytes;
    size_t bitCount{};
};
// Wire range is0..6; the original GameClient setter ignores6 before producing
// an event. Session ownership must preserve that lifecycle separately.
EncodedLoginStartupEvent serializeConnectionTypeEvent(uint8_t type);

// Original client request, not the server's fully initialized player event.
// Names are original encoded bytes, capped at31 plus NUL; no Unicode conversion
// occurs here. Caller owns profile-name encoding and initial team selection.
// Unwritten spawn/AI fields and unused name bytes are safely zeroed explicitly.
EncodedLoginStartupEvent serializeCreatePlayerRequest(std::string_view originalNameBytes,uint8_t team);
} // namespace bf::net
