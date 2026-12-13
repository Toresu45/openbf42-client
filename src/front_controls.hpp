// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "front_key_bindings.hpp"
#include <optional>
#include <string>
namespace bf {
class GameModActivation;
struct SpawnMenuView;
class MenuLexicon;
std::string frontControlsContext(const std::string& layer);
bool frontControlsPageFor(const std::string& context,const std::string& page);
std::optional<FrontKeySlot> frontControlSlot(const std::string& context,int row,unsigned alternate);
std::string frontControlKeyLabel(const std::string& token,const MenuLexicon* lexicon);
void bindFrontControlKeys(const FrontKeyBindings&,const std::string& context,SpawnMenuView&,const MenuLexicon* lexicon=nullptr);
struct FrontAirSettings {
    float mouseSensitivity=0;
    bool invert=false;
    float landSeaSensitivity=0;
    bool landSeaInvert=false;
    static FrontAirSettings load(const GameModActivation&,const std::string& profile);
    bool set(const std::string& binding,float value);
    void bind(SpawnMenuView&)const;
};
}
