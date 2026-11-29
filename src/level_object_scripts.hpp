// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vfs.hpp"
#include "ai_startup.hpp"
namespace bf {
// Preserve single arguments containing spaces when adapting evaluated console
// words for the legacy typed declarations. An empty quoted argument is significant.
inline std::string levelCommandArguments(const std::vector<std::string>& words){
    std::string args;
    for(const auto& word:words){
        if(!args.empty())args+=' ';
        const bool keepQuotes=word.empty()||word.find_first_of(" \t")!=std::string::npos;
        if(keepQuotes)args+='"';
        args+=word;
        if(keepQuotes)args+='"';
    }
    return args;
}
// Game::load begins with Init.con. Run and include share the console's
// normal relative-path, scope, selection and game-mode handling.
inline void runLevelObjectScripts(Vfs& assets,const std::string& prefix,AiStartupConsole& console){
    if(prefix.empty())return;
    const auto path=originalArchivePath(prefix+"/Init.con");
    if(assets.contains(path))console.run({path});
}
}
