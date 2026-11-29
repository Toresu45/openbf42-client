// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <functional>
#include <optional>
#include <string>
namespace bf {
// GeneralOptions::makeValidPlayerName. Caller supplies DEFAULT_PLAYER_NAME
// from the active lexicon; this function does not invent a native default.
std::string originalValidPlayerName(const std::string&,const std::string& localizedDefault);
// Profile::getPlayerName's opened GeneralOptions.con consumer. A missing
// file is distinct: the original returns empty before validation. This is
// not the full profile activation/ordered Settings CON interpreter.
std::string originalProfilePlayerName(const std::optional<std::string>& openedFile,
    const std::string& localizedDefault);
// GameServer::createPlayer: 23 bytes, then ID suffix, then integer suffixes.
// Name reservation/creation remains the caller's registry operation.
std::string originalCreatedPlayerName(const std::string&,int playerId,
    const std::function<bool(const std::string&)>& nameExists);
}
