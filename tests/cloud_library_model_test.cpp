#include "../src/ui/home_channels.h"

#include <cassert>
#include <iostream>

using lunar::api::CloudTitle;
using lunar::ui::CloudLibraryFilter;
using lunar::ui::CloudLibrarySort;
using lunar::ui::buildCloudLibraryViewModel;

namespace {

CloudTitle title(const char* id, const char* name, const char* publisher) {
    CloudTitle value;
    value.title_id = id;
    value.product_id = id;
    value.name = name;
    value.publisher = publisher;
    value.access = lunar::api::CloudAccess::Direct;
    return value;
}

} // namespace

static void homeTests() {
    using namespace lunar::ui;
    using lunar::api::CloudAccess;
    for(size_t selected=0;selected<homeSlots;++selected) {
        float edge=0;
        for(size_t i=0;i<homeSlots;++i) {
            const auto pose=homePose(i,selected);
            const auto left=i*homePitch+pose.offset;
            assert(left==edge);
            assert(pose.side==(i==selected?homeWide:homeSmall));
            edge=left+pose.side+homeGap;
        }
        assert(edge-homeGap==1144);
    }
    assert(stepChannel(HomeChannel::Home,-1)==HomeChannel::Shuffle);
    assert(stepChannel(HomeChannel::Shuffle,1)==HomeChannel::Home);
    assert(stepChannel(HomeChannel::Related,1)==HomeChannel::Home);
    assert(homeGameSlots==8 && homeSlots==9 && homeSlotWidth==114);
    assert(homeSlotWidth*int(homeSlots)+homeGap*int(homeSlots-1)<=1144);
    assert(homePageCount(0)==0 && homePageCount(8)==1 && homePageCount(9)==2);
    assert(stepHomePage(0,0,-1)==0 && stepHomePage(0,17,-1)==2 && stepHomePage(2,17,1)==0);
    auto base=title("1","One","Studio"), both=title("2","Two","Studio");
    auto genre=title("3","Three","Other"), publisher=title("4","Four","Studio");
    auto blocked=title("5","Five","Studio"), missing=title("","No ID","Studio");
    auto uncertain=title("6","Six","Other");
    base.genre=both.genre=genre.genre=blocked.genre="Racing";
    blocked.access=CloudAccess::Unavailable;
    uncertain.access=CloudAccess::Unknown;
    std::vector<CloudTitle> all{publisher,genre,both,base,blocked,missing,both,uncertain};
    all[0].xbox_title_id="99";
    assert(achievementGame(all,"99","")==&all[0]);
    assert(!achievementGame(all,"98","Four"));
    assert(achievementGame(all,"","Four")==&all[0]);
    all[1].xbox_title_id="99";
    assert(!achievementGame(all,"99","Four"));
    auto related=homeCollection(HomeChannel::Related,all,{},{},{},{},base,7);
    assert(related.size()==3 && related[0].name=="Two" && related[1].name=="Three" && related[2].name=="Four");
    auto mixed=homeCollection(HomeChannel::Shuffle,all,{},{},{},{},{},3);
    assert(mixed.size()==4);
    for(const auto& g:mixed) assert(quickLaunchable(g) && g.access!=CloudAccess::Unknown);
    auto later=homeCollection(HomeChannel::Later,all,{},{},{},{"p:5"},{},0);
    assert(later.size()==1 && !quickLaunchable(later[0]));
    assert(homeCollection(HomeChannel::Favorites,all,{},{},{"p:2"},{},{},0).size()==1);
    assert(homeCollection(HomeChannel::Recent,all,{genre},{},{},{},{},0).size()==1);
    assert(homeCollection(HomeChannel::New,all,{},{base},{},{},{},0).size()==1);
}
int main() {
    homeTests();
    const std::vector<CloudTitle> library {
        title("3", "Halo Infinite", "Xbox Game Studios"),
        title("1", "Forza Horizon 5", "Xbox Game Studios"),
        title("2", "Minecraft Dungeons", "Mojang"),
    };
    std::vector<CloudTitle> recent {library[1]};
    std::vector<CloudTitle> newly_added {library[2]};

    auto all = buildCloudLibraryViewModel(
        library, recent, newly_added, "", CloudLibraryFilter::All,
        CloudLibrarySort::Title, 2);
    assert(all.total_matches == 3);
    assert(all.items.size() == 2);
    assert(all.items[0].name == "Forza Horizon 5");
    assert(all.items[0].is_recent);

    auto search = buildCloudLibraryViewModel(
        library, recent, newly_added, "xbox", CloudLibraryFilter::All,
        CloudLibrarySort::Title, 20);
    assert(search.total_matches == 2);

    auto recent_only = buildCloudLibraryViewModel(
        library, recent, newly_added, "", CloudLibraryFilter::Recent,
        CloudLibrarySort::RecentFirst, 20);
    assert(recent_only.items.size() == 1);
    assert(recent_only.items[0].title_id == "1");

    auto new_only = buildCloudLibraryViewModel(
        library, recent, newly_added, "", CloudLibraryFilter::New,
        CloudLibrarySort::Publisher, 20);
    assert(new_only.items.size() == 1);
    assert(new_only.items[0].title_id == "2");

    auto favorites = buildCloudLibraryViewModel(
        library, recent, newly_added, "", CloudLibraryFilter::Favorites,
        CloudLibrarySort::Title, 20, {lunar::ui::cloudFavoriteKey(library[2])});
    assert(favorites.total_matches == 1 && favorites.items[0].title_id == "2");
    auto empty_favorites = buildCloudLibraryViewModel(
        library, recent, newly_added, "", CloudLibraryFilter::Favorites,
        CloudLibrarySort::Title, 20);
    assert(empty_favorites.items.empty());
    auto recent_order = buildCloudLibraryViewModel(
        library, {library[2], library[0]}, {}, "", CloudLibraryFilter::All,
        CloudLibrarySort::RecentFirst, 20);
    assert(recent_order.items.size() == library.size());
    assert(recent_order.items[0].title_id == "2");
    assert(recent_order.items[1].title_id == "3");

    auto later = buildCloudLibraryViewModel(
        library, recent, newly_added, "", CloudLibraryFilter::PlayLater,
        CloudLibrarySort::Title, 20, {}, {lunar::ui::cloudFavoriteKey(library[0])});
    assert(later.total_matches == 1 && later.items[0].title_id == "3");
    auto catalog = buildCloudLibraryViewModel(
        library, recent, newly_added, "", CloudLibraryFilter::Catalog,
        CloudLibrarySort::Title, 20);
    assert(catalog.total_matches == library.size());
    auto genres = library;
    genres[0].genre = "Shooter";
    assert(buildCloudLibraryViewModel(genres, {}, {}, "shooter", CloudLibraryFilter::Catalog,
        CloudLibrarySort::Title, 20).total_matches == 1);
    std::vector<CloudTitle> session;
    lunar::ui::promoteRecentTitle(session, library[2]);
    lunar::ui::promoteRecentTitle(session, library[0]);
    lunar::ui::promoteRecentTitle(session, library[2]);
    assert(session.size() == 2 && session.front().title_id == "2");
    const auto merged = lunar::ui::mergeRecentTitles(session, library);
    assert(merged.size() == 3 && merged.front().title_id == "2");
    assert(!lunar::ui::officialStoreUrl("9NBLGGH4R315").empty());
    assert(lunar::ui::officialStoreUrl("https://evil.example").empty());
    assert(lunar::ui::officialStoreUrl("9NBL/GH4R315").empty());
    auto filter = CloudLibraryFilter::All;
    for (int i = 0; i < 6; ++i) filter = lunar::ui::nextCloudLibraryFilter(filter);
    assert(filter == CloudLibraryFilter::All);

    assert(std::string(lunar::ui::cloudLibraryFilterKey(CloudLibraryFilter::All)) == "lunarnx/dashboard/owned_games");
    auto access_library = library;
    access_library[1].access = lunar::api::CloudAccess::Subscription;
    access_library[2].access = lunar::api::CloudAccess::Unavailable;
    assert(buildCloudLibraryViewModel(access_library, {}, {}, "", CloudLibraryFilter::All,
        CloudLibrarySort::Title, 20).total_matches == 1);
    assert(buildCloudLibraryViewModel(access_library, {}, {}, "", CloudLibraryFilter::Catalog,
        CloudLibrarySort::Title, 20).total_matches == 3);
    assert(buildCloudLibraryViewModel(access_library, {}, {}, "", CloudLibraryFilter::Playable,
        CloudLibrarySort::Title, 20).total_matches == 2);
    // Local membership neither grants access nor duplicates direct licenses.
    const std::set<std::string> marks{lunar::ui::cloudFavoriteKey(access_library[0]),
                                      lunar::ui::cloudFavoriteKey(access_library[2])};
    assert(lunar::ui::stepChannel(lunar::ui::HomeChannel::Home,1)==lunar::ui::HomeChannel::Owned);
    auto ownedShelf=lunar::ui::homeCollection(lunar::ui::HomeChannel::Owned,access_library,{},{},{},{},{},0,marks);
    assert(ownedShelf.size()==2);
    for (const auto& entry:ownedShelf)
        if (!entry.owned()) assert(!lunar::ui::quickLaunchable(entry));
    auto marked = buildCloudLibraryViewModel(access_library, {}, {}, "", CloudLibraryFilter::All,
        CloudLibrarySort::Title, 20, {}, {}, marks);
    assert(marked.total_matches==2 && marked.items.size()==2);
    assert(!access_library[2].owned() && !lunar::api::canAttemptCloudLaunch(access_library[2].access));
    assert(buildCloudLibraryViewModel(access_library, {}, {}, "", CloudLibraryFilter::Playable,
        CloudLibrarySort::Title, 20, {}, {}, marks).total_matches==2);
    assert(buildCloudLibraryViewModel(access_library, {}, {}, "", CloudLibraryFilter::Catalog,
        CloudLibrarySort::Title, 1, {}, {}, marks,true).total_matches==2);
    assert(buildCloudLibraryViewModel(access_library, {}, {}, "", CloudLibraryFilter::All,
        CloudLibrarySort::Title, 20, {}, {}, {}).total_matches==1);
    assert(buildCloudLibraryViewModel(access_library, {}, {}, "", CloudLibraryFilter::Favorites,
        CloudLibrarySort::Title, 20, {}, {}, marks,true).total_matches==0);
    access_library[1].title_id = "FORZAHORIZON5";
    access_library[1].name = "FORZAHORIZON5";
    assert(buildCloudLibraryViewModel(access_library, {}, {}, "Forza Horizon 5", CloudLibraryFilter::Catalog,
        CloudLibrarySort::Title, 20).total_matches == 1);
    auto check = [](const char* json, lunar::api::CloudAccess expected) {
        auto* details = cJSON_Parse(json);
        assert(lunar::api::classifyCloudAccess(details) == expected);
        cJSON_Delete(details);
    };
    using Access = lunar::api::CloudAccess;
    check(R"({"hasEntitlement":true,"userSubscriptions":[],"userPrograms":[],"isFreeInStore":false})", Access::Entitled);
    check(R"({"hasEntitlement":true,"userSubscriptions":["XGPULTIMATE"],"userPrograms":["GPULTIMATE"],"isFreeInStore":false})", Access::Subscription);
    check(R"({"hasEntitlement":true,"userSubscriptions":[],"userPrograms":["F2P"],"isFreeInStore":true})", Access::Free);
    check(R"({"hasEntitlement":false})", Access::Unavailable);
    check(R"({"hasEntitlement":true})", Access::Entitled);
    check(R"({})", Access::Unknown);
    check(R"({"isOwned":true})", Access::Direct);
    check(R"({"HasEntitlement":true,"UserPrograms":["byog"]})", Access::Direct);
    check(R"({"hasEntitlement":true,"isOwned":false,"userPrograms":["BYOG"]})", Access::Entitled);
    check(R"({"hasEntitlement":true,"userPrograms":["BYOG","GPULTIMATE"]})", Access::Direct);
    check(R"({"hasEntitlement":true,"isOwned":true,"userSubscriptions":["XGP"]})", Access::Direct);
    check(R"({"hasEntitlement":false,"isOwned":true})", Access::Unavailable);
    check(R"({"hasEntitlement":true,"userPrograms":["BYOG","GPULTIMATE"],"userSubscriptions":["XGP"]})", Access::Direct);
    check(R"({"hasEntitlement":true,"programs":["BYOG"],"userSubscriptions":["XGP"]})", Access::Subscription);
    auto* blocked=cJSON_Parse(R"({"isOwned":true,"details":{"hasEntitlement":false}})");
    auto* info=cJSON_GetObjectItem(blocked,"details");
    auto game=access_library[0];
    game.ownership=lunar::api::cloudOwnership(info,blocked);
    game.access=lunar::api::classifyCloudAccess(info,blocked);
    cJSON_Delete(blocked);
    assert(game.owned() && !lunar::api::canAttemptCloudLaunch(game.access));
    assert(buildCloudLibraryViewModel({game},{},{},"",CloudLibraryFilter::All,CloudLibrarySort::Title,20).total_matches==1);
    assert(buildCloudLibraryViewModel({game},{},{},"",CloudLibraryFilter::Playable,CloudLibrarySort::Title,20).total_matches==0);
    auto* split=cJSON_Parse(R"({"hasEntitlement":true,"details":{"userPrograms":["BYOG"]}})");
    assert(lunar::api::classifyCloudAccess(cJSON_GetObjectItem(split,"details"),split)==Access::Direct);
    cJSON_Delete(split);

    std::cout << "cloud library model tests passed\n";
    return 0;
}
