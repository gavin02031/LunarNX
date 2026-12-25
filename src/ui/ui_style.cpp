#ifdef __SWITCH__
#include "ui_style.h"
#include "../app/installation_migration.h"
#include "grid_navigation.h"

#include <algorithm>
#include <utility>
#include <cstdio>
#include <cmath>
#include <fstream>
#include <string>
#include <sys/stat.h>

namespace lunar::ui {
namespace {

std::string profileAppearance;
const char* appearancePath() {
    static const auto legacy=lunar::app::dataPath("appearance.txt");
    return profileAppearance.empty()?legacy.c_str():profileAppearance.c_str();
}
int currentAccent = 0;
std::string wallpaper;

UiPalette kDarkPalette{
    .background = nvgRGB(18, 18, 18),
    .surface = nvgRGB(24, 24, 24),
    .surface_alt = nvgRGB(42, 42, 42),
    .card = nvgRGB(36, 36, 36),
    .card_muted = nvgRGB(48, 48, 48),
    .accent = nvgRGB(116, 210, 54),
    .accent_soft = nvgRGBA(28, 42, 18, 220),
    .text = nvgRGB(255, 255, 255),
    .text_muted = nvgRGB(176, 176, 176),
    .border = nvgRGB(58, 58, 58),
    .success = nvgRGB(76, 195, 138),
    .warning = nvgRGB(224, 169, 75),
    .error = nvgRGB(229, 96, 90),
    .stream_overlay = nvgRGBA(14, 14, 14, 238),
};

const UiPalette kLightPalette{
    .background = nvgRGB(236, 238, 239),
    .surface = nvgRGB(247, 248, 248),
    .surface_alt = nvgRGB(255, 255, 255),
    .card = nvgRGB(255, 255, 255),
    .card_muted = nvgRGB(228, 231, 232),
    .accent = nvgRGB(0, 137, 120),
    .accent_soft = nvgRGBA(0, 137, 120, 32),
    .text = nvgRGB(28, 30, 30),
    .text_muted = nvgRGB(99, 103, 104),
    .border = nvgRGB(202, 205, 206),
    .success = nvgRGB(28, 151, 86),
    .warning = nvgRGB(169, 117, 0),
    .error = nvgRGB(186, 43, 37),
    .stream_overlay = nvgRGBA(16, 16, 16, 230),
};

class SidebarButton final : public brls::Button {
public:
    explicit SidebarButton(UiIcon icon, bool icon_only) : icon_(icon), icon_only_(icon_only) {}
    void setActive(bool active) { active_ = active; }
    void setAccentEdge(bool right_edge) { right_edge_ = right_edge; }
    void setTabStyle(bool underline) { tab_ = underline; }
    void onFocusGained() override { brls::Button::onFocusGained(); focused_=true; }
    void onFocusLost() override { brls::Button::onFocusLost(); focused_=false; }

