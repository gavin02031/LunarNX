#pragma once
#ifdef __SWITCH__

#include <borealis.hpp>

#include <string>
#include "local_wallpaper.h"

namespace lunar::ui {

struct UiPalette {
    NVGcolor background;
    NVGcolor surface;
    NVGcolor surface_alt;
    NVGcolor card;
    NVGcolor card_muted;
    NVGcolor accent;
    NVGcolor accent_soft;
    NVGcolor text;
    NVGcolor text_muted;
    NVGcolor border;
    NVGcolor success;
    NVGcolor warning;
    NVGcolor error;
    NVGcolor stream_overlay;
};

void installLunarTheme();
int accentIndex();
NVGcolor accentColor(int index);
inline constexpr char kOrbitWallpaper[] = "lunar:orbit";
inline constexpr char kAuroraWallpaper[] = "lunar:aurora";
inline constexpr char kDuskWallpaper[] = "lunar:dusk";
inline constexpr char kMidnightWallpaper[] = "lunar:midnight";
inline constexpr char kPrismWallpaper[] = "lunar:prism";
inline constexpr char kTideWallpaper[] = "lunar:tide";
inline constexpr char kAccentWallpaper[] = "lunar:accent";
inline bool isBuiltinWallpaper(const std::string& id) {
    return id == kOrbitWallpaper || id == kAuroraWallpaper || id == kDuskWallpaper ||
        id == kMidnightWallpaper || id == kAccentWallpaper || id == kPrismWallpaper || id == kTideWallpaper;
}
constexpr int kAccentCount = 12;
bool saveAppearance(int index, const std::string& wallpaper);
const std::string& wallpaperUrl();
const UiPalette& uiPalette();
void setDashboardVisualPreferences(bool motion, int dim);
bool dashboardMotionEnabled();
int dashboardDimPercent();

brls::Box* makeUiCard(brls::Axis axis = brls::Axis::COLUMN);
brls::Box* makeFlatSection(const std::string& title,
                           const std::string& subtitle = "");
void addFlatRow(brls::Box* section, brls::View* row);
brls::Box* makeSectionHeader(const std::string& title,
                             const std::string& subtitle = "");
brls::Label* makeMutedLabel(const std::string& text, float font_size = 14);
void stylePrimaryButton(brls::Button* button);
void styleSecondaryButton(brls::Button* button);
void styleQuietButton(brls::Button* button);

brls::Box* makeAppFrame(const std::string& title,
                                brls::View* content);
enum class UiIcon {
    None,
    Home,
    Library,
    Recent,
    Controller,
    Resume,
    Console,
    Cloud,
    Search,
    Settings,
    Info,
    Account,
    People,
    Trophy,
    Message,
    Link,
    SignOut,
};
brls::Button* makeSidebarButton(const std::string& label, bool active = false,
                                UiIcon icon = UiIcon::None);
void setSidebarButtonActive(brls::Button* button, bool active);
brls::Box* makePageHeading(const std::string& title,
                           const std::string& subtitle = "");

brls::Box* makeGuideHeader(const std::string& title);

class GuidePanel final : public brls::Box {
public:
    GuidePanel() : Box(brls::Axis::COLUMN) {}
    void draw(NVGcontext* vg, float x, float y, float width, float height,
              brls::Style style, brls::FrameContext* ctx) override;
};

class ConsoleGlyphView : public brls::View {
public:
    ConsoleGlyphView(std::string console_type, bool online);

    void draw(NVGcontext* vg, float x, float y, float width, float height,
              brls::Style style, brls::FrameContext* ctx) override;

private:
    std::string console_type_;
    bool online_ = false;
};

} // namespace lunar::ui
#endif
