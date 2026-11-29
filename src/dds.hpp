// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "rfa.hpp"
namespace bf {
struct Image {uint32_t width=0,height=0;Bytes rgba;};
Image decodeDDS(const Bytes& bytes);
std::vector<Image> decodeDDSMipmaps(const Bytes& bytes);
}
