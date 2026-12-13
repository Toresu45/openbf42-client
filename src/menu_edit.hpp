// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "menu_font.hpp"
#include <algorithm>
#include <cmath>

namespace bf {
// BfEditNode's retained cursor/scroll clock. Character indices refer to the
// existing menu UTF-16-unit representation; UTF-8 remains the native binding.
struct MenuEditState {
    size_t cursor=0,first=0;
    float blink=-.4f;
    void update(float delta) {
        // onUpdate 0x5f0630..5f0668. Stock BfEditNode leaves +0x3a clear.
        blink+=delta;if(blink>=.4f)blink=-.4f;
    }
    void scroll(const MenuFont& font,const std::u32string& text,float width) {
        cursor=std::min(cursor,text.size());first=std::min(first,text.size());
        if(first>=cursor){first=cursor;return;}
        float remaining=width;
        for(size_t i=cursor;i>first;){--i;remaining-=font.characterWidth(text[i]);
            if(remaining<=0){first=i+1;return;}}
    }
    void click(const MenuFont& font,const std::u32string& text,float x,float width) {
        // onButtonPress 0x5f08xx: first glyph whose right extent reaches the
        // mouse, not a half-glyph nearest-position rule. Retail starts at 0.
        float remaining=width;cursor=text.size();
        for(size_t i=0;i<text.size();++i){remaining-=font.characterWidth(text[i]);
            if(remaining<=width-std::abs(x)){cursor=i;break;}}
        scroll(font,text,width);
    }
    MenuFontRect caret(const MenuFont& font,const std::u32string& text,MenuFontRect box) const {
        float x=box.x;
        for(size_t i=first;i<std::min(cursor,text.size());++i)x+=font.characterWidth(text[i]);
        // onPaint 0x5f03e0..5f04b4 and0x5f04ec..5f05bc: untextured,
        // effect-pipe white, 2 menu pixels wide and the actual font height.
        return {x,box.y,2,font.height};
    }
};
}
