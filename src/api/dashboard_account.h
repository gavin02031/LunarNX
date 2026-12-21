#pragma once

#include <cJSON.h>
#include <memory>
#include <string>
#include <vector>

namespace lunar::api {
enum class AccountPage { Profile, Friends, Achievements };

struct DashboardAccountRow { std::string name, detail; };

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
        if (page == AccountPage::Friends) {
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
        out.rows.push_back({name, detail});
    }
    return out;
}
} // namespace lunar::api
