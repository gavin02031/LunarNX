#include "../src/api/catalog_artwork.h"
#include <cassert>

int main() {
    using lunar::api::selectCatalogTile;
    auto check = [](const char* json, const char* expected) {
        auto* root = cJSON_Parse(json);
        assert(root);
        assert(selectCatalogTile(root) == expected);
        cJSON_Delete(root);
    };
    check(R"({"Image_Tile":{"URL":"//host/portrait","Width":300,"Height":450},"Image_FeaturedPromotionalSquareArt":{"URL":"//host/square","Width":400,"Height":400}})", "https://host/square");
    check(R"({"Image_Tile":{"URL":"https://host/tile"},"Image_Poster":{"URL":"https://host/poster","Width":300,"Height":450}})", "https://host/tile");
    check(R"({"Image_Tile":{},"Image_Poster":{"url":"//host/poster"}})", "https://host/poster");
    check(R"({"Image_Tile":{"URL":"http://host/unsafe"}})", "");
}
