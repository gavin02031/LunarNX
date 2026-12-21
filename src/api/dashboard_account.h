#pragma once

#include <cJSON.h>
#include <algorithm>
#include <memory>
#include <string>
#include <vector>
#include <utility>

namespace lunar::api {
enum class AccountPage { Profile, Friends, Achievements, FriendProfiles };

struct DashboardAccountRow {
    std::string name, detail;
    bool favorite = false, online = false;
    std::string image, score;
};

struct DashboardAccount {
    bool available = false;
    std::string picture;
    std::string xuid;
    std::string gamertag, gamerscore, account_tier;
    std::vector<DashboardAccountRow> rows;
    int http_status = 0;
};

inline std::string dashboardImageUrl(std::string url) {
    if (url.rfind("http://", 0) == 0) url.replace(0, 7, "https://");
    if (url.rfind("https://", 0) != 0 || url.size() > 4096 ||
        url.find_first_of("\r\n\t ") != std::string::npos) return {};
    const auto end = url.find_first_of("/?#", 8);
    const auto host = url.substr(8, end == std::string::npos ? end : end - 8);
    auto domain = [&host](const std::string& suffix) {
        return host == suffix || (host.size() > suffix.size() &&
            host.compare(host.size() - suffix.size(), suffix.size(), suffix) == 0 &&
            host[host.size() - suffix.size() - 1] == '.');
    };
    if (host.find_first_of("@:\\") != std::string::npos ||
        !(domain("xboxlive.com") || domain("s-microsoft.com") || domain("xbox.com"))) return {};
    return url;
}

inline DashboardAccount parseDashboardAccount(AccountPage page, const std::string& body) {
    std::unique_ptr<cJSON, decltype(&cJSON_Delete)> root(cJSON_Parse(body.c_str()), cJSON_Delete);
    auto field = [](const cJSON* item, const char* name) -> std::string {
        const auto* value = cJSON_GetObjectItemCaseSensitive(item, name);
        return cJSON_IsString(value) ? value->valuestring : "";
    };
    DashboardAccount out;
    const char* key = page == AccountPage::Profile || page == AccountPage::FriendProfiles ? "profileUsers" :
        page == AccountPage::Friends ? "people" : "achievements";
    const auto* list = cJSON_GetObjectItemCaseSensitive(root.get(), key);
    if (!cJSON_IsArray(list)) return out;
    out.available = true;
    if (page == AccountPage::Profile) {
        const auto* profile = cJSON_GetArrayItem(list, 0);
        out.xuid = field(profile, "id");
        const auto* settings = cJSON_GetObjectItemCaseSensitive(profile, "settings");
        const cJSON* setting;
        cJSON_ArrayForEach(setting, settings) {
            const auto id = field(setting, "id");
            const auto value = field(setting, "value");
            if (id == "GameDisplayPicRaw") out.picture = value;
            else if (id == "Gamertag") out.gamertag = value;
            else if (id == "Gamerscore") out.gamerscore = value;
            else if (id == "AccountTier") out.account_tier = value;
        }
        return out;
    }
    const cJSON* entry;
    cJSON_ArrayForEach(entry, list) {
        if (page == AccountPage::FriendProfiles) {
            DashboardAccountRow row;
            const cJSON* setting;
            cJSON_ArrayForEach(setting, cJSON_GetObjectItemCaseSensitive(entry, "settings")) {
                const auto id = field(setting, "id");
                const auto value = field(setting, "value");
                if (id == "Gamertag") row.name = value;
                else if (id == "GameDisplayPicRaw") row.image = value;
                else if (id == "Gamerscore") row.score = value;
            }
            if (!row.name.empty()) out.rows.push_back(std::move(row));
            continue;
        }
        auto name = field(entry, page == AccountPage::Friends ? "gamertag" : "name");
        if (name.empty()) continue;
        auto detail = page == AccountPage::Friends ? field(entry, "presenceState") :
            field(cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(entry, "titleAssociations"), 0), "name");
        bool favorite = false, online = false;
        std::string image, score;
        if (page == AccountPage::Friends) {
            favorite = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(entry, "isFavorite"));
            online = detail == "Online" || detail == "Away";
            const auto presence = field(entry, "presenceText");
            if (!presence.empty()) detail = presence;
            image = field(entry, "displayPicRaw");
            score = field(entry, "gamerScore");
        } else {
            const cJSON* asset;
            cJSON_ArrayForEach(asset, cJSON_GetObjectItemCaseSensitive(entry, "mediaAssets")) {
                if (field(asset, "type") == "Icon") {
                    image = field(asset, "url");
                    break;
                }
            }
            const cJSON* reward;
            cJSON_ArrayForEach(reward, cJSON_GetObjectItemCaseSensitive(entry, "rewards")) {
                if (field(reward, "type") != "Gamerscore") continue;
                score = field(reward, "value");
                if (!score.empty()) detail += (detail.empty() ? "" : "  ·  ") + score + " G";
                break;
            }
        }
        out.rows.push_back({name, detail, favorite, online, image, score});
    }
    if (page == AccountPage::Friends) {
        std::stable_sort(out.rows.begin(), out.rows.end(), [](const auto& a, const auto& b) {
            if (a.favorite != b.favorite) return a.favorite > b.favorite;
            return a.online > b.online;
        });
    }
    if (out.rows.size() > 100) out.rows.resize(100);
    return out;
}
} // namespace lunar::api
