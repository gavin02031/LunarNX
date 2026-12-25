#include "stream_controller.h"
#include "xbox_ice_preferences.h"
#include "../api/api_constants.h"
#include "../api/owned_seed.h"

#include "../common.h"
#include "../diagnostics.h"
#include "stream_profile.h"
#include "../platform/network_worker.h"
#include <cJSON.h>
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <fstream>

#include <cstdio>

namespace lunar::app {

StreamController::StreamController() = default;

StreamController::~StreamController() {
    // Best-effort teardown. Avoid throwing across destructor boundaries.
    try {
        cancel_requested_ = true;
        stream_generation_.fetch_add(1);
        if (stream_session_) {
            stream_session_->stop(true);
            stream_session_.reset();
        }
        if (transport_) {
            transport_->disconnect();
            transport_.reset();
        }
        if (media_) {
            media_->shutdown();
            media_.reset();
        }
        if (rumble_) {
            rumble_->stop();
            rumble_.reset();
        }
        channels_.reset();
        session_client_.reset();
        api_.reset();
    } catch (...) {
        // swallow
    }
}


api::HttpClient& StreamController::http() {
    if (!http_) {
        http_ = std::make_unique<api::HttpClient>();
    }
    return *http_;
}

auth::AuthManager& StreamController::auth() {
    if (!auth_) {
        auth_ = std::make_unique<auth::AuthManager>(http());
    }
    return *auth_;
}

void StreamController::ensureStreamingComponents() {
    if (!stream_backend_) {
        stream_backend_ = stream::StreamBackendProvider::createDefault();
    }
    if (!media_) {
        media_ = std::make_unique<stream::MediaPipeline>(*stream_backend_);
    }
    if (!gamepad_) {
        gamepad_ = std::make_unique<input::GamepadReader>(
            input::ButtonMappingProfile::Xbox);
    }
    if (!xinput_) {
        xinput_ = std::make_unique<input::XInputEncoder>();
    }
    if (!rumble_) {
        rumble_ = std::make_unique<input::RumbleController>();
        rumble_->setEnabled(rumble_enabled_.load());
        rumble_->setStrengthPercent(rumble_strength_percent_.load());
    }
}

void StreamController::setState(StreamState state, const std::string& info) {
    state_ = state;
    if (state == StreamState::Error || state == StreamState::Disconnected) {
        std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
        last_stream_error_ = info;
    } else if (state == StreamState::Connecting || state == StreamState::Streaming) {
        std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
        last_stream_error_.clear();
    }
    StateCallback callback;
    {
        std::lock_guard<std::mutex> lock(state_callback_mutex_);
        callback = state_cb_;
    }
    if (callback) {
        callback(state, info);
    }
}

void StreamController::setStateCallback(StateCallback cb) {
    std::lock_guard<std::mutex> lock(state_callback_mutex_);
    state_cb_ = std::move(cb);
}

void StreamController::setDefaultVideoBackend(stream::VideoBackend backend) {
    default_video_backend_.store(backend);
    lunar::diagnosticLog("stream-controller",
                         "Default video backend set to %s",
                         stream::videoBackendName(backend));
}

stream::VideoBackend StreamController::getDefaultVideoBackend() const {
    return default_video_backend_.load();
}

void StreamController::setRumbleEnabled(bool enabled) {
    rumble_enabled_.store(enabled);
    if (rumble_) rumble_->setEnabled(enabled);
    lunar::diagnosticLog("stream-controller", "rumble enabled=%s",
                         enabled ? "true" : "false");
}

void StreamController::setRumbleStrengthPercent(int percent) {
    percent = std::clamp(percent, 0, 100);
    rumble_strength_percent_.store(percent);
    if (rumble_) rumble_->setStrengthPercent(percent);
    lunar::diagnosticLog("stream-controller", "rumble strength=%d%%", percent);
}

void StreamController::setForceRegionIp(const std::string& ip) {
    auth().setForceRegionIp(ip);
    lunar::diagnosticLog("stream-controller", "force_region_ip=%s",
                         ip.empty() ? "(default)" : ip.c_str());
}

std::string StreamController::getForceRegionIp() const {
    // const_cast-like access via mutable auth? auth() is non-const.
    // Provide const path by using const_cast on this for auth().
    return const_cast<StreamController*>(this)->auth().getForceRegionIp();
}

void StreamController::setPreferredGameLanguage(const std::string& locale) {
    std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
    const std::string normalized = locale.empty() ? "en-US" : locale;
    if (preferred_game_language_ == normalized) return;
    preferred_game_language_ = normalized;
    cloud_titles_.clear();
    recent_cloud_titles_.clear();
    new_cloud_titles_.clear();
    last_cloud_title_error_.clear();
    lunar::diagnosticLog("stream-controller", "preferred game language=%s",
                         preferred_game_language_.c_str());
}

std::string StreamController::getPreferredGameLanguage() const {
    std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
    return preferred_game_language_;
}

bool StreamController::startAuth() {
    setState(StreamState::Authenticating);
    return auth().startDeviceCodeAuth();
}

bool StreamController::pollAuth() {
    return pollAuthStatus() == auth::DeviceCodePollResult::Authenticated;
}

auth::DeviceCodePollResult StreamController::pollAuthStatus() {
    auto result = auth().pollForTokenResult();
    if (result == auth::DeviceCodePollResult::Authenticated) {
        auth().saveTokens(lunar::get_token_path());
    }
    return result;
}

int StreamController::getAuthPollIntervalSeconds() const {
    return auth_ ? auth_->getPollIntervalSeconds() : 5;
}

int StreamController::getDeviceCodeExpiresInSeconds() const {
    return auth_ ? auth_->getDeviceCodeExpiresInSeconds() : 900;
}

bool StreamController::hasCredentials() const {
    return mock_mode_.load() || (auth_ && auth_->hasSavedCredentials());
}

bool StreamController::loadTokens(const std::string& path) {
    return auth().loadTokens(path);
}

bool StreamController::saveTokens(const std::string& path) {
    return auth().saveTokens(path);
}

void StreamController::signOut() {
    signing_out_ = true;
    requestStreamStop();

    std::lock_guard<std::mutex> auth_lock(auth_operation_mutex_);
    std::lock_guard<std::mutex> operation_lock(stream_operation_mutex_);
    cleanupStreamResources(false);
    native_profile_owner_.clear();
    native_profile_xuid_.clear();
    open_xbl_.disconnect();
    xbox_cache_.clear();
    if (auth_) {
        inventory_status_=InventoryStatus::Cached;
        auth_->clearTokens();
    }
    api_.reset();
    session_client_.reset();
    stream_session_.reset();
    {
        std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
        mock_mode_ = false;
        consoles_.clear();
        open_history_.clear();
        cloud_titles_.clear();
        recent_cloud_titles_.clear();
        new_cloud_titles_.clear();
        last_console_error_.clear();
        last_stream_error_.clear();
        session_id_.clear();
        streaming_ = false;
        input_router_.setOwner(input::StreamInputOwner::Game);
        guide_button_requested_ = false;
    }
    std::remove(lunar::get_cloud_library_cache_path());
    std::remove((std::string(lunar::get_cloud_library_cache_path()) + ".bak").c_str());
    std::remove(lunar::get_token_path());
    std::remove(lunar::get_xbox_console_cache_path());
    std::remove(lunar::get_xbox_ice_preferences_path());
    setState(StreamState::Idle, "Signed out");
    signing_out_ = false;
}

std::string StreamController::getGamertag() const {
    return auth_ ? auth_->getGamertag() : "";
}

api::HttpResponse StreamController::sendDashboardMessage(
    const std::string& recipient, const std::string& text, api::HttpClient::CancelCallback cancel) {
    const auto payload = api::dashboardMessagePayload(recipient, text);
    if (payload.empty() || cancel()) return {};
    std::string credential;
    {
        std::lock_guard<std::mutex> lock(auth_operation_mutex_);
        if (!auth_ || mock_mode_ || signing_out_ || cancel()) return {};
        const auto token = auth_->getWebToken();
        const auto hash = auth_->getUserHash();
        if (token.empty() || hash.empty()) return {};
        credential = "XBL3.0 x=" + hash + ";" + token;
    }
    api::HttpClient client;
    const auto url = "https://xblmessaging.xboxlive.com/network/Xbox/users/me/conversations/users/xuid(" + recipient + ")";
    return client.postSensitive(url, "Xbox message", payload,
        {{"Authorization", credential}, {"Content-Type", "application/json"},
         {"Accept", "application/json"}, {"Accept-Language", getPreferredGameLanguage()},
         {"x-xbl-contract-version", "1"}}, cancel);
}

api::HubStoreMetadata StreamController::fetchGameStore(
    const api::CloudTitle& game, api::HttpClient::CancelCallback cancel) {
    const auto& product=game.product_id;
    if ((cancel && cancel()) || product.size()!=12 ||
        product.find_first_not_of("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz")!=std::string::npos) return {};
    api::HttpClient http;
    auto locale=getPreferredGameLanguage();
    if(locale.empty() || locale.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-")!=std::string::npos) locale="en-US";
    auto response=http.getSensitive("https://displaycatalog.mp.microsoft.com/v7.0/products?bigIds="+product+
        "&market=US&languages="+locale,"Microsoft Store metadata",{{"Accept","application/json"}},cancel,2*1024*1024);
    auto result=response.status_code==200 ? api::parseHubStore(response.body,product) : api::HubStoreMetadata{};
    if(result.description.empty() && locale!="en-US" && !(cancel && cancel())) {
        response=http.getSensitive("https://displaycatalog.mp.microsoft.com/v7.0/products?bigIds="+product+
            "&market=US&languages=en-US","Microsoft Store metadata",{{"Accept","application/json"}},cancel,2*1024*1024);
        if(response.status_code==200) {
            auto fallback=api::parseHubStore(response.body,product);
            if(!fallback.description.empty()) result.description=fallback.description;
            if(result.title_id.empty()) result.title_id=fallback.title_id;
        }
    }
    if(!(cancel && cancel())) {
        std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
        for(auto& item:cloud_titles_) if(item.product_id==product) {
            if(!result.description.empty()) item.description=result.description;
            if(item.xbox_title_id.empty()) item.xbox_title_id=result.title_id;
        }
    }
    return result;
}

api::DashboardAccount StreamController::fetchAddons(const std::string& product,
    api::HttpClient::CancelCallback cancel) {
    api::DashboardAccount result;
    auto key=api::storeKey(product);
    if (key.empty() || mock_mode_ || cancel()) return result;
    api::HttpClient http;
    std::vector<std::string> ids;
    {
        auto page=http.getSensitive("https://www.xbox.com/en-US/games/store/-/"+key,
            "Xbox add-ons",{{"Accept","text/html"},{"Accept-Language","en-US"}},cancel,6*1024*1024);
        if(page.status_code!=200 || page.network_error || cancel()) return result;
        ids=api::addonIds(page.body,key);
        result.available=page.body.find(">Add-ons for this game<")!=std::string::npos;
    }
    for(size_t i=0;i<ids.size() && !cancel();i+=6) {
        std::vector<std::string> batch(ids.begin()+i,ids.begin()+std::min(ids.size(),i+6));
        std::string keys;
        for (auto& id:batch) keys+=(keys.empty()?"":",")+id;
        auto data=http.getSensitive("https://displaycatalog.mp.microsoft.com/v7.0/products?bigIds="+keys+
            "&market=US&languages=en-US","Store add-on details",{{"Accept","application/json"}},cancel,3*1024*1024);
        if(data.status_code!=200 || data.network_error) break;
        auto items=api::addonProducts(data.body,batch);
        result.rows.insert(result.rows.end(),items.begin(),items.end());
    }
    if(!ids.empty() && result.rows.empty()) result.available=false;
    return result;
}

namespace {
api::OpenXbl::Fetch openXblRequest(api::HttpClient& http, const std::string& locale,
                                    api::HttpClient::CancelCallback cancel) {
    return [&http,locale,cancel](const std::string& path,const std::string& key) {
        return http.getSensitive("https://api.xbl.io"+path,"OpenXBL data",
            {{"Accept","application/json"},{"Accept-Language",locale},{"X-Authorization",key}},
            cancel,4*1024*1024);
    };
}
}

api::OpenXbl::State StreamController::syncOpenXbl(const std::string& key,api::HttpClient::CancelCallback cancel) {
    using State=api::OpenXbl::State;
    auto stop=[&]{return signing_out_.load() || (cancel && cancel());};
    std::string owner,token,known_id;
    {
        std::lock_guard<std::mutex> lock(auth_operation_mutex_);
        if(!auth_ || mock_mode_ || stop()) return State::XboxSession;
        owner=auth_->getUserHash();
        token=auth_->getWebToken();
        if(owner==native_profile_owner_) known_id=native_profile_xuid_;
    }
    if(owner.empty()) return State::XboxSession;
    api::HttpClient http;
    auto fetch=openXblRequest(http,getPreferredGameLanguage(),stop);
    if(!key.empty()) {
        // Ask OpenXBL first. Prefer the XUID already verified by Home. Only
        // cold starts need the native profile request, using Home's settings.
        auto resolve=[&]() -> std::string {
            if(api::dashboardXuid(known_id)) return known_id;
            if(token.empty() || stop()) return {};
            api::HttpClient xbox;
            for(auto fields:{"GameDisplayPicRaw,Gamertag,Gamerscore,AccountTier","GameDisplayPicRaw"}) {
                auto me=xbox.getSensitive(std::string("https://profile.xboxlive.com/users/me/profile/settings?settings=")+fields,
                    "Verify Xbox profile",{{"Authorization","XBL3.0 x="+owner+";"+token},{"x-xbl-contract-version","2"},
                    {"Accept","application/json"},{"Accept-Language",getPreferredGameLanguage()}},stop,128*1024);
                if(stop() || me.network_error) return {};
                if(me.status_code==200) return api::parseDashboardAccount(api::AccountPage::Profile,me.body).xuid;
                if(me.status_code!=400) break;
            }
            return {};
        };
        auto status=open_xbl_.link(owner,resolve,key,fetch,stop);
        if(status!=State::Linked) return status;
    } else if(open_xbl_.state()==State::Off) return State::Off;
    State result=State::Saved;
    for(auto page:{"account","titles","friends","recent"}) {
        if(stop()) return State::Offline;
        const auto data=open_xbl_.get(owner,page,fetch,stop,key.empty() || std::string(page)!="account");
        auto state=open_xbl_.state();
        if(state==State::Limited || state==State::Rejected || state==State::Storage) return state;
        if(data.empty() || state==State::Partial || state==State::Offline) result=State::Partial;
        if(std::string(page)=="titles" && !data.empty()) setOpenHistory(owner,data);
    }
    return result;
}

bool StreamController::disconnectOpenXbl() {
    std::lock_guard<std::mutex> lock(auth_operation_mutex_);
    bool removed=open_xbl_.disconnect();
    std::lock_guard<std::mutex> guard(stream_lifecycle_mutex_);
    open_history_.clear();
    return removed;
}

void StreamController::setOpenHistory(const std::string& owner,const std::string& data) {
    auto ids=api::OpenXbl::recentTitles(data);
    std::lock_guard<std::mutex> lock(auth_operation_mutex_);
    if(!auth_ || signing_out_ || auth_->getUserHash()!=owner || open_xbl_.state()==api::OpenXbl::State::Off) return;
    std::lock_guard<std::mutex> guard(stream_lifecycle_mutex_);
    open_history_=std::move(ids);
}

void StreamController::restoreOpenHistory(api::HttpClient::CancelCallback cancel) {
    if(open_xbl_.state()==api::OpenXbl::State::Off) return;
    std::string owner;
    {
        std::lock_guard<std::mutex> lock(auth_operation_mutex_);
        if(!auth_ || mock_mode_ || signing_out_ || cancel()) return;
        owner=auth_->getUserHash();
    }
    api::HttpClient http;
    auto stop=[&]{return signing_out_.load() || cancel();};
    auto data=open_xbl_.get(owner,"titles",openXblRequest(http,getPreferredGameLanguage(),stop),stop);
    if(!stop() && !data.empty()) setOpenHistory(owner,data);
}

api::GameHubStats StreamController::fetchGameHubStats(
    const api::CloudTitle& game, api::GameAwards& awards, api::HttpClient::CancelCallback cancel) {
    api::GameHubStats out;
    std::string credential,owner;
    auto stopped=[&]{return signing_out_.load() || (cancel && cancel());};
    {
        std::lock_guard<std::mutex> lock(auth_operation_mutex_);
        if (!auth_ || mock_mode_ || stopped()) return out;
        const auto token=auth_->getWebToken(),hash=auth_->getUserHash();
        if(token.empty() || hash.empty()) return out;
        owner=hash;
        credential="XBL3.0 x="+hash+";"+token;
    }
    api::HttpClient http;
    std::map<std::string,std::string> headers{{"Authorization",credential},{"Accept","application/json"},
        {"Content-Type","application/json"},{"x-xbl-contract-version","2"}};
    auto fetch=openXblRequest(http,getPreferredGameLanguage(),stopped);
    auto read=[&](const std::string& name){return open_xbl_.get(owner,name,fetch,stopped);};
    auto xuid=api::parseDashboardAccount(api::AccountPage::Profile,read("account")).xuid;
    const auto& id=game.xbox_title_id;
    const bool known=!id.empty() && id.size()<=10 && id.find_first_not_of("0123456789")==std::string::npos;
    if(known) out.title_id=id;
    if(api::dashboardXuid(xuid) && !stopped()) {
        api::parseHubTitle(read("titles"),known?id:"",game.name,out);
        if(!out.title_id.empty() && !stopped()) {
            api::GameAwards saved;
            if(saved.read(read("awards-"+out.title_id),out.title_id) && saved.complete) {
                saved.finish(out);
                awards=std::move(saved);
            }
            out.minutes=api::parseHubMinutes(read("time-"+out.title_id),xuid);
            if(awards.complete && out.minutes>=0) {
                if(out.earned<0 || out.possible<=0)
                    awards.finish(out);
                return out;
            }
        }
    }
    if(stopped()) return out;
    if(!api::dashboardXuid(xuid)) {
        auto profile=http.getSensitive("https://profile.xboxlive.com/users/me/profile/settings?settings=Gamertag",
            "Xbox game statistics",headers,stopped,128*1024);
        xuid=api::parseDashboardAccount(api::AccountPage::Profile,profile.body).xuid;
        if(profile.status_code==200 && api::dashboardXuid(xuid)) xbox_cache_.writeJson("profile", profile.body);
        if(!api::dashboardXuid(xuid))
            xuid=api::parseDashboardAccount(api::AccountPage::Profile, xbox_cache_.readJson("profile")).xuid;
        if(!api::dashboardXuid(xuid) || stopped()) return out;
    }
    const auto base="https://titlehub.xboxlive.com/users/xuid("+xuid+")/titles/";
    if(out.earned<0 && !awards.complete) {
        auto history=http.getSensitive(base+(known?"titleid("+id+")/decoration/Achievement":
            "titleHistory/decoration/Achievement?maxItems=1000"),"Xbox game statistics",headers,stopped,2*1024*1024);
        if(history.status_code==200) {
            api::parseHubTitle(history.body,known?id:"",game.name,out);
            if(!out.title_id.empty()) xbox_cache_.writeJson("titles", history.body);
        } else if(out.title_id.empty() || out.earned<0) {
            api::parseHubTitle(xbox_cache_.readJson("titles"),known?id:"",game.name,out);
        }
        if(known && out.earned<0 && !stopped()) {
            auto list=http.getSensitive(base+"titlehistory/decoration/achievement?maxItems=1000",
                "Title achievement summary",headers,stopped,3*1024*1024);
            if(list.status_code==200) {
                api::parseHubTitle(list.body,id,game.name,out);
                xbox_cache_.writeJson("titles", list.body);
            } else if(out.earned<0) {
                api::parseHubTitle(xbox_cache_.readJson("titles"),id,game.name,out);
            }
        }
    }
    if(out.title_id.empty() || stopped()) return out;
    if(out.minutes<0) {
        const auto payload="{\"arrangebyfield\":\"xuid\",\"xuids\":[\""+xuid+
            "\"],\"stats\":[{\"name\":\"MinutesPlayed\",\"titleId\":\""+out.title_id+"\"}]}";
        auto minutes=http.postSensitive("https://userstats.xboxlive.com/batch","Xbox game statistics",payload,headers,stopped);
        if(minutes.status_code==200 && !stopped()) {
            out.minutes=api::parseHubMinutes(minutes.body,xuid);
            if(out.minutes>=0) {
                open_xbl_.saveMinutes(owner,xuid,out.title_id,minutes.body);
                xbox_cache_.writeJson("time-"+out.title_id, minutes.body);
            }
        } else if(!stopped()) {
            out.minutes=api::parseHubMinutes(xbox_cache_.readJson("time-"+out.title_id), xuid);
        }
    }
    if(awards.complete || stopped()) {
        if(out.earned<0 || out.possible<=0) awards.finish(out);
        return out;
    }
    headers["x-xbl-contract-version"]="4";
    headers["Accept-Language"]=getPreferredGameLanguage();
    const auto endpoint="https://achievements.xboxlive.com/users/xuid("+xuid+
        ")/achievements?titleId="+out.title_id+"&maxItems=100";
    for(int i=0;i<8 && !stopped();++i) {
        const auto token=awards.next;
        auto result=http.getSensitive(endpoint+api::pageQuery(token),"Title achievements",
            headers,stopped,2*1024*1024);
        if(result.status_code!=200 || result.network_error || stopped() ||
            !awards.read(result.body,out.title_id) || awards.next.empty() ||
            awards.next==token || awards.next.size()>2048) break;
    }
    if(!awards.complete && !stopped()) {
        api::GameAwards cached;
        if(cached.read(xbox_cache_.readJson("awards-"+out.title_id), out.title_id) &&
           (cached.complete || awards.rows.empty()))
            awards=std::move(cached);
    } else if(awards.complete) {
        // Persist a compact snapshot of the pages we already parsed by
        // re-reading is unnecessary; the next successful full fetch overwrites.
    }
    awards.finish(out);
    if(awards.complete) {
        // Store the last successful title-history style summary fields with awards
        // by keeping the parsed rows available through the native cache key.
        xbox_cache_.writeJson("hub-"+out.title_id,
            std::string("{\"earned\":")+std::to_string(std::max(0LL,out.earned))+
            ",\"possible\":"+std::to_string(std::max(0LL,out.possible))+
            ",\"unlocked\":"+std::to_string(std::max(0LL,out.unlocked))+
            ",\"total\":"+std::to_string(std::max(0LL,out.total))+"}");
    } else {
        const auto summary=xbox_cache_.readJson("hub-"+out.title_id);
        if(!summary.empty()) {
            api::GameHubStats cached=out;
            // Reuse previously completed hub totals when this refresh is partial.
            api::HubJson root(cJSON_Parse(summary.c_str()), cJSON_Delete);
            if(root) {
                auto earned=api::hubNumber(root.get(),"earned");
                auto possible=api::hubNumber(root.get(),"possible");
                auto unlocked=api::hubNumber(root.get(),"unlocked");
                auto total=api::hubNumber(root.get(),"total");
                api::applyHubAwardScores(out, earned, possible, unlocked, total, true);
                if(cached.minutes>=0) out.minutes=cached.minutes;
            }
        }
    }
    return out;
}

api::DashboardAccount StreamController::fetchDashboardAccount(
    api::AccountPage page, api::HttpClient::CancelCallback cancel, const std::string& recipient) {
    std::string credential,owner;
    {
        std::lock_guard<std::mutex> lock(auth_operation_mutex_);
        if (!auth_ || mock_mode_ || signing_out_ || cancel()) return {};
        const auto token = auth_->getWebToken();
        const auto hash = auth_->getUserHash();
        if (token.empty() || hash.empty()) return {};
        owner=hash;
        credential = "XBL3.0 x=" + hash + ";" + token;
    }
    api::HttpClient client;
    if(open_xbl_.state()!=api::OpenXbl::State::Off && recipient.empty()) {
        const bool profile=page==api::AccountPage::Profile || page==api::AccountPage::ProfileDetails;
        const char* resource=profile?"account":page==api::AccountPage::Friends?"friends":
            page==api::AccountPage::Achievements?"recent":nullptr;
        if(resource) {
            auto stop=[&]{return signing_out_.load() || cancel();};
            auto data=open_xbl_.get(owner,resource,openXblRequest(client,getPreferredGameLanguage(),stop),stop);
            if(stop()) return {};
            auto result=api::parseDashboardAccount(page,data);
            if(result.available && (profile || !result.rows.empty() || page==api::AccountPage::Friends)) {
                if(page==api::AccountPage::Achievements) {
                    std::stable_sort(result.rows.begin(),result.rows.end(),[](const auto& a,const auto& b){return a.timestamp>b.timestamp;});
                    if(result.rows.size()>25) result.rows.resize(25);
                }
                if(const char* cached=api::dashboardCacheResource(page)) xbox_cache_.writeJson(cached, data);
                return result;
            }
        }
    }
    auto fetch = [&](const std::string& url, const char* version) {
        return client.getSensitive(url, "Xbox account", {{"Authorization", credential},
            {"Accept", "application/json"}, {"Accept-Language", getPreferredGameLanguage()}, {"x-xbl-contract-version", version}}, cancel, 2 * 1024 * 1024);
    };
    std::string endpoint = "https://profile.xboxlive.com/users/me/profile/settings?settings=GameDisplayPicRaw";
    if (page == api::AccountPage::Friends) {
        endpoint = "https://peoplehub.xboxlive.com/users/me/people/friends/decoration/detail,presenceDetail";
    } else if (page == api::AccountPage::Inbox || page == api::AccountPage::Conversation) {
        const auto profile = fetch(endpoint, "2");
        if (cancel() || profile.network_error || profile.status_code != 200) return {};
        const auto me = api::parseDashboardAccount(api::AccountPage::Profile, profile.body).xuid;
        if (!api::dashboardXuid(me)) return {};
        const std::string base = "https://xblmessaging.xboxlive.com/network/Xbox/users/me/";
        if (page == api::AccountPage::Conversation && (!api::dashboardXuid(recipient) || recipient == me)) return {};
        const auto response = fetch(page == api::AccountPage::Inbox ? base + "inbox?maxItems=50" :
            base + "conversations/users/xuid(" + recipient + ")?maxItems=100", "1");
        if (cancel()) return {};
        if (response.network_error || response.status_code != 200) {
            api::DashboardAccount failure;
            failure.http_status = response.status_code;
            return failure;
        }
        auto result = api::parseDashboardAccount(page, response.body, me);
        if (page == api::AccountPage::Inbox && !result.rows.empty() && !cancel()) {
            const auto friends = fetchDashboardAccount(api::AccountPage::Friends, cancel);
            auto applyPerson = [](api::DashboardAccountRow& row, const api::DashboardAccountRow& person) {
                if (!person.name.empty()) row.name = person.name;
                if (row.image.empty() && !person.image.empty()) {
                    row.image = api::dashboardImageUrl(person.image);
                    if (row.image.empty()) row.image = person.image;
                }
                if (row.image_fallback.empty() && !person.image_fallback.empty()) {
                    row.image_fallback = api::dashboardImageUrl(person.image_fallback);
                    if (row.image_fallback.empty()) row.image_fallback = person.image_fallback;
                }
            };
            for (auto& row : result.rows) {
                for (const auto& person : friends.rows) {
                    if (row.xuid != person.xuid) continue;
                    applyPerson(row, person);
                    break;
                }
            }
            const bool missing = std::any_of(result.rows.begin(), result.rows.end(), [](const auto& row) {
                return row.image.empty() || row.name == row.xuid;
            });
            if (missing && !cancel()) {
                std::string body = "{\"settings\":[\"Gamertag\",\"GameDisplayPicRaw\",\"GameDisplayPic\"],\"userIds\":[";
                bool first = true;
                for (const auto& row : result.rows) {
                    if (!api::dashboardXuid(row.xuid)) continue;
                    if (!row.image.empty() && row.name != row.xuid) continue;
                    if (!first) body += ',';
                    body += '"' + row.xuid + '"';
                    first = false;
                }
                body += "]}";
                if (!first) {
                    const auto profiles = client.postSensitive(
                        "https://profile.xboxlive.com/users/batch/profile/settings",
                        "Xbox inbox profiles", body,
                        {{"Authorization", credential}, {"Accept", "application/json"},
                         {"Content-Type", "application/json"}, {"x-xbl-contract-version", "2"}},
                        cancel);
                    if (!cancel() && !profiles.network_error && profiles.status_code == 200) {
                        const auto parsed = api::parseDashboardAccount(api::AccountPage::FriendProfiles, profiles.body);
                        for (auto& row : result.rows) {
                            for (const auto& person : parsed.rows) {
                                if (row.xuid != person.xuid) continue;
                                applyPerson(row, person);
                                break;
                            }
                        }
                    }
                }
            }
        }
        return result;
    } else if (page == api::AccountPage::Achievements) {
        const auto profile = fetch(endpoint, "2");
        if (profile.network_error || profile.status_code != 200 || cancel()) {
            auto cached = cachedDashboardAccount(page, recipient);
            return cached.available ? cached : api::DashboardAccount{};
        }
        xbox_cache_.writeJson("profile", profile.body);
        const auto xuid = api::parseDashboardAccount(api::AccountPage::Profile, profile.body).xuid;
        if (xuid.empty() || xuid.size() > 20 || xuid.find_first_not_of("0123456789") != std::string::npos) {
            auto cached = cachedDashboardAccount(page, recipient);
            return cached.available ? cached : api::DashboardAccount{};
        }
        endpoint = "https://achievements.xboxlive.com/users/xuid(" + xuid +
            ")/achievements?unlockedOnly=true&orderBy=UnlockTime&maxItems=25";
        if (!recipient.empty() && recipient.size()<=10 && recipient.find_first_not_of("0123456789")==std::string::npos)
            endpoint += "&titleId="+recipient;
    }
    auto response = fetch(page == api::AccountPage::ProfileDetails
        ? endpoint + ",Gamertag,Gamerscore,AccountTier,RealName,Bio,Location"
        : page == api::AccountPage::Profile ? endpoint + ",Gamertag,Gamerscore,AccountTier" : endpoint,
        page == api::AccountPage::Friends ? "7" : (page == api::AccountPage::Achievements && !recipient.empty() ? "4" : "2"));
    if (page == api::AccountPage::ProfileDetails && !cancel() && !response.network_error &&
            response.status_code == 400)
        response = fetch(endpoint + ",Gamertag,Gamerscore,AccountTier", "2");
    if ((page == api::AccountPage::Profile || page == api::AccountPage::ProfileDetails) &&
            !cancel() && !response.network_error && response.status_code == 400)
        response = fetch(endpoint, "2");
    if (page == api::AccountPage::Friends)
        lunar::diagnosticLog("social", "Friends PeopleHub status=%d network=%d", response.status_code, response.network_error);
    // Some accounts require an explicit owner identifier. Resolve it from the
    // authenticated profile, never from an arbitrary account or local cache.
    if (page == api::AccountPage::Friends && !cancel() && !response.network_error &&
            (response.status_code == 400 || response.status_code == 404)) {
        const auto profile = fetch("https://profile.xboxlive.com/users/me/profile/settings?settings=GameDisplayPicRaw", "2");
        if (!cancel() && !profile.network_error && profile.status_code == 200) {
            const auto xuid = api::parseDashboardAccount(api::AccountPage::Profile, profile.body).xuid;
            if (!xuid.empty() && xuid.size() <= 20 && xuid.find_first_not_of("0123456789") == std::string::npos)
                response = fetch("https://peoplehub.xboxlive.com/users/xuid(" + xuid +
                    ")/people/friends/decoration/detail,presenceDetail", "7");
        }
    }
    if (page == api::AccountPage::Friends && !cancel() && !response.network_error &&
            (response.status_code == 400 || response.status_code == 404 || response.status_code == 403)) {
        // The profile people endpoint does not expose live presence. Never
        // infer that a friend is offline when only their profile is returned.
        const auto fallback = fetch("https://profile.xboxlive.com/users/me/profile/settings/people/people?settings=GameDisplayPicRaw,Gamertag,Gamerscore", "2");
        if (!cancel() && !fallback.network_error && fallback.status_code == 200) {
            auto result = api::parseDashboardAccount(api::AccountPage::FriendProfiles, fallback.body);
            if (result.available) {
                xbox_cache_.writeJson("friends", fallback.body);
                return result;
            }
        }
    }
    if (cancel()) return {};
    if (response.network_error || response.status_code != 200) {
        auto cached = cachedDashboardAccount(page, recipient);
        if (cached.available) return cached;
        api::DashboardAccount result;
        result.http_status = response.status_code;
        return result;
    }
    auto result = api::parseDashboardAccount(page, response.body);
    if((page==api::AccountPage::Profile || page==api::AccountPage::ProfileDetails) &&
       api::dashboardXuid(result.xuid) && !cancel()) {
        std::lock_guard<std::mutex> lock(auth_operation_mutex_);
        if(auth_ && !signing_out_ && owner==auth_->getUserHash()) {
            native_profile_owner_=owner;
            native_profile_xuid_=result.xuid;
        }
    }
    if (page == api::AccountPage::Friends && result.available && !cancel() &&
        std::any_of(result.rows.begin(), result.rows.end(), [](const auto& row) { return row.image.empty(); })) {
        const auto fallback = fetch("https://profile.xboxlive.com/users/me/profile/settings/people/people?settings=GameDisplayPicRaw,GameDisplayPic,Gamertag,Gamerscore", "2");
        if (!cancel() && !fallback.network_error && fallback.status_code == 200) {
            const auto profiles = api::parseDashboardAccount(api::AccountPage::FriendProfiles, fallback.body);
            for (auto& row : result.rows) {
                if (!api::dashboardXuid(row.xuid)) continue;
                for (const auto& profile : profiles.rows) {
                    if (row.xuid != profile.xuid) continue;
                    if (row.image.empty()) {
                        row.image = profile.image;
                        row.image_fallback = profile.image_fallback;
                    } else if (row.image_fallback.empty() && row.image != profile.image) row.image_fallback = profile.image;
                    break;
                }
            }
        }
    }
    if (result.available) {
        std::string key = api::dashboardCacheResource(page) ? api::dashboardCacheResource(page) : "";
        if (page == api::AccountPage::Achievements && !recipient.empty() &&
            recipient.size() <= 10 && recipient.find_first_not_of("0123456789") == std::string::npos)
            key = "achievements-" + recipient;
        if (!key.empty()) xbox_cache_.writeJson(key, response.body);
        if ((page == api::AccountPage::Profile || page == api::AccountPage::ProfileDetails) &&
            !result.picture.empty())
            xbox_cache_.writeJson("profile", response.body);
    }
    return result;
}

api::DashboardAccount StreamController::cachedDashboardAccount(
    api::AccountPage page, const std::string& recipient) {
    std::string key = api::dashboardCacheResource(page) ? api::dashboardCacheResource(page) : "";
    if (page == api::AccountPage::Achievements && !recipient.empty() &&
        recipient.size() <= 10 && recipient.find_first_not_of("0123456789") == std::string::npos)
        key = "achievements-" + recipient;
    if (key.empty()) return {};
    auto body = xbox_cache_.readJson(key);
    if (body.empty() && page == api::AccountPage::Achievements) body = xbox_cache_.readJson("achievements");
    if (body.empty()) return {};
    auto result = api::parseDashboardAccount(page, body);
    if (!result.available && (page == api::AccountPage::Friends || page == api::AccountPage::FriendProfiles))
        result = api::parseDashboardAccount(api::AccountPage::FriendProfiles, body);
    if (page == api::AccountPage::Achievements && result.available) {
        std::stable_sort(result.rows.begin(), result.rows.end(),
                         [](const auto& a, const auto& b) { return a.timestamp > b.timestamp; });
        if (recipient.empty() && result.rows.size() > 25) result.rows.resize(25);
    }
    return result;
}

std::string StreamController::cachedGamerpic() const {
    return xbox_cache_.readImage();
}

void StreamController::saveGamerpic(const std::string& bytes) {
    xbox_cache_.writeImage(bytes);
}

std::string StreamController::getAuthError() const {
    return auth_ ? auth_->getLastError() : "";
}

std::string StreamController::getAuthCode() const {
    return auth_ ? auth_->getUserCode() : "";
}

std::string StreamController::getAuthUrl() const {
    return auth_ ? auth_->getVerificationUri() : "";
}

bool StreamController::fetchConsoles() {
    std::lock_guard<std::mutex> auth_lock(auth_operation_mutex_);
    auto signout_requested = [this]() {
        return signing_out_.load() ||
            lunar::platform::networkWorkersShuttingDown();
    };

    if (mock_mode_.load()) {
        std::shared_ptr<api::XboxApiClient> api;
        {
            std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
            api = api_;
        }
        if (!api) {
            std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
            last_console_error_ = "Mock mode is not initialized.";
            lunar::diagnosticLog("stream-controller", "Mock fetch consoles blocked: no api");
            return false;
        }
        auto consoles = api->getConsoles(signout_requested);
        const bool found = !consoles.empty();
        const std::string api_error = api->getLastError();
        if (signout_requested()) {
            std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
            consoles_.clear();
            last_console_error_ = "Signing out...";
            lunar::diagnosticLog("stream-controller", "Mock fetch consoles cancelled by sign-out");
            return false;
        }
        {
            std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
            consoles_ = std::move(consoles);
            last_console_error_ = found
                ? ""
                : (api_error.empty()
                    ? "No mock Xbox consoles found."
                    : api_error);
            if (!last_console_error_.empty()) {
                lunar::diagnosticLog("stream-controller", "Mock fetch consoles failed: %s",
                                     last_console_error_.c_str());
            } else {
                lunar::diagnosticLog("stream-controller", "Mock fetch consoles succeeded count=%zu",
                                     consoles_.size());
            }
            return found;
        }
    }

    auto& auth_ref = auth();
    // If cloud still missing (e.g. previous InvalidCountry), force re-derive after region change.
    if (!auth_ref.hasCloudAccess() && !auth_ref.getForceRegionIp().empty()) {
        auth_ref.refreshStreamingTokens(true, signout_requested);
    }
    if (signout_requested() ||
        !auth_ref.refreshTokensIfNeeded(signout_requested) ||
        !auth_ref.isAuthenticated() ||
        signout_requested()) {
        std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
        consoles_.clear();
        api_.reset();
        if (signout_requested()) {
            last_console_error_ = "Signing out...";
        } else if (auth_ref.hasSavedCredentials()) {
            last_console_error_ = auth_ref.getLastError().empty()
                ? "Saved sign-in could not be refreshed. Check WiFi or sign in again."
                : auth_ref.getLastError();
        } else {
            last_console_error_ = "Please sign in again.";
        }
        lunar::diagnosticLog("stream-controller", "Fetch consoles blocked: %s",
                             last_console_error_.c_str());
        return false;
    }
    auth_ref.saveTokens(lunar::get_token_path());

    auto api = makeApiClient(SessionType::Home);
    if (!api) {
        std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
        consoles_.clear();
        last_console_error_ = "Could not create Xbox API client.";
        return false;
    }
    auto consoles = api->getConsoles(signout_requested);
    const bool found = !consoles.empty();
    const std::string api_error = api->getLastError();
    if (signout_requested()) {
        std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
        consoles_.clear();
        api_.reset();
        last_console_error_ = "Signing out...";
        lunar::diagnosticLog("stream-controller", "Fetch consoles cancelled by sign-out");
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
        consoles_ = std::move(consoles);
        if (!streaming_) {
            api_ = std::move(api);
        }
        last_console_error_ = found
            ? ""
            : (api_error.empty()
                ? "No Xbox consoles found for this account."
                : api_error);
        if (!last_console_error_.empty()) {
            lunar::diagnosticLog("stream-controller", "Fetch consoles failed: %s",
                                 last_console_error_.c_str());
        } else {
            lunar::diagnosticLog("stream-controller", "Fetch consoles succeeded count=%zu",
                                 consoles_.size());
        }
    }
    // Snapshot under stream_lifecycle_mutex_, then serialize and write after
    // releasing it. SD-card latency must not block other lifecycle readers.
    if (found) saveConsoleCache();
    return found;
}

std::vector<api::XboxConsole> StreamController::getConsoles() const {
    std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
    return consoles_;
}

std::string StreamController::getConsoleFetchError() const {
    std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
    return last_console_error_;
}

bool StreamController::hasCloudAccess() const {
    if (mock_mode_.load()) return true;
    return auth_ && auth_->hasCloudAccess();
}

bool StreamController::restoreCloudTitlesFromCache() {
    if (!loadCloudLibraryCache(true)) return false;

    std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
    last_cloud_title_error_.clear();
    lunar::diagnosticLog("stream-controller",
                         "Restored cloud library cache count=%zu recent=%zu new=%zu",
                         cloud_titles_.size(),
                         recent_cloud_titles_.size(),
                         new_cloud_titles_.size());
    return !cloud_titles_.empty();
}

bool StreamController::fetchCloudTitles(bool force_refresh) {
    std::lock_guard<std::mutex> auth_lock(auth_operation_mutex_);
    auto signout_requested = [this]() {
        return signing_out_.load() ||
            lunar::platform::networkWorkersShuttingDown();
    };

    if (!force_refresh) {
        if (loadCloudLibraryCache()) {
            std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
            if (!cloud_titles_.empty()) {
                last_cloud_title_error_.clear();
                lunar::diagnosticLog("stream-controller",
                                     "Loaded cloud library from cache count=%zu recent=%zu new=%zu",
                                     cloud_titles_.size(),
                                     recent_cloud_titles_.size(),
                                     new_cloud_titles_.size());
                return true;
            }
        }
    }

    std::shared_ptr<api::XboxApiClient> api;
    if (mock_mode_.load()) {
        {
            std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
            api = api_;
        }
        if (!api) {
            std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
            last_cloud_title_error_ = "Mock mode is not initialized.";
            return false;
        }
        api->setSessionKind(api::GssvSessionKind::Cloud);
        if (!base_url_.empty()) {
            api->setBaseUrl(base_url_);
            api->setCatalogBaseUrl(base_url_);
        }
    } else {
    auto& auth_ref = auth();
    // If cloud still missing (e.g. previous InvalidCountry), force re-derive after region change.
    if (!auth_ref.hasCloudAccess() && !auth_ref.getForceRegionIp().empty()) {
        auth_ref.refreshStreamingTokens(true, signout_requested);
    }
    if (signout_requested() ||
        !auth_ref.refreshTokensIfNeeded(signout_requested) ||
        !auth_ref.isAuthenticated() ||
        signout_requested()) {
        std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
        cloud_titles_.clear();
        recent_cloud_titles_.clear();
        new_cloud_titles_.clear();
        last_cloud_title_error_ = signout_requested()
            ? "Signing out..."
            : (auth_ref.getLastError().empty()
                ? "Please sign in again."
                : auth_ref.getLastError());
        return false;
    }
    auth_ref.saveTokens(lunar::get_token_path());
    lunar::diagnosticLog("stream-controller",
                         "Cloud fetch auth ready cloud=%s home=%s",
                         auth_ref.hasCloudAccess() ? "yes" : "no",
                         auth_ref.getHomeStreamingToken().valid() ? "yes" : "no");

    if (!auth_ref.hasCloudAccess()) {
        std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
        cloud_titles_.clear();
        recent_cloud_titles_.clear();
        new_cloud_titles_.clear();
        last_cloud_title_error_ = auth_ref.getLastError().empty()
            ? "xCloud access denied by Xbox (HTTP 403). Game Pass Ultimate required, or region/subscription unavailable."
            : auth_ref.getLastError();
        return false;
    }

    api = makeApiClient(SessionType::Cloud);
    if (!api) {
        std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
        cloud_titles_.clear();
        recent_cloud_titles_.clear();
        new_cloud_titles_.clear();
        last_cloud_title_error_ = "Could not create xCloud API client.";
        return false;
    }
    } // !mock_mode

    api->setCatalogLanguage(getPreferredGameLanguage());

    std::vector<api::CloudTitle> recent;
    std::vector<api::CloudTitle> newly;
    auto titles = api->getHydratedCloudLibrary(&recent, &newly, signout_requested);
    std::string api_error = api->getLastError();
    // Use account inventory separately from subscription availability. Match
    // exact Store IDs first. Legacy title IDs must identify a single product.
    inventory_status_=InventoryStatus::Unavailable;
    if (!titles.empty() && !mock_mode_ && auth_ && !auth_->getWebToken().empty() &&
        !auth_->getUserHash().empty() && !signout_requested()) {
        api::Inventory inventory;
        api::HttpClient client;
        std::map<std::string,std::string> headers{
            {"Authorization","XBL3.0 x="+auth_->getUserHash()+";"+auth_->getWebToken()},
            {"x-xbl-contract-version","4"},{"Accept","application/json"}};
        const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
        auto stop=[&]{return signout_requested() || std::chrono::steady_clock::now()>=deadline;};
        for(int i=0;i<12 && !stop();++i) {
            auto token=inventory.next;
            auto response=client.getSensitive(
                "https://inventory.xboxlive.com/users/me/inventory?state=Enabled&availability=Available"
                "&expandSatisfyingEntitlements=false&maxItems=100"+api::pageQuery(token),
                "Xbox inventory",headers,stop,2*1024*1024);
            lunar::diagnosticLog("inventory","page=%d status=%d",i+1,response.status_code);
            if(i==0 && (response.status_code==400 || response.status_code==406)) {
                headers.erase("x-xbl-contract-version");
                continue;
            }
            if(response.status_code!=200 || response.network_error || !inventory.read(response.body)) break;
            inventory_status_=inventory.next.empty()?InventoryStatus::Checked:InventoryStatus::Partial;
            if(inventory.next.empty() || token==inventory.next || inventory.next.size()>2048) break;
        }
        std::map<std::string,std::set<std::string>> products;
        for(const auto& title:titles) if(!title.xbox_title_id.empty())
            products[title.xbox_title_id].insert(title.product_id);
        for(auto* group:{&titles,&recent,&newly}) for(auto& title:*group) {
            auto& matches=products[title.xbox_title_id];
            if(inventory.products.count(api::storeKey(title.product_id)) ||
                (inventory.titles.count(title.xbox_title_id) && matches.size()==1 && matches.count(title.product_id))) {
                title.ownership=api::Ownership::Yes;
            }
        }
        lunar::diagnosticLog("inventory","direct products=%zu legacy titles=%zu",inventory.products.size(),inventory.titles.size());
    }
    api::applyOwnedSeed(titles);
    api::applyOwnedSeed(recent);
    api::applyOwnedSeed(newly);
    if (titles.empty() && !mock_mode_.load()) {
        // Prefer showing a cached library over a blank screen after timeout.
        if (loadCloudLibraryCache(true)) {
            std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
            if (!cloud_titles_.empty()) {
                last_cloud_title_error_ =
                    api_error.empty()
                        ? "Showing cached xCloud library (live refresh timed out)."
                        : ("Showing cached library. Live refresh failed: " + api_error);
                lunar::diagnosticLog("stream-controller",
                                     "Using cache after live fetch miss count=%zu",
                                     cloud_titles_.size());
                return true;
            }
        }
    }
    if (signout_requested()) {
        std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
        cloud_titles_.clear();
        recent_cloud_titles_.clear();
        new_cloud_titles_.clear();
        last_cloud_title_error_ = "Signing out...";
        return false;
    }

    {
        std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
        cloud_titles_ = std::move(titles);
        recent_cloud_titles_ = std::move(recent);
        new_cloud_titles_ = std::move(newly);
        last_cloud_title_error_ = cloud_titles_.empty()
            ? (api_error.empty() ? "No cloud titles found." : api_error)
            : "";
        lunar::diagnosticLog("stream-controller",
                             "Fetched cloud library count=%zu recent=%zu new=%zu",
                             cloud_titles_.size(),
                             recent_cloud_titles_.size(),
                             new_cloud_titles_.size());
        if (cloud_titles_.empty()) {
            return false;
        }
    }
    cloud_artwork_refresh_needed_.store(false);
    saveCloudLibraryCache();
    return true;
}

std::vector<api::CloudTitle> StreamController::hydrateCloudPage(
    const std::vector<api::CloudTitle>& titles, api::HttpClient::CancelCallback cancel) {
    if (mock_mode_.load() || (cancel && cancel())) return {};
    const auto locale = getPreferredGameLanguage();
    api::HttpClient http;
    api::XboxApiClient public_catalog(http, "", "", "");
    public_catalog.setCatalogLanguage(locale);
    auto result = public_catalog.hydrateVisibleCloudTitles(titles, cancel);
    if (result.empty() || (cancel && cancel())) return {};
    std::lock_guard<std::mutex> auth_lock(auth_operation_mutex_);
    if (signing_out_.load() || (cancel && cancel()) || getPreferredGameLanguage() != locale) return {};
    {
        std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
        for (auto& item : cloud_titles_) {
            for (const auto& metadata : result) {
                if (item.product_id != metadata.product_id) continue;
                // Metadata only: never overwrite account access or launch IDs.
                if (!metadata.name.empty()) item.name = metadata.name;
                if (!metadata.image_url.empty()) item.image_url = metadata.image_url;
                if (!metadata.hero_url.empty()) item.hero_url = metadata.hero_url;
                if (!metadata.publisher.empty()) item.publisher = metadata.publisher;
                if (!metadata.description.empty()) item.description = metadata.description;
                if (!metadata.genre.empty()) item.genre = metadata.genre;
                if (!metadata.xbox_title_id.empty()) item.xbox_title_id=metadata.xbox_title_id;
                break;
            }
        }
        api::applyOwnedSeed(cloud_titles_);
        api::applyOwnedSeed(recent_cloud_titles_);
        api::applyOwnedSeed(new_cloud_titles_);
    }
    // Page metadata stays in memory; the artwork cache persists separately.
    // Do not renew the timestamp of account entitlement data on a metadata fetch.
    return result;
}

std::vector<api::CloudTitle> StreamController::getCloudTitles() const {
    std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
    return cloud_titles_;
}

std::vector<api::CloudTitle> StreamController::getRecentCloudTitles() const {
    std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
    if(open_history_.empty()) return recent_cloud_titles_;
    // History contributes ordering only. Preserve the live catalog's launch
    // identifier and license flags, and skip ambiguous editions.
    std::map<std::string,const api::CloudTitle*> matches;
    for(const auto& game:cloud_titles_) if(!game.xbox_title_id.empty()) {
        auto inserted=matches.emplace(game.xbox_title_id,&game);
        if(!inserted.second) inserted.first->second=nullptr;
    }
    std::vector<api::CloudTitle> recent;
    std::set<std::string> added;
    for(const auto& id:open_history_) {
        auto it=matches.find(id);
        if(it==matches.end() || !it->second || it->second->title_id.empty() ||
            !api::canAttemptCloudLaunch(it->second->access) || !added.insert(it->second->title_id).second) continue;
        recent.push_back(*it->second);
        if(recent.size()==25) break;
    }
    for(const auto& game:recent_cloud_titles_) if(added.insert(game.title_id).second) recent.push_back(game);
    return recent;
}

std::vector<api::CloudTitle> StreamController::getNewCloudTitles() const {
    std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
    return new_cloud_titles_;
}

std::string StreamController::getCloudTitleFetchError() const {
    std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
    return last_cloud_title_error_;
}

namespace {

constexpr long kMaxCloudLibraryCacheBytes = 16L * 1024L * 1024L;
constexpr long kMaxConsoleCacheBytes = 1024L * 1024L;

bool writeCacheAtomically(const std::string& path, const char* data) {
    if (!data) return false;
    const std::string temporary = path + ".tmp";
    const std::string backup = path + ".bak";

    FILE* output = std::fopen(temporary.c_str(), "wb");
    if (!output) return false;
    const size_t length = std::strlen(data);
    const bool wrote = std::fwrite(data, 1, length, output) == length;
    const bool closed = std::fclose(output) == 0;
    if (!wrote || !closed) {
        std::remove(temporary.c_str());
        return false;
    }

    bool had_existing = false;
    if (FILE* current = std::fopen(path.c_str(), "rb")) {
        had_existing = true;
        std::fclose(current);
    }
    std::remove(backup.c_str());
    if (had_existing && std::rename(path.c_str(), backup.c_str()) != 0) {
        std::remove(temporary.c_str());
        return false;
    }
    if (std::rename(temporary.c_str(), path.c_str()) != 0) {
        if (had_existing) std::rename(backup.c_str(), path.c_str());
        std::remove(temporary.c_str());
        return false;
    }
    if (had_existing) std::remove(backup.c_str());
    return true;
}

void appendCloudTitleJson(cJSON* arr, const api::CloudTitle& title) {
    if (!arr) return;
    cJSON* obj = cJSON_CreateObject();
    if (!obj) return;
    cJSON_AddStringToObject(obj, "title_id", title.title_id.c_str());
    if (!title.xbox_title_id.empty()) cJSON_AddStringToObject(obj,"xbox_title_id",title.xbox_title_id.c_str());
    cJSON_AddStringToObject(obj, "product_id", title.product_id.c_str());
    cJSON_AddStringToObject(obj, "name", title.name.c_str());
    cJSON_AddStringToObject(obj, "image_url", title.image_url.c_str());
    if (!title.hero_url.empty()) cJSON_AddStringToObject(obj, "hero_url", title.hero_url.c_str());
    cJSON_AddStringToObject(obj, "publisher", title.publisher.c_str());
    if (!title.description.empty()) cJSON_AddStringToObject(obj, "description", title.description.c_str());
    if (!title.genre.empty()) cJSON_AddStringToObject(obj, "genre", title.genre.c_str());
    cJSON_AddBoolToObject(obj, "owned", title.owned());
    cJSON_AddNumberToObject(obj, "access", static_cast<int>(title.access));
    cJSON_AddBoolToObject(obj, "is_recent", title.is_recent);
    cJSON_AddItemToArray(arr, obj);
}

std::vector<api::CloudTitle> parseCloudTitleArray(cJSON* arr) {
    std::vector<api::CloudTitle> out;
    if (!arr || !cJSON_IsArray(arr)) return out;
    const int n = cJSON_GetArraySize(arr);
    out.reserve(static_cast<size_t>(n));
    cJSON* item;
    cJSON_ArrayForEach(item, arr) {
        if (!item) continue;
        api::CloudTitle title;
        cJSON* v;
        if ((v = cJSON_GetObjectItem(item, "title_id")) && cJSON_IsString(v) && v->valuestring)
            title.title_id = v->valuestring;
        title.xbox_title_id=api::hubTitleId(item,"xbox_title_id");
        if ((v = cJSON_GetObjectItem(item, "product_id")) && cJSON_IsString(v) && v->valuestring)
            title.product_id = v->valuestring;
        if ((v = cJSON_GetObjectItem(item, "name")) && cJSON_IsString(v) && v->valuestring)
            title.name = v->valuestring;
        if ((v = cJSON_GetObjectItem(item, "image_url")) && cJSON_IsString(v) && v->valuestring)
            title.image_url = v->valuestring;
        if ((v = cJSON_GetObjectItem(item, "hero_url")) && cJSON_IsString(v) && v->valuestring)
            title.hero_url = v->valuestring;
        if ((v = cJSON_GetObjectItem(item, "publisher")) && cJSON_IsString(v) && v->valuestring)
            title.publisher = v->valuestring;
        if ((v = cJSON_GetObjectItem(item, "description")) && cJSON_IsString(v) && v->valuestring && std::strlen(v->valuestring) <= 2048)
            title.description = v->valuestring;
        if ((v = cJSON_GetObjectItem(item, "genre")) && cJSON_IsString(v) && v->valuestring && std::strlen(v->valuestring) <= 100)
            title.genre = v->valuestring;
        if ((v = cJSON_GetObjectItem(item, "is_recent")) && cJSON_IsBool(v))
            title.is_recent = cJSON_IsTrue(v);
        if (cJSON_IsTrue(cJSON_GetObjectItem(item,"owned"))) title.ownership = api::Ownership::Yes;
        if ((v = cJSON_GetObjectItem(item, "access")) && cJSON_IsNumber(v) && v->valueint >= 0 && v->valueint <= static_cast<int>(api::CloudAccess::Entitled))
            title.access = static_cast<api::CloudAccess>(v->valueint);
        if (!title.title_id.empty()) out.push_back(std::move(title));
    }
    return out;
}

} // namespace

bool StreamController::loadCloudLibraryCache(bool allow_stale) {
    const std::string expected_locale = getPreferredGameLanguage();
    const char* path = lunar::get_cloud_library_cache_path();
    FILE* f = std::fopen(path, "rb");
    if (!f) return false;
    if (std::fseek(f, 0, SEEK_END) != 0) { std::fclose(f); return false; }
    long len = std::ftell(f);
    if (len <= 0 || len > kMaxCloudLibraryCacheBytes) {
        std::fclose(f);
        return false;
    }
    std::rewind(f);
    std::string content(static_cast<size_t>(len), '\0');
    if (std::fread(content.data(), 1, static_cast<size_t>(len), f) != static_cast<size_t>(len)) {
        std::fclose(f);
        return false;
    }
    std::fclose(f);

    cJSON* root = cJSON_Parse(content.c_str());
    if (!root) return false;
    cJSON* ts = cJSON_GetObjectItem(root, "cache_time_ms");
    if (!ts || !cJSON_IsNumber(ts)) {
        cJSON_Delete(root);
        return false;
    }
    cJSON* locale = cJSON_GetObjectItem(root, "locale");
    const std::string cached_locale =
        locale && cJSON_IsString(locale) && locale->valuestring
            ? locale->valuestring
            : "en-US";
    if (cached_locale != expected_locale) {
        cJSON_Delete(root);
        return false;
    }
    const auto now_ms = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count());
    const auto cache_ms = static_cast<uint64_t>(ts->valuedouble);
    // A fresh cache can satisfy fetchCloudTitles(false). The UI may explicitly
    // restore an older cache for immediate browsing until the user refreshes it.
    constexpr uint64_t kMaxAgeMs = 7ULL * 24ULL * 60ULL * 60ULL * 1000ULL;
    const bool stale = now_ms < cache_ms || now_ms - cache_ms > kMaxAgeMs;
    if (stale && !allow_stale) {
        cJSON_Delete(root);
        return false;
    }

    const auto* schema = cJSON_GetObjectItem(root, "access_version");
    const auto* owner = cJSON_GetObjectItem(root, "account");
    const auto account = getGamertag();
    const bool access_valid = cJSON_IsNumber(schema) && schema->valueint == 4 &&
        cJSON_IsString(owner) && !account.empty() && account == owner->valuestring;
    const bool legacy_artwork = cJSON_GetObjectItem(root, "artwork_version") == nullptr || !access_valid || stale;
    if (!access_valid && !allow_stale) { cJSON_Delete(root); return false; }
    auto library = parseCloudTitleArray(cJSON_GetObjectItem(root, "library"));
    auto recent = parseCloudTitleArray(cJSON_GetObjectItem(root, "recent"));
    auto newly = parseCloudTitleArray(cJSON_GetObjectItem(root, "new_titles"));
    cJSON_Delete(root);
    if (library.empty()) return false;
    if (!access_valid) {
        for (auto& title : library) { title.access = api::CloudAccess::Unknown; title.ownership = api::Ownership::Unknown; title.is_recent = false; }
        recent.clear();
        newly.clear();
    }
    api::applyOwnedSeed(library);
    api::applyOwnedSeed(recent);
    api::applyOwnedSeed(newly);

    std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
    cloud_artwork_refresh_needed_.store(legacy_artwork);
    cloud_titles_ = std::move(library);
    recent_cloud_titles_ = std::move(recent);
    new_cloud_titles_ = std::move(newly);
    lunar::diagnosticLog("stream-controller",
                         "Cloud library cache loaded stale=%s allow_stale=%s",
                         stale ? "true" : "false",
                         allow_stale ? "true" : "false");
    return true;
}

void StreamController::saveCloudLibraryCache() const {
    std::vector<api::CloudTitle> library;
    std::vector<api::CloudTitle> recent;
    std::vector<api::CloudTitle> newly;
    std::string locale;
    {
        std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
        library = cloud_titles_;
        recent = recent_cloud_titles_;
        newly = new_cloud_titles_;
        locale = preferred_game_language_;
    }
    if (library.empty()) return;

    cJSON* root = cJSON_CreateObject();
    if (!root) return;
    const auto now_ms = static_cast<double>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count());
    cJSON_AddNumberToObject(root, "cache_time_ms", now_ms);
    cJSON_AddNumberToObject(root, "artwork_version", 1);
    cJSON_AddNumberToObject(root, "access_version", 4);
    cJSON_AddStringToObject(root, "account", getGamertag().c_str());
    cJSON_AddStringToObject(root, "locale", locale.c_str());
    cJSON* lib_arr = cJSON_CreateArray();
    cJSON* recent_arr = cJSON_CreateArray();
    cJSON* new_arr = cJSON_CreateArray();
    if (!lib_arr || !recent_arr || !new_arr) {
        cJSON_Delete(lib_arr);
        cJSON_Delete(recent_arr);
        cJSON_Delete(new_arr);
        cJSON_Delete(root);
        return;
    }
    for (const auto& t : library) appendCloudTitleJson(lib_arr, t);
    for (const auto& t : recent) appendCloudTitleJson(recent_arr, t);
    for (const auto& t : newly) appendCloudTitleJson(new_arr, t);
    cJSON_AddItemToObject(root, "library", lib_arr);
    cJSON_AddItemToObject(root, "recent", recent_arr);
    cJSON_AddItemToObject(root, "new_titles", new_arr);