    void draw(NVGcontext* vg, float x, float y, float width, float height,
              brls::Style style, brls::FrameContext* ctx) override {
        brls::Button::draw(vg, x, y, width, height, style, ctx);
        const auto color = active_ ? uiPalette().accent : uiPalette().text;
        const float cx = x + (icon_only_ || width <= 60 ? width * .5f : 25.0f);
        const float cy = y + height * 0.5f;
        nvgSave(vg);
        if(icon_only_ && icon_!=UiIcon::None && dashboardMotionEnabled()) {
            const auto now=std::chrono::steady_clock::now();
            const float elapsed=std::chrono::duration<float>(now-last_).count();
            last_=now;
            const float target=focused_?1.f:0.f;
            emphasis_+=(target-emphasis_)*std::min(1.f,elapsed*18.f);
            const float scale=1.f+.1f*emphasis_;
            nvgTranslate(vg,cx,cy); nvgScale(vg,scale,scale); nvgTranslate(vg,-cx,-cy);
        }
        nvgStrokeWidth(vg, 2.0f);
        nvgStrokeColor(vg, color);
        nvgFillColor(vg, color);
        nvgLineCap(vg, NVG_ROUND);
        nvgLineJoin(vg, NVG_ROUND);
        nvgBeginPath(vg);
        switch (icon_) {
            case UiIcon::Filter:
                nvgMoveTo(vg,cx-10,cy-8); nvgLineTo(vg,cx+10,cy-8);
                nvgLineTo(vg,cx+2,cy+1); nvgLineTo(vg,cx+2,cy+10);
                nvgLineTo(vg,cx-2,cy+7); nvgLineTo(vg,cx-2,cy+1); nvgClosePath(vg);
                break;
            case UiIcon::Check:
                nvgRoundedRect(vg,cx-10,cy-10,20,20,3);
                nvgMoveTo(vg,cx-6,cy); nvgLineTo(vg,cx-2,cy+4); nvgLineTo(vg,cx+6,cy-5);
                break;
            case UiIcon::Bell:
                nvgMoveTo(vg,cx-10,cy+6);
                nvgBezierTo(vg,cx-5,cy+2,cx-11,cy-10,cx,cy-10);
                nvgBezierTo(vg,cx+11,cy-10,cx+5,cy+2,cx+10,cy+6);
                nvgClosePath(vg);
                nvgMoveTo(vg,cx-2,cy+10); nvgLineTo(vg,cx+2,cy+10);
                break;
            case UiIcon::Store:
                nvgRoundedRect(vg,cx-10,cy-7,20,18,2);
                nvgMoveTo(vg,cx-4,cy-7); nvgLineTo(vg,cx-4,cy-11);
                nvgLineTo(vg,cx+4,cy-11); nvgLineTo(vg,cx+4,cy-7);
                for(int i=0;i<4;++i) nvgRect(vg,cx-5+6*(i%2),cy-3+6*(i/2),4,4);
                break;
            case UiIcon::Home:
                nvgMoveTo(vg, cx-11, cy-1);
                nvgLineTo(vg, cx, cy-11); nvgLineTo(vg, cx+11, cy-1);
                nvgLineTo(vg, cx+11, cy+10); nvgLineTo(vg, cx+3, cy+10);
                nvgLineTo(vg, cx+3, cy+3); nvgLineTo(vg, cx-3, cy+3);
                nvgLineTo(vg, cx-3, cy+10); nvgLineTo(vg, cx-11, cy+10);
                nvgClosePath(vg);
                break;
            case UiIcon::Library:
                nvgRoundedRect(vg,cx-11,cy-10,4,20,1);
                nvgRoundedRect(vg,cx-4,cy-10,4,20,1);
                nvgMoveTo(vg,cx+3,cy-9); nvgLineTo(vg,cx+7,cy-10);
                nvgLineTo(vg,cx+12,cy+9); nvgLineTo(vg,cx+8,cy+10); nvgClosePath(vg);
                break;
            case UiIcon::Recent:
                nvgCircle(vg, cx, cy, 10);
                nvgMoveTo(vg, cx, cy-6); nvgLineTo(vg, cx, cy);
                nvgLineTo(vg, cx+5, cy+3);
                break;
            case UiIcon::Controller:
                nvgRoundedRect(vg, cx-12, cy-8, 24, 16, 6);
                nvgMoveTo(vg, cx-8, cy); nvgLineTo(vg, cx-2, cy);
                nvgMoveTo(vg, cx-5, cy-3); nvgLineTo(vg, cx-5, cy+3);
                nvgCircle(vg, cx+4, cy+2, 1); nvgCircle(vg, cx+8, cy-2, 1);
                break;
            case UiIcon::Resume:
                nvgMoveTo(vg, cx-6, cy-10); nvgLineTo(vg, cx+9, cy);
                nvgLineTo(vg, cx-6, cy+10); nvgClosePath(vg);
                break;
            case UiIcon::Console:
                nvgRoundedRect(vg, cx - 10, cy - 7, 20, 14, 3);
                nvgMoveTo(vg, cx - 5, cy + 7);
                nvgLineTo(vg, cx - 8, cy + 11);
                nvgMoveTo(vg, cx + 5, cy + 7);
                nvgLineTo(vg, cx + 8, cy + 11);
                break;
            case UiIcon::Cloud:
                nvgMoveTo(vg, cx - 10, cy + 6);
                nvgBezierTo(vg, cx - 15, cy + 1, cx - 10, cy - 5, cx - 5, cy - 4);
                nvgBezierTo(vg, cx - 2, cy - 12, cx + 9, cy - 10, cx + 10, cy - 3);
                nvgBezierTo(vg, cx + 16, cy - 2, cx + 16, cy + 7, cx + 9, cy + 7);
                nvgClosePath(vg);
                break;
            case UiIcon::Settings:
                for(int i=0;i<32;++i) {
                    const float angle=(i+.5f)*.19634954f;
                    const float radius=(i%4==0 || i%4==3)?12.f:9.f;
                    const float px=cx+radius*std::cos(angle), py=cy+radius*std::sin(angle);
                    if(i==0) nvgMoveTo(vg,px,py); else nvgLineTo(vg,px,py);
                }
                nvgClosePath(vg);
                nvgMoveTo(vg,cx+4,cy); nvgCircle(vg,cx,cy,4);
                break;
            case UiIcon::Info:
                nvgCircle(vg, cx, cy, 10); nvgStroke(vg);
                nvgBeginPath(vg); nvgCircle(vg, cx, cy - 5, 1.5f); nvgFill(vg);
                nvgBeginPath(vg); nvgMoveTo(vg, cx, cy - 1); nvgLineTo(vg, cx, cy + 6);
                break;
            case UiIcon::Message:
                nvgRoundedRect(vg, cx-11, cy-9, 22, 16, 4);
                nvgMoveTo(vg, cx-6, cy+7); nvgLineTo(vg, cx-6, cy+12);
                nvgLineTo(vg, cx, cy+7);
                nvgMoveTo(vg, cx-6, cy-3); nvgLineTo(vg, cx+6, cy-3);
                nvgMoveTo(vg, cx-6, cy+2); nvgLineTo(vg, cx+3, cy+2);
                break;
            case UiIcon::Trophy:
                nvgMoveTo(vg, cx-7, cy-10); nvgLineTo(vg, cx+7, cy-10);
                nvgLineTo(vg, cx+7, cy-3); nvgQuadTo(vg, cx+7, cy+4, cx, cy+4);
                nvgQuadTo(vg, cx-7, cy+4, cx-7, cy-3); nvgClosePath(vg);
                nvgMoveTo(vg, cx-7, cy-7); nvgLineTo(vg, cx-12, cy-7);
                nvgQuadTo(vg, cx-12, cy+1, cx-5, cy+1);
                nvgMoveTo(vg, cx+7, cy-7); nvgLineTo(vg, cx+12, cy-7);
                nvgQuadTo(vg, cx+12, cy+1, cx+5, cy+1);
                nvgMoveTo(vg, cx, cy+4); nvgLineTo(vg, cx, cy+10);
                nvgMoveTo(vg, cx-6, cy+10); nvgLineTo(vg, cx+6, cy+10);
                break;
            case UiIcon::People:
                nvgCircle(vg, cx-4, cy-5, 4);
                nvgMoveTo(vg, cx-12, cy+9);
                nvgQuadTo(vg, cx-12, cy+1, cx-4, cy+1);
                nvgQuadTo(vg, cx+4, cy+1, cx+4, cy+9);
                nvgMoveTo(vg, cx+4, cy-9);
                nvgQuadTo(vg, cx+12, cy-5, cx+5, cy-1);
                nvgMoveTo(vg, cx+7, cy+2);
                nvgQuadTo(vg, cx+12, cy+3, cx+12, cy+9);
                break;
            case UiIcon::Account:
                nvgCircle(vg, cx, cy - 5, 5);
                nvgMoveTo(vg, cx - 9, cy + 10);
                nvgBezierTo(vg, cx - 8, cy + 2, cx + 8, cy + 2, cx + 9, cy + 10);
                break;
            case UiIcon::Link:
                nvgRoundedRect(vg, cx - 11, cy - 6, 14, 12, 5);
                nvgRoundedRect(vg, cx - 3, cy - 6, 14, 12, 5);
                break;
            case UiIcon::SignOut:
                nvgMoveTo(vg, cx - 10, cy - 10); nvgLineTo(vg, cx - 10, cy + 10);
                nvgLineTo(vg, cx, cy + 10);
                nvgMoveTo(vg, cx - 2, cy); nvgLineTo(vg, cx + 11, cy);
                nvgMoveTo(vg, cx + 6, cy - 5); nvgLineTo(vg, cx + 11, cy);
                nvgLineTo(vg, cx + 6, cy + 5);
                break;
            case UiIcon::Search:
                nvgCircle(vg, cx - 2, cy - 2, 7);
                nvgMoveTo(vg, cx + 4, cy + 4); nvgLineTo(vg, cx + 11, cy + 11);
                break;
            case UiIcon::None:
                break;
        }
        nvgStroke(vg);
        nvgRestore(vg);
        if (focused_) {
            const bool circular = icon_only_ && width <= 64 && std::fabs(width - height) < 4.f;
            drawXboxFocusRing(vg, x, y, width, height, circular ? width * .5f : 6.f, circular);
        }
        if (!active_) return;
        nvgBeginPath(vg);
        if (tab_) nvgRoundedRect(vg, x + 8, y + height - 4, std::max(12.f, width - 16), 3, 1.5f);
        else if (icon_only_) nvgRoundedRect(vg, x + 3, y + height - 5, width - 6, 4, 2);
        else if (right_edge_) nvgRect(vg, x + width - 5, y, 5, height);
        else if (icon_ != UiIcon::None || width >= 280) nvgRect(vg, x, y, 5, height);
        nvgFillColor(vg, uiPalette().accent);
        nvgFill(vg);
    }

private:
    bool focused_=false;
    float emphasis_=0;
    std::chrono::steady_clock::time_point last_{};
    bool active_ = false;
    UiIcon icon_ = UiIcon::None;
    bool icon_only_ = false;
    bool right_edge_ = false;
    bool tab_ = false;
};

void installThemeVariant(brls::Theme& theme, const UiPalette& p, bool dark) {
    theme.addColor("brls/background", p.background);
    theme.addColor("brls/text", p.text);
    theme.addColor("brls/text_disabled", p.text_muted);
    theme.addColor("brls/accent", p.accent);
    theme.addColor("brls/click_pulse", p.accent_soft);
    theme.addColor("brls/highlight/background", dark
        ? nvgRGB(37, 37, 37)
        : nvgRGB(220, 235, 234));
    theme.addColor("brls/highlight/color1", dark
        ? p.accent
        : nvgRGB(0, 137, 120));
    theme.addColor("brls/highlight/color2", dark
        ? nvgLerpRGBA(p.accent, nvgRGB(255, 255, 255), .28f)
        : nvgRGB(0, 137, 120));
    theme.addColor("brls/applet_frame/separator", p.border);
    theme.addColor("brls/sidebar/background", p.surface);
    theme.addColor("brls/sidebar/active_item", p.accent);
    theme.addColor("brls/sidebar/separator", p.border);
    theme.addColor("brls/header/border", p.border);
    theme.addColor("brls/header/rectangle", p.accent);
    theme.addColor("brls/header/subtitle", p.text_muted);
    theme.addColor("brls/button/primary_enabled_background", p.accent);
    theme.addColor("brls/button/primary_disabled_background", p.card_muted);
    theme.addColor("brls/button/primary_enabled_text", nvgRGB(24, 30, 30));
    theme.addColor("brls/button/primary_disabled_text", p.text_muted);
    theme.addColor("brls/button/default_enabled_background", p.card_muted);
    theme.addColor("brls/button/default_disabled_background", p.surface_alt);
    theme.addColor("brls/button/default_enabled_text", p.text);
    theme.addColor("brls/button/default_disabled_text", p.text_muted);
    theme.addColor("brls/button/highlight_enabled_text", p.accent);
    theme.addColor("brls/button/highlight_disabled_text", p.text_muted);
    theme.addColor("brls/button/enabled_border_color", p.border);
    theme.addColor("brls/button/disabled_border_color", p.border);
    theme.addColor("brls/list/listItem_value_color", p.accent);
    theme.addColor("brls/slider/line_filled", p.accent);
    theme.addColor("brls/slider/line_empty", p.border);
    theme.addColor("brls/spinner/bar_color", nvgRGBA(
        static_cast<unsigned char>(p.accent.r * 255.0f),
        static_cast<unsigned char>(p.accent.g * 255.0f),
        static_cast<unsigned char>(p.accent.b * 255.0f),
        150));
}

} // namespace

void GuidePanel::draw(NVGcontext* vg, float x, float y, float width, float height,
                      brls::Style style, brls::FrameContext* ctx) {
    const auto now=std::chrono::steady_clock::now();
    if(opened_==std::chrono::steady_clock::time_point{}) opened_=now;
    const float t=dashboardMotionEnabled()?std::min(1.f,std::chrono::duration<float>(now-opened_).count()/.19f):1.f;
    const float remaining=(1-t)*(1-t)*(1-t);
    nvgSave(vg);
    nvgTranslate(vg,-(width+52)*remaining,0);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x + 6, y + 10, width, height, 12);
    nvgFillColor(vg, nvgRGBA(0, 0, 0, 140));
    nvgFill(vg);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, y, width, height, 12);
    // Series X Guide: deep charcoal at the top, then a multi-stop accent
    // wash rising from the bottom edge. Bright swatches use a slightly
    // lower blend so white labels and footer badges stay readable.
    const auto base = nvgRGBA(20, 20, 20, 246);
    const auto accent = uiPalette().accent;
    const float luma = 0.2126f * accent.r + 0.7152f * accent.g + 0.0722f * accent.b;
    const float rich = luma > 0.78f ? 0.32f : luma > 0.62f ? 0.40f : 0.50f;
    const auto mid = nvgLerpRGBA(base, accent, rich * 0.22f);
    const auto lower = nvgLerpRGBA(base, accent, rich * 0.58f);
    const auto bottom = nvgLerpRGBA(base, uiPalette().accent, rich);
    nvgFillColor(vg, base);
    nvgFill(vg);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, y, width, height, 12);
    nvgFillPaint(vg, nvgLinearGradient(vg, x, y + height * .34f, x, y + height * .72f,
        nvgRGBA(20, 20, 20, 0), mid));
    nvgFill(vg);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, y, width, height, 12);
    nvgFillPaint(vg, nvgLinearGradient(vg, x, y + height * .68f, x, y + height,
        lower, bottom));
    nvgFill(vg);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x + .5f, y + .5f, width - 1, height - 1, 12);
    nvgStrokeColor(vg, nvgRGBA(255, 255, 255, 32));
    nvgStrokeWidth(vg, 1);
    nvgStroke(vg);

    nvgSave(vg);
    nvgIntersectScissor(vg, x, y, width, height);
    Box::draw(vg, x, y, width, height, style, ctx);
    nvgRestore(vg);
    nvgRestore(vg);
}

