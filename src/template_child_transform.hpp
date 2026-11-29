// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "console_arguments.hpp"
#include "console_reused_float.hpp"
#include <simd/simd.h>
#include <optional>
#include <utility>
namespace bf {
inline std::optional<size_t> originalTemplateChildMember(
        const std::vector<std::string>& words,int activeMember,size_t childCount){
    if(words.size()!=1&&words.size()!=2)return {};
    // Both bundle setters accept a vector and an optional integer member index.
    // Formatted integer extraction leaves an authored suffix unread.
    int member=activeMember;
    if(words.size()==2){
        std::istringstream in(words[1]);in.imbue(std::locale::classic());
        if(!(in>>member))throw std::runtime_error("Unresolved template member index: "+words[1]);
    }
    if(member<0||size_t(member)>=childCount)return {};
    return size_t(member);
}
inline std::optional<std::pair<size_t,simd::float3>> originalTemplateChildTransformValue(
        const std::vector<std::string>& words,int activeMember,size_t childCount){
    const auto member=originalTemplateChildMember(words,activeMember,childCount);
    if(!member)return {};
    // Position 0x183928 and rotation 0x183d28 reuse the same stack float
    // across all axes. Both leave trailing characters in the stream unread.
    const auto values=originalConsoleReusedFloatComponents<3>(words[0],"template child transform");
    return std::pair<size_t,simd::float3>{*member,simd::float3{values[0],values[1],values[2]}};
}
inline std::optional<std::pair<size_t,simd::float3>> originalTemplateChildTransformValue(
        const std::string& argument,int activeMember,size_t childCount){
    return originalTemplateChildTransformValue(originalConsoleArguments(argument),activeMember,childCount);
}
template<class Children>void applyTemplateChildTransform(const std::string& property,
        const std::string& arguments,int activeMember,Children& children){
    if(auto member=originalTemplateChildTransformValue(arguments,activeMember,children.size())){
        auto& child=children[member->first];
        if(property=="setposition")child.position=member->second;
        else child.rotation=member->second;
    }
}
}
