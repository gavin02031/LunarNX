#pragma once
#include "cloud_library_model.h"
#include <algorithm>
#include <random>

namespace lunar::ui {
enum class HomeChannel { Home, Owned, Recent, Favorites, Later, New, Shuffle, Related };
inline constexpr size_t homeSlots = 9;
inline constexpr size_t homeGameSlots = 8; // last visual slot is My games & apps
inline constexpr int homeWide=152, homeSmall=110, homeGap=14;
// Integer Yoga slots. Borealis enables Yoga web defaults (flex-shrink: 1) and
// View::setWidth also pins minWidth. The previous float width
// (1144+gap)/slots-gap overflowed the 1144px row by ~4e-5 px, Yoga could not
// shrink the tiles, and each slot exploded to 1032px — only the first cover
// stayed on screen.
inline constexpr int homeSlotWidth = 114;
static_assert(homeWide+(homeSlots-1)*(homeSmall+homeGap)==1280-2*68);
static_assert(homeSlotWidth*int(homeSlots)+homeGap*int(homeSlots-1)<=1280-2*68);

// Nine stationary focus targets span the row. Only paint coordinates move.
inline constexpr float homePitch=float(homeSlotWidth+homeGap);
struct HomePose {float offset, side;};
constexpr HomePose homePose(size_t slot,size_t selected) {
    const float left=slot*(homeSmall+homeGap)+(slot>selected?homeWide-homeSmall:0);
    return {left-slot*homePitch,slot==selected?float(homeWide):float(homeSmall)};
}

inline HomeChannel stepChannel(HomeChannel current, int direction) {
    constexpr int count = static_cast<int>(HomeChannel::Related);
    if (current == HomeChannel::Related) return HomeChannel::Home;
    return static_cast<HomeChannel>((static_cast<int>(current)+count+direction)%count);
}

inline const char* channelKey(HomeChannel channel) {
    switch(channel) {
        case HomeChannel::Owned: return cloudLibraryFilterKey(CloudLibraryFilter::All);
        case HomeChannel::Recent: return cloudLibraryFilterKey(CloudLibraryFilter::Recent);
        case HomeChannel::Favorites: return cloudLibraryFilterKey(CloudLibraryFilter::Favorites);
        case HomeChannel::Later: return cloudLibraryFilterKey(CloudLibraryFilter::PlayLater);
        case HomeChannel::New: return cloudLibraryFilterKey(CloudLibraryFilter::New);
        case HomeChannel::Shuffle: return "lunarnx/dashboard/shuffle";
        case HomeChannel::Related: return "lunarnx/dashboard/related";
        default: return "lunarnx/dashboard/home";
    }
}

inline bool quickLaunchable(const api::CloudTitle& game) {
    return !game.title_id.empty() && api::canAttemptCloudLaunch(game.access);
}

// Build the order once per collection change. Paging reuses this snapshot.
// Discovery never promotes a catalog entry to an entitlement.
inline std::vector<api::CloudTitle> homeCollection(HomeChannel channel,
        const std::vector<api::CloudTitle>& all, const std::vector<api::CloudTitle>& recent,
        const std::vector<api::CloudTitle>& additions, const std::set<std::string>& favorites,
        const std::set<std::string>& later, const api::CloudTitle& source, unsigned seed,
        const std::set<std::string>& marks = {}) {
    using F=CloudLibraryFilter;
    std::vector<api::CloudTitle> games;
    if(channel==HomeChannel::Related || channel==HomeChannel::Shuffle) {
        const bool related=channel==HomeChannel::Related;
        const auto exclude=cloudFavoriteKey(source);
        std::set<std::string> seen;
        auto score=[&](const api::CloudTitle& g) {
            return (!source.genre.empty() && g.genre==source.genre ? 2 : 0)
                 + (!source.publisher.empty() && g.publisher==source.publisher ? 1 : 0);
        };
        for(const auto& g:all) {
            if(!quickLaunchable(g)) continue;
            if(related ? !score(g) : g.access==api::CloudAccess::Unknown) continue;
            auto key=cloudFavoriteKey(g);
            if(key.empty() || (related && (key==exclude || (!source.title_id.empty() && g.title_id==source.title_id))) ||
               !seen.insert(key).second) continue;
            games.push_back(g);
        }
        std::mt19937 rng(seed);
        std::shuffle(games.begin(),games.end(),rng);
        if(related) std::stable_sort(games.begin(),games.end(),[&](const auto& a,const auto& b){
            return score(a)>score(b);
        });
        return games;
    }
    auto filter=channel==HomeChannel::Favorites?F::Favorites:channel==HomeChannel::Later?F::PlayLater:
        channel==HomeChannel::New?F::New:channel==HomeChannel::Owned?F::All:F::Recent;
    auto model=buildCloudLibraryViewModel(all,recent,additions,"",filter,
        CloudLibrarySort::RecentFirst,all.size(),favorites,later,marks);
    std::set<std::string> seen;
    for(auto& game:model.items) {
        auto key=cloudFavoriteKey(game);
        if(!key.empty() && seen.insert(key).second) games.push_back(std::move(game));
    }
    return games;
}
// A shared Xbox title ID can map to several editions. Never pick an
// arbitrary edition or match an achievement on a partial game name.
inline const api::CloudTitle* achievementGame(const std::vector<api::CloudTitle>& games,
                                             const std::string& id,const std::string& name) {
    const api::CloudTitle* match=nullptr;
    for(const auto& game:games) {
        if(!id.empty()?game.xbox_title_id!=id:name.empty() || game.name!=name) continue;
        if(match && cloudFavoriteKey(*match)!=cloudFavoriteKey(game)) return nullptr;
        match=&game;
    }
    return match;
}
inline size_t homePageCount(size_t size) {return (size+homeGameSlots-1)/homeGameSlots;}
inline size_t stepHomePage(size_t page,size_t size,int direction) {
    const size_t pages=homePageCount(size);
    if(!pages) return 0;
    return (page+(direction<0?pages-1:1))%pages;
}
}
