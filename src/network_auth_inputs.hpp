// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "network_auth.hpp"
#include "network_startup.hpp"
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace bf::net {

enum class AuthClientProfile { Unsupported, RetainedMacPpc1600, RetainedWindows1610 };
enum class AuthUnwrittenPolicy {
    RejectUnwrittenFields,
    ZeroUnwrittenFields,
    ZeroUnwrittenMacFields = ZeroUnwrittenFields // Existing callers retain the same explicit repair policy.
};
enum class AuthCredentialKind { Battlefield1942, RoadToRome, SecretWeapons };
std::string_view authProductName(AuthCredentialKind);
enum class AuthInputIssue {
    None, UnsupportedIdentity, UnwrittenFieldsNotAdmitted, MalformedChallenge,
    MissingGameIdentity, UnsupportedExpansion, MissingBaseKey, MissingExpansionKey,
    MissingArchiveChecksum, MissingClockSample, InvalidKey
};
struct OriginalMacAuthClockSample {
    uint32_t unixSeconds;
    int32_t minutesWest;
    int32_t daylightSavingTime;
    bool succeeded;
};
// Original __get_time arithmetic, modulo32 bits; no native clock read.
uint32_t originalMacAuthTime(const OriginalMacAuthClockSample& sample);
struct OriginalAuthNonce {
    uint32_t nonce;
    uint32_t stateAfterTwoDraws;
};
// Each original response reseeds independently. This isolated state intentionally
// does not overwrite the native game's RNG/thread state or call the host rand().
OriginalAuthNonce originalMacAuthNonce(uint32_t originalTimeSeconds);
// Windows time() is UTC Unix seconds; its CRT rand() and draw order differ
// from the retained Mac implementation. Neither helper reads the host clock.
uint32_t originalWindowsAuthTime(const OriginalMacAuthClockSample& sample);
OriginalAuthNonce originalWindowsAuthNonce(uint32_t utcSeconds);

struct AuthIdentityDescription {
    uint32_t gameVersion{}; // BFGameVersionNumber; transport protocol is separately0x1002.
    uint32_t compiledExecutableChecksum{};
    std::string sourceSha256;
    bool windowsServerCompatibilityEstablished{};
};
// Throws for an unrecovered profile; never supplies a guessed wire identity.
AuthIdentityDescription identityForProfile(AuthClientProfile profile);
struct AuthResponseRequirement {
    int32_t selector;
    AuthCredentialKind credential;
    std::string archivePath; // Original logical path; never opened by this module.
};
struct AuthInputRequest {
    AuthClientProfile profile;
    AuthUnwrittenPolicy unwrittenPolicy;
    std::string gameId; // Setup gameId, not modId/mapId or the challenge mod name.
    ServerChallengeEvent challenge;
};
struct AuthInputPlan {
    AuthInputIssue issue{AuthInputIssue::None};
    std::string diagnostic;
    AuthIdentityDescription identity;
    std::vector<AuthResponseRequirement> responses; // Base first, then additional selector.
    bool supported() const { return issue == AuthInputIssue::None; }
};
AuthInputPlan planAuthenticationInputs(const AuthInputRequest& request);

// Borrowed key views exist only during the call; this is not key retrieval or
// storage. Archive values must be supplied from the exact paths in the plan.
// Callers collect one gettimeofday-shaped sample for each response. The profile
// selects original time semantics; Windows ignores the timezone/DST members.
struct SuppliedAuthenticationInputs {
    std::map<AuthCredentialKind,std::string_view> keys;
    std::map<std::string,uint32_t> archiveChecksums;
    std::vector<OriginalMacAuthClockSample> clockSamples;
    bool punkBusterEnabled;
};
struct AuthInputAssembly {
    enum class Status { Ready, UnsupportedAuthInputs };
    Status status{Status::UnsupportedAuthInputs};
    AuthInputIssue issue{AuthInputIssue::None};
    std::string diagnostic;
    AuthIdentityDescription identity;
    bool nativeZeroRepairApplied{};
    std::vector<ChallengeResponseFields> responses;
};
// Pure preflight/assembly. Missing inputs produce no partially usable response
// vector; no file, clock, credential, network or global-RNG service is called.
// Ready only means response fields are assembled, never authenticated/joined.
AuthInputAssembly assembleAuthenticationInputs(const AuthInputRequest& request,
                                               const SuppliedAuthenticationInputs& supplied);

} // namespace bf::net