static bool dashboardMotion = true;
static int dashboardDim = 0;
void setDashboardVisualPreferences(bool motion, int dim) { dashboardMotion = motion; dashboardDim = std::clamp(dim, 0, 60); }
bool dashboardMotionEnabled() { return dashboardMotion; }
int dashboardDimPercent() { return dashboardDim; }

int accentIndex() { return currentAccent; }
const std::string& wallpaperUrl() { return wallpaper; }

NVGcolor accentColor(int index) {
    static const NVGcolor colors[kAccentCount] = {
        nvgRGB(116, 210, 54), nvgRGB(45, 209, 184), nvgRGB(64, 173, 255),
        nvgRGB(167, 133, 255), nvgRGB(255, 115, 192), nvgRGB(255, 89, 83),
        nvgRGB(255, 151, 61), nvgRGB(255, 207, 60),
        nvgRGB(221, 228, 239), nvgRGB(92, 116, 255), nvgRGB(218, 112, 230), nvgRGB(35, 161, 126)
    };
    return colors[std::clamp(index, 0, kAccentCount - 1)];
}

static bool validWallpaper(const std::string& url) {
    return url.empty() || url == kLocalWallpaper || isBuiltinWallpaper(url) || (url.size() <= 4096 && url.rfind("https://", 0) == 0 &&
                           url.find_first_of("\r\n") == std::string::npos);
}

