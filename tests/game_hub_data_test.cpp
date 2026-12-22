#include "../src/api/game_hub_data.h"
#include <cassert>
using namespace lunar::api;
int main() {
    auto* lightweight=cJSON_Parse(R"({"ProductDescription":"A long description"})");
    assert(hubDescription(lightweight)=="A long description");
    cJSON_Delete(lightweight);
    auto store=parseHubStore(R"({"Products":[{"ProductId":"OTHER","LocalizedProperties":[{"ShortDescription":"Wrong"}]},{"ProductId":"123456789ABC","LocalizedProperties":[{"ShortDescription":" ","ProductDescription":"Survive together."}],"Properties":{"XboxTitleId":4294967295}}]})","123456789ABC");
    assert(store.description=="Survive together." && store.title_id=="4294967295");
    assert(parseHubStore("{}","123456789ABC").description.empty());
    GameHubStats stats;
    parseHubTitle(R"({"titles":[{"titleId":"42","name":"Other","achievement":{"currentGamerscore":999}},{"titleId":123,"name":"Game","achievement":{"currentGamerscore":320,"totalGamerscore":1000,"currentAchievements":16,"totalAchievements":55}}]})","123","Game",stats);
    assert(stats.title_id=="123" && stats.earned==320 && stats.possible==1000 && stats.unlocked==16 && stats.total==55);
    GameHubStats ambiguous;
    parseHubTitle(R"({"titles":[{"titleId":"1","name":"Game"},{"titleId":"2","name":"Game"}]})","","Game",ambiguous);
    assert(ambiguous.title_id.empty());
    GameHubStats missing;
    parseHubTitle(R"({"titles":[{"titleId":"123","achievement":{"currentAchievements":5,"totalAchievements":0}}]})","123","",missing);
    assert(missing.unlocked==5 && missing.total==-1 && missing.earned==-1);
    assert(parseHubMinutes(R"({"statlistscollection":[{"xuid":"1","stats":[{"name":"MinutesPlayed","value":"4532"}]}]})","1")==4532);
    assert(parseHubMinutes(R"({"statlistscollection":[{"xuid":"2","stats":[{"name":"MinutesPlayed","value":"4532"}]}]})","1")==-1);
    assert(parseHubMinutes(R"({"statlistscollection":[{"stats":[{"name":"MinutesPlayed","value":0}]}]})","1")==0);
    assert(parseHubMinutes(R"({"statlistscollection":[{"stats":[{"name":"MinutesPlayed"}]}]})","1")==-1);
}
