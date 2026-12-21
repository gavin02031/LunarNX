#include "../src/api/dashboard_account.h"
#include <cassert>

int main() {
    using namespace lunar::api;
    auto profile = parseDashboardAccount(AccountPage::Profile,
        R"({"profileUsers":[{"id":"123","settings":[{"id":"GameDisplayPicRaw","value":"https://example.org/pic"}]}]})");
    assert(profile.available && profile.xuid == "123" && profile.picture == "https://example.org/pic");
    auto friends = parseDashboardAccount(AccountPage::Friends,
        R"({"people":[{"gamertag":"Atlas","presenceState":"Online"},{"gamertag":null}]})");
    assert(friends.rows.size() == 1 && friends.rows[0].name == "Atlas" && friends.rows[0].detail == "Online");
    auto sorted = parseDashboardAccount(AccountPage::Friends,
        R"({"people":[{"gamertag":"Offline","presenceState":"Offline"},{"gamertag":"Online","presenceState":"Online"},{"gamertag":"Favorite","isFavorite":true,"presenceState":"Offline"}]})");
    assert(sorted.rows.size() == 3 && sorted.rows[0].name == "Favorite" && sorted.rows[1].name == "Online");
    auto achievements = parseDashboardAccount(AccountPage::Achievements,
        R"({"achievements":[{"name":"First flight","titleAssociations":[{"name":"Orbit"}]}]})");
    assert(achievements.rows.size() == 1 && achievements.rows[0].name == "First flight" && achievements.rows[0].detail == "Orbit");
    assert(parseDashboardAccount(AccountPage::Friends, R"({"people":[]})").available);
    assert(!parseDashboardAccount(AccountPage::Friends, R"({"error":"Forbidden"})").available);
    assert(!parseDashboardAccount(AccountPage::Profile, "bad JSON").available);
}