static void applyAppearance(int index, const std::string& url) {
    currentAccent = index;
    wallpaper = url;
    kDarkPalette.accent = accentColor(index);
    kDarkPalette.accent_soft = nvgLerpRGBA(kDarkPalette.background, kDarkPalette.accent, .23f);
    installThemeVariant(brls::Theme::getDarkTheme(), kDarkPalette, true);
}

bool saveAppearance(int index, const std::string& url) {
    if (!validWallpaper(url) || index < 0 || index >= kAccentCount) return false;
    ::mkdir(lunar::app::dataRoot().c_str(), 0777);
    const std::string tmp = std::string(appearancePath()) + ".tmp";
    std::ofstream out(tmp, std::ios::trunc);
    out << index << '\n' << url << '\n';
    out.close();
    if (!out.good()) return false;
    // libnx filesystems can refuse to rename over an existing file.
    const std::string backup = std::string(appearancePath()) + ".bak";
    std::remove(backup.c_str());
    const bool backedUp = std::rename(appearancePath(), backup.c_str()) == 0;
    if (std::rename(tmp.c_str(), appearancePath()) != 0) {
        if (backedUp) std::rename(backup.c_str(), appearancePath());
        return false;
    }
    std::remove(backup.c_str());
    applyAppearance(index, url);
    return true;
}

void selectProfileAppearance(const std::string& path) {
    profileAppearance=path;
    std::ifstream file(appearancePath());
    if (!file) file.open(std::string(appearancePath()) + ".bak");
    // Preserve pre-2.2 choices until the first save for this gamertag.
    if (!file && !path.empty()) {
        const auto legacy=lunar::app::dataPath("appearance.txt");
        file.open(legacy);
        if (!file) file.open(std::string(legacy)+".bak");
    }
    int index = 0;
    std::string url;
    if (file >> index) file >> url;
    applyAppearance(index >= 0 && index < kAccentCount ? index : 0,
                    validWallpaper(url) ? url : "");
}

void installLunarTheme() {
    selectProfileAppearance({});
    installThemeVariant(brls::Theme::getLightTheme(), kLightPalette, false);
}

const UiPalette& uiPalette() {
    return brls::Application::getThemeVariant() == brls::ThemeVariant::DARK
        ? kDarkPalette
        : kLightPalette;
}

