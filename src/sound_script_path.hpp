// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vfs.hpp"
namespace bf {
// SimpleSoundTemplate::loadSoundScript0x19c7c8..19c7d4 concatenates the
// console's working directory and argument as strings. A leading slash in
// the argument therefore does not replace the directory. SSC include uses
// the same concatenation (directory + "/" + argument) at0x3d5bf4..3d5c10.
inline std::string originalSoundScriptPath(const std::string& source,const std::string& argument){
    const auto file=canonical(source),name=canonical(argument);
    const auto slash=file.rfind('/');
    const auto directory=slash==std::string::npos?std::string{}:file.substr(0,slash+1);
    return std::filesystem::path(directory+name).lexically_normal().generic_string();
}
}
