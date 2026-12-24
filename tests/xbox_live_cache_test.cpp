#include "../src/api/xbox_live_cache.h"

#include <cassert>
#include <string>
#include <unistd.h>

int main() {
    using namespace lunar::api;
    char dir[] = "/tmp/xphere-xbox-cache-XXXXXX";
    assert(mkdtemp(dir));
    XboxLiveCache cache(dir);
    assert(!XboxLiveCache::validResource("../profile"));
    assert(!cache.writeJson("profile", "not-json"));
    const std::string profile =
        R"({"profileUsers":[{"id":"123","settings":[{"id":"Gamertag","value":"Nova"},{"id":"Gamerscore","value":"8860"},{"id":"GameDisplayPicRaw","value":"https://images-eds.xboxlive.com/pic"}]}]})";
    assert(cache.writeJson("profile", profile));
    assert(cache.readJson("profile") == profile);
    auto parsed = parseDashboardAccount(AccountPage::Profile, cache.readJson("profile"));
    assert(parsed.available && parsed.gamertag == "Nova" && parsed.gamerscore == "8860");
    assert(parsed.picture == "https://images-eds-ssl.xboxlive.com/pic");

    const std::string friends =
        R"({"people":[{"gamertag":"Flapjack 69","displayPicRaw":"http://images-eds.xboxlive.com/friend","gamerScore":"9300","presenceState":"Online"}]})";
    assert(cache.writeJson("friends", friends));
    auto social = parseDashboardAccount(AccountPage::Friends, cache.readJson("friends"));
    assert(social.available && social.rows.size() == 1);
    assert(social.rows[0].image == "https://images-eds-ssl.xboxlive.com/friend");

    const std::string png("\x89PNG\r\n\x1a\nxxxx", 12);
    assert(cache.writeImage(png));
    assert(cache.readImage() == png);
    assert(!cache.writeImage("RIFFWEBP"));
    assert(cache.readImage() == png);

    // A rejected write must keep the previous valid snapshot.
    assert(!cache.writeJson("profile", ""));
    assert(cache.readJson("profile") == profile);

    cache.clear();
    assert(cache.readJson("profile").empty());
    assert(cache.readImage().empty());
    assert(rmdir(dir) == 0);
}
