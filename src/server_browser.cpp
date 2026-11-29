// SPDX-License-Identifier: GPL-3.0-or-later
#include "server_browser.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace bf::net {
namespace {
std::string_view value(const ServerInfo& server,const std::string& key){
    const auto found=server.fields.find(key);return found==server.fields.end()?std::string_view{}:found->second;
}
unsigned char lower(unsigned char c){return c>='A'&&c<='Z'?c+('a'-'A'):c;}
int compare(std::string_view a,std::string_view b,bool insensitive){
    for(size_t i=0;i<std::min(a.size(),b.size());++i){
        const auto x=insensitive?lower(a[i]):static_cast<unsigned char>(a[i]);
        const auto y=insensitive?lower(b[i]):static_cast<unsigned char>(b[i]);
        if(x!=y)return x<y?-1:1;
    }
    return a.size()==b.size()?0:a.size()<b.size()?-1:1;
}
bool startsNoCase(std::string_view a,std::string_view prefix){return a.size()>=prefix.size()&&compare(a.substr(0,prefix.size()),prefix,true)==0;}
int32_t integer(std::string_view text){
    // Original uses atoi. Defined-range prefix conversion is retained; hostile
    // out-of-range query values saturate instead of invoking signed overflow.
    size_t p=0;while(p<text.size()&&(text[p]==' '||text[p]=='\t'||text[p]=='\r'||text[p]=='\n'||text[p]=='\v'||text[p]=='\f'))++p;
    bool negative=false;if(p<text.size()&&(text[p]=='+'||text[p]=='-'))negative=text[p++]=='-';
    uint64_t n=0;const uint64_t limit=negative?2147483648ull:2147483647ull;
    while(p<text.size()&&text[p]>='0'&&text[p]<='9'){
        const auto digit=unsigned(text[p++]-'0');
        if(n>(limit-digit)/10)return negative?std::numeric_limits<int32_t>::min():std::numeric_limits<int32_t>::max();
        n=n*10+digit;
    }
    return negative?int32_t(-int64_t(n)):int32_t(n);
}
struct Numeric {int mode{};int32_t amount{};};
Numeric numeric(std::string_view text,int defaultMode){
    if(text.empty())return {};
    // validateNumericFilter0x4cd8a8. Keep its zero/operator and prefix parsing,
    // including the unusual rejection of <=0 or >=0 (while =0 is valid).
    int mode=0;size_t skip=0;bool bare=false;
    const auto digit=[](char c){return c>='0'&&c<='9';};
    if(text.size()==1){if(digit(text[0])){bare=true;mode=defaultMode;}}
    else {
        if(text[0]=='>'){skip=1;mode=2;}
        else if(text[0]=='<'){skip=1;mode=1;}
        else if(text[0]=='='){skip=1;mode=5;}
        else if(digit(text[0])){bare=true;mode=defaultMode;}
        if(text.size()>2){
            char second=text[1];
            if(second==' '){if(text.size()<4)return {};second=text[2];++skip;}
            if(second=='='){
                if(mode==2){++skip;mode=3;}else if(mode==1){++skip;mode=4;}else mode=0;
            }
        }
    }
    if(skip>=text.size())return {};
    const auto numberText=text.substr(skip,bare?text.size():text.size()-1);
    const auto result=integer(numberText);
    if(result==0&&!((text.size()==1||text.size()==2)&&numberText=="0"))return {};
    return {bare?defaultMode:mode,result};
}
bool numericMatch(Numeric n,int32_t actual){
    switch(n.mode){case 0:return true;case 1:return actual<n.amount;case 2:return actual>n.amount;
        case 3:return actual>=n.amount;case 4:return actual<=n.amount;case 5:return actual==n.amount;}
    return false;
}
bool textMatch(std::string_view filter,std::string_view candidate){
    if(filter.empty())return true;
    std::string text(candidate);for(size_t at=0;(at=text.find("%32",at))!=std::string::npos;)text.replace(at,3," ");
    std::string pattern(filter);pattern+='*';
    // Same '*'/'?' and byte-case behavior as0x4d1380, using bounded iterative
    // matching rather than the retail recursive/unchecked iterator traversal.
    size_t t=0,p=0,star=std::string::npos,retry=0;
    while(t<text.size()){
        if(p<pattern.size()&&pattern[p]!='*'&&(pattern[p]=='?'||lower(pattern[p])==lower(text[t]))){++p;++t;}
        else if(p<pattern.size()&&pattern[p]=='*'){star=p++;retry=t;}
        else if(star!=std::string::npos){p=star+1;t=++retry;}
        else return false;
    }
    while(p<pattern.size()&&pattern[p]=='*')++p;
    return p==pattern.size();
}
int32_t ping(const ServerInfo& row){
    if(!std::isfinite(row.pingMilliseconds)||row.pingMilliseconds<0)return 0;
    return int32_t(std::min(row.pingMilliseconds,double(std::numeric_limits<int32_t>::max())));
}
struct Rule {const char* key;const char* label;};
// g_gamespy_keys rules-category rows0x919680..0x919818; ServerData stores them
// in a string-keyed map, and updateServer walks that map in key order.
constexpr Rule rules[]{
    {"version","Version"},{"bot_skill","AI skill"},{"cpu_given_to_ai","AI CPU"},{"cpu","CPU"},
    {"number_of_rounds","Number of rounds"},{"spawn_wave_time","Spawn wave time"},{"spawn_delay","Spawn delay"},
    {"soldier_friendly_fire","Soldier FF"},{"vehicle_friendly_fire","Vehicle FF"},{"game_start_delay","Game start delay"},
    {"ticket_ratio","Ticket ratio"},{"allow_nose_cam","Allow nose cam"},{"allied_team_ratio","Allied team ratio"},
    {"axis_team_ratio","Axis team ratio"},{"bandwidth_choke_limit","Bandwidth choke"},{"free_camera","Free camera"},
    {"auto_balance_teams","Auto balance teams"},{"name_tag_distance","Name tag distance"},{"name_tag_distance_scope","Name tag scope d."},
    {"kickback","Kickback"},{"kickback_on_splash","Kickback on splash"},{"soldier_friendly_fire_on_splash","Soldier splash FF"},
    {"vehicle_friendly_fire_on_splash","Vehicle splash FF"},{"game_id","Game ID"},{"tk_mode","TK mode"},
    {"hit_indicator","Hit indicator"},{"time_limit","Time limit"},{"score_limit","Score limit"},{"password","Password"},
    {"active_mods","Active mods"},{"content_check","Content check"},{"dedicated","Dedicated"},
    {"sv_punkbuster","PunkBuster"},{"official_stats","Official stats"},{"unpure_mods","Unpure mods"}
};
}
std::vector<ServerBrowserPicture> serverBrowserPictures(const ServerInfo& server,
        const std::function<std::string(const std::string&)>& modPicture){
    const auto host=value(server,"hostname");
    if(host.empty()||host=="(NONE)")return {};
    auto id=std::string(value(server,"gameid"));
    if(id.empty()||id=="(NONE)")id="BF1942";
    if(value(server,"active_mods").find(',')!=std::string_view::npos)id="multiMod";
    const auto dedicated=value(server,"dedicated"),status=value(server,"status");
    const std::string prefix="Menu/serverinfo/menu_icon_";
    const std::string empty="Debriefing/medals/empty_8x8.tga";
    std::string hostPicture;
    if(dedicated=="yes"||dedicated=="1"||dedicated=="2"||dedicated=="linux"){
        hostPicture=prefix+((dedicated=="2"||dedicated=="linux")?"linux":"dedicated");
        if(status=="1")hostPicture+="_red";
        else if(status=="2")hostPicture+="_yellow";
        else if(status=="3"||status=="4")hostPicture+="_green";
        hostPicture+="_16x16.tga";
    }else hostPicture=prefix+(dedicated=="mac"?"mac_player_16x16.tga":"player_16x16.dds");
    // The Mac lobby builds a ranking filename but never puts it in column 4.
    return {{0,-8,12,modPicture(id)}, {1,4,11,value(server,"password")=="1"?prefix+"password_16x16.tga":empty},
        {2,15,11,std::move(hostPicture)}, {3,29,11,value(server,"content_check")=="1"?prefix+"pure_16x16.tga":empty},
        {5,42,11,value(server,"sv_punkbuster")=="1"?prefix+"punkb_16x16.tga":empty}};
}
void validateServerBrowserFilters(const ServerBrowserFilters& f){
    for(const auto* text:{&f.server,&f.players,&f.ping,&f.game,&f.map})
        if(text->size()>32)throw std::invalid_argument("ERROR_INVALID_FILTER");
    if((!f.players.empty()&&!numeric(f.players,3).mode)||(!f.ping.empty()&&!numeric(f.ping,4).mode))
        throw std::invalid_argument("ERROR_INVALID_FILTER");
    if(f.customGame.size()>256)throw std::invalid_argument("ERROR_INVALID_FILTER");
}
std::vector<size_t> serverBrowserRows(const std::vector<ServerInfo>& servers,const ServerBrowserFilters& f,
                                    ServerBrowserSort sort,const std::vector<Endpoint>& favorites){
    validateServerBrowserFilters(f);const auto playerFilter=numeric(f.players,3),pingFilter=numeric(f.ping,4);
    std::vector<size_t> out;
    for(size_t i=0;i<servers.size();++i){const auto& s=servers[i];
        if(!textMatch(f.server,value(s,"hostname"))||!textMatch(f.game,value(s,"gametype"))||!textMatch(f.map,value(s,"mapname"))||
           !numericMatch(playerFilter,integer(value(s,"numplayers")))||!numericMatch(pingFilter,ping(s)))continue;
        // Original compares the selected custom-game identifier's byte count,
        // making it a case-insensitive prefix test (including FILTER_ALL).
        if(!f.customGame.empty()&&!startsNoCase("filter_all",f.customGame)&&!startsNoCase(value(s,"gameid"),f.customGame))continue;
        if(f.noPassword&&value(s,"password")=="1")continue;
        if(f.dedicatedOnly){const auto d=s.fields.count("dedicated")?value(s,"dedicated"):std::string_view("(NONE)");if(d=="no"||d=="0"||d=="(NONE)"||d=="mac")continue;}
        if(f.nonEmptyOnly&&value(s,"numplayers")=="0")continue;
        if(f.favoritesOnly&&std::find(favorites.begin(),favorites.end(),s.gameEndpoint)==favorites.end())continue;
        if(f.pureOnly&&value(s,"content_check")!="1")continue;
        if(f.officialOnly&&value(s,"official_stats")!="1")continue;
        if(f.punkBusterOnly&&value(s,"sv_punkbuster")!="1")continue;
        out.push_back(i);
    }
    if(sort.field==ServerBrowserSortField::None)return out;
    std::stable_sort(out.begin(),out.end(),[&](size_t a,size_t b){const auto& x=servers[a];const auto& y=servers[b];int c=0;
        switch(sort.field){
            case ServerBrowserSortField::Server:c=compare(value(x,"hostname"),value(y,"hostname"),false);break;
            case ServerBrowserSortField::Game:c=compare(value(x,"gametype"),value(y,"gametype"),true);break;
            case ServerBrowserSortField::Map:c=compare(value(x,"mapname"),value(y,"mapname"),true);break;
            case ServerBrowserSortField::Players:{auto u=integer(value(x,"numplayers")),v=integer(value(y,"numplayers"));c=u==v?0:u<v?-1:1;break;}
            case ServerBrowserSortField::Ping:{auto u=ping(x),v=ping(y);c=u==v?0:u<v?-1:1;break;}
            case ServerBrowserSortField::None:break;
        }
        return sort.ascending?c<0:c>0;
    });return out;
}
ServerBrowserDetails serverBrowserDetails(const ServerInfo& s,const std::string& msLabel){
    ServerBrowserDetails out;
    out.name=std::string(value(s,"hostname"));if(!out.name.empty())out.name="> "+out.name;
    if(!s.gameEndpoint.host.empty()){out.address=s.gameEndpoint.host+":"+std::to_string(s.gameEndpoint.port);out.ping=(s.fields.empty()?std::string("-"):std::to_string(ping(s)))+" "+msLabel;}
    const int32_t count=integer(value(s,"numplayers"));
    if(count>4096)throw std::runtime_error("Server player list exceeds native limit");
    constexpr const char* keys[]{"playername","score","kills","deaths","ping"};
    for(int32_t i=0;i<count;++i){std::array<std::string,8> row{};
        for(size_t k=0;k<5;++k){const auto key=std::string(keys[k])+"_"+std::to_string(i);const auto found=s.fields.find(key);
            row[k]=found==s.fields.end()?"(NONE)":found->second.empty()?"-":found->second;
        }
        row[0]=std::to_string(i+1)+"  "+row[0];row[7]="0";out.players.push_back(std::move(row));
    }
    std::map<std::string,std::string> labels;for(const auto& r:rules)labels.emplace(r.key,r.label);
    for(const auto& [key,label]:labels){const auto found=s.fields.find(key);if(found==s.fields.end()||found->second=="(NONE)")continue;
        if(key=="active_mods"||key=="unpure_mods"){
            // addMultipleLines0x543424 uses stringstream operator>>, splitting
            // whitespace tokens; commas are retained, not separate delimiters.
            std::istringstream stream(found->second);std::string token;bool first=true;
            while(stream>>token){out.rules.push_back({first?label+":":"","",token,""});first=false;}
        }else out.rules.push_back({label+":","",found->second,""});
    }
    return out;
}
} // namespace bf::net
