#pragma once

#include "../api/xbox_api_client.h"

#include <cstddef>
#include <string>
#include <set>
#include <vector>

namespace lunar::ui {

enum class CloudLibraryFilter {
    All,
    Recent,
    New,
    Favorites,
    PlayLater,
    Catalog,
    Playable, // Home only: no ownership claim
};

enum class CloudLibrarySort {
    Title,
    Publisher,
    RecentFirst,
};

struct CloudLibraryViewModel {
    std::vector<api::CloudTitle> items;
    size_t total_matches = 0;
};

CloudLibraryViewModel buildCloudLibraryViewModel(
    const std::vector<api::CloudTitle>& library,
    const std::vector<api::CloudTitle>& recent,
    const std::vector<api::CloudTitle>& newly_added,
    const std::string& query,
    CloudLibraryFilter filter,
    CloudLibrarySort sort,
    size_t visible_limit, const std::set<std::string>& favorites = {},
    const std::set<std::string>& play_later = {},
    const std::set<std::string>& marked_owned = {}, bool marked_only = false);

std::string officialStoreUrl(const std::string& product_id);
void promoteRecentTitle(std::vector<api::CloudTitle>& recent, const api::CloudTitle& title);
std::vector<api::CloudTitle> mergeRecentTitles(const std::vector<api::CloudTitle>& local, const std::vector<api::CloudTitle>& service);
std::string cloudFavoriteKey(const api::CloudTitle& title);

const char* cloudLibraryFilterKey(CloudLibraryFilter filter);
const char* cloudLibrarySortKey(CloudLibrarySort sort);
CloudLibraryFilter nextCloudLibraryFilter(CloudLibraryFilter filter);
CloudLibrarySort nextCloudLibrarySort(CloudLibrarySort sort);

} // namespace lunar::ui
