#pragma once
#include <cJSON.h>
#include <algorithm>
#include <memory>
#include <string>

namespace lunar::ui {
inline constexpr char kArtCatalog[] =
    "https://displaycatalog.mp.microsoft.com/v7.0/products?bigIds=";

inline std::string artworkSource(const std::string& product, const std::string& hero,
                                 const std::string& tile) {
    if (!hero.empty()) return hero;
    if (product.size() != 12 || !std::all_of(product.begin(), product.end(), [](char c) {
            return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
        })) return tile;
    return std::string(kArtCatalog) + product + "&market=US&languages=en-US";
}

// Select a landscape image by purpose, independent of catalog ordering.
inline std::string landscapeImage(const std::string& json) {
    if (json.empty() || json.size() > 1024 * 1024) return {};
    std::unique_ptr<cJSON, decltype(&cJSON_Delete)> data(cJSON_Parse(json.c_str()), cJSON_Delete);
    auto first = [](cJSON* parent, const char* key) {
        return cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(parent, key), 0);
    };
    auto* localized = first(first(data.get(), "Products"), "LocalizedProperties");
    auto* images = cJSON_GetObjectItemCaseSensitive(localized, "Images");
    for (const char* purpose : {"TitledHeroArt", "SuperHeroArt", "HeroArt", "Screenshot", "BoxArt"}) {
        cJSON* item = nullptr;
        cJSON_ArrayForEach(item, images) {
            auto* type = cJSON_GetObjectItemCaseSensitive(item, "ImagePurpose");
            auto* uri = cJSON_GetObjectItemCaseSensitive(item, "Uri");
            if (!cJSON_IsString(type) || !cJSON_IsString(uri) ||
                std::string(type->valuestring) != purpose) continue;
            std::string url = uri->valuestring;
            if (url.rfind("//", 0) == 0) url.insert(0, "https:");
            if (url.rfind("https://store-images.s-microsoft.com/", 0) == 0) return url;
        }
    }
    return {};
}
} // namespace lunar::ui
