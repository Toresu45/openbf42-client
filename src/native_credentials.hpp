// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "network_auth_local.hpp"
#include <array>
#include <filesystem>
#include <string>
#include <string_view>

namespace bf {
enum class SavedGameKey { Battlefield1942, RoadToRome, SecretWeapons };
// Local text file outside the game/package. A supplied path is an explicit
// isolated-store override; empty selects Application Support/OpenBF42/cdkeys.txt.
std::filesystem::path gameKeyFilePath();
bool normalizeGameKey(std::string_view input,std::string& output);
// Status is0 on success, ENOENT for a missing file/product, or another errno
// (EBADMSG for malformed file contents). Missing auth files load as empty keys
// with true/ENOENT; other read errors return false and preserve the output.
bool saveGameKey(SavedGameKey,std::string_view,int32_t& status,const std::filesystem::path& path={});
// Empty fields preserve existing products. All nonempty inputs are validated
// before one atomic0600 replacement; malformed existing stores are not erased.
bool saveGameKeys(const std::array<std::string_view,3>&,int32_t& status,const std::filesystem::path& path={});
bool savedGameKeyExists(SavedGameKey,int32_t& status,const std::filesystem::path& path={});
// The session borrows only the product keys requested by the login challenge.
bool loadSavedAuthCredentials(net::SessionAuthCredentials&,int32_t& status,const std::filesystem::path& path={});
void eraseCredentialText(std::string&) noexcept;
// Explicit local administration, hidden stdin only; no keys in argv/output.
int importGameKeysFromStdin();
int checkSavedGameKeys();
}
