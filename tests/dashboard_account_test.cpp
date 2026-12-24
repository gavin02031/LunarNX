#include "../src/api/dashboard_account.h"
#include <cassert>

int main() {
    using namespace lunar::api;
    assert(dashboardMessagePayload("bad", "hello").empty());
    assert(dashboardMessagePayload("123", "  ").empty());
    assert(dashboardMessagePayload("123", std::string(257, 'x')).empty());
    auto payload = dashboardMessagePayload("123", "Hi \"friend\"");
    auto* encoded = cJSON_Parse(payload.c_str());
    assert(encoded);
    auto* part = cJSON_GetArrayItem(cJSON_GetObjectItem(encoded, "parts"), 0);
    assert(std::string(cJSON_GetObjectItem(part, "text")->valuestring) == "Hi \"friend\"");
    cJSON_Delete(encoded);
    auto profile = parseDashboardAccount(AccountPage::Profile,
        R"({"profileUsers":[{"id":"123","settings":[{"id":"GameDisplayPicRaw","value":"https://example.org/pic"}]}]})");
    assert(profile.available && profile.xuid == "123" && profile.picture == "https://example.org/pic");
    auto full = parseDashboardAccount(AccountPage::Profile,
        R"({"profileUsers":[{"id":"123","settings":[{"id":"Gamertag","value":"Nova"},{"id":"Gamerscore","value":"3240"},{"id":"AccountTier","value":"Gold"}]}]})");
    assert(full.gamertag == "Nova" && full.gamerscore == "3240" && full.account_tier == "Gold");
    auto rich = parseDashboardAccount(AccountPage::ProfileDetails,
        R"({"profileUsers":[{"id":"123","settings":[{"id":"Bio","value":"Hello"},{"id":"Location","value":"Earth"},{"id":"RealName","value":"Nova"}]}]})");
    assert(rich.available && rich.bio == "Hello" && rich.location == "Earth" && rich.real_name == "Nova");
    auto achievement_detail = parseDashboardAccount(AccountPage::Achievements,
        R"({"achievements":[{"name":"Orbit","description":"First flight","progression":{"timeUnlocked":"2026-12-20T12:00:00Z"}}]})");
    assert(achievement_detail.rows.size() == 1 && achievement_detail.rows[0].description == "First flight" &&
           achievement_detail.rows[0].timestamp == "2026-12-20T12:00:00Z");
    auto basic = parseDashboardAccount(AccountPage::FriendProfiles,
        R"({"profileUsers":[{"settings":[{"id":"Gamertag","value":"Nova"},{"id":"Gamerscore","value":"3240"},{"id":"GameDisplayPicRaw","value":"https://images-eds-ssl.xboxlive.com/pic"}]}]})");
    assert(basic.available && basic.rows.size() == 1 && basic.rows[0].name == "Nova" &&
           basic.rows[0].score == "3240" && basic.rows[0].detail.empty());
    assert(dashboardImageUrl("http://images-eds.xboxlive.com/a") == "https://images-eds-ssl.xboxlive.com/a");
    assert(dashboardImageUrl("https://xboxlive.com.evil.test/a").empty());
    assert(dashboardImageUrl("//images-eds.xboxlive.com/a") == "https://images-eds-ssl.xboxlive.com/a");
    assert(dashboardImageUrl("https://dlassets.xboxlive.com/x") == "https://dlassets-ssl.xboxlive.com/x");
    assert(dashboardImageUrl("https://avatar.xboxlive.com/avatar/x") == "https://avatar-ssl.xboxlive.com/avatar/x");
    assert(dashboardThumbnailUrl("https://images-eds.xboxlive.com/a?foo=1").find("&w=208") != std::string::npos);
    assert(dashboardImageUrl("https://evil.test@xboxlive.com/a").empty());
    assert(dashboardSupportedImage("\xff\xd8\xff"));
    assert(dashboardSupportedImage("\x89PNG\r\n\x1a\n"));
    assert(!dashboardSupportedImage("RIFF1234WEBP"));
    auto artwork = parseDashboardAccount(AccountPage::Achievements,
        R"({"achievements":[{"name":"Launch","mediaAssets":[{"type":"Icon","url":"https://images-eds.xboxlive.com/a"}],"rewards":[{"type":"Gamerscore","value":"10"}]}]})");
    assert(artwork.rows.size() == 1 && artwork.rows[0].score == "10" && !artwork.rows[0].image.empty());
    auto alternate = parseDashboardAccount(AccountPage::Achievements,
        R"({"achievements":[{"name":"Alternate","mediaAssets":[{"type":"Image","uri":"https://images-eds.xboxlive.com/large"},{"type":"Icon","url":"https://images-eds.xboxlive.com/small"}],"rewards":[{"type":"Gamerscore","value":15}]},{"name":"Legacy","image":{"uri":"//images-eds.xboxlive.com/legacy"}}]})");
    assert(alternate.rows.size() == 2 && alternate.rows[0].image == "https://images-eds-ssl.xboxlive.com/small");
    assert(alternate.rows[0].image_fallback == "https://images-eds-ssl.xboxlive.com/large" && alternate.rows[0].score == "15");
    assert(alternate.rows[1].image == "https://images-eds-ssl.xboxlive.com/legacy");
    auto mixed = parseDashboardAccount(AccountPage::Friends,
        R"({"people":[{"gamertag":"Nova","displayPicRaw":"https://invalid.example/pic","displayPic":{"url":"//images-eds.xboxlive.com/nova"},"gamerPicUrl":"https://images-eds.xboxlive.com/alt"}]})");
    assert(mixed.rows.size() == 1 && mixed.rows[0].image == "https://images-eds-ssl.xboxlive.com/nova");
    assert(mixed.rows[0].image_fallback == "https://images-eds-ssl.xboxlive.com/alt");
    assert(dashboardThumbnailUrl("https://images-eds.xboxlive.com/a?w=999&h=999&format=webp&foo=1") ==
        "https://images-eds-ssl.xboxlive.com/a?foo=1&w=208&h=208&format=png");
    assert(dashboardThumbnailUrl("https://images-eds.xboxlive.com/a", true) ==
        "https://images-eds-ssl.xboxlive.com/a?w=208&h=208&format=jpg");
    assert(dashboardThumbnailUrl("https://images-eds-ssl.xboxlive.com/a?w=256&h=256&format=png") ==
        "https://images-eds-ssl.xboxlive.com/a?w=208&h=208&format=png");
    auto friends = parseDashboardAccount(AccountPage::Friends,
        R"({"people":[{"gamertag":"Atlas","presenceState":"Online"},{"gamertag":null}]})");
    assert(friends.rows.size() == 1 && friends.rows[0].name == "Atlas" && friends.rows[0].detail == "Online");
    auto sorted = parseDashboardAccount(AccountPage::Friends,
        R"({"people":[{"gamertag":"Offline","presenceState":"Offline"},{"gamertag":"Online","presenceState":"Online"},{"gamertag":"Favorite","isFavorite":true,"presenceState":"Offline"}]})");
    assert(sorted.rows.size() == 3 && sorted.rows[0].name == "Online" && sorted.rows[1].name == "Favorite");
    auto inbox = parseDashboardAccount(AccountPage::Inbox,
        R"({"primary":{"conversations":[{"participants":["123","456"],"isRead":false,"lastMessage":{"sender":"456","timestamp":"2026-01-01","contentPayload":{"content":{"parts":[{"contentType":"text","text":"Hi"}]}}}},{"participants":["123","456","789"]}]}})", "123");
    assert(inbox.available && inbox.rows.size() == 1 && inbox.rows[0].xuid == "456" && inbox.rows[0].unread && inbox.rows[0].detail == "Hi");
    auto chat = parseDashboardAccount(AccountPage::Conversation,
        R"({"messages":[{"sender":"123","timestamp":"2026-01-02","contentPayload":{"content":{"parts":[{"contentType":"text","text":"Reply"}]}}},{"sender":"456","isDeleted":true,"contentPayload":{"content":{"parts":[{"contentType":"text","text":"Deleted"}]}}}]})", "123");
    assert(chat.available && chat.rows.size() == 1 && chat.rows[0].mine && chat.rows[0].detail == "Reply");
    assert(!parseDashboardAccount(AccountPage::Inbox, R"({"primary":{"conversations":[]}})").available);
    auto achievements = parseDashboardAccount(AccountPage::Achievements,
        R"({"achievements":[{"name":"First flight","titleAssociations":[{"name":"Orbit"}]}]})");
    assert(achievements.rows.size() == 1 && achievements.rows[0].name == "First flight" && achievements.rows[0].detail == "Orbit");
    assert(parseDashboardAccount(AccountPage::Friends, R"({"people":[]})").available);
    assert(!parseDashboardAccount(AccountPage::Friends, R"({"error":"Forbidden"})").available);
    assert(!parseDashboardAccount(AccountPage::Profile, "bad JSON").available);
}