    char* json = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!json) return;
    if (writeCacheAtomically(lunar::get_cloud_library_cache_path(), json)) {
        lunar::diagnosticLog("stream-controller", "Saved cloud library cache path=%s",
                             lunar::get_cloud_library_cache_path());
    }
    free(json);
}


bool StreamController::loadConsoleCache() {
    const char* path = lunar::get_xbox_console_cache_path();
    FILE* f = std::fopen(path, "rb");
    if (!f) return false;
    if (std::fseek(f, 0, SEEK_END) != 0) { std::fclose(f); return false; }
    long len = std::ftell(f);
    if (len <= 0 || len > kMaxConsoleCacheBytes) {
        std::fclose(f);
        return false;
    }
    std::rewind(f);
    std::string content(static_cast<size_t>(len), '\0');
    if (std::fread(content.data(), 1, static_cast<size_t>(len), f) != static_cast<size_t>(len)) {
        std::fclose(f);
        return false;
    }
    std::fclose(f);

    cJSON* root = cJSON_Parse(content.c_str());
    if (!root) return false;
    cJSON* arr = cJSON_GetObjectItem(root, "consoles");
    if (!arr || !cJSON_IsArray(arr)) { cJSON_Delete(root); return false; }

    std::vector<api::XboxConsole> cached;
    cJSON* item = nullptr;
    cJSON_ArrayForEach(item, arr) {
        api::XboxConsole c;
        cJSON* jid = cJSON_GetObjectItem(item, "id");
        cJSON* jname = cJSON_GetObjectItem(item, "name");
        cJSON* jtype = cJSON_GetObjectItem(item, "console_type");
        cJSON* jpower = cJSON_GetObjectItem(item, "power_state");
        if (jid && cJSON_IsString(jid)) c.id = jid->valuestring;
        if (jname && cJSON_IsString(jname)) c.name = jname->valuestring;
        if (jtype && cJSON_IsString(jtype)) c.console_type = jtype->valuestring;
        if (jpower && cJSON_IsString(jpower)) c.power_state = jpower->valuestring;
        cached.push_back(std::move(c));
    }
    cJSON_Delete(root);

    if (cached.empty()) return false;
    {
        std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
        consoles_ = std::move(cached);
    }
    lunar::diagnosticLog("stream-controller", "Loaded console cache count=%zu", consoles_.size());
    return true;
}

