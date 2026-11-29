// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dds.hpp"
#include "vfs.hpp"
#include <array>
#include <map>
#include <optional>

namespace bf {
// Retail TGA reader plus the Mac 32-bit texture fallback: L8 becomes RGBA=L.
// Font rendering then whitens RGB using the separate Texture+0x3e state.
Image decodeMenuTGA(const Bytes&);

struct MenuFontGlyph {
    float left=0,width=0,right=0,baseline=0,height=0;
    std::array<uint16_t,4> pixels{}; // x0,y0,x1,y1 in the original atlas
    float advance() const {return right+(left+width);}
};
struct MenuFontRect {float x=0,y=0,width=0,height=0;};
enum class MenuTextAlignment {Left,Center,Right,BfStyle2,OutlineCenter,BfStyle,List,ListChat,WordCenter};
MenuTextAlignment menuTextAlignment(const std::string& originalStyle);
// BfTextNode black passes in original order, including repeated offsets.
// Ratio is DifFont's resolution/800, independent of physical menu scaling.
std::array<std::array<float,2>,8> menuTextOutlineOffsets(float resolutionRatio=1);
// BfNewListBoxNode chatOutline uses its own complete eight-neighbor kernel.
// BfListBoxData resolution defaults to800, independent of the atlas resolution.
std::array<std::array<float,2>,8> menuChatOutlineOffsets(float resolution=800);
// The original lexicon widens UTF16 code units to wchar_t. Preserve those
// units across the viewer's UTF8 string bindings; lone surrogates use WTF8.
std::string menuUTF8(const std::u32string&);
std::u32string menuUTF32(const std::string&);
// Original narrow player names use MSL's unsigned-byte C-locale conversion.
// Convert only that source at the presentation boundary; UI bindings are UTF8.
std::string menuByteStringUTF8(const std::string&);
struct MenuGlyphQuad {
    char32_t character=0;
    MenuFontRect rectangle;
    std::array<float,4> uv{};
};
class MenuFont {
public:
    std::string source,texture,family;
    unsigned version=0,atlasWidth=0,atlasHeight=0;
    unsigned declaredAtlasWidth=0,declaredAtlasHeight=0;
    float height=0;
    // DifFontRenderer sets Texture+0x3e. The caller preserves that renderer
    // state; the atlas stores the original luminance values in RGB.
    bool luminanceAlpha=true;
    Image atlas;
    std::map<char32_t,MenuFontGlyph> glyphs;
    std::map<std::pair<char32_t,char32_t>,float> kernings;
    static MenuFont parseDIF(const std::string&);
    static MenuFont load(Vfs&,const std::string& name,const std::string& language="English");
    const MenuFontGlyph* findGlyph(char32_t) const;
    const MenuFontGlyph& glyph(char32_t) const;
    float characterWidth(char32_t) const;
    float kerning(char32_t,char32_t) const;
    float lineWidth(const std::u32string&) const;
    // Original Style, CenterAlignedStyle, RightAlignedStyle, and BfStyle2 at
    // the 800x600 coordinate scale. None applies the available kerning table.
    std::vector<MenuGlyphQuad> layout(const std::u32string&,MenuFontRect,
        MenuTextAlignment=MenuTextAlignment::Left) const;
};

class MenuLexicon {
    std::map<std::string,std::u32string> strings_;
public:
    std::string language;
    uint32_t rowCount=0,columnCount=0;
    static MenuLexicon parse(const Bytes&,const std::string& language="English");
    static MenuLexicon load(Vfs&,const std::string& language="English");
    const std::u32string* find(const std::string& key) const;
    // Locale::getWideLocale returns the first translation, or widens the
    // original key bytes when no lexicon contains it (including literal labels).
    std::u32string at(const std::string& key) const;
    size_t size() const {return strings_.size();}
};
}
