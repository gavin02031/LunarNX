#include "../src/api/game_extras.h"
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
    GameAwards awards;
    GameHubStats total;
    assert(awards.read(R"({"achievements":[
      {"id":"1","name":"First","progressState":"Achieved","titleAssociations":[{"id":123}],
       "rewards":[{"type":"Gamerscore","value":"25"}],"mediaAssets":[{"type":"Icon","url":"https://images-eds.xboxlive.com/a"}]},
      {"id":"2","name":"Spoiler","isSecret":true,"progressState":"NotStarted","titleAssociations":[{"id":"123"}],
       "rewards":[{"type":"Gamerscore","value":10}],"lockedDescription":"Spoiler"}],
      "pagingInfo":{"continuationToken":"a+b/c=","totalRecords":3}})","123"));
    assert(pageQuery(awards.next)=="&continuationToken=a%2Bb%2Fc%3D");
    awards.finish(total);
    assert(total.earned==-1 && !awards.complete);
    assert(awards.rows[1].name.empty() && awards.rows[1].description.empty());
    assert(!awards.rows[0].image.empty());
    assert(awards.read(R"({"achievements":[{"id":"3","name":"Next","progressState":"Achieved",
      "titleAssociations":[{"id":123}],"rewards":[{"type":"Gamerscore","value":"15"}],
      "progression":{"timeUnlocked":"2026-12-20"}}],"pagingInfo":{"totalRecords":3}})","123"));
    awards.finish(total);
    assert(awards.complete && total.earned==40 && total.possible==50 && total.total==3 && total.unlocked==2);
    assert(awards.rows.front().name=="Next");
    GameAwards mixed;
    assert(mixed.read(R"({"achievements":[{"id":"1","titleAssociations":[{"id":456}],"progressState":"Achieved"}]})","123"));
    assert(!mixed.complete && mixed.rows.empty());
    Inventory inv;
    assert(inv.read(R"({"items":[
      {"itemType":"GameV2","trial":false,"state":"Enabled","productId":"abc123456789"},
      {"itemType":"GameV2","trial":false,"state":"Enabled","titleId":4123456789,"endDate":"9999-12-31"},
      {"itemType":"GameV2","trial":true,"state":"Enabled","productId":"111111111111"},
      {"itemType":"Subscription","trial":false,"state":"Enabled","productId":"222222222222"},
      {"itemType":"GameContent","trial":false,"state":"Enabled","productId":"333333333333"},
      {"itemType":"Game","trial":false,"state":"Expired","productId":"444444444444"},
      {"itemType":"Game","trial":false,"state":"Enabled","productId":"555555555555","endDate":"2027-01-01"},
      {"itemType":"Game","trial":false,"state":"Enabled","url":"https://inventory.xboxlive.com/users/me/inventory/666666666666?test=1"}
    ]})"));
    assert(inv.products.size()==2 && inv.products.count("ABC123456789") && inv.products.count("666666666666"));
    assert(inv.titles.size()==1 && inv.titles.count("4123456789"));
    assert(!inv.read("{}"));
    auto ids=addonIds(R"(<h2>Add-ons for this game</h2><a href="/en-US/games/store/a/ABC123456789"></a>
        <a href="https://www.xbox.com/en-US/games/store/b/ABC123456789"></a>
        <a href="https://evil.test/en-US/games/store/c/555555555555"></a>
        <a href="/en-US/games/store/base/111111111111"></a>
        <h2>People also like</h2><a href="/en-US/games/store/d/444444444444"></a>)","111111111111");
    assert(ids.size()==1 && ids[0]=="ABC123456789");
    auto products=addonProducts(R"({"Products":[{"ProductId":"ABC123456789","LocalizedProperties":[{"ProductTitle":"Chapter","Images":[{"Uri":"//store-images.s-microsoft.com/image/test"}]}]},{"ProductId":"111111111111","LocalizedProperties":[{"ProductTitle":"Other"}]}]})",ids);
    assert(products.size()==1 && products.front().name=="Chapter" && !products.front().image.empty());
}
