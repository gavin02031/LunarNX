#include "../src/api/owned_seed.h"
#include "../src/ui/cloud_library_model.h"
#include "../src/ui/home_channels.h"

#include <cassert>
#include <iostream>
#include <set>
#include <string>
#include <vector>

using lunar::api::CloudAccess;
using lunar::api::CloudTitle;
using lunar::api::Ownership;
using lunar::api::applyOwnedSeed;
using lunar::api::ownedSeedMatch;
using lunar::api::ownedSeedTitleCount;
using lunar::ui::CloudLibraryFilter;
using lunar::ui::CloudLibrarySort;
using lunar::ui::buildCloudLibraryViewModel;

namespace {

CloudTitle game(const char* product, const char* name, CloudAccess access = CloudAccess::Subscription) {
    CloudTitle title;
    title.product_id = product;
    title.title_id = product;
    title.name = name;
    title.access = access;
    title.ownership = Ownership::Unknown;
    return title;
}

} // namespace

int main() {
    assert(ownedSeedTitleCount() == 42);
    const char* photo_titles[] = {
        "Apex Legends", "Asphalt Legends Unite", "Assassin's Creed Mirage",
        "Assassin's Creed Odyssey", "Assassin's Creed Origins",
        "Assassin's Creed Rogue Remastered", "Assassin's Creed Valhalla",
        "Batman: Arkham Knight", "Batman: Return to Arkham - Arkham Asylum",
        "Batman: Return to Arkham - Arkham City", "Brawlhalla", "Call of Duty",
        "Call of Duty: Black Ops Cold War", "Call of Duty: Modern Warfare",
        "Call of Duty: Modern Warfare II", "Call of Duty: Modern Warfare III",
        "Call of Duty: Modern Warfare Remastered", "Clicker Heroes", "Crossout",
        "Cyberpunk 2077", "Fall Guys", "Five Nights at Freddy's: Security Breach",
        "Fortnite", "Friday the 13th: The Game", "Grand Theft Auto Online",
        "Grand Theft Auto V", "HITMAN World of Assassination", "Hyper Scape",
        "Injustice 2", "Insects", "LEGO Batman: The Videogame",
        "LEGO Harry Potter Collection", "LEGO Jurassic World",
        "LEGO Marvel Super Heroes", "LEGO Marvel Super Heroes 2",
        "LEGO Marvel's Avengers", "Life is Strange", "Madden NFL 21",
        "Madden NFL 25", "Grand Theft Auto VI", "Marvel Rivals", "Overwatch 2",
    };
    assert(sizeof(photo_titles) / sizeof(photo_titles[0]) == ownedSeedTitleCount());
    for (const char* name : photo_titles) {
        auto title = game("NOPRODUCTID", name);
        title.product_id.clear();
        assert(ownedSeedMatch(title));
    }

    auto apex = game("BV9ML45J2Q5V", "Apex Legends™");
    auto asphalt = game("OTHERPRODUCT", "Asphalt Legends");
    auto mw = game("9NVQBQ3F6W9W", "Call of Duty®: Modern Warfare® - Digital Standard Edition");
    auto mw2 = game("9PNGFSX7S117", "Call of Duty®: Modern Warfare® II - Cross-Gen Bundle");
    auto cod = game("9N201KQXS5BM", "Call of Duty®");
    auto gta = game("9P8RQH67TTT1", "Grand Theft Auto V (Xbox One & Xbox Series X|S)");
    auto hitman = game("9NN82NH949D5", "HITMAN World of Assassination Part One");
    auto insects = game("9P798W4VDT91", "Insects: An Xbox One X Enhanced Experience");
    auto overwatch = game("C1C4DZJPBC2V", "Overwatch®");
    auto halo = game("9NBLGGH4R315", "Halo Infinite");
    auto sequel = game("UNRELATEDID1", "Call of Duty: Modern Warfare II");
    auto unhydrated = game("BT5P2X999VH2", "BT5P2X999VH2");
    auto missing = game("NOTAREALPROD", "Some Console Exclusive");
    missing.access = CloudAccess::Unavailable;

    assert(ownedSeedMatch(apex));
    assert(ownedSeedMatch(asphalt));
    assert(ownedSeedMatch(mw));
    assert(ownedSeedMatch(mw2));
    assert(ownedSeedMatch(cod));
    assert(ownedSeedMatch(gta));
    assert(ownedSeedMatch(hitman));
    assert(ownedSeedMatch(insects));
    assert(ownedSeedMatch(overwatch));
    assert(ownedSeedMatch(unhydrated));
    assert(!ownedSeedMatch(halo));
    assert(!ownedSeedMatch(missing));
    // Exact Call of Duty must not absorb later Modern Warfare titles by prefix.
    auto bare_cod = game("ZZZZZZZZZZZZ", "Call of Duty");
    auto later_mw = game("YYYYYYYYYYYY", "Call of Duty: Modern Warfare");
    assert(ownedSeedMatch(bare_cod));
    assert(ownedSeedMatch(later_mw));
    auto unrelated = game("XXXXXXXXXXXX", "Call of Duty: Warzone");
    assert(!ownedSeedMatch(unrelated));
    assert(ownedSeedMatch(sequel));

    std::vector<CloudTitle> library{apex, asphalt, mw, mw2, cod, gta, hitman, insects, overwatch,
                                    halo, unhydrated, missing};
    library[9].ownership = Ownership::Yes; // existing confirmed ownership stays
    applyOwnedSeed(library);
    applyOwnedSeed(library); // idempotent
    size_t owned = 0;
    for (const auto& title : library) owned += title.owned();
    assert(owned == 11);
    assert(library[9].owned());
    assert(!library[11].owned());
    assert(library[0].access == CloudAccess::Subscription);
    assert(library[11].access == CloudAccess::Unavailable);
    assert(!lunar::api::canAttemptCloudLaunch(library[11].access));

    auto view = buildCloudLibraryViewModel(library, {}, {}, "", CloudLibraryFilter::All,
                                           CloudLibrarySort::Title, 20);
    assert(view.total_matches == 11);
    auto catalog = buildCloudLibraryViewModel(library, {}, {}, "", CloudLibraryFilter::Catalog,
                                              CloudLibrarySort::Title, 20);
    assert(catalog.total_matches == library.size());
    auto owned_shelf = lunar::ui::homeCollection(lunar::ui::HomeChannel::Owned, library, {}, {}, {}, {}, {}, 0);
    assert(owned_shelf.size() == 11);

    std::cout << "owned seed tests passed\n";
    return 0;
}
