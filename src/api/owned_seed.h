#pragma once

#include "game_extras.h"
#include "xbox_api_client.h"

#include <cctype>
#include <cstddef>
#include <string>
#include <vector>

namespace lunar::api {
namespace owned_seed_detail {

inline std::string compactOwnedName(std::string value) {
    std::string out;
    out.reserve(value.size());
    for (unsigned char ch : value) {
        if (ch < 128 && std::isalnum(ch))
            out.push_back(static_cast<char>(std::tolower(ch)));
    }
    return out;
}

inline bool ownedEditionSuffix(const std::string& rest) {
    static constexpr const char* kSuffixes[] = {
        "xboxone",
        "xboxseriesx",
        "xboxseriesxs",
        "xboxonexboxseriesxs",
        "digitalstandardedition",
        "standardedition",
        "crossgenbundle",
        "partone",
        "thevideogame",
        "remastered",
        "anxoboxonexenhancedexperience",
        "unite",
    };
    for (const char* suffix : kSuffixes)
        if (rest == suffix) return true;
    return false;
}

struct OwnedSeedEntry {
    const char* name;
    const char* const* aliases;
    size_t alias_count;
    const char* const* product_ids;
    size_t product_count;
};

template <size_t N>
constexpr size_t countof(const char* const (&)[N]) { return N; }

} // namespace owned_seed_detail

// Console library titles from the signed-in Series X photos and Xbox mobile
// library screenshots. Matching never injects a catalog row: unmatched or
// non-cloud titles stay absent, and access flags are left unchanged so launch
// still follows xCloud entitlement.
inline bool ownedSeedMatch(const CloudTitle& title) {
    using namespace owned_seed_detail;
    static constexpr const char* kApexIds[] = {"BV9ML45J2Q5V"};
    static constexpr const char* kApexNames[] = {"Apex Legends"};
    static constexpr const char* kAsphaltIds[] = {"9NZQPT0MWTD0"};
    static constexpr const char* kAsphaltNames[] = {"Asphalt Legends Unite", "Asphalt Legends"};
    static constexpr const char* kMirageIds[] = {"9N4096HX1WWQ", "9NZCJF5VF1NV", "9NTK0V6ZK6T8", "9N1VXP11C7ND"};
    static constexpr const char* kMirageNames[] = {"Assassin's Creed Mirage", "Assassin's Creed Mirage Master Assassin Edition"};
    static constexpr const char* kOdysseyIds[] = {"BW9TWC8L4JCS", "9PDNF24PP2V2"};
    static constexpr const char* kOdysseyNames[] = {"Assassin's Creed Odyssey"};
    static constexpr const char* kOriginsIds[] = {"BZGJRJC1FGF3", "9P2CHXX6D861"};
    static constexpr const char* kOriginsNames[] = {"Assassin's Creed Origins"};
    static constexpr const char* kRogueIds[] = {"BWT5L9P3L60X"};
    static constexpr const char* kRogueNames[] = {"Assassin's Creed Rogue Remastered"};
    static constexpr const char* kValhallaIds[] = {"9P4NJFH17MRT", "9NJ2SFHNCCRV"};
    static constexpr const char* kValhallaNames[] = {"Assassin's Creed Valhalla"};
    static constexpr const char* kArkhamKnightIds[] = {"BSLX1RNXR6H7"};
    static constexpr const char* kArkhamKnightNames[] = {"Batman: Arkham Knight"};
    static constexpr const char* kArkhamAsylumIds[] = {"BSJ3TWD7R47V", "BRW49CBS558D"};
    static constexpr const char* kArkhamAsylumNames[] = {"Batman: Return to Arkham - Arkham Asylum", "Batman: Return to Arkham"};
    static constexpr const char* kArkhamCityIds[] = {"BTV379CSHGQ0"};
    static constexpr const char* kArkhamCityNames[] = {"Batman: Return to Arkham - Arkham City"};
    static constexpr const char* kBrawlhallaIds[] = {"C3B1V55CDL0C", "9NKFLWWM9CZ1"};
    static constexpr const char* kBrawlhallaNames[] = {"Brawlhalla"};
    static constexpr const char* kCodIds[] = {"9N201KQXS5BM"};
    static constexpr const char* kCodNames[] = {"Call of Duty"};
    static constexpr const char* kBocwIds[] = {"9P7PFH4RMFZD"};
    static constexpr const char* kBocwNames[] = {"Call of Duty: Black Ops Cold War"};
    static constexpr const char* kMwIds[] = {"C5DTJ99626K3", "9NVQBQ3F6W9W"};
    static constexpr const char* kMwNames[] = {"Call of Duty: Modern Warfare"};
    static constexpr const char* kMw2Ids[] = {"9N872NBW5XG5", "9PNGFSX7S117"};
    static constexpr const char* kMw2Names[] = {"Call of Duty: Modern Warfare II"};
    static constexpr const char* kMw3Ids[] = {"9PMFDKG5F9R7", "9NLZZ74TFD7P"};
    static constexpr const char* kMw3Names[] = {"Call of Duty: Modern Warfare III"};
    static constexpr const char* kMwrIds[] = {"BQLMFLL88BSW"};
    static constexpr const char* kMwrNames[] = {"Call of Duty: Modern Warfare Remastered"};
    static constexpr const char* kClickerIds[] = {"C5CZ41LM1DLM"};
    static constexpr const char* kClickerNames[] = {"Clicker Heroes"};
    static constexpr const char* kCrossoutIds[] = {"C0FZNGPNQQRQ"};
    static constexpr const char* kCrossoutNames[] = {"Crossout", "Crossout Remastered"};
    static constexpr const char* kCyberpunkIds[] = {"BX3M8L83BBRW"};
    static constexpr const char* kCyberpunkNames[] = {"Cyberpunk 2077"};
    static constexpr const char* kFallGuysIds[] = {"9PMXH5249DG5"};
    static constexpr const char* kFallGuysNames[] = {"Fall Guys"};
    static constexpr const char* kFnafIds[] = {"9NMP8KFRTNCD"};
    static constexpr const char* kFnafNames[] = {"Five Nights at Freddy's: Security Breach"};
    static constexpr const char* kFortniteIds[] = {"BT5P2X999VH2"};
    static constexpr const char* kFortniteNames[] = {"Fortnite"};
    static constexpr const char* kFridayIds[] = {"C0723XB6XJSX"};
    static constexpr const char* kFridayNames[] = {"Friday the 13th: The Game"};
    static constexpr const char* kGtaoIds[] = {"9P079R5LGV4T"};
    static constexpr const char* kGtaoNames[] = {"Grand Theft Auto Online"};
    static constexpr const char* kGtavIds[] = {"BPJ686W6S0NH", "9P8RQH67TTT1"};
    static constexpr const char* kGtavNames[] = {"Grand Theft Auto V"};
    static constexpr const char* kHitmanIds[] = {"9NN82NH949D5"};
    static constexpr const char* kHitmanNames[] = {"HITMAN World of Assassination", "Hitman 3", "HITMAN World of Assassination Part One"};
    static constexpr const char* kHyperIds[] = {"BRM8XNCMVQSM"};
    static constexpr const char* kHyperNames[] = {"Hyper Scape"};
    static constexpr const char* kInjusticeIds[] = {"BW2HX6RC1DR3"};
    static constexpr const char* kInjusticeNames[] = {"Injustice 2"};
    static constexpr const char* kInsectsIds[] = {"9P798W4VDT91"};
    static constexpr const char* kInsectsNames[] = {"Insects", "Insects: An Xbox One X Enhanced Experience"};
    static constexpr const char* kLegoBatmanIds[] = {"C1V1FFWQ7B17"};
    static constexpr const char* kLegoBatmanNames[] = {"LEGO Batman: The Videogame", "LEGO Batman"};
    static constexpr const char* kLegoHarryIds[] = {"C3QJ2Z8Q7HFR"};
    static constexpr const char* kLegoHarryNames[] = {"LEGO Harry Potter Collection"};
    static constexpr const char* kLegoJurassicIds[] = {"BPTWSRMJH2JF"};
    static constexpr const char* kLegoJurassicNames[] = {"LEGO Jurassic World"};
    static constexpr const char* kLegoMarvelIds[] = {"BZGZ3G053NTH"};
    static constexpr const char* kLegoMarvelNames[] = {"LEGO Marvel Super Heroes"};
    static constexpr const char* kLegoMarvel2Ids[] = {"C0G91V37489H"};
    static constexpr const char* kLegoMarvel2Names[] = {"LEGO Marvel Super Heroes 2"};
    static constexpr const char* kLegoAvengersIds[] = {"BRW7FLNQ19PK"};
    static constexpr const char* kLegoAvengersNames[] = {"LEGO Marvel's Avengers"};
    static constexpr const char* kLisIds[] = {"BP5HKF86C1NJ"};
    static constexpr const char* kLisNames[] = {"Life is Strange"};
    static constexpr const char* kMadden21Ids[] = {"9NW6RJDFKV5V", "9PBLVTGXLV7D"};
    static constexpr const char* kMadden21Names[] = {"Madden NFL 21"};
    static constexpr const char* kMadden25Ids[] = {"9N0FWWQ94X62", "9NL9QN69HCL7"};
    static constexpr const char* kMadden25Names[] = {"Madden NFL 25"};
    static constexpr const char* kGta6Ids[] = {"9NL3WWNZLZZN", "9P3H4968GRSM", "9NP019G7NZXT"};
    static constexpr const char* kGta6Names[] = {"Grand Theft Auto VI"};
    static constexpr const char* kRivalsIds[] = {"9N8PMW7QMD3D"};
    static constexpr const char* kRivalsNames[] = {"Marvel Rivals"};
    static constexpr const char* kOverwatchIds[] = {"C1C4DZJPBC2V"};
    static constexpr const char* kOverwatchNames[] = {"Overwatch 2", "Overwatch"};
    static constexpr const char* kCandyCrushIds[] = {"9NBLGGH18846"};
    static constexpr const char* kCandyCrushNames[] = {"Candy Crush Saga"};
    static constexpr const char* kAdCapNames[] = {"AdVenture Capitalist", "Adventure Capitalist"};
    static constexpr const char* kLn2Ids[] = {"C1H74N0TR8KT", "9PNXV84C0T2H", "9PBM67RXX3V8"};
    static constexpr const char* kLn2Names[] = {
        "Little Nightmares II", "Little Nightmares 2", "Little Nightmares II Enhanced Edition",
        "Little Nightmares II Enhanced Edition - Windows", "Little Nightmares II Demo",
        "Little Nightmares II DEMO"};
    static constexpr const char* kMatrixIds[] = {"9NG8RK1F3HCC"};
    static constexpr const char* kMatrixNames[] = {
        "The Matrix Awakens: An Unreal Engine 5 Experience", "The Matrix Awakens"};
    static constexpr const char* kMinecraftIds[] = {"9NBLGGH537BL", "9MVXMVT8ZKWC", "9NBLGGH2JHXJ", "9NXP44L49SHJ"};
    static constexpr const char* kMinecraftNames[] = {
        "Minecraft", "Minecraft for Windows", "Minecraft: Java & Bedrock Edition for PC"};
    static constexpr const char* kMultiVersusIds[] = {"9NDKXXBL90GF"};
    static constexpr const char* kMultiVersusNames[] = {"MultiVersus"};
    static constexpr const char* kNba2k19Ids[] = {"BQN7QHN8KMDP"};
    static constexpr const char* kNba2k19Names[] = {"NBA 2K19"};
    static constexpr const char* kOneLeavesIds[] = {"9P4VFFC16C43"};
    static constexpr const char* kOneLeavesNames[] = {"One Leaves"};
    static constexpr const char* kPubgIds[] = {"C0MN5DN8KR3F", "C4T3V1J9J63V"};
    static constexpr const char* kPubgNames[] = {
        "PUBG: Battlegrounds", "PUBG: BATTLEGROUNDS", "PLAYERUNKNOWN'S BATTLEGROUNDS",
        "PUBG Public Test Server", "PUBG: BATTLEGROUNDS Public Test Server",
        "PLAYERUNKNOWN'S BATTLEGROUNDS - Public Test Server",
        "PLAYERUNKNOWN'S BATTLEGROUNDS – Public Test Server"};
    static constexpr const char* kRecRoomIds[] = {"9PGPQK0XTHRZ"};
    static constexpr const char* kRecRoomNames[] = {"Rec Room"};
    static constexpr const char* kRdr2Ids[] = {"BPSWGQBW7R3G", "9N2ZDN7NWQKV", "9PH339L3Z99C", "BP53ZX212RJJ"};
    static constexpr const char* kRdr2Names[] = {
        "Red Dead Redemption 2", "Red Dead Redemption II", "Red Dead Redemption 2: Ultimate Edition",
        "Red Dead Redemption 2: Special Edition"};
    static constexpr const char* kReVerseIds[] = {"9N19JBMWKSPT"};
    static constexpr const char* kReVerseNames[] = {"Resident Evil Re:Verse", "Resident Evil Re Verse"};
    static constexpr const char* kRobloxIds[] = {"BQ1TN1T79V9K", "9PMF91N3LZ3M", "9NBLGGGZM6WM"};
    static constexpr const char* kRobloxNames[] = {"Roblox", "ROBLOX", "Roblox - Xbox", "Roblox - Windows"};
    static constexpr const char* kRocketLeagueIds[] = {"C125W9BG2K0V"};
    static constexpr const char* kRocketLeagueNames[] = {"Rocket League"};
    static constexpr const char* kRogueCompanyIds[] = {"BPHSZ44NGDB2"};
    static constexpr const char* kRogueCompanyNames[] = {"Rogue Company"};
    static constexpr const char* kBossFactoryIds[] = {"9N6X49F6S472"};
    static constexpr const char* kBossFactoryNames[] = {"Saints Row: Boss Factory", "Saints Row Boss Factory"};
    static constexpr const char* kSr3Ids[] = {"C0NZWZF27K7W", "BXHMPV1JT9WH"};
    static constexpr const char* kSr3Names[] = {
        "Saints Row: The Third", "Saints Row The Third", "Saints Row: The Third Remastered",
        "Saints Row The Third Remastered"};
    static constexpr const char* kSims4Ids[] = {"C08JXNK0VG5L"};
    static constexpr const char* kSims4Names[] = {"The Sims 4"};
    static constexpr const char* kSmiteIds[] = {"C2MHS238PDNS"};
    static constexpr const char* kSmiteNames[] = {"SMITE", "SMITE: Battleground of the Gods"};
    static constexpr const char* kSpongeBobIds[] = {"C35S5BRNWL70"};
    static constexpr const char* kSpongeBobNames[] = {
        "SpongeBob SquarePants: Battle for Bikini Bottom - Rehydrated",
        "SpongeBob SquarePants: Battle for Bikini Bottom – Rehydrated",
        "SpongeBob SquarePants Battle for Bikini Bottom Rehydrated"};
    static constexpr const char* kVigorIds[] = {"BQL8L17RV09Z"};
    static constexpr const char* kVigorNames[] = {"Vigor"};

#define LUNAR_OWNED_SEED(name, aliases, ids) \
    {name, aliases, countof(aliases), ids, countof(ids)}
    static constexpr OwnedSeedEntry kSeed[] = {
        LUNAR_OWNED_SEED("Apex Legends", kApexNames, kApexIds),
        LUNAR_OWNED_SEED("Asphalt Legends Unite", kAsphaltNames, kAsphaltIds),
        LUNAR_OWNED_SEED("Assassin's Creed Mirage", kMirageNames, kMirageIds),
        LUNAR_OWNED_SEED("Assassin's Creed Odyssey", kOdysseyNames, kOdysseyIds),
        LUNAR_OWNED_SEED("Assassin's Creed Origins", kOriginsNames, kOriginsIds),
        LUNAR_OWNED_SEED("Assassin's Creed Rogue Remastered", kRogueNames, kRogueIds),
        LUNAR_OWNED_SEED("Assassin's Creed Valhalla", kValhallaNames, kValhallaIds),
        LUNAR_OWNED_SEED("Batman: Arkham Knight", kArkhamKnightNames, kArkhamKnightIds),
        LUNAR_OWNED_SEED("Batman: Return to Arkham - Arkham Asylum", kArkhamAsylumNames, kArkhamAsylumIds),
        LUNAR_OWNED_SEED("Batman: Return to Arkham - Arkham City", kArkhamCityNames, kArkhamCityIds),
        LUNAR_OWNED_SEED("Brawlhalla", kBrawlhallaNames, kBrawlhallaIds),
        LUNAR_OWNED_SEED("Call of Duty", kCodNames, kCodIds),
        LUNAR_OWNED_SEED("Call of Duty: Black Ops Cold War", kBocwNames, kBocwIds),
        LUNAR_OWNED_SEED("Call of Duty: Modern Warfare", kMwNames, kMwIds),
        LUNAR_OWNED_SEED("Call of Duty: Modern Warfare II", kMw2Names, kMw2Ids),
        LUNAR_OWNED_SEED("Call of Duty: Modern Warfare III", kMw3Names, kMw3Ids),
        LUNAR_OWNED_SEED("Call of Duty: Modern Warfare Remastered", kMwrNames, kMwrIds),
        LUNAR_OWNED_SEED("Clicker Heroes", kClickerNames, kClickerIds),
        LUNAR_OWNED_SEED("Crossout", kCrossoutNames, kCrossoutIds),
        LUNAR_OWNED_SEED("Cyberpunk 2077", kCyberpunkNames, kCyberpunkIds),
        LUNAR_OWNED_SEED("Fall Guys", kFallGuysNames, kFallGuysIds),
        LUNAR_OWNED_SEED("Five Nights at Freddy's: Security Breach", kFnafNames, kFnafIds),
        LUNAR_OWNED_SEED("Fortnite", kFortniteNames, kFortniteIds),
        LUNAR_OWNED_SEED("Friday the 13th: The Game", kFridayNames, kFridayIds),
        LUNAR_OWNED_SEED("Grand Theft Auto Online", kGtaoNames, kGtaoIds),
        LUNAR_OWNED_SEED("Grand Theft Auto V", kGtavNames, kGtavIds),
        LUNAR_OWNED_SEED("HITMAN World of Assassination", kHitmanNames, kHitmanIds),
        LUNAR_OWNED_SEED("Hyper Scape", kHyperNames, kHyperIds),
        LUNAR_OWNED_SEED("Injustice 2", kInjusticeNames, kInjusticeIds),
        LUNAR_OWNED_SEED("Insects", kInsectsNames, kInsectsIds),
        LUNAR_OWNED_SEED("LEGO Batman: The Videogame", kLegoBatmanNames, kLegoBatmanIds),
        LUNAR_OWNED_SEED("LEGO Harry Potter Collection", kLegoHarryNames, kLegoHarryIds),
        LUNAR_OWNED_SEED("LEGO Jurassic World", kLegoJurassicNames, kLegoJurassicIds),
        LUNAR_OWNED_SEED("LEGO Marvel Super Heroes", kLegoMarvelNames, kLegoMarvelIds),
        LUNAR_OWNED_SEED("LEGO Marvel Super Heroes 2", kLegoMarvel2Names, kLegoMarvel2Ids),
        LUNAR_OWNED_SEED("LEGO Marvel's Avengers", kLegoAvengersNames, kLegoAvengersIds),
        LUNAR_OWNED_SEED("Life is Strange", kLisNames, kLisIds),
        LUNAR_OWNED_SEED("Madden NFL 21", kMadden21Names, kMadden21Ids),
        LUNAR_OWNED_SEED("Madden NFL 25", kMadden25Names, kMadden25Ids),
        LUNAR_OWNED_SEED("Grand Theft Auto VI", kGta6Names, kGta6Ids),
        LUNAR_OWNED_SEED("Marvel Rivals", kRivalsNames, kRivalsIds),
        LUNAR_OWNED_SEED("Overwatch 2", kOverwatchNames, kOverwatchIds),
        LUNAR_OWNED_SEED("Candy Crush Saga", kCandyCrushNames, kCandyCrushIds),
        {"AdVenture Capitalist", kAdCapNames, countof(kAdCapNames), nullptr, 0},
        LUNAR_OWNED_SEED("Little Nightmares II", kLn2Names, kLn2Ids),
        LUNAR_OWNED_SEED("The Matrix Awakens: An Unreal Engine 5 Experience", kMatrixNames, kMatrixIds),
        LUNAR_OWNED_SEED("Minecraft", kMinecraftNames, kMinecraftIds),
        LUNAR_OWNED_SEED("MultiVersus", kMultiVersusNames, kMultiVersusIds),
        LUNAR_OWNED_SEED("NBA 2K19", kNba2k19Names, kNba2k19Ids),
        LUNAR_OWNED_SEED("One Leaves", kOneLeavesNames, kOneLeavesIds),
        LUNAR_OWNED_SEED("PUBG: Battlegrounds", kPubgNames, kPubgIds),
        LUNAR_OWNED_SEED("Rec Room", kRecRoomNames, kRecRoomIds),
        LUNAR_OWNED_SEED("Red Dead Redemption 2", kRdr2Names, kRdr2Ids),
        LUNAR_OWNED_SEED("Resident Evil Re:Verse", kReVerseNames, kReVerseIds),
        LUNAR_OWNED_SEED("Roblox", kRobloxNames, kRobloxIds),
        LUNAR_OWNED_SEED("Rocket League", kRocketLeagueNames, kRocketLeagueIds),
        LUNAR_OWNED_SEED("Rogue Company", kRogueCompanyNames, kRogueCompanyIds),
        LUNAR_OWNED_SEED("Saints Row: Boss Factory", kBossFactoryNames, kBossFactoryIds),
        LUNAR_OWNED_SEED("Saints Row: The Third", kSr3Names, kSr3Ids),
        LUNAR_OWNED_SEED("The Sims 4", kSims4Names, kSims4Ids),
        LUNAR_OWNED_SEED("SMITE", kSmiteNames, kSmiteIds),
        LUNAR_OWNED_SEED("SpongeBob SquarePants: Battle for Bikini Bottom - Rehydrated", kSpongeBobNames, kSpongeBobIds),
        LUNAR_OWNED_SEED("Vigor", kVigorNames, kVigorIds),
    };
#undef LUNAR_OWNED_SEED

    const std::string product = storeKey(title.product_id);
    const std::string compact_name = compactOwnedName(title.name);
    const bool named = !compact_name.empty() && compact_name != compactOwnedName(title.title_id) &&
        compact_name != compactOwnedName(title.product_id);
    for (const auto& entry : kSeed) {
        if (!product.empty()) {
            for (size_t i = 0; i < entry.product_count; ++i)
                if (product == entry.product_ids[i]) return true;
        }
        if (!named) continue;
        for (size_t i = 0; i < entry.alias_count; ++i) {
            const std::string alias = compactOwnedName(entry.aliases[i]);
            if (alias.empty()) continue;
            if (compact_name == alias) return true;
            if (compact_name.size() > alias.size() &&
                compact_name.compare(0, alias.size(), alias) == 0 &&
                ownedEditionSuffix(compact_name.substr(alias.size())))
                return true;
        }
    }
    return false;
}

inline size_t ownedSeedTitleCount() { return 63; }

inline void applyOwnedSeed(std::vector<CloudTitle>& titles) {
    for (auto& title : titles) {
        if (ownedSeedMatch(title)) title.ownership = Ownership::Yes;
    }
}

} // namespace lunar::api
