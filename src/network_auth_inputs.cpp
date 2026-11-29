// SPDX-License-Identifier: GPL-3.0-or-later
#include "network_auth_inputs.hpp"
#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>

namespace bf::net {
namespace {
constexpr uint32_t retainedMacGameVersion = 1600;
constexpr uint32_t retainedMacExecutableChecksum = 0xabe75410;
constexpr char retainedMacSha256[] = "d0bf1152a5e3e92ce60eb59da3296cdcae93ac4f25ce9189d4691df6f6c23a1a";
constexpr uint32_t retainedWindowsGameVersion = 1610;
constexpr uint32_t retainedWindowsExecutableChecksum = 0xa14aac64;
constexpr char retainedWindowsSha256[] = "607689e2b4ce563e86f70a6f8214cda677c4c3422a54d50738872b0745e39def";
bool sameId(std::string_view left, std::string_view right) {
    if (left.size() != right.size()) return false;
    auto lower=[](unsigned char c) { return c >= 'A' && c <= 'Z' ? uint8_t(c + 32) : c; };
    for (size_t i = 0; i < left.size(); ++i) if (lower(left[i]) != lower(right[i])) return false;
    return true;
}
bool safeModComponent(std::string_view name) {
    // Native path boundary for a server-supplied folder name. The original
    // ChallengeEvent has a16-byte name buffer, including its terminator; do not
    // reproduce its unchecked deserialize write or escape the Mods root.
    if (name.empty() || name.size() > 15 || name == "." || name == "..") return false;
    for (unsigned char c : name) if (c < 32 || c == 127 || c == '/' || c == '\\' || c == ':') return false;
    return true;
}
std::string_view challengeString(const ServerChallengeEvent& event) {
    auto end = std::find(event.challenge.begin(), event.challenge.end(), uint8_t(0));
    if (end == event.challenge.end()) return {};
    return {reinterpret_cast<const char*>(event.challenge.data()), size_t(end - event.challenge.begin())};
}
uint32_t challengePrefix(const ServerChallengeEvent& event) {
    uint32_t value = 0;
    for (unsigned i = 0; i < 4; ++i) value |= uint32_t(event.challenge[i]) << (i * 8);
    return value;
}
AuthInputPlan unsupportedPlan(AuthInputIssue issue, std::string diagnostic) {
    AuthInputPlan plan; plan.issue = issue; plan.diagnostic = std::move(diagnostic); return plan;
}
}
uint32_t originalMacAuthTime(const OriginalMacAuthClockSample& sample) {
    if (!sample.succeeded) return 0xffffffff;
    return sample.unixSeconds + (sample.daylightSavingTime != 0 ? 3600u : 0u) - uint32_t(sample.minutesWest) * 60u;
}
OriginalAuthNonce originalMacAuthNonce(uint32_t seconds) {
    uint32_t state = seconds ^ 0x33333333;
    auto draw = [&] { state = state * 0x41c64e6du + 0x3039u; return (state >> 16) & 0x7fffu; };
    const uint32_t low = draw();
    const uint32_t high = draw();
    return {(high << 16) | low, state};
}
uint32_t originalWindowsAuthTime(const OriginalMacAuthClockSample& sample) {
    return sample.succeeded ? sample.unixSeconds : 0xffffffff;
}
OriginalAuthNonce originalWindowsAuthNonce(uint32_t seconds) {
    uint32_t state = seconds ^ 0x33333333;
    auto draw = [&] { state = state * 0x343fdu + 0x269ec3u; return (state >> 16) & 0x7fffu; };
    const uint32_t high = draw();
    const uint32_t low = draw();
    return {(high << 16) | low, state};
}
AuthIdentityDescription identityForProfile(AuthClientProfile profile) {
    switch (profile) {
    case AuthClientProfile::RetainedMacPpc1600:
        return {retainedMacGameVersion, retainedMacExecutableChecksum, retainedMacSha256, false};
    case AuthClientProfile::RetainedWindows1610:
        return {retainedWindowsGameVersion, retainedWindowsExecutableChecksum, retainedWindowsSha256, false};
    default:
        throw std::invalid_argument("No recovered authentication identity for this client profile");
    }
}
std::string_view authProductName(AuthCredentialKind product) {
    switch (product) {
    case AuthCredentialKind::Battlefield1942: return "Battlefield 1942";
    case AuthCredentialKind::RoadToRome: return "Road to Rome";
    case AuthCredentialKind::SecretWeapons: return "Secret Weapons of WWII";
    }
    throw std::invalid_argument("Unknown game credential");
}
AuthInputPlan planAuthenticationInputs(const AuthInputRequest& request) {
    if (request.profile != AuthClientProfile::RetainedMacPpc1600 && request.profile != AuthClientProfile::RetainedWindows1610)
        return unsupportedPlan(AuthInputIssue::UnsupportedIdentity, "No recovered authentication identity for this client profile");
    if (request.unwrittenPolicy != AuthUnwrittenPolicy::ZeroUnwrittenFields)
        return unsupportedPlan(AuthInputIssue::UnwrittenFieldsNotAdmitted, "Original third-checksum and stats fields are unwritten; explicit native repair policy is required");
    if (request.gameId.empty())
        return unsupportedPlan(AuthInputIssue::MissingGameIdentity, "Server game identity is needed to select the original credential path");
    if (request.gameId.size() > 15 || request.gameId.find('\0') != std::string::npos)
        return unsupportedPlan(AuthInputIssue::MalformedChallenge, "Server game identity is outside the bounded original string representation");
    if (challengeString(request.challenge).empty() || request.challenge.expansionId == std::numeric_limits<int32_t>::min())
        return unsupportedPlan(AuthInputIssue::MalformedChallenge, "Authentication challenge is missing its bounded string or has an unrepresentable selector");
    AuthInputPlan plan;
    plan.identity = identityForProfile(request.profile);
    plan.responses.push_back({-1, AuthCredentialKind::Battlefield1942, "Mods/BF1942/Archives/objects.rfa"});
    if (request.challenge.expansionId != -1) {
        if (!safeModComponent(request.challenge.modName))
            return unsupportedPlan(AuthInputIssue::MalformedChallenge, "Authentication mod name is not a supported bounded folder component");
        auto credential = AuthCredentialKind::Battlefield1942;
        if (sameId(request.gameId, "XPack1")) credential = AuthCredentialKind::RoadToRome;
        if (sameId(request.gameId, "XPack2")) {
            if (request.profile == AuthClientProfile::RetainedMacPpc1600)
                return unsupportedPlan(AuthInputIssue::UnsupportedExpansion, "The original Mac authentication profile does not support Secret Weapons of WWII");
            credential = AuthCredentialKind::SecretWeapons;
        }
        plan.responses.push_back({request.challenge.expansionId, credential, "Mods/" + request.challenge.modName + "/Archives/objects.rfa"});
    }
    return plan;
}
AuthInputAssembly assembleAuthenticationInputs(const AuthInputRequest& request, const SuppliedAuthenticationInputs& supplied) {
    const auto plan = planAuthenticationInputs(request);
    AuthInputAssembly result;
    result.issue = plan.issue; result.diagnostic = plan.diagnostic; result.identity = plan.identity;
    if (!plan.supported()) return result;
    auto missing = [&](AuthInputIssue issue, std::string diagnostic) {
        result.issue = issue; result.diagnostic = std::move(diagnostic);
        result.responses.clear(); return result;
    };
    if (supplied.clockSamples.size() != plan.responses.size())
        return missing(AuthInputIssue::MissingClockSample, "One explicit original clock sample is required for each authentication response");
    // Preflight every key and archive before deriving any output, so an absent
    // expansion key cannot accidentally leave a half-authentication packet set.
    for (const auto& response : plan.responses) {
        auto key = supplied.keys.find(response.credential);
        if (key == supplied.keys.end() || key->second.empty()) {
            const bool base = response.credential == AuthCredentialKind::Battlefield1942;
            return missing(base ? AuthInputIssue::MissingBaseKey : AuthInputIssue::MissingExpansionKey,
                           "An owned " + std::string(authProductName(response.credential)) + " key is required");
        }
        // Both original preference calls use a40-byte C-string buffer.
        if (key->second.size() > 39 || key->second.find('\0') != std::string_view::npos)
            return missing(AuthInputIssue::InvalidKey, "Authentication key is outside the recovered preference string bounds");
        if (supplied.archiveChecksums.find(response.archivePath) == supplied.archiveChecksums.end())
            return missing(AuthInputIssue::MissingArchiveChecksum, "Missing supplied checksum for " + response.archivePath);
    }
    const uint32_t prefix = challengePrefix(request.challenge);
    const auto challenge = challengeString(request.challenge);
    const std::array<uint8_t,32> clearedStats{};
    for (size_t i = 0; i < plan.responses.size(); ++i) {
        const auto& requirement = plan.responses[i];
        const auto nonce = request.profile == AuthClientProfile::RetainedWindows1610
            ? originalWindowsAuthNonce(originalWindowsAuthTime(supplied.clockSamples[i]))
            : originalMacAuthNonce(originalMacAuthTime(supplied.clockSamples[i]));
        try {
            const auto response = computeCdKeyResponse(supplied.keys.at(requirement.credential), challenge, nonce.nonce);
            result.responses.emplace_back(response, plan.identity.compiledExecutableChecksum ^ prefix,
                                          supplied.archiveChecksums.at(requirement.archivePath) ^ prefix,
                                          0, requirement.selector, clearedStats, supplied.punkBusterEnabled);
        } catch (const std::invalid_argument&) {
            return missing(AuthInputIssue::InvalidKey, "Authentication key or challenge input is outside the recovered string bounds");
        }
    }
    result.status = AuthInputAssembly::Status::Ready;
    result.nativeZeroRepairApplied = true;
    result.diagnostic = "Response inputs assembled using the selected recovered profile and explicit zero-unwritten repair; server compatibility is unverified";
    return result;
}
} // namespace bf::net
