// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "network_auth_inputs.hpp"
#include <filesystem>
#include <functional>

namespace bf::net {

// Session-only owned credentials. No file/preferences/keychain I/O and no
// printable conversion. The fixed buffers are cleared on replacement, move
// and destruction. Callers must keep this object alive and unchanged while a
// worker borrows it, and must also clear their own UI/string copies.
class SessionAuthCredentials {
    std::array<std::array<char,40>,3> bytes_{};
    std::array<size_t,3> lengths_{};
public:
    SessionAuthCredentials() = default;
    ~SessionAuthCredentials();
    SessionAuthCredentials(const SessionAuthCredentials&) = delete;
    SessionAuthCredentials& operator=(const SessionAuthCredentials&) = delete;
    SessionAuthCredentials(SessionAuthCredentials&&) noexcept;
    SessionAuthCredentials& operator=(SessionAuthCredentials&&) noexcept;
    // Empty removes this product's key. Invalid input clears its old key and
    // returns false; no truncation, normalization or fallback is performed.
    bool set(AuthCredentialKind, std::string_view) noexcept;
    std::string_view get(AuthCredentialKind) const noexcept;
    void clear() noexcept;
};

struct PreparedAuthArchive {
    std::string logicalPath;
    uint64_t byteCount{};
    uint32_t checksum{};
};
struct LocalAuthOptions {
    const SessionAuthCredentials* credentials{};
    // Both are required. Resolver preserves the content system's case/path
    // semantics; its result must be a regular file within this Data root.
    std::filesystem::path dataDirectory;
    std::function<std::filesystem::path(const std::string&)> resolveArchive;
    std::function<bool()> cancelled;
    // Empty uses gettimeofday with the original Mac-shaped timezone sample.
    // Injection exists for deterministic synthetic tests, not nonce guessing.
    std::function<OriginalMacAuthClockSample()> clockSample;
    bool punkBusterEnabled{};
};
struct LocalAuthResult {
    AuthInputAssembly assembly;
    bool cancelled{};
    std::vector<PreparedAuthArchive> archives;
};

// Blocking local preparation for a separate worker. Keep the transport polling
// on its owning worker while checksums are prepared. Checks cancellation between
// bounded reads; checks file identity/metadata before and after the read. Nothing
// is transmitted, persisted, logged, or marked authenticated here. Returned
// responses are credential material too and must never be logged.
LocalAuthResult prepareLocalAuthentication(const AuthInputRequest&, const LocalAuthOptions&);

} // namespace bf::net