void drawXboxFocusRing(NVGcontext* vg, float x, float y, float width, float height,
                       float radius, bool circular) {
    if (!vg || width <= 0 || height <= 0) return;
    const auto now = std::chrono::steady_clock::now();
    const float seconds = std::chrono::duration<float>(now.time_since_epoch()).count();
    const float breath = dashboardMotionEnabled()
        ? .72f + .28f * (.5f + .5f * std::sin(seconds * 3.4f))
        : 1.f;
    const float gap = circular ? 3.5f : 4.f;
    auto glow = uiPalette().accent;
    glow.a = .34f * breath;
    auto ring = nvgRGB(255, 255, 255);
    ring.a = .96f * breath;
    nvgSave(vg);
    nvgBeginPath(vg);
    if (circular) nvgCircle(vg, x + width * .5f, y + height * .5f, width * .5f + gap + 2.4f);
    else nvgRoundedRect(vg, x - gap - 2.4f, y - gap - 2.4f, width + 2 * (gap + 2.4f),
                        height + 2 * (gap + 2.4f), radius + gap);
    nvgStrokeColor(vg, glow);
    nvgStrokeWidth(vg, 5.2f);
    nvgStroke(vg);
    nvgBeginPath(vg);
    if (circular) nvgCircle(vg, x + width * .5f, y + height * .5f, width * .5f + gap);
    else nvgRoundedRect(vg, x - gap, y - gap, width + 2 * gap, height + 2 * gap, radius + 2.f);
    nvgStrokeColor(vg, ring);
    nvgStrokeWidth(vg, 3.f);
    nvgStroke(vg);
    nvgRestore(vg);
}

void drawXboxTileShadow(NVGcontext* vg, float x, float y, float width, float height, float radius) {
    if (!vg || width <= 0 || height <= 0) return;
    nvgSave(vg);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x + 1.5f, y + 7.f, width, height, radius);
    nvgFillColor(vg, nvgRGBA(0, 0, 0, 96));
    nvgFill(vg);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x + .5f, y + 3.5f, width, height, radius);
    nvgFillColor(vg, nvgRGBA(0, 0, 0, 54));
    nvgFill(vg);
    nvgRestore(vg);
}

void drawXboxAccentFocusRing(NVGcontext* vg, float x, float y, float width, float height,
                             float radius, bool circular) {
    if (!vg || width <= 0 || height <= 0) return;
    const auto now = std::chrono::steady_clock::now();
    const float seconds = std::chrono::duration<float>(now.time_since_epoch()).count();
    const float breath = dashboardMotionEnabled()
        ? .72f + .28f * (.5f + .5f * std::sin(seconds * 3.4f))
        : 1.f;
    const float gap = circular ? 3.5f : 4.f;
    auto glow = uiPalette().accent;
    glow.a = .42f * breath;
    auto ring = uiPalette().accent;
    ring.a = .98f * breath;
    nvgSave(vg);
    nvgBeginPath(vg);
    if (circular) nvgCircle(vg, x + width * .5f, y + height * .5f, width * .5f + gap + 2.4f);
    else nvgRoundedRect(vg, x - gap - 2.4f, y - gap - 2.4f, width + 2 * (gap + 2.4f),
                        height + 2 * (gap + 2.4f), radius + gap);
    nvgStrokeColor(vg, glow);
    nvgStrokeWidth(vg, 5.2f);
    nvgStroke(vg);
    nvgBeginPath(vg);
    if (circular) nvgCircle(vg, x + width * .5f, y + height * .5f, width * .5f + gap);
    else nvgRoundedRect(vg, x - gap, y - gap, width + 2 * gap, height + 2 * gap, radius + 2.f);
    nvgStrokeColor(vg, ring);
    nvgStrokeWidth(vg, 3.f);
    nvgStroke(vg);
    nvgRestore(vg);
}

std::string formatGamerscore(const std::string& raw) {
    std::string digits;
    for (unsigned char c : raw) if (c >= '0' && c <= '9') digits.push_back(static_cast<char>(c));
    if (digits.empty()) return raw;
    std::string out;
    int count = 0;
    for (auto it = digits.rbegin(); it != digits.rend(); ++it) {
        if (count && count % 3 == 0) out.push_back(',');
        out.push_back(*it);
        ++count;
    }
    std::reverse(out.begin(), out.end());
    return out;
}

const char* uiFontFace() {
    return "regular";
}

std::string ellipsizeToWidth(NVGcontext* vg, const std::string& text, float max_width) {
    if (!vg || text.empty() || max_width <= 0.f) return {};
    float bounds[4]{};
    nvgTextBounds(vg, 0, 0, text.c_str(), nullptr, bounds);
    if (bounds[2] - bounds[0] <= max_width) return text;
    std::string clipped = text;
    while (!clipped.empty()) {
        clipped.pop_back();
        while (!clipped.empty() && (static_cast<unsigned char>(clipped.back()) & 0xC0) == 0x80)
            clipped.pop_back();
        const std::string trial = clipped + "…";
        nvgTextBounds(vg, 0, 0, trial.c_str(), nullptr, bounds);
        if (bounds[2] - bounds[0] <= max_width) return trial;
    }
    return "…";
}

