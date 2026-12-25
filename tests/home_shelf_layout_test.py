#!/usr/bin/env python3
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def require(condition: bool, message: str) -> None:
    if not condition:
        raise SystemExit(f"FAIL: {message}")


def read(path: str) -> str:
    file_path = ROOT / path
    require(file_path.exists(), f"missing {path}")
    return file_path.read_text()


def main() -> None:
    channels = read("src/ui/home_channels.h")
    main_source = read("src/ui/main_activity.cpp")
    game_art = read("src/ui/game_art.h")
    loading = read("src/ui/stream_loading_activity.cpp")

    require("homeSlotWidth = 114" in channels and "homeGameSlots = 8" in channels,
            "Home must use integer Yoga slots and reserve the last tile for My games & apps")
    require("homePitch=float(homeSlotWidth+homeGap)" in channels,
            "paint pitch must match the integer Yoga slot stride")
    require("(1144.f+homeGap)/homeSlots" not in channels,
            "float slot widths overflowed the 1144px shelf and exploded Yoga layout")
    require("homeSlotWidth*int(homeSlots)+homeGap*int(homeSlots-1)<=1280-2*68" in channels,
            "integer Home slots plus gaps must fit the padded 1280px shelf")

    tile = main_source.split("class HomeGameTile final", 1)[1].split("class HomeLibraryTile", 1)[0]
    library = main_source.split("class HomeLibraryTile final", 1)[1].split("class DashboardLink", 1)[0]
    require("setWidth(homeSlotWidth)" in tile and "setShrink(0)" in tile,
            "Home game tiles must keep a fixed integer width and refuse Yoga flex-shrink")
    require("setWidth(homeSlotWidth)" in library and "setShrink(0)" in library,
            "My games & apps collage must use the same non-shrinking Home slot")
    require("shelf_->setWidth(1144)" in main_source and "shelf_->setShrink(0)" in main_source,
            "Home shelf must keep an explicit 1144px width so sibling tiles stay on screen")
    require("new HomeLibraryTile(" in main_source and "my_games_apps" in main_source,
            "Home recent row must end with the My games & apps collage tile")
    require("homeGameSlots" in main_source and "home_slot_<pageCount" in main_source,
            "Home paging and quick-play must ignore the trailing library collage slot")

    require("wallpaper_ ? 176.f" in game_art and "nvgRGBA(8,8,10,wallpaper_ ? 214 : 28)" in game_art,
            "Home hero art needs a stronger charcoal top scrim that fades out by ~176px")
    require("y+h*(wallpaper_ ? .50f : .70f)" in game_art and
            "nvgRGBA(8,8,10,wallpaper_ ? 204 : 210)" in game_art,
            "Home hero art needs a lower scrim behind the recent row and promo cards")
    require("y+176.f" in main_source and "nvgRGBA(8,8,10,214)" in main_source,
            "fallback Home wallpaper must keep the same readable top scrim")
    require("class HomeFocusCaption final" in main_source and
            "ellipsizeToWidth" in main_source and
            "guide_visible_ && *guide_visible_" in main_source,
            "focused Home titles must sit above the recent row, ellipsize, and hide under the Guide")
    require("nvgText(vg, left + size_ * .5f, top + size_ - 18, title_.c_str()" not in tile,
            "focused Home tiles must never draw an overflowing title across the bottom badges")
    require("caption_->setVisibility(brls::Visibility::GONE)" in tile,
            "Home tile caption labels must stay hidden so they cannot collide with X|S badges")

    promo = main_source.split("auto link = [this, links, &index]", 1)[1].split("home_->addView(links);", 1)[0]
    require("caption->setSingleLine(true)" in promo and "makeMutedLabel(title, 15)" in promo,
            "promo card titles must stay on one line")
    require("setPadding(14, 12, 12, 12)" in promo,
            "promo cards need slightly tighter horizontal padding so titles fit")

    require('name->setGrow(1); name->setWidth(0);' in main_source,
            "Game Hub title must shrink inside the header row instead of overflowing")
    require("art->setHeight(228)" in main_source and "mark->setHeight(40)" in main_source,
            "Game Hub poster and mark-owned button must fit the 334px cover panel")
    require("progress_->setWidth(brls::Application::ORIGINAL_WINDOW_WIDTH)" in loading and
            "progress_->setShrink(0)" in loading,
            "cloud launch progress must keep a full-width non-shrinking track")

    print("Home shelf layout tests passed")


if __name__ == "__main__":
    main()
