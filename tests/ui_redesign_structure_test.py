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
    main_entry = read("src/main.cpp")
    create_window = main_entry.find('brls::Application::createWindow("Xphere")')
    set_dark_theme = main_entry.find("setThemeVariant(brls::ThemeVariant::DARK)")
    require(create_window >= 0, "main must create the Borealis window")
    require(set_dark_theme > create_window,
            "dark theme must be selected after createWindow to avoid Switch startup crashes")
    style_header = read("src/ui/ui_style.h")
    style_source = read("src/ui/ui_style.cpp")
    auth_source = read("src/ui/auth_activity.cpp")
    platform_source = read("src/ui/platform_activity.cpp")
    main_source = read("src/ui/main_activity.cpp")
    main_header = read("src/ui/main_activity.h")
    settings_header = read("src/ui/stream_settings_activity.h")
    settings_source = read("src/ui/stream_settings_activity.cpp")
    loading_source = read("src/ui/stream_loading_activity.cpp")
    ps_source = read("src/ui/ps_activity.cpp")
    ps_settings_source = read("src/ui/ps_settings_activity.cpp")
    psn_login_source = read("src/ui/psn_login_activity.cpp")
    registration_source = read("src/ui/ps_registration_activity.cpp")
    about_source = read("src/ui/about_activity.cpp")
    mapping_source = read("src/ui/button_mapping_activity.cpp")
    stream_overlay = read("src/ui/stream_overlay.cpp")
    perf_overlay = read("src/ui/perf_overlay.cpp")
    stream_view = read("src/ui/stream_view.cpp")
    switch_makefile = read("Makefile.switch")

    require("installLunarTheme" in main_entry,
            "application startup must install the shared LunarNX theme")
    require("struct UiPalette" in style_header and
            "Theme::getDarkTheme" in style_source and
            "Theme::getLightTheme" in style_source,
            "shared UI style must support Borealis light and dark themes")
    for color in (
        "nvgRGB(18, 18, 18)", "nvgRGB(24, 24, 24)",
        "nvgRGB(36, 36, 36)", "nvgRGB(116, 210, 54)",
        "nvgLerpRGBA(p.accent", "nvgRGB(176, 176, 176)",
        "nvgRGB(58, 58, 58)",
    ):
        require(color in style_source, f"approved UI token missing: {color}")
    require("makeFlatSection" in style_header and "addFlatRow" in style_header,
            "flat sections and divider rows must be reusable")
    require("class SidebarButton" in style_source and
            "nvgRect(vg, x, y, 5, height)" in style_source,
            "active sidebar items need the left-edge accent bar")
    require("enum class UiIcon" in style_header and
            "UiIcon::Search" in main_source and "UiIcon::Cloud" in ps_source,
            "sidebar navigation must use local vector icons")
    require('makeSidebarButton(brls::getStr(cloudLibraryFilterKey(filter)), false, UiIcon::None)' in main_source,
            "library tabs must be constructed with labels to avoid centered icons overlapping text")
    require("PosterLoader::instance().preview(art, entry.cover)" in main_source and
            "guide->recent.push_back" in main_source,
            "Guide recent game shortcuts must restore artwork")
    guide = main_source.split("class Guide final", 1)[1].split("void MainActivity::applyWallpaper", 1)[0]
    require("rail = new brls::Box(brls::Axis::ROW)" in guide and "panel->setWidth(386)" in guide and
            "tabs_.resize(6)" in guide and "shortcuts->addView(icon)" in guide and
            "addProfileCard()" in guide and "makeGamerpic(110)" in guide and
            "guide_controls_basic" in guide and "addDivider(content)" in guide,
            "Guide must use its horizontal tabs and shortcut dock, real account summary and contextual footer")
    chat = main_source.split("class ConversationActivity final", 1)[1].split("class Guide final", 1)[0]
    require("dock->setWidth(380)" in chat and "shade->setPadding(21,32,0,126)" in chat and
            "new GuidePanel()" not in chat and "last_bubble_ = nullptr" in chat and
            "BUTTON_Y" in chat and "draft_focus_" in chat,
            "conversation must match the fixed guide and preserve safe message focus")
    require("kAccentCount = 12" in style_header and "isBuiltinWallpaper(url)" in style_source and
            "class WallpaperPreview" in main_source and "drawBuiltinWallpaper" in main_source and
            "isBuiltinWallpaper(wallpaperUrl())" in main_source,
            "appearance must persist built-in wallpapers and render previews")
    require("AccountPage::ProfileDetails" in main_source and "recent_unlocked" in main_source and
            "recent_score" in main_source and "row.description" in main_source,
            "profile must present real account and recent achievement information")
    require("request_->store(false)" in guide and "!alive->load() || !request->load()" in guide,
            "Guide social requests must cancel when their tab is replaced")
    require("UiIcon::Trophy" in main_source and "UiIcon::People" in main_source,
            "Guide account tabs must use distinct icons")
    require("content_title_->setHeight(42)" in main_source and
            "content_subtitle_->setHeight(25)" in main_source,
            "library title and controls must have independent height")
    require("class ProfileActivity" in main_source and "openProfile()" in main_source and
            "makeAccountRow" in main_source, "real profile and account artwork must remain reachable")
    require("ConsoleGlyphView" in style_header,
            "Remote Play cards need a code-native console identity view")

    require('#include "ui_style.h"' in auth_source,
            "authentication page must use the shared visual system")
    require('"lunarnx/auth/tagline"' in auth_source and
            '"lunarnx/auth/sign_in"' in auth_source,
            "authentication page must use the approved branded hierarchy")
    for name, source in (
        ("platform", platform_source),
        ("PlayStation", ps_source), ("global settings", settings_source),
        ("PS settings", ps_settings_source), ("Xbox auth", auth_source),
        ("PSN login", psn_login_source), ("PS registration", registration_source),
        ("About", about_source), ("button mapping", mapping_source),
    ):
        require("makeAppFrame" in source,
                f"{name} Activity must use the shared AppletFrame shell")

    deck = read("src/ui/ui_style.cpp").split("SettingsDeck::SettingsDeck", 1)[1]
    appearance = main_source.split("class AppearanceActivity final", 1)[1].split("struct DashboardEntry", 1)[0]
    require("new SettingsDeck()" in settings_source and "new SettingsDeck()" in appearance and
            "makeSettingsTile(entry.label, entry.icon)" in main_source and
            "makeSettingsTile(label, icon)" in deck,
            "dashboard, stream and appearance settings share the wide tile style")
    require("backToMenu()" in settings_source and "backToMenu()" in appearance and
            "giveFocus(return_focus_)" in deck and "wireVerticalGridNavigation(routes_)" in deck,
            "category navigation must restore focus and preserve the page state")
    require('addSection(brls::getStr("lunarnx/dashboard/color")' in appearance and
            'addSection(brls::getStr("lunarnx/dashboard/wallpaper")' in appearance and
            'addTile(brls::getStr("lunarnx/dashboard/game_wallpaper")' in appearance and
            'addTile(brls::getStr("lunarnx/dashboard/home_preferences")' in appearance,
            "personalization retains all four paths with independent color and wallpaper panes")
    gradient = read("src/ui/ui_style.cpp").split("void GuidePanel::draw", 1)[1].split("static bool dashboardMotion", 1)[0]
    require("new GuidePanel()" in guide and
            "nvgLerpRGBA(base, uiPalette().accent" in gradient and
            "nvgLinearGradient" in gradient and
            "rich" in gradient and
            ".05f" not in gradient and
            "height * .34f" in gradient,
            "Guide backdrop must restore the Series X bottom-up accent gradient")
    require("styleXboxPill" in style_header and "styleXboxPill(button)" in main_source and
            "kRecentColumns = 6" in main_source and
            'score->setText(profile.gamerscore + " G")' in main_source,
            "My profile must use Series X action pills, a full-width recent grid and Gamerscore G")
    require("drawXboxFocusRing" in style_header and "drawXboxButtonBadge" in style_source and
            "drawXboxFocusRing" in main_source and 'uiFontFace()' in style_source and
            'return "regular"' in style_source,
            "dashboard focus must use the shared Series X ring and Guide button badges")
    require("drawXboxAccentFocusRing" in style_header and "drawXboxAccentFocusRing" in main_source,
            "Home and library tiles must use the accent-colored Series X focus ring")
    require("lunarnx/dashboard/game_pass" in main_source and
            "lunarnx/dashboard/browse_catalog" in main_source and
            "lunarnx/dashboard/my_games_apps" in main_source and
            "lunarnx/loading/launching_cloud" in loading_source,
            "Home, promo cards and cloud launch must use the Series X labels")
    require("class ProfileHero" in main_source and "class ProfilePortrait" in main_source and
            "UiIcon::Trophy" in main_source and "G  " in main_source,
            "profile must use the full-width Series X hero, portrait ring and tab bar")
    require("class HintLegend" in style_header and "new HintLegend()" in main_source and
            "dashboardThumbnailUrl(value.image)" in main_source,
            "Game Hub, Settings and conversation hints must use circular button badges")
    require("users/batch/profile/settings" in read("src/app/stream_controller.cpp"),
            "inbox rows missing gamerpics must resolve Xbox Live profile pictures")
    require("class StreamSettingsActivity : public brls::Activity" in settings_header,
            "stream settings must live in a dedicated Activity")
    require("SelectorCell" in settings_source and "BooleanCell" in settings_source,
            "settings page must use controller-friendly Borealis cells")
    require("SelectorCell" in settings_source and "BooleanCell" in settings_source,
            "settings must retain controller-first selectable rows")
    require("SelectorCell" in ps_settings_source,
            "PlayStation settings must retain controller-first selectable rows")
    require("makeUiCard" not in mapping_source and
            "makeFlatSection" in mapping_source and "addFlatRow" in mapping_source,
            "button mapping must use the shared flat list hierarchy")
    require("ButtonMappingProfile::Xbox" in settings_source and
            "ButtonMappingProfile::PlayStation" in ps_settings_source,
            "settings must keep Xbox and PlayStation mapping profiles separate")
    require("StreamSettingsScope::Global" in platform_source and
            '"lunarnx/dashboard/stream"' in main_source and
            '"lunarnx/common/playstation_settings"' in ps_source,
            "navigation must make global Xbox and PlayStation settings scope explicit")
    require("StreamSettingsScope::Global" in platform_source and
            "scope_ != StreamSettingsScope::Xbox" in settings_source and
            '"lunarnx/common/xbox_settings"' in settings_source,
            "global settings must be semantically separate from Xbox stream settings")
    require("Console Type" in registration_source and
            "PlayStation 5" in registration_source and
            "PlayStation 4" in registration_source,
            "pairing flow must retain explicit console type selection context")
    require("pairing_card->setWidth(920)" in registration_source and
            "details->setWidth(500)" in registration_source and
            "btn->setMargins(4, 4, 4, 4)" in registration_source and
            "back_btn->setWidth(112)" in registration_source and
            "submit_btn->setWidth(112)" in registration_source,
            "PS pairing keypad must use an aligned two-column card layout")
    require('page_title->setText("PlayStation")' not in ps_source and
            'title->setText(brls::getStr("lunarnx/ps/login_title"))' not in psn_login_source and
            'intro_title->setText(brls::getStr("lunarnx/about/title"))' not in about_source,
            "AppletFrame pages must not repeat their page title inside content")
    require("new StreamSettingsActivity" in main_source,
            "MainActivity must navigate to the dedicated settings page")
    require("res_720_" not in main_header + main_source and
            "video_backend_btn_" not in main_header + main_source and
            "region_btn_" not in main_header + main_source,
            "home content must no longer contain inline stream settings controls")
    shelf = main_source.split("void MainActivity::refreshShelf()", 1)[1].split("brls::View* MainActivity::createContentView()", 1)[0]
    tile = main_source.split("class HomeGameTile final",1)[1].split("class HomeLibraryTile",1)[0]
    require("new HomeGameTile(" in shelf and "homePose(slot_,*selected_)" in tile and
            "setWidth(" not in tile.split("void onFocusGained()",1)[1] and
            "children[i]->setWidth" not in shelf and
            "setCustomNavigationRoute" not in shelf,
            "Home shelf must use fixed slots and never resize views or install neighbor routes during focus handling")
    require("setShrink(0)" in tile and "setWidth(homeSlotWidth)" in tile and
            "new HomeLibraryTile(" in shelf and "shelf_->setWidth(1144)" in main_source and
            "shelf_->setShrink(0)" in main_source,
            "Home recent row must keep integer Yoga slots, refuse flex-shrink, and end with My games & apps")
    require("class ConsoleSettings final" in main_source and
            "grid_->isChildFocused()" in main_source and
            "cloud_toolbar_ = new brls::Box(brls::Axis::ROW)" in main_source and
            "scroll_frame_ = scroll;\n    scroll->setHeight(0)" in main_source,
            "Settings must restore category focus and library cards must scroll below filters")
    require("DashboardLink" in main_source and "refreshShelf()" in main_source,
            "Home must provide a game shelf and dashboard links")

    require('#include "ui_style.h"' in loading_source,
            "stream startup page must share the LunarNX palette")
    require("new GameArt(false)" in loading_source and
            "new StreamView(ctrl, art)" in loading_source and
            "video_frames.load()" in stream_view,
            "launch artwork must bridge startup and video presentation")
    require("class PsConnectActivity" in ps_source and
            "root->setBackgroundColor" in ps_source,
            "PlayStation connection state must share the themed transient surface")
    require('#include "ui_style.h"' in stream_overlay + perf_overlay,
            "stream overlays must share the LunarNX palette")
    require("root->registerAction" in stream_view and
            "this->registerAction" not in stream_view,
            "stream actions must be registered on the available root view")
    require("setDetachedPosition" in stream_view and
            "quick_menu_->setDetachedPosition(50, 22)" in stream_view,
            "stream quick menu must open as a left Guide panel")

    require("src/ui/ui_style.cpp" in switch_makefile and
            "src/ui/stream_settings_activity.cpp" in switch_makefile,
            "Switch build must include the design system and settings Activity")

    print("UI redesign structure tests passed")


if __name__ == "__main__":
    main()
