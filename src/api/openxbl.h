#pragma once

#include "game_extras.h"
#include "http_client.h"
#include "../app/installation_migration.h"
#include <atomic>
#include <ctime>
#include <mutex>
#include <sstream>

namespace lunar::api {

// Read-only OpenXBL data. Streaming credentials and message bodies never
// enter this adapter. The saved key is bound to the verified Xbox profile.
class OpenXbl {
public:
    enum class State { Off, Linked, Saved, Limited, Rejected, WrongAccount, Offline, Storage, Partial, XboxSession, XboxProfile, InvalidProfile, Transport, Worker };
    using Fetch = std::function<HttpResponse(const std::string&,const std::string&)>;
    using Cancel = HttpClient::CancelCallback;
    static constexpr int profileLife=86400, friendLife=900, historyLife=21600, recentLife=3600;
    explicit OpenXbl(std::string dir):dir_(std::move(dir)) {
        if(app::existsFile(dir_+"/link") || app::existsFile(dir_+"/link.bak")) state_=State::Linked;
    }
    State state() const { return state_.load(); }
    static bool validKey(const std::string& key) {
        return key.size()>=16 && key.size()<=128 &&
            key.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-")==std::string::npos;
    }

    // Link only after native Xbox authentication has established the XUID.
    State link(const std::string& owner,const std::function<std::string()>& resolveXuid,
               const std::string& key,const Fetch& fetch,const Cancel& cancel) {
        std::lock_guard<std::mutex> lock(mutex_);
        if(owner.empty()) return State::XboxSession;
        if(!validKey(key)) return State::Rejected;
        if(cancel()) return State::Offline;
        if(std::time(nullptr)<resume_ && state()==State::Limited) return State::Limited;
        auto response=fetch("/v2/account",key);
        if(cancel()) return State::Offline;
        if(response.network_error) return State::Transport;
        if(response.status_code==401 || response.status_code==403) return State::Rejected;
        if(response.status_code!=200 && response.status_code!=429) return State::Offline;
        if(response.status_code==429) {ok(response); return State::Limited;}
        auto body=unwrap(response.body);
        auto profile=parseDashboardAccount(AccountPage::Profile,body);
        if(!profile.available || !dashboardXuid(profile.xuid)) return State::InvalidProfile;
        auto xuid=resolveXuid();
        if(cancel() || !dashboardXuid(xuid)) return State::XboxProfile;
        if(profile.xuid!=xuid || body.find(key)!=std::string::npos) return State::WrongAccount;
        if(!app::ensureDirectory(dir_) || !write("link",owner+"\n"+xuid+"\n"+key+"\n")) return State::Storage;
        resume_=0;
        ok(response);
        retry_.clear();
        if(state()!=State::Limited) state_=State::Linked;
        if(!save(xuid+"-account",body)) state_=State::Storage;
        return state();
    }

    bool disconnect() {
        std::lock_guard<std::mutex> lock(mutex_);
        bool success=true;
        if(auto* dir=opendir(dir_.c_str())) {
            while(auto* item=readdir(dir)) {
                std::string name=item->d_name;
                if(name=="." || name=="..") continue;
                if(name=="link" || name=="link.bak" || name=="link.tmp" ||
                   cacheFile(name)) {
                    if(std::remove((dir_+"/"+name).c_str())!=0) success=false;
                }
            }
            closedir(dir);
        } else if(errno!=ENOENT) success=false;
        retry_.clear();
        state_=success?State::Off:State::Storage;
        return success;
    }