void drawXboxButtonBadge(NVGcontext* vg, float cx, float cy, float radius, const char* label) {
    if (!vg || !label || !*label) return;
    NVGcolor fill = nvgRGB(48, 48, 48);
    NVGcolor ink = nvgRGB(255, 255, 255);
    const bool bumper = label[0] == 'L' || label[0] == 'R';
    if (label[0] == 'A' && !label[1]) fill = nvgRGB(16, 124, 16);
    else if (label[0] == 'B' && !label[1]) fill = nvgRGB(196, 43, 43);
    else if (label[0] == 'X' && !label[1]) fill = nvgRGB(32, 96, 196);
    else if (label[0] == 'Y' && !label[1]) { fill = nvgRGB(232, 196, 48); ink = nvgRGB(18, 18, 18); }
    nvgBeginPath(vg);
    if (bumper) nvgRoundedRect(vg, cx - radius * 1.15f, cy - radius * .78f, radius * 2.3f, radius * 1.56f, radius * .7f);
    else nvgCircle(vg, cx, cy, radius);
    nvgFillColor(vg, fill);
    nvgFill(vg);
    nvgFontSize(vg, radius * (bumper ? 1.05f : 1.18f));
    nvgFontFace(vg, uiFontFace());
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, ink);
    nvgText(vg, cx, cy + .4f, label, nullptr);
}

HintLegend::HintLegend() : Box(brls::Axis::ROW) {
    setHeight(36);
}

void HintLegend::setItems(std::vector<std::pair<std::string, std::string>> items) {
    items_ = std::move(items);
}

void HintLegend::setActionHint(const std::string& action) {
    setItems({{"A", action}, {"B", brls::getStr("lunarnx/common/back")}});
}

void HintLegend::draw(NVGcontext* vg, float x, float y, float w, float h,
                      brls::Style, brls::FrameContext*) {
    const float cy = y + h * .5f;
    float cursor = x + 2;
    nvgSave(vg);
    nvgIntersectScissor(vg, x, y, w, h);
    for (const auto& item : items_) {
        if (!item.first.empty()) {
            drawXboxButtonBadge(vg, cursor + 11, cy, 11, item.first.c_str());
            cursor += 26;
        }
        if (item.second.empty()) continue;
        nvgFontSize(vg, 14);
        nvgFontFace(vg, uiFontFace());
        nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        nvgFillColor(vg, uiPalette().text);
        nvgText(vg, cursor, cy, item.second.c_str(), nullptr);
        float bounds[4]{};
        nvgTextBounds(vg, cursor, cy, item.second.c_str(), nullptr, bounds);
        cursor = bounds[2] + 16;
    }
    nvgRestore(vg);
}

brls::Box* makeUiCard(brls::Axis axis) {
    const auto& p = uiPalette();
    auto* card = new brls::Box(axis);
    card->setBackgroundColor(p.card);
    card->setBorderThickness(1);
    card->setBorderColor(p.border);
    card->setCornerRadius(6);
    card->setPadding(18, 20, 18, 20);
    return card;
}

brls::Box* makeFlatSection(const std::string& title,
                           const std::string& subtitle) {
    const auto& p = uiPalette();
    auto* section = new brls::Box(brls::Axis::COLUMN);
    section->setCornerRadius(0);
    section->setMarginTop(18);
    auto* top_border = new brls::Box();
    top_border->setHeight(1);
    top_border->setBackgroundColor(p.border);
    section->addView(top_border);
    section->addView(makeSectionHeader(title, subtitle));
    return section;
}

void addFlatRow(brls::Box* section, brls::View* row) {
    if (!section || !row) return;
    const auto& p = uiPalette();
    row->setHeight(64);
    row->setBackgroundColor(nvgRGBA(0, 0, 0, 0));
    row->setHighlightCornerRadius(8);
    section->addView(row);
    auto* divider = new brls::Box();
    divider->setHeight(1);
    divider->setBackgroundColor(p.border);
    section->addView(divider);
}

brls::Box* makeSectionHeader(const std::string& title,
                             const std::string& subtitle) {
    const auto& p = uiPalette();
    auto* row = new brls::Box(brls::Axis::ROW);
    row->setHeight(subtitle.empty() ? 48 : 58);
    row->setAlignItems(brls::AlignItems::CENTER);

    auto* accent = new brls::Box();
    accent->setWidth(5);
    accent->setHeight(subtitle.empty() ? 24 : 34);
    accent->setCornerRadius(3);
    accent->setBackgroundColor(p.accent);
    row->addView(accent);

    auto* text = new brls::Box(brls::Axis::COLUMN);
    text->setGrow(1.0f);
    text->setPadding(0, 0, 0, 14);

    auto* title_label = new brls::Label();
    title_label->setText(title);
    title_label->setFontSize(22);
    title_label->setTextColor(p.text);
    text->addView(title_label);

    if (!subtitle.empty()) {
        auto* subtitle_label = new brls::Label();
        subtitle_label->setText(subtitle);
        subtitle_label->setFontSize(13);
        subtitle_label->setTextColor(p.text_muted);
        text->addView(subtitle_label);
    }
    row->addView(text);
    return row;
}

brls::Label* makeMutedLabel(const std::string& text, float font_size) {
    auto* label = new brls::Label();
    label->setText(text);
    label->setFontSize(font_size);
    label->setTextColor(uiPalette().text_muted);
    return label;
}

void stylePrimaryButton(brls::Button* button) {
    if (!button) return;
    button->setStyle(&brls::BUTTONSTYLE_PRIMARY);
    button->setHeight(48);
    button->setCornerRadius(8);
    button->setHighlightCornerRadius(10);
}

void styleSecondaryButton(brls::Button* button) {
    if (!button) return;
    button->setStyle(&brls::BUTTONSTYLE_DEFAULT);
    button->setHeight(48);
    button->setCornerRadius(8);
    button->setHighlightCornerRadius(10);
    button->setBorderThickness(1);
    button->setBorderColor(uiPalette().border);
}

void styleQuietButton(brls::Button* button) {
    if (!button) return;
    button->setStyle(&brls::BUTTONSTYLE_BORDERLESS);
    button->setHeight(44);
    button->setHighlightCornerRadius(8);
}

