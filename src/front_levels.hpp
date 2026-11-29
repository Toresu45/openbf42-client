// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vfs.hpp"
#include <array>
#include <optional>

namespace bf {
class GameModActivation;
class MenuLexicon;
std::vector<std::string> originalMenuLevelOrder(Vfs&,const MenuLexicon&);
struct FrontLevel {
    std::filesystem::path archive;
    std::string directory,serverInfoIcon;
    std::string name,thumbnail,briefingPicture,loadPicture,backgroundMusic,conquestObjectives,conquestType;
    // The three menu picture fields hold original Ref2System handle names.
    // The menu binds loadPicture verbatim. A level archive may supply the
    // decoded preview under a different path or extension.
    std::string levelLoadPictureAsset;
    std::array<bool,3> available{};
    std::array<std::optional<unsigned>,3> playerLimit;
    std::array<std::string,3> briefing,objectives;
    bool localized=false;
    std::vector<std::string> modes;
    static std::vector<FrontLevel> skirmishRows(const std::vector<FrontLevel>&,Vfs&,const MenuLexicon&);
    static std::vector<FrontLevel> catalog(const GameModActivation&);
    static std::vector<FrontLevel> skirmish(const std::filesystem::path& directory);
};
}
