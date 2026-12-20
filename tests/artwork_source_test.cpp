#include "ui/artwork_source.h"
#include <cassert>
#include <fstream>
#include <iterator>

int main(int argc, char** argv) {
    using namespace lunar::ui;
    assert(artworkSource("9MSMGTKDM41V", "hero", "tile") == "hero");
    assert(artworkSource("9MSMGTKDM41V", "", "tile") ==
           std::string(kArtCatalog) + "9MSMGTKDM41V&market=US&languages=en-US");
    assert(artworkSource("9MSMGTKDM41?", "", "tile") == "tile");
    assert(artworkSource("", "", "tile") == "tile");
    assert(landscapeImage("bad JSON").empty());
    assert(landscapeImage("{}").empty());
    assert(landscapeImage(std::string(1024 * 1024 + 1, 'x')).empty());
    const std::string prefix = R"({"Products":[{"LocalizedProperties":[{"Images":[)";
    const std::string suffix = "]}]}]}";
    const std::string shot = R"({"ImagePurpose":"Screenshot","Uri":"https://store-images.s-microsoft.com/s"})";
    const std::string title = R"({"ImagePurpose":"TitledHeroArt","Uri":"//store-images.s-microsoft.com/t"})";
    const std::string bad = R"({"ImagePurpose":"HeroArt","Uri":"//store-images.s-microsoft.com.invalid/t"})";
    assert(landscapeImage(prefix + bad + suffix).empty());
    assert(landscapeImage(prefix + shot + suffix) == "https://store-images.s-microsoft.com/s");
    assert(landscapeImage(prefix + shot + "," + title + suffix) == "https://store-images.s-microsoft.com/t");
    if (argc == 2) {
        std::ifstream file(argv[1]);
        std::string live(std::istreambuf_iterator<char>(file), {});
        assert(landscapeImage(live).find("https://store-images.s-microsoft.com/") == 0);
    }
}
