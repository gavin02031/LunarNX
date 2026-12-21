#pragma once
#include "../app/installation_migration.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <iomanip>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

namespace lunar::ui {
// Local dashboard data stores only identities, never credentials or access flags.
struct DashboardPreferences {
    static constexpr size_t max_pins = 7, max_recent = 25, max_group = 8;
    struct Group { std::string name; std::vector<std::string> titles; };
    std::vector<std::string> pins, recent;
    std::array<Group, 3> groups{};
    int banner = 0;
    bool private_profile = false;
    bool auto_update = false;
    std::string motto;
    std::string featured_achievement; // local showcase, not a service setting
    bool motion = true;
    bool pins_only = false; // Home shelf only; does not erase service history
    int dim = 0; // additional darkening, percent
};
inline bool validDashboardKey(const std::string& key) {
    return key.size() > 2 && key.size() <= 128 && (key.rfind("p:",0)==0 || key.rfind("t:",0)==0) &&
        std::all_of(key.begin()+2,key.end(),[](unsigned char c){return std::isalnum(c)||c=='-'||c=='_'||c=='.';});
}
inline bool toggleDashboardKey(std::vector<std::string>& keys, const std::string& key, size_t limit) {
    if (!validDashboardKey(key)) return false;
    auto it=std::find(keys.begin(),keys.end(),key);
    if(it!=keys.end()){keys.erase(it);return true;}
    if(keys.size()>=limit)return false;
    keys.push_back(key);return true;
}
inline bool promoteDashboardPin(DashboardPreferences& state,const std::string& key) {
    auto it=std::find(state.pins.begin(),state.pins.end(),key);
    if(it==state.pins.end() || it==state.pins.begin()) return false;
    std::rotate(state.pins.begin(),it,it+1);
    return true;
}
inline void recordDashboardRecent(DashboardPreferences& state,const std::string& key) {
    if(!validDashboardKey(key))return;
    auto& v=state.recent;
    v.erase(std::remove(v.begin(),v.end(),key),v.end());v.insert(v.begin(),key);
    if(v.size()>DashboardPreferences::max_recent)v.resize(DashboardPreferences::max_recent);
}
inline bool validGroupName(const std::string& name) {
    return !name.empty() && name.size()<=48 && std::any_of(name.begin(),name.end(),[](unsigned char c){return !std::isspace(c);}) &&
        std::none_of(name.begin(),name.end(),[](unsigned char c){return c<32 || c==127;});
}
inline bool validFeaturedAchievement(const std::string& name) {
    return name.size() <= 192 && std::none_of(name.begin(), name.end(), [](unsigned char c) { return c < 32 || c == 127; });
}
inline std::string encodeDashboardPreferences(const DashboardPreferences& state,const std::string& owner) {
    if(owner.empty()||owner.size()>128)return {};
    std::ostringstream out;out<<"LNX85 "<<std::quoted(owner)<<'\n'<<state.motion<<' '<<state.dim<<'\n';
    auto list=[&](const auto& keys){out<<keys.size();for(const auto& key:keys)out<<' '<<std::quoted(key);out<<'\n';};
    list(state.pins);list(state.recent);
    for(const auto& group:state.groups){out<<std::quoted(group.name)<<'\n';list(group.titles);}
    out<<"profile86 "<<state.banner<<' '<<state.private_profile<<' '<<state.auto_update<<' '<<std::quoted(state.motto)<<'\n';
    out<<"showcase89 "<<std::quoted(state.featured_achievement)<<'\n';
    out<<"home100 "<<state.pins_only<<'\n';
    return out.str();
}
inline DashboardPreferences decodeDashboardPreferences(const std::string& data,const std::string& owner) {
    DashboardPreferences state;
    if(data.size()>16384||owner.empty())return state;
    std::istringstream in(data);std::string magic,account;int motion,dim;
    if(!(in>>magic>>std::quoted(account)>>motion>>dim)||magic!="LNX85"||account!=owner||motion<0||motion>1||dim<0||dim>60)return {};
    state.motion=motion;state.dim=dim;
    auto list=[&](auto& keys,size_t limit){size_t n;if(!(in>>n)||n>limit)return false;for(size_t i=0;i<n;++i){std::string k;if(!(in>>std::quoted(k))||!validDashboardKey(k)||std::find(keys.begin(),keys.end(),k)!=keys.end())return false;keys.push_back(k);}return true;};
    if(!list(state.pins,state.max_pins)||!list(state.recent,state.max_recent))return {};
    for(auto& group:state.groups)if(!(in>>std::quoted(group.name))||(!group.name.empty()&&!validGroupName(group.name))||!list(group.titles,state.max_group))return {};
    int banner, privacy, updates;
    std::string marker,motto;
    if (in>>marker>>banner>>privacy>>updates>>std::quoted(motto) && marker=="profile86" &&
        banner>=0 && banner<6 && (privacy==0 || privacy==1) && (updates==0 || updates==1) &&
        (motto.empty() || validGroupName(motto))) {
        state.banner=banner;
        state.private_profile=privacy;
        state.auto_update=updates;
        state.motto=motto;
        std::string featured;
        if (in >> marker >> std::quoted(featured) && marker == "showcase89" && validFeaturedAchievement(featured))
            state.featured_achievement = featured;
        int pins_only;
        if (in >> marker >> pins_only && marker == "home100" && (pins_only == 0 || pins_only == 1))
            state.pins_only = pins_only != 0;
    }
    return state;
}
inline std::string dashboardPreferencesPath(const std::string& owner) {
    uint64_t hash=1469598103934665603ULL;for(unsigned char c:owner){hash^=c;hash*=1099511628211ULL;}
    std::ostringstream out;out<<lunar::app::dataRoot()<<"/dashboard85-"<<std::hex<<hash<<".txt";return out.str();
}
inline bool dashboardVersionNewer(std::string release,std::string current) {
    auto parse=[](std::string value,std::array<int,3>& out){
        if(!value.empty()&&value.front()=='v')value.erase(0,1);
        if(value.empty()||value.size()>20)return false;
        std::istringstream in(value);char dot1,dot2;
        return (in>>out[0]>>dot1>>out[1]>>dot2>>out[2])&&dot1=='.'&&dot2=='.'&&in.peek()==EOF&&
            std::all_of(out.begin(),out.end(),[](int n){return n>=0&&n<=9999;});
    };
    std::array<int,3> a{},b{};return parse(release,a)&&parse(current,b)&&a>b;
}
// Deleted/denied titles are skipped rather than reviving stale launch metadata.
}