    // Serialize the read-through cache so two open views cannot spend two
    // requests on the same cold resource. Only worker threads call this.
    std::string get(const std::string& owner,const std::string& resource,
                    const Fetch& fetch,const Cancel& cancel,bool force=false) {
        if(owner.empty() || state()==State::Off || cancel()) return {};
        std::lock_guard<std::mutex> lock(mutex_);
        if(cancel()) return {};
        std::istringstream config(read("link",512));
        std::string account,xuid,key;
        std::getline(config,account); std::getline(config,xuid); std::getline(config,key);
        if(account!=owner || !dashboardXuid(xuid) || !validKey(key)) return {};
        const auto file=xuid+"-"+resource;
        std::string path,field,id;
        int ttl=historyLife;
        if(resource=="account") {path="/v2/account"; field="profileUsers"; ttl=profileLife;}
        else if(resource=="friends") {path="/v2/friends"; field="people"; ttl=friendLife;}
        else if(resource=="titles") {path="/v2/titles"; field="titles";}
        else if(resource=="recent") {path="/v3/achievements?maxItems=100"; field="achievements"; ttl=recentLife;}
        else {
            const auto dash=resource.find('-');
            if(dash==std::string::npos) return {};
            id=resource.substr(dash+1);
            if(id.empty() || id.size()>10 || id.find_first_not_of("0123456789")!=std::string::npos) return {};
            if(resource.substr(0,dash)=="awards") {path="/v2/achievements/title/"+id;field="achievements";}
            else if(resource.substr(0,dash)=="time") {path="/v2/achievements/stats/"+id;field="minutes";}
            else return {};
        }
        auto now=std::time(nullptr);
        auto saved=read(file,maxBytes+64);
        auto split=saved.find('\n');
        long long stamp=0;
        if(split!=std::string::npos && split<20) {
            std::istringstream(saved.substr(0,split))>>stamp;
            saved.erase(0,split+1);
        } else saved.clear();
        auto valid=[&](const std::string& data) {
            if(data.empty() || data.size()>maxBytes) return false;
            HubJson json(cJSON_Parse(data.c_str()),cJSON_Delete);
            if(!json) return false;
            const auto user=hubString(json.get(),"xuid");
            if(!user.empty() && user!=xuid) return false;
            if(field=="minutes") return parseHubMinutes(data,xuid)>=0;
            auto* values=cJSON_GetObjectItem(json.get(),field.c_str());
            if(!cJSON_IsArray(values)) return false;
            if(field=="profileUsers") return hubString(cJSON_GetArrayItem(values,0),"id")==xuid;
            if(!id.empty()) {
                GameAwards awards;
                if(!awards.read(data,id) || !awards.complete) return false;
            }
            return true;
        };
        if(!valid(saved)) saved.clear();
        const bool game=!id.empty();
        if(game) {
            long long since=0;
            std::istringstream(read(xuid+"-refresh",32))>>since;
            if(since>stamp) stamp=0;
        }
        if(!force && !saved.empty() && stamp>0 && now>=stamp && now-stamp<ttl) return saved;
        if(now<resume_ || cancel()) return saved;
        if(state()==State::Rejected && !force) return saved;
        if(!force && retry_[file]>now) return saved;
        auto response=fetch(path,key);
        if(cancel()) return {};
        if(!ok(response)) {retry_[file]=now+300; return saved;}
        retry_[file]=now+300;
        auto data=unwrap(response.body);
        if(!id.empty() && field=="achievements") {
            // Commit a single snapshot only after the last page. Do not
            // combine pages from different syncs or cache truncated totals.
            state_=state()==State::Limited?State::Limited:State::Partial;
            HubJson root(cJSON_Parse(data.c_str()),cJSON_Delete);
            auto* list=cJSON_GetObjectItem(root.get(),"achievements");
            std::set<std::string> seen;
            auto next=pageToken(root.get());
            size_t size=data.size();
            while(cJSON_IsArray(list) && !next.empty()) {
                if(seen.size()>=15 || next.size()>2048 || !seen.insert(next).second ||
                   std::time(nullptr)<resume_ || cancel()) return saved;
                auto page=fetch(path+"?"+pageQuery(next).substr(1),key);
                if(cancel() || !ok(page)) return saved;
                auto block=unwrap(page.body);
                size+=block.size();
                if(size>maxBytes) return saved;
                HubJson part(cJSON_Parse(block.c_str()),cJSON_Delete);
                auto* items=cJSON_GetObjectItem(part.get(),"achievements");
                if(!cJSON_IsArray(items) || !items->child) return saved;
                while(items->child) cJSON_AddItemToArray(list,cJSON_DetachItemFromArray(items,0));
                next=pageToken(part.get());
            }
            if(auto* paging=cJSON_GetObjectItem(root.get(),"pagingInfo"))
                cJSON_DeleteItemFromObject(paging,"continuationToken");
            data=encode(root.get());
        }
        if(!valid(data) || data.find(key)!=std::string::npos) {
            retry_[file]=now+300; state_=State::Partial; return saved;
        }
        if(cancel()) return {};
        retry_.erase(file);
        if(!save(file,data) || (force && resource=="titles" &&
            !write(xuid+"-refresh",std::to_string(now)))) state_=State::Storage;
        else if(state()!=State::Limited) state_=State::Saved;
        return data;
    }

