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


def method_body(source: str, signature: str, next_signature: str) -> str:
    start = source.find(signature)
    require(start >= 0, f"missing method: {signature}")
    end = source.find(next_signature, start)
    require(end > start, f"missing method boundary after: {signature}")
    return source[start:end]


def main() -> None:
    loading_header = read("src/ui/stream_loading_activity.h")
    loading_source = read("src/ui/stream_loading_activity.cpp")
    main_header = read("src/ui/main_activity.h")
    main_source = read("src/ui/main_activity.cpp")
    cloud_model = read("src/ui/cloud_library_model.cpp")
    cloud_card = read("src/ui/cloud_game_card.cpp")
    grid_navigation = read("src/ui/grid_navigation.h")
    controller_header = read("src/app/stream_controller.h")
    controller_source = read("src/app/stream_controller.cpp")
    api_source = read("src/api/xbox_api_client.cpp")
    poster_header = read("src/ui/poster_loader.h")
    poster_source = read("src/ui/poster_loader.cpp")

    require("https://www.xbox.com/cloud-gaming" in main_source and "CloudPlaytimeActivity" in main_source and
            "openCloudPlaytime" in main_header,
            "cloud playtime must hand off to the official Xbox site")
    require("void MainActivity::openLibraryStatus()" in main_source and "return title.owned();" in main_source,
            "the library status must count only confirmed direct ownership")
    hub = main_source.split("class HubAction final",1)[1].split("// Account artwork",1)[0]
    require("bool isTranslucent() override { return true; }" in hub and
            "hero->setHeight(panelHeight)" in hub and "panelRoot->addView(hero)" in hub and
            "root->addView(hero)" not in hub and "panelRoot->setDefaultFocusedIndex(1)" in hub,
            "the game popup must preserve the underlying activity and constrain its art")
    require("setHideHighlight(true)" in hub and "nvgRoundedRect" in hub and
            "bar->setDefaultFocusedIndex(0)" in hub and "ScrollingFrame" not in hub,
            "game hub must paint focus on the action tile")
    require("QrCodeView" not in hub and "gallery(stats" in hub and "gallery(store" in hub
            and "FocusDirection::UP" in hub and "fetchAddons" in hub and "hubImage(recent" in hub,
            "game hub must navigate to illustrated achievement and add-on galleries")
    require("inventory.xboxlive.com/users/me/inventory" in controller_source and
            "expandSatisfyingEntitlements=false" in controller_source,
            "library refresh should request only direct inventory")
    require("applyOwnedSeed" in controller_source and
            '#include "../api/owned_seed.h"' in controller_source,
            "library refresh must merge the photo owned-game seed without replacing inventory")
    require("openGameDetails(selected);" in main_source and
            "startCloudTitleStream(selected)" not in main_source and
            "startCloudTitleStream(game)" not in main_source and
            "startCloudTitleStream(title)" in main_source,
            "game selection must open details before Play")
    require("dashboard_prefs_.pins_only" in main_source and "promoteDashboardPin" in main_source,
            "the Home shelf must honor local pin layout preferences")
    require("cloud_filter_ != CloudLibraryFilter::Catalog && (cloud_filter_ == CloudLibraryFilter::All || !cloud_search_query_.empty())" in main_source,
            "empty filtered searches must offer the full catalog")
    require("https://api.github.com/repos/gavin02031/Xphere/releases/latest" in main_source,
            "new updates must use the renamed repository")

    require("acknowledgeFailure" in loading_header + loading_source,
            "stream startup failures must wait for explicit acknowledgement")
    require("failure_pending_" in loading_header and
            "error_card_" in loading_header,
            "the loading activity must retain a visible failure card")
    failure_body = method_body(
        loading_source,
        "void StreamLoadingActivity::handleConnectionResult",
        "void StreamLoadingActivity::showFailure")
    require("finish(StreamLaunchResult::Failed" not in failure_body and
            "returnToMain();" not in failure_body,
            "a failed connection must not immediately return to MainActivity")
    require("ControllerButton::BUTTON_X" in loading_source and
            "ControllerButton::BUTTON_Y" in loading_source,
            "common controller buttons must acknowledge the failure prompt")

    require("setListLoading" in main_header + main_source and
            "ProgressSpinner" in main_source,
            "Xbox and xCloud fetches must show an inline loading card")
    require("setFetchControlsEnabled" in main_header + main_source and
            "ButtonState::DISABLED" in main_source,
            "fetch controls must be disabled while a request is running")
    require("used_cached_fallback" in main_source,
            "live refresh fallback must be reported as cached data")
    require("restoreCloudTitlesFromCache" in controller_header + controller_source,
            "the controller must expose a cache-only cloud library restore")
    cloud_source_body = method_body(
        main_source,
        "brls::View* MainActivity::createContentView",
        "void MainActivity::onResume")
    require("restoreCloudTitlesFromCache" in cloud_source_body,
            "entering xCloud must restore the disk cache without networking")
    require("fetchCloudTitles(true)" in main_source,
            "Refresh Library must remain an explicit live refresh")

    recent_index = api_source.find("recent_raw = getRecentCloudTitles")
    new_index = api_source.find("auto new_ids = getNewCloudProductIds")
    hydrate_index = api_source.find("hydrateCatalogProducts(hydrate_ids")
    require(0 <= recent_index < hydrate_index and 0 <= new_index < hydrate_index,
            "recent and new title IDs must be known before catalog hydration")
    require("kMaxCatalogHydrate = 80" in api_source,
            "one catalog request should cover recent, new, and first-screen titles")
    require("large_covers_ ? 4 : 6" in main_source and "start += columns" in main_source and
            "cloud_visible_limit_ = 20" in main_header,
            "the cloud library must use a bounded four- or six-column, 20-item grid")
    require("new CloudGameCard" in main_source and
            "PosterLoader::instance().load" in cloud_card,
            "cloud cards must own bounded poster loading")
    require('setImageFromRes("img/platform/xbox.png")' in cloud_card,
            "cloud cards must retain an Xbox placeholder when cover loading fails")
    require("selectCatalogTile(child)" in api_source,
            "catalog hydration must prefer square artwork and fall back to posters")
    require("image->setWidth(cover_size)" in cloud_card and
            "image->setHeight(cover_size)" in cloud_card and
            "ImageScalingType::FIT" in cloud_card,
            "library covers must respect the source aspect ratio in square tiles")
    require('setImageFromRes("img/platform/xbox.png");\n    image->setFreeTexture(true)' not in cloud_card,
            "a card must not claim ownership of the shared Xbox placeholder texture")
    require("replacePosterTexture" in poster_source and
            poster_source.find("image->setFreeTexture(false)") <
            poster_source.find("image->setImageFromMem") <
            poster_source.find("image->setFreeTexture(true)"),
            "poster replacement must preserve the shared placeholder before owning the new texture")
    require("CloudLibraryFilter::Recent" in cloud_model and
            "CloudLibrarySort::RecentFirst" in cloud_model,
            "cloud filtering and sorting must remain in the testable model")
    for tab in ("cloud_all_tab_", "cloud_recent_tab_", "cloud_new_tab_"):
        require(tab in main_header + main_source,
                f"cloud category must be a directly focusable tab: {tab}")
    require("cloud_filter_ = CloudLibraryFilter::Recent" in main_header and
            main_source.find("add_cloud_tab(cloud_all_tab_") <
            main_source.find("add_cloud_tab(cloud_recent_tab_") <
            main_source.find("add_cloud_tab(cloud_new_tab_"),
            "cloud tabs default to Recently played, with Owned games first in the sidebar")
    require("stepCloudTab(-1)" in main_source and
            "stepCloudTab(1)" in main_source,
            "ZL/ZR must switch directly between cloud category tabs")
    rebuild_body = method_body(
        main_source,
        "void MainActivity::rebuildCloudList()",
        "void MainActivity::refreshCloudTitles")
    safe_replace_body = method_body(
        main_source,
        "void MainActivity::prepareConsoleListForReplacement(",
        "void MainActivity::confirmSignOut")
    require("prepareConsoleListForReplacement(selected_tab)" in rebuild_body and
            "console_list_->isChildFocused()" in safe_replace_body and
            "giveFocus(stable_focus)" in safe_replace_body,
            "rebuilding a cloud tab must hand focus off before deleting cards")
    require("giveFocus(cloud_search_btn_)" not in rebuild_body,
            "tab changes must not force focus back to Search")
    for button in ("BUTTON_Y", "BUTTON_LT", "BUTTON_RT", "BUTTON_X"):
        require(button in main_source,
                f"cloud library controller shortcut missing: {button}")
    for english_hint in ('"Back"', '"Search"', '"Previous tab"',
                         '"Next tab"', '"More / Refresh"'):
        require(english_hint not in main_source,
                f"bottom action hint must not be hard-coded in English: {english_hint}")
    require(main_source.count("}, true, false);") >= 4,
            "secondary cloud shortcuts must remain functional without crowding the hint bar")

    require("posterThumbnailUrl" in poster_source and
            "store-images.s-microsoft.com" in poster_source,
            "Microsoft Store covers must use a bounded thumbnail URL")
    for parameter in ("w=240", "q=80", "format=jpg"):
        require(parameter in poster_source,
                f"poster thumbnail URL is missing {parameter}")
    require(poster_source.find("posterThumbnailUrl") <
            poster_source.find("http.get("),
            "poster URL must be resized before the HTTP request")
    require("kPosterMemoryCacheLimit = 8 * 1024 * 1024" in poster_source and
            "findCachedPosterLocked" in poster_source and
            "cachePosterLocked" in poster_source,
            "poster loading must reuse a bounded in-memory cache")
    require("g_queue.size() >= 32" not in poster_source,
            "loading more than 32 games must not discard leading poster jobs")
    require("void runQueueWorker()" in poster_source and
            "while (true)" in poster_source and
            "finishAndContinue" not in poster_source,
            "one persistent worker must drain a poster batch without racing detached thread teardown")
    require(poster_source.count('startNetworkWorker(\n        "poster-load"') == 1,
            "poster loading must not create one detached worker per cover")
    require("kMaximumPosterBytes = 1024 * 1024" in poster_source,
            "resized covers may use up to one MiB without accepting full-size images")
    require("kPosterDiskCacheLimit = 128 * 1024 * 1024" in poster_source and
            "readDiskPoster" in poster_source and
            "writeDiskPoster" in poster_source and
            'temporary = path + ".tmp"' in poster_source,
            "poster loading must use a bounded, atomic SD-card cache")
    require("cloud_page_start_ += 20" in main_source and
            "std::vector<api::CloudTitle> page_items" in main_source and
            "appendCloudCards(page_items, 0)" in main_source,
            "pagination must keep only one 20-card page mounted at a time")
    require("setContentOffsetY(0, false)" in main_source and
            "attachCloudPreviousButton" not in main_source,
            "forward pagination must reset stale scroll offset without a top previous-page control")
    require("CloudPageSentinel" in main_source and
            "loadPreviousCloudTitles" in main_source and
            "attachCloudPreviousSentinel" in main_source,
            "the bounded cloud window must navigate continuously in both directions")
    require("wireVerticalGridNavigation" in grid_navigation and
            "setCustomNavigationRoute" in grid_navigation and
            "rewireCloudNavigation" in main_source,
            "cloud rows must use explicit vertical focus routes")
    require("cloud_navigation_rows_.push_back" in main_source,
            "every appended card row must participate in focus routing")
    require('brls::getStr("lunarnx/main/cloud_grid_hint")' not in main_source and
            '"lunarnx/main/sort_by"' in main_source,
            "the grid must avoid duplicate controller hints and distinguish sorting from tabs")
    require("makeSectionHeader(" not in rebuild_body,
            "the selected cloud tab must not be repeated as a section heading")

    require("using BatchId = uint32_t" in poster_header and
            "beginBatch" in poster_header,
            "poster loading must expose a generation-scoped batch API")
    begin_batch_body = method_body(
        poster_source,
        "PosterLoader::BatchId PosterLoader::beginBatch()",
        "void PosterLoader::load")
    require("g_queue" in begin_batch_body and
            "ptrUnlock" in begin_batch_body,
            "starting a new poster batch must unlock and cancel queued views")
    load_body = method_body(
        poster_source,
        "void PosterLoader::load",
        "void PosterLoader::clear")
    batch_guard = load_body.find("batch != g_batch")
    pointer_lock = load_body.find("view->ptrLock()")
    queue_insert = load_body.find("g_queue.push_back")
    require(0 <= batch_guard < pointer_lock < queue_insert,
            "poster views must be generation-checked and locked before queueing")
    require("isBatchCurrent" in poster_source and
            poster_source.find("isBatchCurrent") <
            poster_source.find("image->setImageFromMem"),
            "stale poster callbacks must not write to replaced image views")
    require("poster_batch" in main_source and
            "PosterLoader::BatchId poster_batch" in cloud_card,
            "cloud cards must retain the originating poster batch")

    main_destructor = method_body(
        main_source,
        "MainActivity::~MainActivity()",
        "brls::View* MainActivity::createContentView")
    require("PosterLoader::instance().beginBatch()" in main_destructor,
            "destroying MainActivity must invalidate queued poster callbacks")

    for signature, next_signature in (
        ("void MainActivity::showHome()",
         "void MainActivity::refreshShelf()"),
        ("void MainActivity::setConsoleListMessage",
         "void MainActivity::setListLoading"),
        ("void MainActivity::setListLoading",
         "void MainActivity::setFetchControlsEnabled"),
        ("void MainActivity::rebuildCloudList()",
         "void MainActivity::refreshCloudTitles"),
    ):
        body = method_body(main_source, signature, next_signature)
        require(body.find("PosterLoader::instance().beginBatch()") <
                body.find("prepareConsoleListForReplacement("),
                f"{signature} must invalidate poster jobs before clearing views")
    require("console_list_->clearViews()" in safe_replace_body and
            "cloud_navigation_rows_.clear()" in safe_replace_body,
            "centralized list replacement must clear views and stale navigation pointers")

    shelf = method_body(main_source, "void MainActivity::refreshShelf()",
                        "brls::View* MainActivity::createContentView")
    require(0 <= shelf.find("beginBatch()") < shelf.find("shelf_->clearViews()"),
            "Home must cancel pending images before releasing covers")
    require("startConsoleStream" not in main_source and
            "openPlayStation" not in read("src/ui/platform_activity.cpp"),
            "only cloud games may be launched")
    print("xCloud library UX tests passed")


if __name__ == "__main__":
    main()
