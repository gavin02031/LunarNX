#include "cloud_library_model.h"

#include <algorithm>
#include <cctype>
#include <set>
#include <unordered_map>

namespace lunar::ui {
namespace {

std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return value;
}

std::string compact(std::string value) {
    value = lower(std::move(value));
    value.erase(std::remove_if(value.begin(), value.end(), [](unsigned char c) {
        return c < 128 && !std::isalnum(c);
    }), value.end());
    return value;
}

std::string identity(const api::CloudTitle& title) {
    if (!title.product_id.empty()) return "p:" + lower(title.product_id);
    if (!title.title_id.empty()) return "t:" + lower(title.title_id);
    return "n:" + lower(title.name);
}

std::set<std::string> identities(const std::vector<api::CloudTitle>& titles) {
    std::set<std::string> result;
    for (const auto& title : titles) result.insert(identity(title));
    return result;
}

} // namespace

std::string cloudFavoriteKey(const api::CloudTitle& title) {
    if (title.product_id.empty() && title.title_id.empty()) return {};
    const auto key = identity(title);
    if (key.size() > 128 || key.find_first_of("\r\n\t ") != std::string::npos) return {};
    return key;
}

std::string officialStoreUrl(const std::string& product_id) {
    if (product_id.size() != 12 || product_id.find_first_not_of("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz") != std::string::npos)
        return {};
    return "https://www.xbox.com/games/store/" + product_id;
}

void promoteRecentTitle(std::vector<api::CloudTitle>& recent, const api::CloudTitle& title) {
    if (title.title_id.empty()) return;
    const auto id = identity(title);
    recent.erase(std::remove_if(recent.begin(), recent.end(), [&](const auto& item) {
        return identity(item) == id || item.title_id == title.title_id;
    }), recent.end());
    auto item = title;
    item.is_recent = true;
    recent.insert(recent.begin(), std::move(item));
    if (recent.size() > 32) recent.resize(32);
}

std::vector<api::CloudTitle> mergeRecentTitles(const std::vector<api::CloudTitle>& local,
                                              const std::vector<api::CloudTitle>& service) {
    auto result = local;
    std::set<std::string> seen;
    for (const auto& item : local) seen.insert(identity(item));
    for (const auto& item : service) if (seen.insert(identity(item)).second) result.push_back(item);
    return result;
}

