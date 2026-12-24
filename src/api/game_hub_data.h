#pragma once
#include <cJSON.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>

namespace lunar::api {
inline std::string hubString(const cJSON* obj,const char* key) {
    const auto* v=cJSON_GetObjectItem(obj,key);
    return cJSON_IsString(v) && v->valuestring ? v->valuestring : "";
}
inline long long hubNumber(const cJSON* obj,const char* key,long long limit=100000000) {
    const auto* v=cJSON_GetObjectItem(obj,key);
    if(cJSON_IsNumber(v) && std::isfinite(v->valuedouble) && v->valuedouble>=0 &&
        v->valuedouble<=limit && std::floor(v->valuedouble)==v->valuedouble)
        return static_cast<long long>(v->valuedouble);
    if(cJSON_IsString(v) && v->valuestring) {
        std::string s=v->valuestring;
        if(!s.empty() && s.size()<=10 && s.find_first_not_of("0123456789")==std::string::npos) {
            auto n=std::stoll(s); if(n<=limit) return n;
        }
    }
    return -1;
}
inline std::string hubTitleId(const cJSON* obj,const char* key) {
    auto n=hubNumber(obj,key,4294967295LL);
    return n>0 ? std::to_string(n) : "";
}
inline std::string hubDescription(const cJSON* obj) {
    for(auto key : {"ShortDescription","ProductDescription","Description"}) {
        auto text=hubString(obj,key);
        if(text.find_first_not_of(" \t\r\n")==std::string::npos) continue;
        if(text.size()>2048) {
            size_t cut=2048;
            while(cut && (static_cast<unsigned char>(text[cut])&192)==128) --cut;
            text.resize(cut);
        }
        return text;
    }
    return {};
}
using HubJson=std::unique_ptr<cJSON,decltype(&cJSON_Delete)>;
struct HubStoreMetadata { std::string description,title_id; };
inline HubStoreMetadata parseHubStore(const std::string& body,const std::string& product) {
    HubJson root(cJSON_Parse(body.c_str()),cJSON_Delete);
    const cJSON* item;
    cJSON_ArrayForEach(item,cJSON_GetObjectItem(root.get(),"Products")) {
        if(hubString(item,"ProductId")!=product) continue;
        auto* localized=cJSON_GetArrayItem(cJSON_GetObjectItem(item,"LocalizedProperties"),0);
        auto* props=cJSON_GetObjectItem(item,"Properties");
        return {hubDescription(localized),hubTitleId(props,"XboxTitleId")};
    }
    return {};
}
struct GameHubStats {
    long long minutes=-1, earned=-1, possible=-1, unlocked=-1, total=-1;
    std::string title_id;
};
inline void parseHubTitle(const std::string& body,const std::string& id,const std::string& name,GameHubStats& out) {
    HubJson root(cJSON_Parse(body.c_str()),cJSON_Delete);
    const cJSON* match=nullptr;
    const cJSON* title;
    cJSON_ArrayForEach(title,cJSON_GetObjectItem(root.get(),"titles")) {
        auto candidate=hubTitleId(title,"titleId");
        if(candidate.empty() || (!id.empty()? candidate!=id : hubString(title,"name")!=name)) continue;
        if(match && hubTitleId(match,"titleId")!=candidate) return;
        match=title;
    }
    if(!match) return;
    out.title_id=hubTitleId(match,"titleId");
    auto* ach=cJSON_GetObjectItem(match,"achievement");
    out.earned=hubNumber(ach,"currentGamerscore");
    out.possible=hubNumber(ach,"totalGamerscore");
    out.unlocked=hubNumber(ach,"currentAchievements");
    out.total=hubNumber(ach,"totalAchievements");
    if(out.total<=0 || out.total<out.unlocked) out.total=-1;
    if(out.possible<=0 || (out.earned>=0 && out.possible<out.earned)) out.possible=-1;
    if(out.earned<0) out.earned=-1;
}

inline void applyHubAwardScores(GameHubStats& stats, long long earned, long long possible,
                                long long unlocked, long long total, bool complete) {
    if(complete) {
        if(unlocked>=0) stats.unlocked=unlocked;
        if(total>0) stats.total=total;
    }
    if(possible>0 && earned>=0 && earned<=possible &&
       (stats.earned<0 || stats.possible<=0)) {
        stats.earned=earned;
        stats.possible=possible;
    }
}
inline long long parseHubMinutes(const std::string& body,const std::string& xuid) {
    HubJson root(cJSON_Parse(body.c_str()),cJSON_Delete);
    const cJSON* group;
    cJSON_ArrayForEach(group,cJSON_GetObjectItem(root.get(),"statlistscollection")) {
        auto user=hubString(group,"xuid");
        if(!user.empty() && user!=xuid) continue;
        const cJSON* stat;
        cJSON_ArrayForEach(stat,cJSON_GetObjectItem(group,"stats")) {
            if(hubString(stat,"name")=="MinutesPlayed") {
                auto n=hubNumber(stat,"value");
                if(n>=0) return n;
            }
        }
    }
    return -1;
}
}
