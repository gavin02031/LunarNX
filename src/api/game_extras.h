#pragma once
#include "dashboard_account.h"
#include <set>
#include <map>

namespace lunar::api {
inline std::string storeKey(std::string key) {
    if (key.size()!=12 || key.find_first_not_of("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ")!=std::string::npos) return {};
    for (auto& c:key) if (c>='a' && c<='z') c-=32;
    return key;
}
inline std::string pageToken(const cJSON* root) {
    return hubString(cJSON_GetObjectItem(root,"pagingInfo"),"continuationToken");
}
inline std::string pageQuery(const std::string& token) {
    static const char hex[]="0123456789ABCDEF";
    std::string out;
    for (unsigned char c: token) {
        if ((c>='0'&&c<='9') || (c>='A'&&c<='Z') || (c>='a'&&c<='z') || c=='-' || c=='_') out+=c;
        else {out+='%'; out+=hex[c>>4]; out+=hex[c&15];}
    }
    return out.empty() ? "" : "&continuationToken="+out;
}
struct Inventory {
    std::set<std::string> products, titles;
    std::string next;
    bool read(const std::string& body) {
        HubJson root(cJSON_Parse(body.c_str()),cJSON_Delete);
        auto* items=cJSON_GetObjectItem(root.get(),"items");
        if (!cJSON_IsArray(items)) return false;
        next=pageToken(root.get());
        const cJSON* item;
        cJSON_ArrayForEach(item,items) {
            auto type=hubString(item,"itemType");
            if (type!="GameV2" && type!="Game" && type!="ArcadeGame") continue;
            if (hubString(item,"state")!="Enabled" || !cJSON_IsFalse(cJSON_GetObjectItem(item,"trial")) ||
                cJSON_IsTrue(cJSON_GetObjectItem(item,"isSubscription")) ||
                cJSON_IsTrue(cJSON_GetObjectItem(item,"isTrial")) ||
                !hubString(item,"subscriptionId").empty()) continue;
            auto expiry=hubString(item,"endDate");
            if (!expiry.empty() && expiry.rfind("9999-",0)!=0) continue;
            auto key=storeKey(hubString(item,"productId"));
            if (key.empty()) key=storeKey(hubString(item,"bigId"));
            if (key.empty()) {
                auto url=hubString(item,"url");
                auto end=url.find_first_of("?#");
                if(end!=std::string::npos) url.resize(end);
                auto slash=url.rfind('/');
                if(slash!=std::string::npos) key=storeKey(url.substr(slash+1));
            }
            if (!key.empty()) products.insert(key);
            else {
                auto title=hubTitleId(item,"titleId");
                if (!title.empty()) titles.insert(title);
            }
        }
        return true;
    }
};

struct GameAwards {
    std::vector<DashboardAccountRow> rows;
    std::set<std::string> seen;
    std::string next;
    long long unlocked=0, earned=0, possible=0;
    bool reliable=true, points=true, complete=false;
    bool read(const std::string& body,const std::string& title) {
        HubJson root(cJSON_Parse(body.c_str()),cJSON_Delete);
        auto* entries=cJSON_GetObjectItem(root.get(),"achievements");
        if (!cJSON_IsArray(entries) || title.empty()) return false;
        next=pageToken(root.get());
        const cJSON* entry;
        cJSON_ArrayForEach(entry,entries) {
            auto* games=cJSON_GetObjectItem(entry,"titleAssociations");
            const cJSON* game;
            bool matched=false;
            cJSON_ArrayForEach(game,games) if(hubTitleId(game,"id")==title) matched=true;
            if (!matched) { reliable=false; continue; }
            auto id=hubString(entry,"id");
            if (id.empty() || !seen.insert(hubString(entry,"serviceConfigId")+"/"+id).second) {
                reliable=false; continue;
            }
            auto state=hubString(entry,"progressState");
            bool earnedNow=state=="Achieved";
            if (!earnedNow && state!="NotStarted" && state!="InProgress") {reliable=false; continue;}
            if (earnedNow) ++unlocked;
            DashboardAccountRow row;
            row.game_title_id=title;
            row.name=hubString(entry,"name");
            row.description=hubString(entry,earnedNow?"description":"lockedDescription");
            row.timestamp=earnedNow ? hubString(cJSON_GetObjectItem(entry,"progression"),"timeUnlocked") : "";
            const cJSON* reward;
            cJSON_ArrayForEach(reward,cJSON_GetObjectItem(entry,"rewards")) {
                if(hubString(reward,"type")!="Gamerscore") continue;
                auto score=hubNumber(reward,"value",99999);
                if(score<0) {points=false; break;}
                row.score=std::to_string(score);
                possible+=score;
                if (earnedNow) earned+=score;
                break;
            }
            if(row.score.empty() && hubString(entry,"type")!="Challenge") points=false;
            const cJSON* art;
            cJSON_ArrayForEach(art,cJSON_GetObjectItem(entry,"mediaAssets")) {
                auto url=dashboardImageUrl(hubString(art,"url"));
                if(url.empty()) url=dashboardImageUrl(hubString(art,"uri"));
                if(url.empty()) continue;
                if (hubString(art,"type")=="Icon") row.image=url;
                else if (row.image_fallback.empty()) row.image_fallback=url;
            }
            if(row.image.empty()) row.image=dashboardImageUrl(hubString(entry,"imageUrl"));
            if(row.image.empty()) row.image=row.image_fallback;
            if(!earnedNow && cJSON_IsTrue(cJSON_GetObjectItem(entry,"isSecret"))) {
                row.name.clear(); row.description.clear(); row.image.clear(); row.image_fallback.clear();
            }
            row.detail=earnedNow?"earned":"locked";
            rows.push_back(std::move(row));
        }
        auto count=hubNumber(cJSON_GetObjectItem(root.get(),"pagingInfo"),"totalRecords");
        complete=next.empty() && reliable && !rows.empty() && (count<0 || count==static_cast<long long>(rows.size()));
        return true;
    }
    void finish(GameHubStats& stats) {
        std::stable_sort(rows.begin(),rows.end(),[](const auto& a,const auto& b){
            if(a.detail!=b.detail) return a.detail=="earned";
            return a.timestamp>b.timestamp;
        });
        if(complete) {
            stats.unlocked=unlocked;
            stats.total=static_cast<long long>(rows.size());
            if(possible>0) {
                stats.earned=earned;
                stats.possible=possible;
            }
        } else if(possible>0 && points) {
            // Title history sometimes omits currentGamerscore even when the
            // achievement list is present. Sum whatever scored rows we have.
            applyHubAwardScores(stats, earned, possible, unlocked,
                                static_cast<long long>(rows.size()), false);
        }
    }
};

// Only collect Store IDs from the game's own add-ons shelf. Never request
// a URL supplied by the HTML, follow recommendations or infer a purchase.
inline std::vector<std::string> addonIds(const std::string& html,const std::string& base) {
    std::vector<std::string> ids;
    size_t start=html.find(">Add-ons for this game<");
    if(start==std::string::npos) return ids;
    auto end=std::min(html.size(),start+768*1024);
    for(auto boundary:{"<h2",">People also like<","</section>","<script"})
        end=std::min(end,html.find(boundary,start));
    for(size_t pos=start;pos<end && ids.size()<24;) {
        auto link=html.find("href=\"",pos);
        if(link>=end) break;
        auto stop=html.find('"',link+6);
        if(stop>=end) break;
        pos=stop+1;
        auto href=html.substr(link+6,stop-link-6);
        if(href.rfind("https://www.xbox.com/",0)==0) href.erase(0,20);
        if(href.rfind("/en-US/games/store/",0)!=0 && href.rfind("/en-us/games/store/",0)!=0 &&
            href.rfind("/games/store/",0)!=0) continue;
        href=href.substr(0,href.find_first_of("?#"));
        if(!href.empty() && href.back()=='/') href.pop_back();
        auto key=storeKey(href.substr(href.rfind('/')+1));
        if(!key.empty() && key!=base && std::find(ids.begin(),ids.end(),key)==ids.end()) ids.push_back(key);
    }
    return ids;
}
inline std::vector<DashboardAccountRow> addonProducts(const std::string& body,const std::vector<std::string>& ids) {
    HubJson root(cJSON_Parse(body.c_str()),cJSON_Delete);
    std::vector<DashboardAccountRow> rows;
    const cJSON* product;
    cJSON_ArrayForEach(product,cJSON_GetObjectItem(root.get(),"Products")) {
        auto key=storeKey(hubString(product,"ProductId"));
        if (key.empty() || std::find(ids.begin(),ids.end(),key)==ids.end()) continue;
        auto* info=cJSON_GetArrayItem(cJSON_GetObjectItem(product,"LocalizedProperties"),0);
        DashboardAccountRow row;
        row.name=hubString(info,"ProductTitle");
        if(row.name.empty()) continue;
        row.description=hubDescription(info);
        row.detail=hubString(info,"PublisherName");
        const cJSON* image;
        cJSON_ArrayForEach(image,cJSON_GetObjectItem(info,"Images")) {
            auto url=dashboardImageUrl(hubString(image,"Uri"));
            if(url.empty()) continue;
            if(row.image.empty()) row.image=url;
            auto purpose=hubString(image,"ImagePurpose");
            if(purpose=="BoxArt" || purpose=="Poster" || purpose=="Tile") {row.image=url; break;}
        }
        rows.push_back(std::move(row));
    }
    return rows;
}
}
