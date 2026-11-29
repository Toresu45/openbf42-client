// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/menu_font.hpp"
#include <functional>

static void menuFontTests(const std::function<void(const char*,const std::function<void()>&)>& test) {
    using namespace bf;
    const std::string dif="header\n2\nRetail Test Face\n16\n16\n8\nglyphs\n3\n"
        "32 0 1 2 0 0 0 1 1\n65 1 4 2 6 1 1 5 8\n66 -1 5 1 5 6 1 11 7\nkerning\n1\n65 66 -2\n";
    auto font=MenuFont::parseDIF(dif);
    auto rejected=[](const std::function<void()>& fn){try{fn();}catch(const std::exception&){return true;}return false;};
    test("DIF keeps authored bearing baseline atlas rectangles and unused kerning",[&]{
        check(font.family=="Retail Test Face"&&font.version==2&&font.height==8);
        check(font.glyph(U'A').height==7&&font.glyph(U'B').left==-1&&font.kerning(U'A',U'B')==-2);
        check(font.lineWidth(U"AB")==12&&font.lineWidth(U"A B")==15);
        auto q=font.layout(U"A B",{10,20,100,40});
        check(q.size()==2&&q[0].rectangle.x==11&&q[0].rectangle.y==22);
        check(q[1].rectangle.x==19&&q[1].rectangle.y==23);
        check(q[0].rectangle.width==4&&q[0].rectangle.height==7);
        check(q[0].uv==std::array<float,4>{1.f/16,1.f/16,5.f/16,8.f/16});
    });
    test("Plain Style wraps at equality and distinguishes carriage return from newline",[&]{
        auto q=font.layout(U"AAA",{0,0,7,16});check(q.size()==1); // second baseline equals bottom
        q=font.layout(U"A\nB",{0,0,100,40});check(q.size()==2&&q[1].rectangle.x==6&&q[1].rectangle.y==11);
        q=font.layout(U"A\rB",{0,0,100,40});check(q.size()==2&&q[1].rectangle.x==-1&&q[1].rectangle.y==3);
        q=font.layout(U"A\r\nB",{0,0,100,40});check(q.size()==2&&q[1].rectangle.x==-1&&q[1].rectangle.y==11);
    });
    test("CenterAlignedStyle centers each line without clipping or wrapping",[&]{
        auto q=font.layout(U"AB\r\nA",{0,0,20,1},MenuTextAlignment::Center);
        check(q.size()==3&&q[0].rectangle.x==5&&q[1].rectangle.x==10);
        check(q[2].rectangle.x==7.5f&&q[2].rectangle.y==10);
        q=font.layout(std::u32string{U'A',0,U'\n',U'B'},{0,0,20,40},MenuTextAlignment::Center);
        check(q.size()==1&&q[0].rectangle.x==7.5f);
    });
    test("RightAlignedStyle paints backwards and uses strict left-edge wrapping",[&]{
        auto q=font.layout(U"AB",{0,0,20,40},MenuTextAlignment::Right);
        check(q.size()==2&&q[0].character==U'B'&&q[0].rectangle.x==14);
        check(q[1].character==U'A'&&q[1].rectangle.x==9);
        q=font.layout(U"AA",{0,0,7,40},MenuTextAlignment::Right);
        check(q.size()==2&&q[1].rectangle.y==2&&q[1].rectangle.x==-6); // x=0 does not wrap
        q=font.layout(U"A\nB",{0,0,20,40},MenuTextAlignment::Right);
        check(q.size()==2&&q[0].character==U'B'&&q[1].rectangle.y==10&&q[1].rectangle.x==9);
    });
    test("BfStyle2 wraps upcoming words and advances lines by one and a quarter",[&]{
        auto q=font.layout(U"A BB",{0,0,16,40},MenuTextAlignment::BfStyle2);
        check(q.size()==3&&q[1].rectangle.x==-1&&q[1].rectangle.y==13&&q[2].rectangle.x==4);
        q=font.layout(U"A B A",{0,0,15,40},MenuTextAlignment::BfStyle2);
        check(q.size()==3&&q[1].rectangle.x==-1&&q[1].rectangle.y==13); // terminating space participates
        q=font.layout(U"A\r\nB",{0,0,100,40},MenuTextAlignment::BfStyle2);
        check(q.size()==2&&q[1].rectangle.y==23); // original CRLF advances twice
    });
    test("Original menu style selection rejects unsupported style substitutions",[&]{
        check(menuTextAlignment("Style")==MenuTextAlignment::Left);
        check(menuTextAlignment("CenterAlignedStyle")==MenuTextAlignment::Center);
        check(menuTextAlignment("RightAlignedStyle")==MenuTextAlignment::Right);
        check(menuTextAlignment("BfStyle2")==MenuTextAlignment::BfStyle2);
        check(menuTextAlignment("BfCenterStyle")==MenuTextAlignment::WordCenter);
        check(rejected([&]{menuTextAlignment("UnknownStyle");}));
    });
    test("Malformed DIF and missing characters cannot silently substitute fonts",[&]{
        check(rejected([&]{MenuFont::parseDIF("header\n3\nUnknown\n16\n8\n");}));
        check(rejected([&]{MenuFont::parseDIF(dif+"unknown\n");}));
        check(font.layout(U"C",{0,0,100,40}).empty());
        auto truncated=dif.substr(0,dif.find("kerning")-3);check(rejected([&]{MenuFont::parseDIF(truncated);}));
    });
    test("Unmapped network bytes use each original font style's paint and advance rules",[&]{
        const std::u32string text={U'A',128,U'B'};
        for(auto style:{MenuTextAlignment::Left,MenuTextAlignment::Center,MenuTextAlignment::BfStyle,
                MenuTextAlignment::OutlineCenter,MenuTextAlignment::BfStyle2,MenuTextAlignment::WordCenter}){
            auto q=font.layout(text,{0,0,80,40},style);check(q.size()==1&&q.front().character==U'A');
        }
        auto right=font.layout(text,{0,0,80,40},MenuTextAlignment::Right);
        check(right.size()==1&&right.front().character==U'B');
        for(auto style:{MenuTextAlignment::List,MenuTextAlignment::ListChat}){
            auto q=font.layout(text,{0,0,80,40},style);
            check(q.size()==2&&q.back().character==U'B'&&q.back().rectangle.x==(style==MenuTextAlignment::List?13:15));
        }
        check(font.characterWidth(128)==0&&font.lineWidth(text)==12);
        check(font.layout({U' ',128,U'B'},{0,0,80,40},MenuTextAlignment::BfStyle2).size()==0);
    });
    auto tga=[](unsigned type,unsigned width,unsigned height,unsigned bits,unsigned origin,Bytes body){
        Bytes b(18);b[2]=uint8_t(type);b[12]=uint8_t(width);b[13]=uint8_t(width>>8);
        b[14]=uint8_t(height);b[15]=uint8_t(height>>8);b[16]=uint8_t(bits);b[17]=uint8_t(origin);
        b.insert(b.end(),body.begin(),body.end());return b;
    };
    test("Menu TGA uses the original L8 to ARGB32 alpha and vertical origin",[&]{
        auto p=decodeMenuTGA(tga(3,1,2,8,0,{64,192}));check(p.width==1&&p.height==2);
        check(p.rgba==Bytes({192,192,192,192,64,64,64,64}));
        p=decodeMenuTGA(tga(3,1,2,8,32,{64,192}));check(p.rgba==Bytes({64,64,64,64,192,192,192,192}));
    });
    test("Menu TGA preserves truecolor alpha and compressed row-order quirk",[&]{
        auto p=decodeMenuTGA(tga(2,1,1,32,32,{2,4,6,8}));check(p.rgba==Bytes({6,4,2,8}));
        p=decodeMenuTGA(tga(10,1,2,24,0,{1,2,4,6,8,10,12}));
        check(p.rgba==Bytes({6,4,2,255,12,10,8,255})); // RLE routine ignores bottom origin
        p=decodeMenuTGA(tga(10,2,1,32,32,{129,2,4,6,8}));check(p.rgba==Bytes({6,4,2,8,6,4,2,8}));
        check(rejected([&]{decodeMenuTGA(tga(10,1,1,24,32,{129,0,0,0}));}));
        check(rejected([&]{decodeMenuTGA(tga(2,1,1,24,32,{0}));}));
    });
    test("Sixteen-bit retail Targa samples opaque X1R5G5B5 in raw and RLE images",[&]{
        auto p=decodeMenuTGA(tga(2,2,2,16,1,{0,124,224,131,31,0,255,255}));
        check(p.rgba==Bytes({0,0,255,255,255,255,255,255,255,0,0,255,0,255,0,255}));
        p=decodeMenuTGA(tga(10,2,1,16,1,{129,16,64}));
        check(p.rgba==Bytes({132,0,132,255,132,0,132,255}));
        check(rejected([&]{decodeMenuTGA(tga(2,1,1,16,1,{0}));}));
    });
    test("Menu TGA fixed 256-entry palette keeps the authored colors",[&]{
        auto b=tga(1,1,1,8,32,{});b[1]=1;b[6]=1;b[7]=24;
        Bytes palette(256*3);palette[21]=3;palette[22]=5;palette[23]=7;
        b.insert(b.end(),palette.begin(),palette.end());b.push_back(7);
        check(decodeMenuTGA(b).rgba==Bytes({7,5,3,255}));
    });
    auto lexicon=[] {
        Bytes b;auto u32=[&](uint32_t n){for(unsigned i=0;i<4;++i)b.push_back(uint8_t(n>>(i*8)));};
        auto cell=[&](const std::u32string& s){for(auto c:s){b.push_back(uint8_t(c));b.push_back(uint8_t(c>>8));}b.push_back(0);b.push_back(0);};
        u32(4);u32(3);for(const auto& row:std::vector<std::array<std::u32string,3>>{
            {U"Key",U"English",U"Japanese"},{U"KEY",U"First",U"\u65e5\u672c"},
            {U"key",U"Second",U"Duplicate"},{U"WIDE",{0xd83d,0xde00},U"Value"}})for(const auto& c:row)cell(c);
        return b;
    };
    test("Original lexicon uses little-endian UTF16 units and first insensitive key",[&]{
        auto b=lexicon();auto l=MenuLexicon::parse(b,"eNgLiSh");
        check(l.rowCount==4&&l.columnCount==3&&l.size()==2&&l.at("KeY")==U"First");
        check(l.at("wide")==std::u32string({0xd83d,0xde00})); // original widens units, not Unicode scalar decoding
        check(MenuLexicon::parse(b,"Japanese").at("key")==U"\u65e5\u672c");
        // Locale::getWideLocale falls back to the caller's original bytes;
        // literal mod labels need no dictionary entry and must retain case.
        check(l.find("UnKnOwN")==nullptr&&l.at("UnKnOwN")==U"UnKnOwN");
        check(l.size()==2&&l.at(std::string("\xe9\0x",3))==std::u32string({0xe9,0,U'x'}));
    });
    test("Lexicon rejects incomplete cells and absent language",[&]{
        auto b=lexicon();check(rejected([&]{MenuLexicon::parse(b,"Missing");}));
        b.pop_back();check(rejected([&]{MenuLexicon::parse(b);}));
    });
    test("Viewer UTF8 bindings preserve original widened UTF16 localization units",[&]{
        std::u32string units={U'A',0xe9,0x65e5,0xd83d,0xde00,0xd800};
        const std::string bytes="A\xc3\xa9\xe6\x97\xa5\xf0\x9f\x98\x80\xed\xa0\x80";
        check(menuUTF8(units)==bytes&&menuUTF32(bytes)==units);
        check(menuUTF32(menuUTF8(U"RESPAWN_DONE"))==U"RESPAWN_DONE");
    });
    test("UTF8 bindings reject truncated overlong and out-of-range sequences",[&]{
        for(const auto& bad:{std::string("\xc3"),std::string("\xe0\x80\x80"),std::string("\xf4\x90\x80\x80"),std::string("\xc3!")})
            check(rejected([&]{menuUTF32(bad);}));
        check(rejected([&]{menuUTF8(std::u32string{0x110000});}));
    });
}