void StreamController::saveConsoleCache() const {
    std::vector<api::XboxConsole> copy;
    {
        std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
        copy = consoles_;
    }
    if (copy.empty()) return;

    cJSON* root = cJSON_CreateObject();
    cJSON* arr = cJSON_CreateArray();
    if (!root || !arr) {
        cJSON_Delete(root);
        cJSON_Delete(arr);
        return;
    }
    for (const auto& c : copy) {
        cJSON* entry = cJSON_CreateObject();
        if (!entry) continue;
        cJSON_AddStringToObject(entry, "id", c.id.c_str());
        cJSON_AddStringToObject(entry, "name", c.name.c_str());
        cJSON_AddStringToObject(entry, "console_type", c.console_type.c_str());
        cJSON_AddStringToObject(entry, "power_state", c.power_state.c_str());
        cJSON_AddItemToObject(arr, "", entry);
    }
    cJSON_AddItemToObject(root, "consoles", arr);

    char* json = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!json) return;
    if (writeCacheAtomically(lunar::get_xbox_console_cache_path(), json)) {
        lunar::diagnosticLog("stream-controller", "Saved console cache count=%zu",
                             copy.size());
    }
    free(json);
}

std::string StreamController::getLastStreamError() const {
    std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
    return last_stream_error_;
}

