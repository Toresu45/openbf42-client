// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <string>
namespace bf {
// Retail initializes the counter to one before addBundleChilds increments it.
inline constexpr unsigned originalInitialBundleVariantOrdinal=1;
// BundleTemplate::addBundleChilds 0x19697c..0x1969f0 uses one construction
// counter for every child declaration, including soldier visual parts.
inline std::string originalBundleVariantName(const std::string& base,unsigned count,unsigned& ordinal) {
    if(!count)return base;
    ++ordinal;if(ordinal>count)ordinal=1;
    return base+std::to_string(ordinal);
}
}