void styleXboxPill(brls::Button* button) {
    if (!button) return;
    button->setStyle(&brls::BUTTONSTYLE_BORDERLESS);
    button->setHeight(38);
    button->setCornerRadius(19);
    button->setHighlightCornerRadius(19);
    button->setBackgroundColor(nvgRGB(28, 28, 28));
    button->setBorderThickness(1);
    button->setBorderColor(nvgRGBA(255, 255, 255, 32));
    button->setHideHighlight(true);
    button->setHideHighlightBackground(true);
}

brls::Box* makeGuideHeader(const std::string& title) {
    auto* row = new brls::Box(brls::Axis::ROW);
    row->setHeight(68);
    row->setAlignItems(brls::AlignItems::CENTER);
    auto* label = makeMutedLabel(title, 32);
    label->setSingleLine(true);
    label->setTextColor(uiPalette().text);
    label->setGrow(1);
    row->addView(label);
    return row;
}

brls::Box* makeAppFrame(const std::string& title, brls::View* content) {
    auto* page = new brls::Box(brls::Axis::COLUMN);
    page->setBackgroundColor(uiPalette().background);
    auto* header = makeGuideHeader(title);
    header->setMarginLeft(52);
    header->setMarginRight(52);
    header->setMarginTop(16);
    header->setMarginBottom(4);
    page->addView(header);
    content->setGrow(1);
    page->addView(content);
    auto* hints = new HintLegend();
    hints->setHeight(34);
    hints->setMarginLeft(52);
    hints->setMarginRight(52);
    hints->setMarginBottom(10);
    hints->setItems({{"A", brls::getStr("lunarnx/dashboard/hint_select")},
                     {"B", brls::getStr("lunarnx/common/back")}});
    page->addView(hints);
    return page;
}

brls::Button* makeSidebarButton(const std::string& label, bool active, UiIcon icon) {
    auto* button = new SidebarButton(icon, label.empty());
    button->setText(label);
    button->setStyle(&brls::BUTTONSTYLE_BORDERLESS);
    button->setHeight(52);
    button->setCornerRadius(5);
    button->setHighlightCornerRadius(5);
    button->setHideHighlight(true);
    button->setHideHighlightBackground(true);
    button->setJustifyContent(brls::JustifyContent::FLEX_START);
    button->setPaddingLeft(label.empty() ? 0 : icon == UiIcon::None ? 18 : 48);
    button->setFontSize(18);
    setSidebarButtonActive(button, active);
    return button;
}

void setSidebarButtonActive(brls::Button* button, bool active) {
    if (!button) return;
    const auto& p = uiPalette();
    button->setTextColor(p.text);
    button->setBackgroundColor(active ? p.accent_soft : nvgRGBA(0, 0, 0, 0));
    if (auto* sidebar = dynamic_cast<SidebarButton*>(button)) {
        sidebar->setActive(active);
    }
}

void setSidebarAccentEdge(brls::Button* button, bool right_edge) {
    if (auto* sidebar = dynamic_cast<SidebarButton*>(button)) sidebar->setAccentEdge(right_edge);
}

void setSidebarTabStyle(brls::Button* button, bool underline) {
    if (auto* sidebar = dynamic_cast<SidebarButton*>(button)) sidebar->setTabStyle(underline);
}

brls::Button* makeSettingsTile(const std::string& label, UiIcon icon) {
    auto* tile = makeSidebarButton(label, false, icon);
    tile->setWidth(548);
    tile->setHeight(104);
    tile->setMarginRight(16);
    tile->setCornerRadius(6);
    tile->setHighlightCornerRadius(8);
    tile->setBackgroundColor(nvgRGB(28, 28, 28));
    tile->setBorderThickness(1);
    tile->setBorderColor(nvgRGBA(255, 255, 255, 32));
    return tile;
}

SettingsDeck::SettingsDeck() : Box(brls::Axis::COLUMN) {
    setPadding(36, 64, 32, 64);
    menu_ = new brls::Box(brls::Axis::COLUMN);
    menu_->setGrow(1);
    addView(menu_);
}

brls::Button* SettingsDeck::appendTile(const std::string& label, UiIcon icon) {
    if (routes_.empty() || routes_.back().size() == 2) {
        row_ = new brls::Box(brls::Axis::ROW);
        row_->setMarginTop(16);
        menu_->addView(row_);
        routes_.emplace_back();
    }
    auto* tile = makeSettingsTile(label, icon);
    row_->addView(tile);
    routes_.back().push_back(tile);
    wireVerticalGridNavigation(routes_);
    return tile;
}

void SettingsDeck::addTile(const std::string& label, UiIcon icon,
                           std::function<bool()> action) {
    appendTile(label, icon)->registerClickAction(
        [action = std::move(action)](brls::View*) { return action(); });
}

void SettingsDeck::addSection(const std::string& label, const std::string& subtitle,
                              UiIcon icon, brls::Box* controls) {
    auto* tile = appendTile(label, icon);
    auto* pane = new brls::Box(brls::Axis::COLUMN);
    pane->setGrow(1);
    pane->setVisibility(brls::Visibility::GONE);
    pane->addView(makeSectionHeader(label, subtitle));
    controls->setMarginTop(16);
    pane->addView(controls);
    addView(pane);
    tile->registerClickAction([this, pane, tile, controls](brls::View*) {
        active_ = pane;
        return_focus_ = tile;
        menu_->setVisibility(brls::Visibility::GONE);
        pane->setVisibility(brls::Visibility::VISIBLE);
        if (auto* first = controls->getDefaultFocus()) brls::Application::giveFocus(first);
        return true;
    });
}