void StreamController::requestGuideButton() {
    guide_button_requested_.store(true);
}

void StreamController::requestPlatformHomeButton() {
    requestGuideButton();
}

bool StreamController::consumeGuideButtonRequest() {
    return guide_button_requested_.exchange(false);
}

bool StreamController::isStreamCancelled(uint32_t generation) const {
    return cancel_requested_.load() || stream_generation_.load() != generation;
}

void StreamController::requestStreamStop() {
    cancel_requested_ = true;
    stream_generation_.fetch_add(1);
}

void StreamController::cleanupStreamResources(bool set_disconnected) {
    {
        std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
        streaming_ = false;
        input_router_.setOwner(input::StreamInputOwner::Game);
        guide_button_requested_ = false;
        session_id_.clear();
    }

    if (stream_session_) {
        stream_session_->stop(true);
    } else {
        if (transport_) {
            transport_->disconnect();
        }
        if (media_) {
            media_->shutdown();
        }
        if (rumble_) {
            rumble_->stop();
        }
    }

    if (set_disconnected) {
        setState(StreamState::Disconnected);
    }
}

bool StreamController::startStream(const std::string& server_id,
                                   int width,
                                   int height) {
    return startStream(server_id, width, height, stream::MediaPipelineOptions{});
}

bool StreamController::startStream(const std::string& server_id,
                                   int width,
                                   int height,
                                   const stream::MediaPipelineOptions& options) {
    return startStream(server_id, width, height, options, 0);
}