    // Xbox sometimes supplies playtime only through the native statistics
    // request. Keep that successful response in the same verified scope.
    void saveMinutes(const std::string& owner,const std::string& xuid,const std::string& title,
                     const std::string& data) {
        if(state()==State::Off || title.empty() || title.size()>10 ||
           title.find_first_not_of("0123456789")!=std::string::npos ||
           !dashboardXuid(xuid) || data.size()>maxBytes || parseHubMinutes(data,xuid)<0) return;
        std::lock_guard<std::mutex> lock(mutex_);
        if(read("link",512).rfind(owner+"\n"+xuid+"\n",0)!=0) return;
        if(!save(xuid+"-time-"+title,data)) state_=State::Storage;
    }
    static std::vector<std::string> recentTitles(const std::string& data) {
        HubJson json(cJSON_Parse(data.c_str()),cJSON_Delete);
        std::vector<std::pair<std::string,std::string>> history;
        const cJSON* title;
        cJSON_ArrayForEach(title,cJSON_GetObjectItem(json.get(),"titles")) {
            if(hubString(title,"type")!="Game") continue;
            auto* played=cJSON_GetObjectItem(title,"titleHistory");
            auto id=hubTitleId(title,"titleId"),date=hubString(played,"lastTimePlayed");
            if(id.empty() || date.size()<10 || cJSON_IsFalse(cJSON_GetObjectItem(played,"visible"))) continue;
            history.emplace_back(date,id);
        }
        std::sort(history.rbegin(),history.rend());
        std::vector<std::string> result;
        for(const auto& game:history) {
            if(result.size()>=100) break;
            result.push_back(game.second);
        }
        return result;
    }
    static std::string unwrap(const std::string& data) {
        HubJson json(cJSON_Parse(data.c_str()),cJSON_Delete);
        if(!json) return {};
        if(cJSON_GetObjectItem(json.get(),"code") && hubNumber(json.get(),"code")!=200) return {};
        auto* content=cJSON_GetObjectItem(json.get(),"content");
        return encode(content?content:json.get());
    }
private:
    static bool cacheFile(std::string name,bool gamesOnly=false) {
        if(!gamesOnly && name.size()>4 &&
           (name.substr(name.size()-4)==".bak" || name.substr(name.size()-4)==".tmp"))
            name.resize(name.size()-4);
        auto split=name.find('-');
        if(split==std::string::npos || !dashboardXuid(name.substr(0,split))) return false;
        auto part=name.substr(split+1);
        if(part=="account" || part=="friends" || part=="recent" || part=="titles" || part=="refresh")
            return !gamesOnly;
        if(part.rfind("awards-",0)!=0 && part.rfind("time-",0)!=0) return false;
        auto id=part.substr(part.find('-')+1);
        return id.size()<=10 && dashboardXuid(id);
    }
    static constexpr size_t maxBytes=4*1024*1024;
    std::string dir_;
    std::mutex mutex_;
    std::atomic<State> state_{State::Off};
    std::time_t resume_=0;
    std::map<std::string,std::time_t> retry_;
    static std::string encode(const cJSON* obj) {
        if(!obj) return {};
        auto* buffer=cJSON_PrintUnformatted(obj);
        if(!buffer) return {};
        std::string data(buffer); cJSON_free(buffer); return data;
    }
    bool ok(const HttpResponse& response) {
        int wait=0;
        bool empty=false;
        for(auto& h:response.headers) {
            auto key=h.first;
            for(auto& c:key) if(c>='A' && c<='Z') c+=32;
            if(key=="retry-after" && h.second.size()<=8 && h.second.find_first_not_of("0123456789")==std::string::npos)
                wait=std::atoi(h.second.c_str());
            if(key=="x-ratelimit-remaining" && h.second=="0") empty=true;
        }
        if(response.status_code==429 || empty || wait>0) {
            resume_=std::time(nullptr)+(wait>0?wait:empty?3600:300);
            state_=State::Limited;
        } else if(response.status_code==401 || response.status_code==403) {
            state_=State::Rejected;
        } else if(response.network_error || response.status_code!=200) {
            state_=State::Offline; resume_=std::time(nullptr)+60;
        } else state_=State::Linked;
        return response.status_code==200 && !response.network_error;
    }
    std::string read(const std::string& name,size_t limit) const {
        auto file=dir_+"/"+name;
        std::ifstream in(file,std::ios::binary|std::ios::ate);
        if(!in) in.open(file+".bak",std::ios::binary|std::ios::ate);
        if(!in || in.tellg()<=0 || in.tellg()>static_cast<std::streamoff>(limit)) return {};
        std::string data(static_cast<size_t>(in.tellg()),'\0');
        in.seekg(0);
        if(!in.read(data.data(),data.size())) return {};
        return data;
    }
    bool write(const std::string& name,const std::string& data) {
        auto file=dir_+"/"+name, tmp=file+".tmp", backup=file+".bak";
        std::ofstream out(tmp,std::ios::binary|std::ios::trunc);
        if(!out) return false;
        out.write(data.data(),data.size()); out.close();
        if(!out) {std::remove(tmp.c_str());return false;}
        bool exists=app::existsFile(file);
        if(exists) {
            std::remove(backup.c_str());
            if(std::rename(file.c_str(),backup.c_str())!=0) {std::remove(tmp.c_str());return false;}
        }
        if(std::rename(tmp.c_str(),file.c_str())!=0) {
            if(exists) std::rename(backup.c_str(),file.c_str());
            std::remove(tmp.c_str());return false;
        }
        std::remove(backup.c_str());
        return true;
    }
    bool save(const std::string& file,const std::string& body) {
        if(!write(file,std::to_string(std::time(nullptr))+"\n"+body)) return false;
        if(file.find("-awards-")==std::string::npos && file.find("-time-")==std::string::npos) return true;
        // Retain the core profile, then the newest 32 MiB of game data.
        std::vector<std::pair<std::time_t,std::string>> games;
        size_t bytes=0;
        auto* dir=opendir(dir_.c_str());
        if(!dir) return true;
        while(auto* entry=readdir(dir)) {
            std::string name=entry->d_name;
            if(!cacheFile(name,true)) continue;
            auto path=dir_+"/"+name;
            struct stat st{};
            if(stat(path.c_str(),&st)!=0 || !S_ISREG(st.st_mode)) continue;
            bytes+=static_cast<size_t>(st.st_size);
            if(name!=file) games.emplace_back(st.st_mtime,path);
        }
        closedir(dir);
        std::sort(games.begin(),games.end());
        for(const auto& old:games) {
            if(bytes<=32*1024*1024) break;
            struct stat st{};
            if(stat(old.second.c_str(),&st)==0 && std::remove(old.second.c_str())==0)
                bytes-=static_cast<size_t>(st.st_size);
        }
        return true;
    }
};
}