bool SettingsDeck::backToMenu() {
    if (!active_) return false;
    active_->setVisibility(brls::Visibility::GONE);
    active_ = nullptr;
    menu_->setVisibility(brls::Visibility::VISIBLE);
    if (return_focus_) brls::Application::giveFocus(return_focus_);
    return_focus_ = nullptr;
    return true;
}

brls::Box* makePageHeading(const std::string& title,
                           const std::string& subtitle) {
    const auto& p = uiPalette();
    auto* heading = new brls::Box(brls::Axis::COLUMN);
    heading->setHeight(subtitle.empty() ? 52 : 68);
    auto* title_label = new brls::Label();
    title_label->setText(title);
    title_label->setFontSize(30);
    title_label->setTextColor(p.text);
    heading->addView(title_label);
    if (!subtitle.empty()) {
        heading->addView(makeMutedLabel(subtitle, 13));
    }
    return heading;
}

ConsoleGlyphView::ConsoleGlyphView(std::string console_type, bool online)
    : console_type_(std::move(console_type)), online_(online) {
    setWidth(112);
    setHeight(96);
}

void ConsoleGlyphView::draw(NVGcontext* vg, float x, float y,
                            float width, float height,
                            brls::Style style, brls::FrameContext* ctx) {
    (void)style;
    (void)ctx;
    const auto& p = uiPalette();
    const float alpha = online_ ? 1.0f : 0.52f;
    const bool series_s = console_type_.find("SeriesS") != std::string::npos;
    const bool series_x = console_type_.find("SeriesX") != std::string::npos;
    const bool is_ps4 = console_type_.find("PS4") != std::string::npos;
    const bool is_ps5 = console_type_.find("PS5") != std::string::npos;
    const bool is_ps  = is_ps4 || is_ps5;

    nvgSave(vg);
    nvgGlobalAlpha(vg, alpha);

    nvgBeginPath(vg);
    nvgRoundedRect(vg, x + 6, y + 6, width - 12, height - 12, 18);
    nvgFillColor(vg, p.surface_alt);
    nvgFill(vg);

    if (series_s) {
        const float tower_w = 35;
        const float tower_h = 68;
        const float tx = x + (width - tower_w) * 0.5f;
        const float ty = y + (height - tower_h) * 0.5f;
        nvgBeginPath(vg);
        nvgRoundedRect(vg, tx, ty, tower_w, tower_h, 5);
        nvgFillColor(vg, nvgRGB(238, 241, 237));
        nvgFill(vg);
        nvgBeginPath(vg);
        nvgCircle(vg, tx + tower_w * 0.5f, ty + 18, 11);
        nvgFillColor(vg, nvgRGB(35, 40, 36));
        nvgFill(vg);
    } else if (series_x) {
        const float tower_w = 42;
        const float tower_h = 70;
        const float tx = x + (width - tower_w) * 0.5f;
        const float ty = y + (height - tower_h) * 0.5f;
        nvgBeginPath(vg);
        nvgRoundedRect(vg, tx, ty, tower_w, tower_h, 5);
        nvgFillColor(vg, nvgRGB(31, 34, 32));
        nvgFill(vg);
        nvgBeginPath(vg);
        nvgRoundedRect(vg, tx + 5, ty + 5, tower_w - 10, 8, 4);
        nvgFillColor(vg, p.accent);
        nvgFill(vg);
    } else if (is_ps) {
        // PlayStation glyph: tilted square with PS colors
        const float cx = x + width * 0.5f;
        const float cy = y + height * 0.5f;
        const float ps_w = 52;
        const float ps_h = 52;
        const float ps_x = cx - ps_w * 0.5f;
        const float ps_y = cy - ps_h * 0.5f;

        nvgBeginPath(vg);
        nvgRoundedRect(vg, ps_x, ps_y, ps_w, ps_h, 8);
        nvgFillColor(vg, nvgRGB(0, 67, 156));
        nvgFill(vg);

        // "PS" text
        nvgFontSize(vg, 22);
        nvgFontFace(vg, uiFontFace());
        nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(vg, nvgRGB(255, 255, 255));
        nvgText(vg, cx, cy, "PS", nullptr);

        if (is_ps5) {
            // Small "5" badge
            nvgBeginPath(vg);
            nvgCircle(vg, ps_x + ps_w - 10, ps_y + 10, 10);
            nvgFillColor(vg, nvgRGB(255, 255, 255));
            nvgFill(vg);
            nvgFontSize(vg, 12);
            nvgFillColor(vg, nvgRGB(0, 67, 156));
            nvgText(vg, ps_x + ps_w - 10, ps_y + 11, "5", nullptr);
        } else {
            // Small "4" badge
            nvgBeginPath(vg);
            nvgCircle(vg, ps_x + ps_w - 10, ps_y + 10, 10);
            nvgFillColor(vg, nvgRGB(255, 255, 255));
            nvgFill(vg);
            nvgFontSize(vg, 12);
            nvgFillColor(vg, nvgRGB(0, 67, 156));
            nvgText(vg, ps_x + ps_w - 10, ps_y + 11, "4", nullptr);
        }
    } else {
        nvgBeginPath(vg);
        nvgRoundedRect(vg, x + 25, y + 24, width - 50, height - 48, 8);
        nvgStrokeWidth(vg, 4);
        nvgStrokeColor(vg, p.text_muted);
        nvgStroke(vg);
        nvgBeginPath(vg);
        nvgCircle(vg, x + width * 0.5f, y + height * 0.5f, 8);
        nvgFillColor(vg, p.accent);
        nvgFill(vg);
    }

    nvgBeginPath(vg);
    nvgCircle(vg, x + width - 20, y + 20, 6);
    nvgFillColor(vg, online_ ? p.success : p.text_muted);
    nvgFill(vg);
    nvgRestore(vg);
}

} // namespace lunar::ui
#endif