bool StreamController::startStream(const std::string& server_id,
                                   int width,
                                   int height,
                                   const stream::MediaPipelineOptions& options,
                                   int bitrate_kbps) {
    StreamProfile profile = makeHomeStreamProfile(
        server_id, width, height, bitrate_kbps);
    return startStreamWithProfile(profile, options);
}

bool StreamController::startCloudStream(const std::string& title_id,
                                        int width,
                                        int height) {
    return startCloudStream(title_id, width, height, stream::MediaPipelineOptions{});
}

bool StreamController::startCloudStream(const std::string& title_id,
                                        int width,
                                        int height,
                                        const stream::MediaPipelineOptions& options) {
    return startCloudStream(title_id, width, height, options, 0);
}

bool StreamController::startCloudStream(const std::string& title_id,
                                        int width,
                                        int height,
                                        const stream::MediaPipelineOptions& options,
                                        int bitrate_kbps) {
    StreamProfile profile = makeCloudStreamProfile(
        title_id, width, height, bitrate_kbps);
    profile.locale = getPreferredGameLanguage();
    return startStreamWithProfile(profile, options);
}

std::shared_ptr<api::XboxApiClient> StreamController::makeApiClient(SessionType type) {
    if (mock_mode_.load()) {
        std::shared_ptr<api::XboxApiClient> api;
        {
            std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
            api = api_;
        }
        if (api) {
            api->setSessionKind(type == SessionType::Cloud
                ? api::GssvSessionKind::Cloud
                : api::GssvSessionKind::Home);
            if (!base_url_.empty()) {
                api->setBaseUrl(base_url_);
                api->setCatalogBaseUrl(base_url_);
            }
        }
        return api;
    }

    auto& auth_ref = auth();
    const bool use_cloud = type == SessionType::Cloud;
    auth::StreamingToken streaming = use_cloud
        ? auth_ref.getCloudStreamingToken()
        : auth_ref.getHomeStreamingToken();
    if (!streaming.valid()) {
        streaming.gs_token = auth_ref.getGssvToken();
    }
    if (streaming.gs_token.empty()) {
        return nullptr;
    }

    auto api = std::make_shared<api::XboxApiClient>(
        http(),
        auth_ref.getWebToken(),
        auth_ref.getUserHash(),
        streaming.gs_token);
    api->setSessionKind(use_cloud ? api::GssvSessionKind::Cloud
                                  : api::GssvSessionKind::Home);

    if (!base_url_.empty() && !use_cloud) {
        api->setBaseUrl(base_url_);
    } else if (!streaming.base_uri.empty()) {
        api->setBaseUrl(streaming.base_uri);
    } else if (use_cloud) {
        api->setBaseUrl(api::constants::GSSV_CLOUD_BASE);
    }
    return api;
}

