#include "../src/api/openxbl.h"
#include <cassert>
#include <unistd.h>

using namespace lunar::api;
static void openXblTests() {
    char dir[]="/tmp/xphere-cache-XXXXXX";
    assert(mkdtemp(dir));
    using State=OpenXbl::State;
    const std::string key(36,'a');
    auto cancel=[] {return false;};
    int calls=0;
    auto response=[](std::string body,int code=200) {
        HttpResponse result;result.status_code=code;result.body=std::move(body);return result;
    };
    auto fetch=[&](const std::string& path,const std::string& secret) {
        assert(secret==key);
        ++calls;
        if(path=="/v2/account") return response(R"({"code":200,"content":{"profileUsers":[{"id":"123","settings":[{"id":"Gamertag","value":"Test"}]}]}})");
        if(path=="/v2/friends") return response(R"({"content":{"people":[{"gamertag":"Friend","xuid":"456"}]}})");
        if(path=="/v2/titles") return response(R"({"content":{"xuid":"123","titles":[
            {"type":"Game","titleId":1,"titleHistory":{"lastTimePlayed":"2026-12-20"}},
            {"type":"Game","titleId":2,"titleHistory":{"lastTimePlayed":"2026-12-21"}},
            {"type":"Game","titleId":3,"titleHistory":{"visible":false,"lastTimePlayed":"2026-12-22"}},
            {"type":"App","titleId":4,"titleHistory":{"lastTimePlayed":"2026-12-23"}}]}})");
        if(path=="/v2/achievements/title/42") return response(R"({"content":{"achievements":[
            {"id":"1","progressState":"Achieved","titleAssociations":[{"id":42}],"rewards":[{"type":"Gamerscore","value":"25"}]}],
            "pagingInfo":{"totalRecords":2,"continuationToken":"abc+/="}}})");
        if(path=="/v2/achievements/title/42?continuationToken=abc%2B%2F%3D") return response(R"({"content":{"achievements":[
            {"id":"2","progressState":"NotStarted","titleAssociations":[{"id":42}],"rewards":[{"type":"Gamerscore","value":50}]}]}})");
        assert(false); return HttpResponse{};
    };
    assert(!OpenXbl::validKey(key+"\r\n"));
    assert(OpenXbl::unwrap(R"({"code":403,"content":{"people":[]}})").empty());
    OpenXbl x(dir);
    assert(x.state()==State::Off);
    assert(x.get("user","account",fetch,cancel).empty() && calls==0);
    auto unavailable=[] {return std::string{};};
    auto denied=[&](auto,auto){return response("{}",401);};
    auto offline=[](auto,auto){HttpResponse r;r.network_error=true;return r;};
    assert(x.link("user",unavailable,key,denied,cancel)==State::Rejected);
    assert(x.link("user",unavailable,key,offline,cancel)==State::Transport);
    assert(x.link("user",unavailable,key,[&](auto,auto){return response("{}");},cancel)==State::InvalidProfile);
    assert(x.link("user",unavailable,key,fetch,cancel)==State::XboxProfile);
    assert(calls==1 && x.state()==State::Off);
    calls=0;
    assert(x.link("user",[&]{assert(calls==1);return "789";},key,fetch,cancel)==State::WrongAccount);
    assert(!lunar::app::existsFile(std::string(dir)+"/link"));
    assert(x.link("user",[]{return "123";},key,fetch,cancel)==State::Linked);
    assert(x.get("other","account",fetch,cancel).empty());
    assert(x.get("user","../link",fetch,cancel).empty());
    assert(x.get("user","awards-../link",fetch,cancel).empty());
    assert(x.get("user","recent",fetch,[]{return true;}).empty());
    auto profile=x.get("user","account",fetch,cancel);
    assert(parseDashboardAccount(AccountPage::Profile,profile).gamertag=="Test" && calls==2);
    auto friends=x.get("user","friends",fetch,cancel);
    assert(parseDashboardAccount(AccountPage::Friends,friends).rows.size()==1);
    assert(calls==3 && friends.find(key)==std::string::npos);
    auto titles=OpenXbl::recentTitles(x.get("user","titles",fetch,cancel));
    assert(titles.size()==2 && titles[0]=="2" && titles[1]=="1");
    auto awards=x.get("user","awards-42",fetch,cancel);
    GameAwards result;
    assert(result.read(awards,"42") && result.complete && result.earned==25 && result.possible==75 && calls==6);
    x.saveMinutes("user","123","42",R"({"statlistscollection":[{"xuid":"123","stats":[{"name":"MinutesPlayed","value":43}]}]})");
    OpenXbl restart(dir);
    assert(parseHubMinutes(restart.get("user","time-42",fetch,cancel),"123")==43);
    assert(restart.get("user","awards-42",fetch,cancel)==awards && calls==6);
    auto interrupted=[&](auto path,auto secret) {
        if(path.find('?')==std::string::npos) return fetch(path,secret);
        return response("{}",200);
    };
    assert(restart.get("user","awards-42",interrupted,cancel,true)==awards);
    assert(restart.get("user","friends",fetch,cancel)==friends && calls==7);
    auto broken=[&](auto,auto){return response("invalid",500);};
    assert(restart.get("user","friends",broken,cancel,true)==friends && restart.state()==State::Offline);
    OpenXbl retry(dir);
    auto limited=[&](auto,auto){auto r=response("",429);r.headers["retry-after"]="300";return r;};
    assert(retry.get("user","friends",limited,cancel,true)==friends && retry.state()==State::Limited);
    assert(retry.get("user","account",fetch,cancel,true)==profile && calls==7);
    auto unrelated=std::string(dir)+"/123-notes";
    std::ofstream(unrelated)<<"keep";
    assert(retry.disconnect() && retry.state()==State::Off);
    assert(std::remove(unrelated.c_str())==0);
    assert(rmdir(dir)==0);
}
int main() {
    openXblTests();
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
    GameHubStats fallback;
    fallback.unlocked=1; fallback.total=55; fallback.earned=-1; fallback.possible=-1;
    applyHubAwardScores(fallback, 10, 1000, 1, 55, true);
    assert(fallback.earned==10 && fallback.possible==1000 && fallback.unlocked==1 && fallback.total==55);
    GameHubStats kept;
    kept.earned=320; kept.possible=1000;
    applyHubAwardScores(kept, 10, 1000, 1, 55, true);
    assert(kept.earned==320 && kept.possible==1000);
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
    assert(total.earned==25 && total.possible==35 && !awards.complete);
    assert(awards.rows[1].name.empty() && awards.rows[1].description.empty());
    assert(!awards.rows[0].image.empty());
    assert(awards.read(R"({"achievements":[{"id":"3","name":"Next","progressState":"Achieved",
      "titleAssociations":[{"id":123}],"rewards":[{"type":"Gamerscore","value":"15"}],
      "progression":{"timeUnlocked":"2026-12-20"}}],"pagingInfo":{"totalRecords":3}})","123"));
    awards.finish(total);
    assert(awards.complete && total.earned==40 && total.possible==50 && total.total==3 && total.unlocked==2);
    GameAwards partial;
    GameHubStats omitted;
    omitted.earned=-1; omitted.possible=-1; omitted.unlocked=1; omitted.total=55;
    assert(partial.read(R"({"achievements":[{"id":"1","name":"First","progressState":"Achieved","titleAssociations":[{"id":123}],
      "rewards":[{"type":"Gamerscore","value":"10"}]}],"pagingInfo":{"continuationToken":"next","totalRecords":55}})","123"));
    partial.finish(omitted);
    assert(!partial.complete && omitted.earned==10 && omitted.possible==10 && omitted.unlocked==1 && omitted.total==55);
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
