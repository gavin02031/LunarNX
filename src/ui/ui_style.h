#pragma once
#ifdef __SWITCH__

#include <borealis.hpp>

#include <string>
#include <functional>
#include <chrono>
#include <utility>
#include <vector>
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
void selectProfileAppearance(const std::string& path);
inline constexpr char kRibbonWallpaper[] = "lunar:ribbon";
inline constexpr char kOrbitWallpaper[] = "lunar:orbit";
inline constexpr char kAuroraWallpaper[] = "lunar:aurora";
inline constexpr char kDuskWallpaper[] = "lunar:dusk";
inline constexpr char kMidnightWallpaper[] = "lunar:midnight";
inline constexpr char kPrismWallpaper[] = "lunar:prism";
inline constexpr char kTideWallpaper[] = "lunar:tide";
inline constexpr char kAccentWallpaper[] = "lunar:accent";
inline bool isBuiltinWallpaper(const std::string& id) {
    return id == kRibbonWallpaper || id == kOrbitWallpaper || id == kAuroraWallpaper || id == kDuskWallpaper ||
        id == kMidnightWallpaper || id == kAccentWallpaper || id == kPrismWallpaper || id == kTideWallpaper;
}
constexpr int kAccentCount = 12;
bool saveAppearance(int index, const std::string& wallpaper);
const std::string& wallpaperUrl();
const UiPalette& uiPalette();
void setDashboardVisualPreferences(bool motion, int dim);
bool dashboardMotionEnabled();
int dashboardDimPercent();

// Series X|S focus: white ring, inner gap, optional accent glow.
void drawXboxFocusRing(NVGcontext* vg, float x, float y, float width, float height,
                       float radius, bool circular = false);
// Home and library tiles: accent-colored ring with an inner gap, matching My color.
void drawXboxAccentFocusRing(NVGcontext* vg, float x, float y, float width, float height,
                             float radius, bool circular = false);
void drawXboxButtonBadge(NVGcontext* vg, float cx, float cy, float radius, const char* label);
void drawXboxTileShadow(NVGcontext* vg, float x, float y, float width, float height, float radius);
const char* uiFontFace();
std::string formatGamerscore(const std::string& raw);
std::string ellipsizeToWidth(NVGcontext* vg, const std::string& text, float max_width);

// Compact Series X hint strip: circular A/B/X/Y badges plus short labels.
class HintLegend final : public brls::Box {
public:
    HintLegend();
    void setItems(std::vector<std::pair<std::string, std::string>> items);
    void setActionHint(const std::string& action);
    void draw(NVGcontext* vg, float x, float y, float width, float height,
              brls::Style style, brls::FrameContext* ctx) override;
private:
    std::vector<std::pair<std::string, std::string>> items_;
};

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
void styleXboxPill(brls::Button* button);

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
    Store,
    Bell,
    SignOut,
    Filter,
    Check,
};
brls::Button* makeSidebarButton(const std::string& label, bool active = false,
                                UiIcon icon = UiIcon::None);
void setSidebarButtonActive(brls::Button* button, bool active);
void setSidebarAccentEdge(brls::Button* button, bool right_edge);
void setSidebarTabStyle(brls::Button* button, bool underline);
brls::Button* makeSettingsTile(const std::string& label, UiIcon icon);

// Shared controller-first settings grid. Detail panes stay alive until
// the activity closes, so switching categories never discards edits.
class SettingsDeck final : public brls::Box {
public:
    SettingsDeck();
    void addTile(const std::string& label, UiIcon icon, std::function<bool()> action);
    void addSection(const std::string& label, const std::string& subtitle,
                    UiIcon icon, brls::Box* controls);
    bool backToMenu();
private:
    brls::Button* appendTile(const std::string& label, UiIcon icon);
    brls::Box* menu_ = nullptr;
    brls::Box* row_ = nullptr;
    brls::Box* active_ = nullptr;
    brls::Button* return_focus_ = nullptr;
    std::vector<std::vector<brls::View*>> routes_;
};
brls::Box* makePageHeading(const std::string& title,
                           const std::string& subtitle = "");

brls::Box* makeGuideHeader(const std::string& title);

class GuidePanel final : public brls::Box {
    std::chrono::steady_clock::time_point opened_{};
public:
    void restartEntrance() {opened_={};}
    explicit GuidePanel(brls::Axis axis = brls::Axis::COLUMN) : Box(axis) {}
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