bool StreamController::startStreamWithProfile(
    const StreamProfile& input_profile,
    const stream::MediaPipelineOptions& options,
    CancelCallback cancel) {
    StreamProfile profile = input_profile;
    const XboxIcePreference ice_preference = XboxIcePreferenceStore().load(
        profile.type == SessionType::Home ? profile.server_id : std::string{});
    profile.preferred_stun_url = ice_preference.preferred_stun_url;
    if (profile.type == SessionType::Home && ice_preference.hasHomeRoute()) {
        profile.preferred_remote_ice_address = ice_preference.remote_address;
        profile.preferred_remote_ice_port = ice_preference.remote_port;
    }
    stream::MediaPipelineOptions xbox_options = options;
    xbox_options.video_scheduling =
        stream::VideoSchedulingMode::RealtimeQueued;
    {
        std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
        active_profile_ = profile;
        active_media_options_ = xbox_options;
        has_active_profile_ = true;
    }
    lunar::diagnosticLog(
        "stream-controller",
        "Start stream begin type=%s target=%s width=%d height=%d backend=%s",
        profile.type == SessionType::Cloud ? "cloud" : "home",
        profile.type == SessionType::Cloud ? profile.title_id.c_str()
                                           : profile.server_id.c_str(),
        profile.width,
        profile.height,
        stream::videoBackendName(options.video_backend));
    requestStreamStop();

    std::lock_guard<std::mutex> operation_lock(stream_operation_mutex_);
    if (cancel && cancel()) return false;
    if (signing_out_.load()) {
        return false;
    }
    const uint32_t generation = stream_generation_.fetch_add(1) + 1;
    cancel_requested_ = false;
    auto stream_cancel = [this, generation, cancel]() {
        return isStreamCancelled(generation) || signing_out_.load() ||
            (cancel && cancel());
    };
    if (cancel && cancel()) {
        requestStreamStop();
        return false;
    }
    input_router_.setOwner(input::StreamInputOwner::Game);
    guide_button_requested_ = false;

    cleanupStreamResources(false);
    stream_session_.reset();
    session_client_.reset();
    channels_.reset();
    ensureStreamingComponents();

    if (isStreamCancelled(generation) || signing_out_.load()) {
        return false;
    }

    if (!mock_mode_.load()) {
        auto& auth_ref = auth();
        if (!auth_ref.refreshTokensIfNeeded(stream_cancel) ||
            !auth_ref.isAuthenticated()) {
            if (stream_cancel()) return false;
            {
                std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
                last_stream_error_ = auth_ref.getLastError().empty()
                    ? "Sign-in expired. Please sign in again."
                    : auth_ref.getLastError();
            }
            setState(StreamState::Error, getLastStreamError());
            return false;
        }
        auth_ref.saveTokens(lunar::get_token_path());

        if (profile.type == SessionType::Cloud) {
            if (!auth_ref.hasCloudAccess()) {
                {
                    std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
                    last_stream_error_ =
                        (auth_ref.getLastError().empty()
                            ? "xCloud access denied by Xbox (HTTP 403). Game Pass Ultimate required, or region/subscription unavailable."
                            : auth_ref.getLastError());
                }
                setState(StreamState::Error, getLastStreamError());
                return false;
            }
            // Must be XStreaming lpt (cloud transfer token), not xboxlive.signin access token.
            profile.msal_user_token =
                auth_ref.getXcloudTransferToken(true, stream_cancel);
            if (profile.msal_user_token.empty()) {
                if (stream_cancel()) return false;
                {
                    std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
                    last_stream_error_ = auth_ref.getLastError().empty()
                        ? "Failed to get xCloud connect token (lpt)."
                        : auth_ref.getLastError();
                }
                setState(StreamState::Error, getLastStreamError());
                return false;
            }
            const auto cloud = auth_ref.getCloudStreamingToken();
            if (profile.base_url.empty()) {
                profile.base_url = cloud.base_uri;
            }
        } else {
            const auto home = auth_ref.getHomeStreamingToken();
            if (profile.base_url.empty() && !home.base_uri.empty()) {
                profile.base_url = home.base_uri;
            }
        }
    } else if (profile.type == SessionType::Cloud) {
        // mock cloud ReadyToConnect path
        if (profile.msal_user_token.empty()) {
            profile.msal_user_token = "mock-msal-token";
        }
        if (profile.base_url.empty() && !base_url_.empty()) {
            profile.base_url = base_url_;
        }
    }

    auto api = makeApiClient(profile.type);
    if (!api) {
        {
            std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
            last_stream_error_ = profile.type == SessionType::Cloud
                ? "No xCloud session is available. Refresh cloud titles after sign-in."
                : "No console session is available. Refresh your Xbox list.";
        }
        lunar::diagnosticLog("stream-controller", "Start stream failed: %s",
                             getLastStreamError().c_str());
        setState(StreamState::Error, getLastStreamError());
        return false;
    }
    if (!profile.base_url.empty()) {
        api->setBaseUrl(profile.base_url);
    }

    {
        std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
        api_ = api;
        active_session_type_ = profile.type;
        session_id_.clear();
    }

    setState(StreamState::Connecting, "");

    transport_ = std::make_unique<WebRtcTransport>(
        std::make_unique<webrtc::PeerManager>());
    channels_ = std::make_unique<XboxChannelManager>(*transport_);
    session_client_ = std::make_unique<XboxSessionClient>(api);
    stream_session_ = std::make_unique<XboxStreamSession>(
        *session_client_,
        *transport_,
        *channels_,
        *media_,
        *gamepad_,
        *xinput_,
        *rumble_,
        input_router_,
        perf_);

    XboxStreamSession::RuntimeCallbacks callbacks;
    callbacks.external_cancel = stream_cancel;
    callbacks.consume_guide_button = [this]() {
        return consumeGuideButtonRequest();
    };
    callbacks.on_status = [this, generation](const std::string& info) {
        if (!isStreamCancelled(generation) && !streaming_.load()) {
            setState(StreamState::Connecting, info);
        }
    };
    callbacks.on_session_id = [this](const std::string& session_id) {
        std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
        session_id_ = session_id;
    };
    callbacks.on_streaming = [this, width = profile.width, height = profile.height]() {
        stream_width_ = width;
        stream_height_ = height;
        streaming_ = true;
        setState(StreamState::Streaming, "");
    };
    callbacks.on_cancelled = [this](const std::string& reason) {
        {
            std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
            streaming_ = false;
            session_id_.clear();
            last_stream_error_ = reason;
        }
        lunar::diagnosticLog("stream-controller", "Stream cancelled: %s", reason.c_str());
        setState(StreamState::Disconnected, reason);
    };
    callbacks.on_error = [this](const std::string& reason) {
        {
            std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
            streaming_ = false;
            session_id_.clear();
            last_stream_error_ = reason;
        }
        lunar::diagnosticLog("stream-controller", "Stream error: %s", reason.c_str());
        setState(StreamState::Error, reason);
    };
    callbacks.refresh_tokens = [this](
                                   bool force,
                                   XboxStreamSession::RuntimeCallbacks::CancelCallback cancel) {
        if (mock_mode_.load()) {
            return true;
        }
        auto& auth_ref = auth();
        const bool refreshed = force
            ? auth_ref.refreshStreamingTokens(true, cancel)
            : auth_ref.refreshTokensIfNeeded(cancel);
        if (!refreshed || (cancel && cancel())) {
            return false;
        }
        auth_ref.saveTokens(lunar::get_token_path());
        if (session_client_) {
            const SessionType type = active_session_type_;
            const auto streaming = type == SessionType::Cloud
                ? auth_ref.getCloudStreamingToken()
                : auth_ref.getHomeStreamingToken();
            const std::string gs = streaming.valid() ? streaming.gs_token
                                                     : auth_ref.getGssvToken();
            session_client_->updateTokens(auth_ref.getWebToken(), gs);
        }
        return true;
    };

    return stream_session_->start(profile, xbox_options, std::move(callbacks));
}

