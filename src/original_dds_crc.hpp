// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace bf::net {
// Actual original ITexture2D allocation inputs, not renderer quality guesses.
// The caller must establish successful mip locks and original request ordering.
struct Dds2DAllocation {uint32_t width,height,mipCount;};
struct DdsChecksumSpan {
    enum class Status {Selected,NoContribution,OriginalLoadRejected,Unsupported};
    Status status{Status::Unsupported};
    size_t offset{},size{};
    uint32_t firstSourceMip{},selectedSourceMip{};
    // Renderer TextureFormat selected by TextureHandlerDDS::getTextureFormat.
    uint8_t textureFormat{};
    std::string diagnostic;
};
// Recovers only TextureHandlerDDS::load's final loaded 2D raw-byte span. It
// neither decodes/reorders pixels nor touches CRC/cache state. Cache hits, RCM
// suppression, active intervals and request order are separate original inputs.
// Source zero mip-count becomes1; pitch and header mip-count flag are not used
// by the original byte-count loop. Destination type is established by the caller.
DdsChecksumSpan selectOriginalDdsChecksumSpan(const uint8_t*,size_t,Dds2DAllocation);
}
