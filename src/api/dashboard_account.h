#pragma once

#include <cJSON.h>
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace lunar::api {
enum class AccountPage { Profile, Friends, Achievements };

struct DashboardAccountRow { std::string name, detail; bool favorite = false; bool online = false; };

struct DashboardAccount {
    bool available = false;
    std::string picture;
    std::string xuid;
    std::vector<DashboardAccountRow> rows;
    int http_status = 0;
};

inline DashboardAccount parseDashboardAccount(AccountPage page, const std::string& body) {
    std::unique_ptr<cJSON, decltype(&cJSON_Delete)> root(cJSON_Parse(body.c_str()), cJSON_Delete);
    auto field = [](const cJSON* item, const char* name) -> std::string {
        const auto* value = cJSON_GetObjectItemCaseSensitive(item, name);
        return cJSON_IsString(value) ? value->valuestring : "";
    };
    DashboardAccount out;
    const char* key = page == AccountPage::Profile ? "profileUsers" :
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
            if (field(setting, "id") == "GameDisplayPicRaw")
                out.picture = field(setting, "value");
        }
        return out;
    }
    const cJSON* entry;
    cJSON_ArrayForEach(entry, list) {
        auto name = field(entry, page == AccountPage::Friends ? "gamertag" : "name");
        if (name.empty()) continue;
        auto detail = page == AccountPage::Friends ? field(entry, "presenceState") :
            field(cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(entry, "titleAssociations"), 0), "name");
        bool favorite = false, online = false;
        if (page == AccountPage::Friends) {
            favorite = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(entry, "isFavorite"));
            online = detail == "Online" || detail == "Away";
            const auto presence = field(entry, "presenceText");
            if (!presence.empty()) detail = presence;
        } else {
            const cJSON* reward;
            cJSON_ArrayForEach(reward, cJSON_GetObjectItemCaseSensitive(entry, "rewards")) {
                if (field(reward, "type") != "Gamerscore") continue;
                auto score = field(reward, "value");
                if (!score.empty()) detail += (detail.empty() ? "" : "  ·  ") + score + " G";
                break;
            }
        }
        out.rows.push_back({name, detail, favorite, online});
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