void StreamController::stopStream() {
    stopStream(true);
}

void StreamController::requestStop() {
    requestStreamStop();
}

void StreamController::stopStream(bool set_disconnected) {
    const auto stop_started_at = std::chrono::steady_clock::now();
    lunar::persistentEventLog("stream-controller",
                              "stop stream begin set_disconnected=%s",
                              set_disconnected ? "true" : "false");
    requestStreamStop();
    const auto lock_started_at = std::chrono::steady_clock::now();
    lunar::persistentEventLog("stream-controller",
                              "stop phase=operation-lock begin");
    std::lock_guard<std::mutex> operation_lock(stream_operation_mutex_);
    const auto lock_wait = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - lock_started_at);
    lunar::persistentEventLog(
        "stream-controller",
        "stop phase=operation-lock done wait_ms=%lld slow=%s",
        static_cast<long long>(lock_wait.count()),
        lock_wait >= std::chrono::seconds(3) ? "true" : "false");
    cleanupStreamResources(set_disconnected);
    const auto total = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - stop_started_at);
    lunar::persistentEventLog(
        "stream-controller", "stop stream complete total_ms=%lld slow=%s",
        static_cast<long long>(total.count()),
        total >= std::chrono::seconds(3) ? "true" : "false");
}

bool StreamController::resumeAfterForeground(
    app::IStreamRuntime::CancelCallback cancel) {
    if (cancel && cancel()) return false;
    {
        std::lock_guard<std::mutex> operation_lock(stream_operation_mutex_);
        if (cancel && cancel()) return false;
        if (state_.load() == StreamState::Streaming && transport_ &&
            transport_->isConnected()) {
            if (media_) {
                media_->requestVideoRecovery("foreground resume", true);
            }
            lunar::diagnosticLog("stream-controller",
                                 "foreground resume kept healthy session");
            return true;
        }
    }

    StreamProfile profile;
    stream::MediaPipelineOptions options;
    {
        std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
        if (!has_active_profile_) {
            lunar::diagnosticLog("stream-controller",
                                 "foreground resume has no saved profile");
            return false;
        }
        profile = active_profile_;
        options = active_media_options_;
    }
    if (cancel && cancel()) return false;
    lunar::diagnosticLog("stream-controller",
                         "foreground resume rebuilding Xbox session");
    return startStreamWithProfile(profile, options, std::move(cancel));
}