CloudLibraryViewModel buildCloudLibraryViewModel(
    const std::vector<api::CloudTitle>& library,
    const std::vector<api::CloudTitle>& recent,
    const std::vector<api::CloudTitle>& newly_added,
    const std::string& query,
    CloudLibraryFilter filter,
    CloudLibrarySort sort,
    size_t visible_limit, const std::set<std::string>& favorites, const std::set<std::string>& play_later,
    const std::set<std::string>& marked_owned, bool marked_only) {
    const auto recent_ids = identities(recent);
    const auto new_ids = identities(newly_added);
    std::unordered_map<std::string, size_t> recent_rank;
    for (size_t index = 0; index < recent.size(); ++index) {
        recent_rank.emplace(identity(recent[index]), index);
    }
    const std::string normalized_query = lower(query);
    const std::string compact_query = compact(query);

    CloudLibraryViewModel result;
    result.items.reserve(std::min(library.size(), visible_limit));
    std::vector<api::CloudTitle> matches;
    matches.reserve(library.size());

    for (const auto& title : library) {
        const std::string id = identity(title);
        const bool is_recent = title.is_recent || recent_ids.count(id) != 0;
        const bool is_new = new_ids.count(id) != 0;
        if (marked_only && !marked_owned.count(cloudFavoriteKey(title))) continue;
        const bool filter_match =
            (filter == CloudLibraryFilter::All &&
                (title.owned() || marked_owned.count(cloudFavoriteKey(title)) != 0)) ||
            filter == CloudLibraryFilter::Catalog ||
            (filter == CloudLibraryFilter::Playable && (is_recent || title.access == api::CloudAccess::Direct || title.access == api::CloudAccess::Subscription || title.access == api::CloudAccess::Free || title.access == api::CloudAccess::Entitled) && api::canAttemptCloudLaunch(title.access)) ||
            (filter == CloudLibraryFilter::Recent && is_recent) ||
            (filter == CloudLibraryFilter::New && is_new) ||
            (filter == CloudLibraryFilter::Favorites && favorites.count(cloudFavoriteKey(title)) != 0) ||
            (filter == CloudLibraryFilter::PlayLater && play_later.count(cloudFavoriteKey(title)) != 0);
        const bool query_match = normalized_query.empty() ||
            lower(title.name + " " + title.publisher + " " + title.genre).find(normalized_query) !=
                std::string::npos || (!compact_query.empty() && compact(title.title_id).find(compact_query) != std::string::npos);
        if (!filter_match || !query_match) continue;

        auto item = title;
        item.is_recent = is_recent;
        matches.push_back(std::move(item));
    }

    auto by_title = [](const api::CloudTitle& left, const api::CloudTitle& right) {
        return lower(left.name) < lower(right.name);
    };
    if (sort == CloudLibrarySort::Publisher) {
        std::stable_sort(matches.begin(), matches.end(),
            [&by_title](const api::CloudTitle& left, const api::CloudTitle& right) {
                const std::string left_publisher = lower(left.publisher);
                const std::string right_publisher = lower(right.publisher);
                return left_publisher == right_publisher
                    ? by_title(left, right)
                    : left_publisher < right_publisher;
            });
    } else if (sort == CloudLibrarySort::RecentFirst) {
        std::stable_sort(matches.begin(), matches.end(),
            [&by_title, &recent_rank](const api::CloudTitle& left,
                                      const api::CloudTitle& right) {
                if (left.is_recent != right.is_recent) {
                    return left.is_recent && !right.is_recent;
                }
                if (left.is_recent) {
                    const auto left_rank = recent_rank.find(identity(left));
                    const auto right_rank = recent_rank.find(identity(right));
                    const size_t left_value = left_rank == recent_rank.end()
                        ? recent_rank.size() : left_rank->second;
                    const size_t right_value = right_rank == recent_rank.end()
                        ? recent_rank.size() : right_rank->second;
                    if (left_value != right_value) return left_value < right_value;
                }
                return by_title(left, right);
            });
    } else {
        std::stable_sort(matches.begin(), matches.end(), by_title);
    }

    result.total_matches = matches.size();
    if (matches.size() > visible_limit) matches.resize(visible_limit);
    result.items = std::move(matches);
    return result;
}

const char* cloudLibraryFilterKey(CloudLibraryFilter filter) {
    switch (filter) {
        case CloudLibraryFilter::Recent: return "lunarnx/main/filter_recent";
        case CloudLibraryFilter::New: return "lunarnx/main/filter_new";
        case CloudLibraryFilter::Favorites: return "lunarnx/dashboard/favorites";
        case CloudLibraryFilter::PlayLater: return "lunarnx/dashboard/play_later";
        case CloudLibraryFilter::Catalog: return "lunarnx/dashboard/catalog";
        case CloudLibraryFilter::All:
        default: return "lunarnx/dashboard/owned_games";
    }
}

const char* cloudLibrarySortKey(CloudLibrarySort sort) {
    switch (sort) {
        case CloudLibrarySort::Publisher: return "lunarnx/main/sort_publisher";
        case CloudLibrarySort::RecentFirst: return "lunarnx/main/sort_recent";
        case CloudLibrarySort::Title:
        default: return "lunarnx/main/sort_title";
    }
}

CloudLibraryFilter nextCloudLibraryFilter(CloudLibraryFilter filter) {
    switch (filter) {
        case CloudLibraryFilter::All: return CloudLibraryFilter::Recent;
        case CloudLibraryFilter::Recent: return CloudLibraryFilter::New;
        case CloudLibraryFilter::New: return CloudLibraryFilter::Favorites;
        case CloudLibraryFilter::Favorites: return CloudLibraryFilter::PlayLater;
        case CloudLibraryFilter::PlayLater: return CloudLibraryFilter::Catalog;
        case CloudLibraryFilter::Catalog:
        default: return CloudLibraryFilter::All;
    }
}

CloudLibrarySort nextCloudLibrarySort(CloudLibrarySort sort) {
    switch (sort) {
        case CloudLibrarySort::Title: return CloudLibrarySort::RecentFirst;
        case CloudLibrarySort::RecentFirst: return CloudLibrarySort::Publisher;
        case CloudLibrarySort::Publisher:
        default: return CloudLibrarySort::Title;
    }
}

} // namespace lunar::ui
