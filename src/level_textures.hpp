// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vfs.hpp"
namespace bf {
// TextureManager's level-specific alternative directories, in declaration order.
class LevelTexturePaths {
    std::string levelPrefix_;
    std::vector<std::string> directories_;
public:
    LevelTexturePaths()=default;
    LevelTexturePaths(Vfs&,const std::string& levelPrefix);
    const std::vector<std::string>& directories() const {return directories_;}
    std::string resolve(const Vfs&,const std::string& authored) const;
    // TextureManager::load's missing-file branch. The fallback explicitly
    // requests DDS; an unrelated TGA is not a substitute for defaultTexture.
    std::string resolveWithFallback(const Vfs&,const std::string& authored,bool required=true) const;
};
}