void StreamController::update() {
    if (state_.load() != StreamState::Streaming) {
        return;
    }
    if (rumble_) {
        rumble_->update();
    }
}

void StreamController::presentVideoFrame() {
    if (media_) {
        media_->presentVideoFrame();
    }
}

void StreamController::setVideoPresentationSuspended(bool suspended) {
    if (media_) {
        media_->setVideoPresentationSuspended(suspended);
    }
}

bool StreamController::bypassAuthForMock(const std::string& base_url) {
    base_url_ = base_url;
    mock_mode_ = true;

    // Create a dummy API client with fake tokens (mock server doesn't validate)
    auto api = std::make_shared<api::XboxApiClient>(
        http(), "mock_web_token", "mock_user_hash", "mock_gssv_token");
    api->setBaseUrl(base_url_);
    api->setCatalogBaseUrl(base_url_);

    // Store it so fetchConsoles / startStream will use it
    {
        std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
        api_ = std::move(api);
    }

    // Populate a mock console so the UI has something to connect to
    {
        std::lock_guard<std::mutex> lock(stream_lifecycle_mutex_);
        api::XboxConsole mock_console;
        mock_console.id = "MOCKXBOX001";
        mock_console.name = "Mock-Xbox-Series-X";
        mock_console.console_type = "XboxSeriesX";
        mock_console.power_state = "On";
        consoles_ = {mock_console};
    }

    setState(StreamState::Disconnected, "Mock mode ready");
    return true;
}

} // namespace lunar::app
