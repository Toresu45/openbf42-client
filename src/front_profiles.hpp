// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <filesystem>
#include <string>
#include <vector>

namespace bf {
struct FrontProfile {std::string name,nickname;};

struct FrontProfiles {
    std::vector<FrontProfile> rows;
    size_t selected=0;
    static FrontProfiles installed(const std::filesystem::path& mod);
    size_t find(const std::string& name)const;
    size_t set(std::string name,std::string nickname);
    static std::string displayName(std::string folder);
    static std::string folderName(std::string display);
    static bool validName(const std::string& name);
};
}
