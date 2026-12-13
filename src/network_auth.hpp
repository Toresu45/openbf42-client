// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace bf::net {

// Pure recovered gcd_compute_response transform. Inputs are the user's owned
// key, the server challenge without its C-string terminator, and an explicit
// client nonce. No key lookup, storage, nonce generation or network operation.
// Output: lower-case MD5(key)[32] + nonce hex[8] + challenge digest[32] + NUL.
// Derived output is credential material too; do not log it outside synthetic tests.
std::array<uint8_t,73> computeCdKeyResponse(std::string_view ownedKey,
                                          std::string_view serverChallenge,
                                          uint32_t clientNonce);

// Original Crc32::calcFileCheckSum byte transform: polynomial 0x04c11db7,
// non-reflected, initial/final XOR 0xffffffff. This computes supplied bytes only;
// it does not substitute the Mac executable's compiled identity constant,
// select files, XOR the challenge, or make a complete ChallengeResponse event.
class OriginalFileChecksum {
    uint32_t state_;
public:
    explicit OriginalFileChecksum(uint32_t initialCrc=0):state_(~initialCrc){}
    void update(const uint8_t* bytes, size_t count);
    uint32_t value() const noexcept { return ~state_; }
};
uint32_t originalFileChecksum(const uint8_t* bytes, size_t count);

// Explicit supplied wire fields: no default constructor or inferred values for
// the Mac caller's unwritten checksum/stats bytes. Construction does not prove
// authentication or establish that any supplied content checksum is valid.
struct ChallengeResponseFields {
    std::array<uint8_t,73> keyResponse;
    uint32_t executableChecksum, objectsChecksum, thirdChecksum;
    int32_t selector;
    std::array<uint8_t,32> statsResponse;
    bool punkBusterEnabled;
    ChallengeResponseFields(const std::array<uint8_t,73>& response,
                            uint32_t executable, uint32_t objects, uint32_t third,
                            int32_t productSelector, const std::array<uint8_t,32>& stats,
                            bool punkBuster)
        : keyResponse(response), executableChecksum(executable), objectsChecksum(objects),
          thirdChecksum(third), selector(productSelector), statsResponse(stats),
          punkBusterEnabled(punkBuster) {}
};
struct EncodedChallengeResponse {
    std::vector<uint8_t> bytes;
    size_t bitCount;
};
// Original event 0x15: 7+584+96+32+256+1 = 976 bits, no byte alignment between
// fields. This is only the event payload, not an event block or datagram.
EncodedChallengeResponse serializeChallengeResponse(const ChallengeResponseFields& fields);

} // namespace bf::net
