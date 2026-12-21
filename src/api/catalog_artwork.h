#pragma once
#include <cJSON.h>
#include <string>

namespace lunar::api {
// Prefer genuine square catalog assets, rather than cropping box covers.
inline std::string selectCatalogTile(const cJSON* product) {
    std::string best;
    int best_score = -1;
    int priority = 5;
    for (const char* key : {"Image_Tile", "Image_SquareArt", "Image_SquarePosterArt",
                            "Image_FeaturedPromotionalSquareArt", "Image_Poster"}) {
        const auto* image = cJSON_GetObjectItemCaseSensitive(product, key);
        --priority;
        if (!cJSON_IsObject(image)) continue;
        const auto* url = cJSON_GetObjectItemCaseSensitive(image, "URL");
        if (!cJSON_IsString(url)) url = cJSON_GetObjectItemCaseSensitive(image, "url");
        if (!cJSON_IsString(url) || !url->valuestring || !*url->valuestring) continue;
        std::string uri = url->valuestring;
        if (uri.rfind("//", 0) == 0) uri = "https:" + uri;
        if (uri.rfind("https://", 0) != 0) continue;
        auto dimension = [image](const char* upper, const char* lower) {
            const auto* value = cJSON_GetObjectItemCaseSensitive(image, upper);
            if (!cJSON_IsNumber(value)) value = cJSON_GetObjectItemCaseSensitive(image, lower);
            return cJSON_IsNumber(value) ? value->valuedouble : 0.0;
        };
        const double w = dimension("Width", "width"), h = dimension("Height", "height");
        const bool measured = w > 0 && h > 0;
        const bool square = measured && w / h >= .97 && w / h <= 1.03;
        const int score = priority + (square ? 100 : !measured && priority > 0 ? 50 : 0);
        if (score > best_score) {
            best_score = score;
            best = uri;
        }
    }
    return best;
}
}
