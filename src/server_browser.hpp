// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "server_discovery.hpp"
#include <array>
#include <functional>

namespace bf::net {
// Values become active together on Apply. The UI retains separate edit values.
struct ServerBrowserFilters {
    std::string server,players,ping,game,map,customGame{"FILTER_ALL"};
    bool noPassword{},dedicatedOnly{},nonEmptyOnly{},favoritesOnly{};
    bool pureOnly{},officialOnly{},punkBusterOnly{};
};
enum class ServerBrowserSortField { None,Server,Players,Ping,Game,Map };
struct ServerBrowserSort {
    ServerBrowserSortField field{ServerBrowserSortField::None};
    bool ascending{true};
};
// Throws invalid_argument("ERROR_INVALID_FILTER") for an invalid numeric field.
// Native size limits additionally bound authored edit strings to32 bytes.
void validateServerBrowserFilters(const ServerBrowserFilters&);
std::vector<size_t> serverBrowserRows(const std::vector<ServerInfo>&,
    const ServerBrowserFilters&,ServerBrowserSort = {},
    const std::vector<Endpoint>& favorites = {});
// BfMultiplayerLobby::outputServer acquires these picture handles as it
// inserts or replaces a filtered row, even below the visible scroll range.
struct ServerBrowserPicture {
    size_t column;
    float x,y;
    std::string name;
};
std::vector<ServerBrowserPicture> serverBrowserPictures(const ServerInfo&,
    const std::function<std::string(const std::string&)>& modPicture);
struct ServerBrowserDetails {
    std::string name,address,ping;
    // Original column positions: players0,132,172,215,257,290,350;7hidden.
    // Rules0,110,112,220; label in0, value in2. Original labels are literal
    // display strings from g_gamespy_keys, not localization identifiers.
    std::vector<std::array<std::string,8>> players;
    std::vector<std::array<std::string,4>> rules;
};
// Original server strings remain their wire bytes. UI performs its encoding
// conversion. Pass the installed locale's MULTIPLAYER_MS for the ping suffix.
ServerBrowserDetails serverBrowserDetails(const ServerInfo&,const std::string& msLabel);
} // namespace bf::net
