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
    assert(ownedSeedTitleCount() == 63);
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
        "Candy Crush Saga", "AdVenture Capitalist", "Little Nightmares II",
        "The Matrix Awakens: An Unreal Engine 5 Experience", "Minecraft",
        "MultiVersus", "NBA 2K19", "One Leaves", "PUBG: Battlegrounds",
        "Rec Room", "Red Dead Redemption 2", "Resident Evil Re:Verse", "Roblox",
        "Rocket League", "Rogue Company", "Saints Row: Boss Factory",
        "Saints Row: The Third", "The Sims 4", "SMITE",
        "SpongeBob SquarePants: Battle for Bikini Bottom - Rehydrated", "Vigor",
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
    auto candy = game("9NBLGGH18846", "Candy Crush Saga");
    auto adcap = game("NOPRODUCTID", "Adventure Capitalist");
    adcap.product_id.clear();
    auto ln2 = game("C1H74N0TR8KT", "Little Nightmares II Enhanced Edition");
    auto ln2_demo = game("9PNXV84C0T2H", "Little Nightmares II DEMO");
    auto matrix = game("9NG8RK1F3HCC", "The Matrix Awakens");
    auto minecraft = game("9NBLGGH537BL", "Minecraft");
    auto minecraft_win = game("9NBLGGH2JHXJ", "Minecraft for Windows");
    auto multiversus = game("9NDKXXBL90GF", "MultiVersus");
    auto nba = game("BQN7QHN8KMDP", "NBA 2K19");
    auto leaves = game("9P4VFFC16C43", "One Leaves");
    auto pubg = game("C0MN5DN8KR3F", "PUBG: BATTLEGROUNDS");
    auto pubg_old = game("OTHERPRODUCT", "PLAYERUNKNOWN'S BATTLEGROUNDS");
    auto pubg_pts = game("C4T3V1J9J63V", "PLAYERUNKNOWN'S BATTLEGROUNDS - Public Test Server");
    auto recroom = game("9PGPQK0XTHRZ", "Rec Room");
    auto rdr2 = game("BPSWGQBW7R3G", "Red Dead Redemption II");
    auto rdr2_bundle = game("9N2ZDN7NWQKV", "Red Dead Redemption 2");
    auto reverse = game("9N19JBMWKSPT", "Resident Evil Re:Verse");
    auto roblox = game("BQ1TN1T79V9K", "Roblox - Xbox");
    auto rocket = game("C125W9BG2K0V", "Rocket League®");
    auto rogue = game("BPHSZ44NGDB2", "Rogue Company");
    auto boss = game("9N6X49F6S472", "Saints Row Boss Factory");
    auto sr3 = game("C0NZWZF27K7W", "Saints Row®: The Third™");
    auto sr3_remaster = game("BXHMPV1JT9WH", "Saints Row The Third Remastered");
    auto sims = game("C08JXNK0VG5L", "The Sims™ 4");
    auto smite = game("C2MHS238PDNS", "SMITE: Battleground of the Gods");
    auto spongebob = game("C35S5BRNWL70", "SpongeBob SquarePants: Battle for Bikini Bottom - Rehydrated");
    auto vigor = game("BQL8L17RV09Z", "Vigor");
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
    assert(ownedSeedMatch(candy));
    assert(ownedSeedMatch(adcap));
    assert(ownedSeedMatch(ln2));
    assert(ownedSeedMatch(ln2_demo));
    assert(ownedSeedMatch(matrix));
    assert(ownedSeedMatch(minecraft));
    assert(ownedSeedMatch(minecraft_win));
    assert(ownedSeedMatch(multiversus));
    assert(ownedSeedMatch(nba));
    assert(ownedSeedMatch(leaves));
    assert(ownedSeedMatch(pubg));
    assert(ownedSeedMatch(pubg_old));
    assert(ownedSeedMatch(pubg_pts));
    assert(ownedSeedMatch(recroom));
    assert(ownedSeedMatch(rdr2));
    assert(ownedSeedMatch(rdr2_bundle));
    assert(ownedSeedMatch(reverse));
    assert(ownedSeedMatch(roblox));
    assert(ownedSeedMatch(rocket));
    assert(ownedSeedMatch(rogue));
    assert(ownedSeedMatch(boss));
    assert(ownedSeedMatch(sr3));
    assert(ownedSeedMatch(sr3_remaster));
    assert(ownedSeedMatch(sims));
    assert(ownedSeedMatch(smite));
    assert(ownedSeedMatch(spongebob));
    assert(ownedSeedMatch(vigor));
    assert(ownedSeedMatch(unhydrated));
    assert(!ownedSeedMatch(halo));
    assert(!ownedSeedMatch(missing));
    assert(!ownedSeedMatch(game("9N8NJ74FZTG9", "Minecraft Dungeons")));
    assert(!ownedSeedMatch(game("9NV8W1KJSQLL", "SMITE 2 (Game Preview)")));
    assert(!ownedSeedMatch(game("9MVBJ3NX67DS", "Little Nightmares III")));
    assert(!ownedSeedMatch(game("BTVQTRMQVLJP", "Saints Row")));
    assert(!ownedSeedMatch(game("BWKLFHWT7DHC", "Red Dead Redemption")));
    assert(!ownedSeedMatch(game("9NDVBN7QKLPC", "SpongeBob SquarePants: The Cosmic Shake")));
    assert(!ownedSeedMatch(game("9NR8QWV3WC67", "PUBG: DED.NET")));
    // Exact Call of Duty must not absorb later Modern Warfare titles by prefix.
    auto bare_cod = game("ZZZZZZZZZZZZ", "Call of Duty");
    auto later_mw = game("YYYYYYYYYYYY", "Call of Duty: Modern Warfare");
    assert(ownedSeedMatch(bare_cod));
    assert(ownedSeedMatch(later_mw));
    auto unrelated = game("XXXXXXXXXXXX", "Call of Duty: Warzone");
    assert(!ownedSeedMatch(unrelated));
    assert(ownedSeedMatch(sequel));

    std::vector<CloudTitle> library{apex, asphalt, mw, mw2, cod, gta, hitman, insects, overwatch,
                                    candy, minecraft, roblox, rocket, smite, rdr2, sims, vigor,
                                    halo, unhydrated, missing};
    library[17].ownership = Ownership::Yes; // existing confirmed ownership stays
    applyOwnedSeed(library);
    applyOwnedSeed(library); // idempotent
    size_t owned = 0;
    for (const auto& title : library) owned += title.owned();
    assert(owned == 19);
    assert(library[17].owned());
    assert(!library[19].owned());
    assert(library[0].access == CloudAccess::Subscription);
    assert(library[19].access == CloudAccess::Unavailable);
    assert(!lunar::api::canAttemptCloudLaunch(library[19].access));

    auto view = buildCloudLibraryViewModel(library, {}, {}, "", CloudLibraryFilter::All,
                                           CloudLibrarySort::Title, 20);
    assert(view.total_matches == 19);
    auto catalog = buildCloudLibraryViewModel(library, {}, {}, "", CloudLibraryFilter::Catalog,
                                              CloudLibrarySort::Title, 20);
    assert(catalog.total_matches == library.size());
    auto owned_shelf = lunar::ui::homeCollection(lunar::ui::HomeChannel::Owned, library, {}, {}, {}, {}, {}, 0);
    assert(owned_shelf.size() == 19);

    std::cout << "owned seed tests passed\n";
    return 0;
}
