#pragma once

#include <cJSON.h>
#include <algorithm>
#include <cctype>
#include <memory>
#include <string>
#include <vector>
#include <utility>

namespace lunar::api {
enum class AccountPage { Profile, Friends, Achievements, FriendProfiles, Inbox, Conversation, ProfileDetails };

struct DashboardAccountRow {
    std::string name, detail;
    bool favorite = false, online = false;
    std::string image, score;
    std::string xuid, timestamp;
    bool unread = false, mine = false;
    std::string description;
};

struct DashboardAccount {
    bool available = false;
    std::string picture;
    std::string xuid;
    std::string gamertag, gamerscore, account_tier;
    std::string real_name, bio, location;
    std::vector<DashboardAccountRow> rows;
    int http_status = 0;
};

inline std::string dashboardImageUrl(std::string url) {
    if (url.rfind("//", 0) == 0) url = "https:" + url;
    if (url.rfind("http://", 0) == 0) url.replace(0, 7, "https://");
    if (url.rfind("https://", 0) != 0 || url.size() > 4096 ||
        url.find_first_of("\r\n\t ") != std::string::npos) return {};
    const auto end = url.find_first_of("/?#", 8);
    auto host = url.substr(8, end == std::string::npos ? end : end - 8);
    std::transform(host.begin(), host.end(), host.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    auto domain = [&host](const std::string& suffix) {
        return host == suffix || (host.size() > suffix.size() &&
            host.compare(host.size() - suffix.size(), suffix.size(), suffix) == 0 &&
            host[host.size() - suffix.size() - 1] == '.');
    };
    if (host.find_first_of("@:\\") != std::string::npos ||
        !(domain("xboxlive.com") || domain("s-microsoft.com") || domain("xbox.com") || domain("xboxservices.com") || host == "store-images.microsoft.com")) return {};
    return url;
}

inline bool dashboardSupportedImage(const std::string& bytes) {
    return (bytes.size() >= 3 && bytes.compare(0, 3, "\xff\xd8\xff", 3) == 0) ||
           (bytes.size() >= 8 && bytes.compare(0, 8, "\x89PNG\r\n\x1a\n", 8) == 0);
}

inline std::string dashboardThumbnailUrl(const std::string& raw) {
    const auto url = dashboardImageUrl(raw);
    if (url.empty()) return {};
    if (url.find("images-eds") == std::string::npos && url.find("images.xboxlive.com") == std::string::npos)
        return url;
    return url + (url.find('?') == std::string::npos ? "?" : "&") + "w=256&h=256&format=png";
}

inline bool dashboardXuid(const std::string& value) {
    return !value.empty() && value.size() <= 20 && value.find_first_not_of("0123456789") == std::string::npos;
}

// Text-only composition. Reject rather than truncate UTF-8 sequences.
inline std::string dashboardMessagePayload(const std::string& recipient, const std::string& text) {
    if (!dashboardXuid(recipient) || text.empty() || text.size() > 256 ||
        text.find_first_not_of(" \t\r\n") == std::string::npos ||
        text.find('\0') != std::string::npos) return {};
    std::unique_ptr<cJSON, decltype(&cJSON_Delete)> root(cJSON_CreateObject(), cJSON_Delete);
    if (!root) return {};
    auto* parts = cJSON_AddArrayToObject(root.get(), "parts");
    if (!parts) return {};
    auto* part = cJSON_CreateObject();
    if (!part || !cJSON_AddItemToArray(parts, part)) { cJSON_Delete(part); return {}; }
    if (!cJSON_AddStringToObject(part, "contentType", "text") ||
        !cJSON_AddNumberToObject(part, "version", 0) ||
        !cJSON_AddStringToObject(part, "text", text.c_str())) return {};
    char* encoded = cJSON_PrintUnformatted(root.get());
    if (!encoded) return {};
    std::string result(encoded);
    cJSON_free(encoded);
    return result;
}

// Service schema reference: denpingus/NXCloud, source/xbox.cpp (GPL-3.0).
// Independently implemented against the existing LunarNX cJSON model.
inline DashboardAccount parseDashboardAccount(AccountPage page, const std::string& body, const std::string& own_xuid = {}) {
    std::unique_ptr<cJSON, decltype(&cJSON_Delete)> root(cJSON_Parse(body.c_str()), cJSON_Delete);
    auto field = [](const cJSON* item, const char* name) -> std::string {
        const auto* value = cJSON_GetObjectItemCaseSensitive(item, name);
        return cJSON_IsString(value) ? value->valuestring : "";
    };
    DashboardAccount out;
    auto messageText = [&field](const cJSON* message) {
        const auto* payload = cJSON_GetObjectItemCaseSensitive(message, "contentPayload");
        const auto* content = cJSON_GetObjectItemCaseSensitive(payload, "content");
        const auto* parts = cJSON_GetObjectItemCaseSensitive(content, "parts");
        std::string text;
        const cJSON* part;
        cJSON_ArrayForEach(part, parts) {
            if (field(part, "contentType") == "text") text += field(part, "text");
            if (text.size() > 4096) break;
        }
        return text;
    };
    if (page == AccountPage::Inbox || page == AccountPage::Conversation) {
        if (!dashboardXuid(own_xuid)) return out;
        const auto* source = page == AccountPage::Inbox
            ? cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(root.get(), "primary"), "conversations")
            : cJSON_GetObjectItemCaseSensitive(root.get(), "messages");
        if (!cJSON_IsArray(source)) return out;
        out.available = true;
        const cJSON* entry;
        cJSON_ArrayForEach(entry, source) {
            DashboardAccountRow row;
            if (page == AccountPage::Inbox) {
                const auto* participants = cJSON_GetObjectItemCaseSensitive(entry, "participants");
                if (!cJSON_IsArray(participants) || cJSON_GetArraySize(participants) != 2) continue;
                bool has_self = false;
                const cJSON* participant;
                cJSON_ArrayForEach(participant, participants) {
                    if (!cJSON_IsString(participant)) continue;
                    const std::string id = participant->valuestring;
                    if (id == own_xuid) has_self = true;
                    else if (dashboardXuid(id)) row.xuid = id;
                }
                if (!has_self || !dashboardXuid(row.xuid)) continue;
                row.name = row.xuid;
                const auto* last = cJSON_GetObjectItemCaseSensitive(entry, "lastMessage");
                row.detail = messageText(last);
                row.timestamp = field(last, "timestamp");
                if (row.timestamp.empty()) row.timestamp = field(entry, "timestamp");
                row.mine = field(last, "sender") == own_xuid;
                row.unread = cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(entry, "isRead"));
            } else {
                if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(entry, "isDeleted"))) continue;
                row.xuid = field(entry, "sender");
                row.mine = row.xuid == own_xuid;
                row.detail = messageText(entry);
                row.timestamp = field(entry, "timestamp");
                if (row.detail.empty()) continue;
            }
            out.rows.push_back(std::move(row));
            if (out.rows.size() >= 100) break;
        }
        std::stable_sort(out.rows.begin(), out.rows.end(), [page](const auto& a, const auto& b) {
            return page == AccountPage::Inbox ? a.timestamp > b.timestamp : a.timestamp < b.timestamp;
        });
        return out;
    }
    const bool own_profile = page == AccountPage::Profile || page == AccountPage::ProfileDetails;
    const char* key = own_profile || page == AccountPage::FriendProfiles ? "profileUsers" :
        page == AccountPage::Friends ? "people" : "achievements";
    const auto* list = cJSON_GetObjectItemCaseSensitive(root.get(), key);
    if (!cJSON_IsArray(list)) return out;
    out.available = true;
    if (own_profile) {
        const auto* profile = cJSON_GetArrayItem(list, 0);
        out.xuid = field(profile, "id");
        const auto* settings = cJSON_GetObjectItemCaseSensitive(profile, "settings");
        const cJSON* setting;
        cJSON_ArrayForEach(setting, settings) {
            const auto id = field(setting, "id");
            const auto value = field(setting, "value");
            if (id == "GameDisplayPicRaw" || (id == "GameDisplayPic" && out.picture.empty())) out.picture = value;
            else if (id == "Gamertag") out.gamertag = value;
            else if (id == "Gamerscore") out.gamerscore = value;
            else if (id == "AccountTier") out.account_tier = value;
            else if (id == "RealName") out.real_name = value;
            else if (id == "Bio") out.bio = value;
            else if (id == "Location") out.location = value;
        }
        return out;
    }
    const cJSON* entry;
    cJSON_ArrayForEach(entry, list) {
        if (page == AccountPage::FriendProfiles) {
            DashboardAccountRow row;
            row.xuid = field(entry, "id");
            const cJSON* setting;
            cJSON_ArrayForEach(setting, cJSON_GetObjectItemCaseSensitive(entry, "settings")) {
                const auto id = field(setting, "id");
                const auto value = field(setting, "value");
                if (id == "Gamertag") row.name = value;
                else if (id == "GameDisplayPicRaw" || (id == "GameDisplayPic" && row.image.empty())) row.image = value;
                else if (id == "Gamerscore") row.score = value;
            }
            if (!row.name.empty()) out.rows.push_back(std::move(row));
            continue;
        }
        auto name = field(entry, page == AccountPage::Friends ? "gamertag" : "name");
        if (page == AccountPage::Friends) {
            auto modern = field(entry, "modernGamertag");
            if (!modern.empty()) name = modern;
            if (name.empty()) name = field(entry, "displayName");
        }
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
            if (image.empty()) image = field(entry, "displayPic");
            if (image.empty()) image = field(entry, "gamerpic");
            score = field(entry, "gamerScore");
            const auto* numeric_score = cJSON_GetObjectItemCaseSensitive(entry, "gamerScore");
            if (score.empty() && cJSON_IsNumber(numeric_score) && numeric_score->valuedouble >= 0 &&
                numeric_score->valuedouble <= 1000000000) score = std::to_string(numeric_score->valueint);
            if (detail.empty()) detail = field(entry, "presenceState");
        } else {
            const cJSON* asset;
            cJSON_ArrayForEach(asset, cJSON_GetObjectItemCaseSensitive(entry, "mediaAssets")) {
                const auto kind = field(asset, "type");
                auto candidate = field(asset, "url");
                if (candidate.empty()) candidate = field(asset, "uri");
                if (dashboardImageUrl(candidate).empty()) continue;
                if (kind == "Icon" || kind == "icon") { image = candidate; break; }
                if (image.empty() && (kind == "Image" || kind == "Art")) image = candidate;
            }
            if (image.empty()) image = field(entry, "imageUrl");
            const cJSON* reward;
            cJSON_ArrayForEach(reward, cJSON_GetObjectItemCaseSensitive(entry, "rewards")) {
                if (field(reward, "type") != "Gamerscore") continue;
                score = field(reward, "value");
                if (!score.empty()) detail += (detail.empty() ? "" : "  ·  ") + score + " G";
                break;
            }
        }
        DashboardAccountRow row{name, detail, favorite, online, image, score, field(entry, "xuid")};
        if (page == AccountPage::Achievements) {
            row.description = field(entry, "description");
            row.timestamp = field(cJSON_GetObjectItemCaseSensitive(entry, "progression"), "timeUnlocked");
        }
        out.rows.push_back(std::move(row));
    }
    if (page == AccountPage::Friends) {
        std::stable_sort(out.rows.begin(), out.rows.end(), [](const auto& a, const auto& b) {
            if (a.online != b.online) return a.online > b.online;
            if (a.favorite != b.favorite) return a.favorite > b.favorite;
            return a.name < b.name;
        });
    }
    if (out.rows.size() > 100) out.rows.resize(100);
    return out;
}
} // namespace lunar::api
