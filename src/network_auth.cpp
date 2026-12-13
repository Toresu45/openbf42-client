// SPDX-License-Identifier: GPL-3.0-or-later
#include "network_auth.hpp"
#include "network_bitstream.hpp"
#include <CommonCrypto/CommonDigest.h>
#include <charconv>
#include <stdexcept>

namespace bf::net {
namespace {
constexpr char hexDigits[] = "0123456789abcdef";
void writeHexDigest(const std::array<uint8_t,16>& digest, uint8_t* output) {
    for (size_t i = 0; i < digest.size(); ++i) {
        output[i * 2] = uint8_t(hexDigits[digest[i] >> 4]);
        output[i * 2 + 1] = uint8_t(hexDigits[digest[i] & 15]);
    }
}
// MD5 is required by the original protocol; this is not a new cryptographic
// design. CommonCrypto is the native Apple implementation of that primitive.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
std::array<uint8_t,16> md5(std::string_view first, std::string_view second = {}, std::string_view third = {}) {
    CC_MD5_CTX context;
    CC_MD5_Init(&context);
    for (const auto part : {first, second, third}) if (!part.empty())
        CC_MD5_Update(&context, part.data(), CC_LONG(part.size()));
    std::array<uint8_t,16> digest{};
    CC_MD5_Final(digest.data(), &context);
    return digest;
}
#pragma clang diagnostic pop
constexpr std::array<uint32_t,256> checksumTable() {
    std::array<uint32_t,256> table{};
    for (uint32_t i = 0; i < table.size(); ++i) {
        uint32_t value = i << 24;
        for (unsigned bit = 0; bit < 8; ++bit)
            value = (value << 1) ^ ((value & 0x80000000) ? 0x04c11db7 : 0);
        table[i] = value;
    }
    return table;
}
}
std::array<uint8_t,73> computeCdKeyResponse(std::string_view key, std::string_view challenge, uint32_t nonce) {
    // The original uses strlen/sprintf and checks 2*keyLen+challengeLen+8<512.
    // Check views before arithmetic; reject embedded terminators, rather than
    // silently authenticating a truncated key supplied by an eventual UI.
    if (key.empty() || key.size() > 251 || challenge.empty() || challenge.size() > 503 ||
        2 * key.size() + challenge.size() + 8 >= 512 ||
        key.find('\0') != std::string_view::npos || challenge.find('\0') != std::string_view::npos)
        throw std::invalid_argument("Invalid CD-key response input length or embedded terminator");
    std::array<uint8_t,73> result{};
    writeHexDigest(md5(key), result.data());
    for (unsigned i = 0; i < 8; ++i) result[32 + i] = uint8_t(hexDigits[(nonce >> (28 - i * 4)) & 15]);
    std::array<char,5> decimal{};
    const auto converted = std::to_chars(decimal.data(), decimal.data() + decimal.size(), nonce % 0xffff);
    if (converted.ec != std::errc{}) throw std::logic_error("CD-key response nonce conversion failed");
    writeHexDigest(md5(key, {decimal.data(), size_t(converted.ptr - decimal.data())}, challenge), result.data() + 40);
    return result;
}
void OriginalFileChecksum::update(const uint8_t* bytes, size_t count) {
    if (!bytes && count) throw std::invalid_argument("Missing checksum input bytes");
    static constexpr auto table = checksumTable();
    for (size_t i = 0; i < count; ++i) state_ = (state_ << 8) ^ table[(state_ >> 24) ^ bytes[i]];
}
uint32_t originalFileChecksum(const uint8_t* bytes, size_t count) {
    OriginalFileChecksum checksum;
    checksum.update(bytes,count);
    return checksum.value();
}
EncodedChallengeResponse serializeChallengeResponse(const ChallengeResponseFields& fields) {
    if (fields.keyResponse.back() != 0)
        throw std::invalid_argument("CD-key response lacks its fixed terminator");
    for (size_t i = 0; i < 72; ++i) {
        const auto c = fields.keyResponse[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
            throw std::invalid_argument("CD-key response contains invalid digest or nonce text");
    }
    NetworkBitWriter writer(122);
    writer.writeUnsigned(0x15, 7);
    writer.writeBits(fields.keyResponse.data(), 73 * 8);
    writer.writeUnsigned(fields.executableChecksum, 32);
    writer.writeUnsigned(fields.objectsChecksum, 32);
    writer.writeUnsigned(fields.thirdChecksum, 32);
    writer.writeSigned(fields.selector, 32);
    writer.writeBits(fields.statsResponse.data(), 32 * 8);
    writer.writeBool(fields.punkBusterEnabled);
    return {writer.bytes(), writer.bitSize()};
}
} // namespace bf::net
