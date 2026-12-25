#ifdef __SWITCH__
#include "main_activity.h"
#include "game_art.h"
#include "immersion.h"
#include "release_install.h"
#include "artwork_source.h"
#include "stream_loading_activity.h"
#include "stream_settings_activity.h"
#include "ui_style.h"
#include "poster_loader.h"
#include "cloud_game_card.h"
#include "cloud_library_model.h"
#include "grid_navigation.h"
#include "qr_code_view.h"
#include "../diagnostics.h"
#include "../app/runtime_context.h"
#include "../platform/network_worker.h"
#include <utility>
#include <vector>
#include <functional>
#include <algorithm>
#include <cctype>
#include <set>
#include <ctime>
#include <chrono>
#include <cmath>
#include <fstream>
#include <cstdio>
#include <borealis/views/widgets/battery.hpp>
#include <borealis/views/widgets/wireless.hpp>

namespace lunar::ui {

namespace {

class CloudPageSentinel : public brls::Button {
public:
    explicit CloudPageSentinel(std::function<void()> action)
        : action_(std::move(action)) {
        setHeight(1);
        setWidth(1);
        setText("");
    }

    void onFocusGained() override {
        brls::Button::onFocusGained();
        if (triggered_) return;
        triggered_ = true;
        auto action = action_;
        brls::sync([action = std::move(action)]() {
            if (action) action();
        });
    }

private:
    std::function<void()> action_;
    bool triggered_ = false;
};

std::string streamStateText(app::StreamState state, const std::string& info) {
    if (!info.empty()) return info;
    switch (state) {
        case app::StreamState::Authenticating:
            return brls::getStr("lunarnx/main/authenticating");
        case app::StreamState::Connecting:
            return brls::getStr("lunarnx/main/connecting");
        case app::StreamState::Streaming:
            return brls::getStr("lunarnx/common/streaming");
        case app::StreamState::Disconnected:
            return brls::getStr("lunarnx/common/disconnected");
        case app::StreamState::Error:
            return brls::getStr("lunarnx/common/connection_failed");
        case app::StreamState::Idle:
        default: return "";
    }
}

}

MainActivity::MainActivity(std::shared_ptr<app::StreamController> ctrl) : ctrl_(std::move(ctrl)) {
    const auto saved = loadStreamSettings();
    stream_width_ = saved.width;
    stream_height_ = saved.height;
    stream_bitrate_kbps_ = saved.bitrate_kbps;
    preferred_game_language_ = saved.preferred_game_language;
    video_backend_ = saved.video_backend;
    post_process_mode_ = saved.post_process_mode;
    dithering_enabled_ = saved.dithering_enabled;
    vibration_enabled_ = saved.vibration_enabled;
    rumble_strength_percent_ = saved.rumble_strength_percent;
    ctrl_->setDefaultVideoBackend(video_backend_);
    ctrl_->setRumbleEnabled(vibration_enabled_);
    ctrl_->setRumbleStrengthPercent(rumble_strength_percent_);
    ctrl_->setPreferredGameLanguage(
        resolvePreferredGameLanguage(preferred_game_language_));
    if (ctrl_->getForceRegionIp().empty()) {
        ctrl_->setForceRegionIp("4.2.2.2");
    }
}

MainActivity::~MainActivity() {
    alive_->store(false);
    PosterLoader::instance().beginBatch();

    if (connecting_->load()) {
        auto ctrl = ctrl_;
        lunar::platform::startNetworkWorker("stop-stream", [ctrl]() {
            ctrl->stopStream(false);
        });
    }
}

namespace {
// Keep the layout stable while the translucent Guide draws its own status cluster.
class HomeIndicators final : public brls::Box {
public:
    std::shared_ptr<bool> covered=std::make_shared<bool>(false);
    HomeIndicators():brls::Box(brls::Axis::ROW) {}
    void draw(NVGcontext* vg,float x,float y,float w,float h,brls::Style style,brls::FrameContext* ctx) override {
        if(!*covered) brls::Box::draw(vg,x,y,w,h,style,ctx);
    }
};

class StorageRing final : public brls::Box {
    float fill_ = .18f;
public:
    StorageRing() : Box(brls::Axis::COLUMN) { setWidth(42); setHeight(42); }
    void setFill(float fill) { fill_ = std::clamp(fill, .08f, 1.f); }
    void draw(NVGcontext* vg, float x, float y, float w, float h,
              brls::Style, brls::FrameContext*) override {
        const float cx = x + w * .5f, cy = y + h * .5f, r = std::min(w, h) * .5f - 3.f;
        nvgBeginPath(vg); nvgCircle(vg, cx, cy, r);
        nvgStrokeColor(vg, nvgRGBA(255,255,255,36)); nvgStrokeWidth(vg, 4.f); nvgStroke(vg);
        nvgBeginPath(vg);
        nvgArc(vg, cx, cy, r, -NVG_PI * .5f, -NVG_PI * .5f + fill_ * NVG_PI * 2.f, NVG_CW);
        nvgStrokeColor(vg, uiPalette().accent); nvgStrokeWidth(vg, 4.f); nvgLineCap(vg, NVG_ROUND); nvgStroke(vg);
    }
};

class DashboardClock : public brls::Label {
    std::time_t minute_ = -1;
public:
    DashboardClock() { setText("00:00"); }
    void draw(NVGcontext* vg, float x, float y, float w, float h,
              brls::Style style, brls::FrameContext* ctx) override {
        const auto now = std::time(nullptr);
        if (now / 60 != minute_) {
            minute_ = now / 60;
            char text[16]{};
            std::tm local{};
            if (localtime_r(&now, &local) && std::strftime(text, sizeof(text), "%I:%M %p", &local))
                setText(text + (text[0] == '0' ? 1 : 0));
        }
        Label::draw(vg, x, y, w, h, style, ctx);
    }
};

// Lightweight procedural artwork shared by Home and personalization previews.
void drawBuiltinWallpaper(NVGcontext* vg, float x, float y, float w, float h,
                          const std::string& id, float time) {
    const auto accent = uiPalette().accent;
    nvgSave(vg);
    nvgIntersectScissor(vg, x, y, w, h);
    nvgBeginPath(vg);
    nvgRect(vg, x, y, w, h);
    if (id == kMidnightWallpaper) {
        nvgFillColor(vg, nvgRGB(9, 12, 19));
    } else {
        const auto center = id == kDuskWallpaper ? nvgRGB(111, 48, 86) :
            id == kAuroraWallpaper ? nvgRGB(18, 75, 84) :
            nvgLerpRGBA(nvgRGB(9, 12, 19), accent, .45f);
        nvgFillPaint(vg, nvgRadialGradient(vg, x+w*.65f, y+h*.42f, 0, w*.74f,
            center, nvgRGB(9, 12, 19)));
    }
    nvgFill(vg);
    if (id == kRibbonWallpaper) {
        // Two layered ribbons with a bright leading edge and a dark fold.
        for(int i=0;i<6;++i) {
            const float phase=time*.24f+i*.24f;
            const float bend=std::sin(phase)*.1f;
            const float level=(i<3?.10f:.65f)+(i%3)*.077f;
            const auto shade=nvgLerpRGBA(nvgRGB(8,8,24),accent,.72f-.16f*(i%3));
            nvgBeginPath(vg);
            nvgMoveTo(vg,x-w*.02f,y+h*(level-.42f));
            nvgBezierTo(vg,x+w*(.21f+bend),y+h*(level+.74f),x+w*.64f,y+h*(level-.4f+bend),x+w*1.02f,y+h*(level+.23f));
            nvgLineTo(vg,x+w*1.02f,y+h*1.4f);
            nvgLineTo(vg,x-w*.02f,y+h*1.4f); nvgClosePath(vg);
            nvgFillPaint(vg,nvgLinearGradient(vg,x,y+h*level,x+w*.88f,y+h*(level+.25f),
                shade,nvgRGB(7,6,22)));
            nvgFill(vg);
        }
    } else if (id == kAuroraWallpaper || id == kDuskWallpaper) {
        const float shift = id == kAuroraWallpaper ? std::sin(time*.18f)*h*.09f : 0;
        for (int i = 0; i < 4; ++i) {
            const float level = y+h*(.32f+i*.14f)+shift;
            auto color = id == kAuroraWallpaper ? nvgRGB(62, 235, 196) : nvgRGB(245, 130, 98);
            color.a = .14f + i*.035f;
            nvgBeginPath(vg);
            nvgMoveTo(vg, x, level+h*.2f);
            nvgBezierTo(vg, x+w*.27f, level-h*.5f, x+w*.60f, level+h*.32f, x+w, level-h*.2f);
            nvgLineTo(vg, x+w, y+h);
            nvgLineTo(vg, x, y+h);
            nvgClosePath(vg);
            nvgFillColor(vg, color);
            nvgFill(vg);
        }
    } else if (id == kPrismWallpaper || id == kTideWallpaper) {
        const bool prism=id==kPrismWallpaper;
        for(int i=0;i<8;++i){
            const float shift=std::sin(time*.19f+i*.55f)*h*.065f;
            auto c=nvgLerpRGBA(accent,prism?nvgRGB(110,95,245):nvgRGB(32,191,214),i/8.f);c.a=.13f;
            nvgBeginPath(vg);nvgMoveTo(vg,x,y+h*(i*.12f)+shift);
            nvgLineTo(vg,x+w*.43f,y+h*(i*.12f+.17f)-shift);
            nvgLineTo(vg,x+w,y+h*(i*.12f-.16f)+shift);
            nvgStrokeColor(vg,c);nvgStrokeWidth(vg,prism?34:12);nvgStroke(vg);
        }
    } else if (id == kOrbitWallpaper || id.empty()) {
        auto color = id.empty() ? nvgRGB(181,216,226) : accent;
        color.a = .32f;
        nvgStrokeColor(vg, color);
        nvgStrokeWidth(vg, 1);
        nvgBeginPath(vg);
        for (int i = 0; i < 14; ++i)
            nvgEllipse(vg, x+w*.62f, y+h*.40f, w*(.04f+i*.048f), h*(.06f+i*.075f));
        nvgStroke(vg);
    }
    nvgRestore(vg);
}

class WallpaperPreview : public brls::Box {
public:
    void setDesign(const std::string& id) { id_=id; }
    explicit WallpaperPreview(std::string id) : Box(brls::Axis::COLUMN), id_(std::move(id)) {}
    void draw(NVGcontext* vg, float x, float y, float w, float h,
              brls::Style style, brls::FrameContext* ctx) override {
        const auto elapsed=std::chrono::duration<float>(std::chrono::steady_clock::now()-start_).count();
        drawBuiltinWallpaper(vg, x, y, w, h, id_, dashboardMotionEnabled()?elapsed:0);
        Box::draw(vg, x, y, w, h, style, ctx);
    }
protected:
    std::string id_;
    const std::chrono::steady_clock::time_point start_=std::chrono::steady_clock::now();
};

class Dashboard : public brls::Box {
public:
    explicit Dashboard(GameArt* wallpaper) : Box(brls::Axis::COLUMN), wallpaper_(wallpaper) {}
    void draw(NVGcontext* vg, float x, float y, float w, float h,
              brls::Style style, brls::FrameContext* ctx) override {
        if (wallpaper_->hasArtwork()) {
            Box::draw(vg, x, y, w, h, style, ctx);
            return;
        }
        auto paintHomeScrim = [](NVGcontext* vg, float x, float y, float w, float h) {
            nvgBeginPath(vg); nvgRect(vg, x, y, w, h);
            nvgFillPaint(vg, nvgLinearGradient(vg, x, y, x, y+176.f,
                nvgRGBA(8,8,10,214), nvgRGBA(8,8,10,0)));
            nvgFill(vg);
            nvgBeginPath(vg); nvgRect(vg, x, y, w, h);
            nvgFillPaint(vg, nvgLinearGradient(vg, x, y, x, y+72.f,
                nvgRGBA(0,0,0,118), nvgRGBA(0,0,0,0)));
            nvgFill(vg);
            nvgBeginPath(vg); nvgRect(vg, x, y, w, h);
            nvgFillPaint(vg, nvgLinearGradient(vg, x, y+h*.50f, x, y+h,
                nvgRGBA(0,0,0,0), nvgRGBA(8,8,10,204)));
            nvgFill(vg);
        };
        if (isBuiltinWallpaper(wallpaperUrl()) && wallpaperUrl() != kOrbitWallpaper) {
            const auto seconds = std::chrono::duration<float>(std::chrono::steady_clock::now() - orbit_start_).count();
            drawBuiltinWallpaper(vg, x, y, w, h, wallpaperUrl(), dashboardMotionEnabled() ? seconds : 0);
            dim(vg, x, y, w, h);
            paintHomeScrim(vg, x, y, w, h);
            Box::draw(vg, x, y, w, h, style, ctx);
            return;
        }
        nvgSave(vg);
        nvgIntersectScissor(vg, x, y, w, h);
        nvgBeginPath(vg);
        nvgRect(vg, x, y, w, h);
        nvgFillPaint(vg, nvgRadialGradient(vg, x+w*.70f, y+h*.48f, 0, w*.65f,
            nvgRGB(23, 50, 63), nvgRGB(6, 14, 25)));
        nvgFill(vg);
        // Nested contours around two peaks, batched into a single stroke.
        nvgTranslate(vg, x+w*.5f, y+h*.5f);
        float angle = -.34f;
        if (wallpaperUrl() == kOrbitWallpaper && dashboardMotionEnabled()) {
            const auto elapsed = std::chrono::steady_clock::now() - orbit_start_;
            const float seconds = std::chrono::duration<float>(elapsed).count();
            angle += .16f * std::sin(seconds * .12f);
        }
        nvgRotate(vg, angle);
        auto contour = wallpaperUrl() == kOrbitWallpaper ? uiPalette().accent : nvgRGB(181, 216, 226);
        contour.a = wallpaperUrl() == kOrbitWallpaper ? .40f : .22f;
        nvgStrokeColor(vg, contour);
        nvgStrokeWidth(vg, 1);
        nvgBeginPath(vg);
        for (int i = 0; i < 23; ++i) {
            const float r = 32 + i*30;
            nvgMoveTo(vg, -r-210, -220);
            nvgBezierTo(vg, -r-210, -220-r, r-210, -220-r, r-210, -220);
            nvgBezierTo(vg, r-210, -220+r*.6f, -210-r*.38f, -220+r*1.4f, -210-r, -220);
            nvgClosePath(vg);
            nvgMoveTo(vg, 425+r, 280);
            nvgBezierTo(vg, 425+r, 280+r, 425-r, 280+r, 425-r, 280);
            nvgBezierTo(vg, 425-r, 280-r, 425+r*.55f, 280-r*1.25f, 425+r, 280);
            nvgClosePath(vg);
        }
        nvgStroke(vg);
        nvgRestore(vg);
        dim(vg, x, y, w, h);
        paintHomeScrim(vg, x, y, w, h);
        Box::draw(vg, x, y, w, h, style, ctx);
    }
private:
    static void dim(NVGcontext* vg,float x,float y,float w,float h) {
        if (!dashboardDimPercent()) return;
        nvgBeginPath(vg); nvgRect(vg,x,y,w,h);
        nvgFillColor(vg,nvgRGBA(0,0,0,dashboardDimPercent()*255/100)); nvgFill(vg);
    }
    GameArt* wallpaper_;
    const std::chrono::steady_clock::time_point orbit_start_ = std::chrono::steady_clock::now();
};

// Series X Home keeps the focused recent-row title above the shelf, never
// across the tile badges. Hide it while the Guide covers Home.
class HomeFocusCaption final : public brls::Box {
public:
    HomeFocusCaption(std::shared_ptr<std::string> title, std::shared_ptr<size_t> slot,
                     std::shared_ptr<bool> guide_visible)
        : Box(brls::Axis::COLUMN), title_(std::move(title)), slot_(std::move(slot)),
          guide_visible_(std::move(guide_visible)) {
        setHeight(28);
        setWidth(1144);
        setShrink(0);
    }
    void draw(NVGcontext* vg, float x, float y, float w, float h,
              brls::Style, brls::FrameContext*) override {
        if (!title_ || title_->empty() || (guide_visible_ && *guide_visible_)) return;
        const size_t slot = slot_ ? *slot_ : 0;
        const auto pose = homePose(slot, slot);
        const float tile_left = x + slot * homePitch + pose.offset;
        const float max_width = std::max(80.f, std::min(560.f, x + w - tile_left));
        nvgSave(vg);
        nvgIntersectScissor(vg, x, y, w, h);
        nvgFontFace(vg, uiFontFace());
        nvgFontSize(vg, 20);
        nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        const auto label = ellipsizeToWidth(vg, *title_, max_width);
        const float cy = y + h * .5f;
        nvgFillColor(vg, nvgRGBA(0, 0, 0, 168));
        nvgText(vg, tile_left + 1.2f, cy + 1.4f, label.c_str(), nullptr);
        nvgFillColor(vg, nvgRGB(255, 255, 255));
        nvgText(vg, tile_left, cy, label.c_str(), nullptr);
        nvgRestore(vg);
    }
private:
    std::shared_ptr<std::string> title_;
    std::shared_ptr<size_t> slot_;
    std::shared_ptr<bool> guide_visible_;
};

// Reserve exactly one expanded slot. Changing selection shifts only the
// intervening covers, preserving the two outer edges of the shelf.
class HomeGameTile final : public brls::Box {
public:
    HomeGameTile(const std::string& title, size_t slot, std::shared_ptr<size_t> selected)
        : Box(brls::Axis::COLUMN), slot_(slot), selected_(std::move(selected)),
          pose_(homePose(slot_,*selected_)), title_(title) {
        // Keep controller focus geometry stable during the entire animation.
        setWidth(homeSlotWidth);
        setHeight(homeWide);
        setShrink(0);
        setFocusable(true);
        setHideHighlight(true);
        cover_ = new brls::Image();
        cover_->setWidth(homeWide); cover_->setHeight(homeWide);
        cover_->detach(); cover_->setDetachedPosition(0,0);
        cover_->setScalingType(brls::ImageScalingType::FILL);
        cover_->setCornerRadius(8);
        cover_->setImageFromRes("img/platform/xbox.png");
        addView(cover_);
        caption_ = makeMutedLabel(title, 16);
        caption_->setSingleLine(true);
        caption_->setHorizontalAlign(brls::HorizontalAlign::CENTER);
        caption_->setVerticalAlign(brls::VerticalAlign::CENTER);
        caption_->setTextColor(nvgRGB(255,255,255));
        caption_->setBackgroundColor(nvgRGBA(8,8,8,0));
        caption_->setHeight(36);
        caption_->setWidth(homeWide);
        caption_->detach();
        caption_->setDetachedPosition(0,homeWide-36);
        caption_->setVisibility(brls::Visibility::GONE);
        addView(caption_);
    }
    brls::Image* cover() const { return cover_; }
    void badges(bool favorite,bool later) {favorite_=favorite; later_=later;}
    void onFocusGained() override { Box::onFocusGained(); *selected_=slot_; focused_ = true; }
    void onFocusLost() override { Box::onFocusLost(); focused_ = false; }
    void draw(NVGcontext* vg, float x, float y, float w, float h,
              brls::Style style, brls::FrameContext* ctx) override {
        const auto now=std::chrono::steady_clock::now();
        const auto target=homePose(slot_,*selected_);
        const float dt=std::chrono::duration<float>(now-last_).count();
        last_=now;
        const float blend=dashboardMotionEnabled() ? std::min(1.f,dt*18.f) : 1.f;
        pose_.offset+=(target.offset-pose_.offset)*blend;
        pose_.side+=(target.side-pose_.side)*blend;
        const float size_=pose_.side, left=x+pose_.offset, top=y+h-size_;
        nvgSave(vg);
        if (focused_) drawXboxTileShadow(vg, left, top, size_, size_, 8.f);
        if(slot_==*selected_) {
            nvgSave(vg);
            nvgTranslate(vg,left,top);
            nvgScale(vg,size_/homeWide,size_/homeWide);
            nvgTranslate(vg,-x,-y);
            Box::draw(vg,x,y,w,h,style,ctx);
            nvgRestore(vg);
        } else {
            const int texture=cover_->getTexture();
            nvgBeginPath(vg); nvgRoundedRect(vg,left,top,size_,size_,8);
            if(texture>0) nvgFillPaint(vg,nvgImagePattern(vg,left,top,size_,size_,0,texture,1));
            else nvgFillColor(vg,uiPalette().surface);
            nvgFill(vg);
        }
        if(slot_==*selected_) {
            nvgBeginPath(vg);
            nvgRoundedRect(vg,left,top+size_-32,size_,32,8);
            nvgFillPaint(vg,nvgLinearGradient(vg,left,top+size_-32,left,top+size_,
                nvgRGBA(0,0,0,0),nvgRGBA(0,0,0,168)));
            nvgFill(vg);
        }
        {
            const float badge=18;
            nvgBeginPath(vg); nvgRoundedRect(vg,left+6,top+size_-badge-6,28,badge,4);
            nvgFillColor(vg,nvgRGBA(8,8,10,210)); nvgFill(vg);
            nvgFontFace(vg,uiFontFace()); nvgFontSize(vg,10);
            nvgFillColor(vg,nvgRGB(255,255,255));
            nvgTextAlign(vg,NVG_ALIGN_CENTER|NVG_ALIGN_MIDDLE);
            nvgText(vg,left+20,top+size_-badge*.5f-6,"X|S",nullptr);
            nvgBeginPath(vg); nvgRoundedRect(vg,left+size_-26,top+size_-24,20,18,4);
            nvgFillColor(vg,nvgRGBA(8,8,10,210)); nvgFill(vg);
            nvgStrokeColor(vg,nvgRGB(255,255,255)); nvgStrokeWidth(vg,1.4f);
            nvgBeginPath(vg);
            nvgMoveTo(vg,left+size_-22,top+size_-12);
            nvgBezierTo(vg,left+size_-24,top+size_-16,left+size_-20,top+size_-20,left+size_-16,top+size_-18);
            nvgBezierTo(vg,left+size_-14,top+size_-22,left+size_-8,top+size_-20,left+size_-8,top+size_-15);
            nvgBezierTo(vg,left+size_-5,top+size_-14,left+size_-6,top+size_-10,left+size_-10,top+size_-10);
            nvgLineTo(vg,left+size_-22,top+size_-10);
            nvgStroke(vg);
        }
        if(favorite_ || later_) {
            const float cy=top+17;
            nvgBeginPath(vg);
            nvgRoundedRect(vg,left+4,cy-12,favorite_ && later_?46:25,24,6);
            nvgFillColor(vg,nvgRGBA(5,8,13,222)); nvgFill(vg);
            if(favorite_) {
                nvgBeginPath(vg);
                for(int i=0;i<10;++i) {
                    const float angle=i*.62831853f, radius=i%2?4.f:9.f;
                    const float px=left+16+radius*std::sin(angle),py=cy-radius*std::cos(angle);
                    if(i==0) nvgMoveTo(vg,px,py); else nvgLineTo(vg,px,py);
                }
                nvgClosePath(vg); nvgFillColor(vg,nvgRGB(255,211,82)); nvgFill(vg);
            }
            if(later_) {
                const float cx=left+(favorite_?38:16);
                nvgBeginPath(vg); nvgCircle(vg,cx,cy,7);
                nvgMoveTo(vg,cx,cy-4); nvgLineTo(vg,cx,cy); nvgLineTo(vg,cx+3,cy+2);
                nvgStrokeWidth(vg,1.7f); nvgStrokeColor(vg,nvgRGB(255,255,255)); nvgStroke(vg);
            }
        }
        if (focused_) drawXboxAccentFocusRing(vg, left, top, size_, size_, 8.f);
        nvgRestore(vg);
    }
private:
    size_t slot_;
    std::shared_ptr<size_t> selected_;
    HomePose pose_;
    std::chrono::steady_clock::time_point last_=std::chrono::steady_clock::now();
    bool focused_ = false, favorite_=false, later_=false;
    std::string title_;
    brls::Label* caption_ = nullptr;
    brls::Image* cover_ = nullptr;
};

// Series X closes the recent row with a 2x2 "My games & apps" collage.
class HomeLibraryTile final : public brls::Box {
public:
    HomeLibraryTile(size_t slot, std::shared_ptr<size_t> selected, const std::vector<brls::Image*>& covers)
        : Box(brls::Axis::COLUMN), slot_(slot), selected_(std::move(selected)),
          pose_(homePose(slot_, *selected_)), covers_(covers) {
        setWidth(homeSlotWidth);
        setHeight(homeWide);
        setShrink(0);
        setFocusable(true);
        setHideHighlight(true);
    }
    void onFocusGained() override { Box::onFocusGained(); *selected_ = slot_; focused_ = true; }
    void onFocusLost() override { Box::onFocusLost(); focused_ = false; }
    void draw(NVGcontext* vg, float x, float y, float w, float h,
              brls::Style, brls::FrameContext*) override {
        const auto now = std::chrono::steady_clock::now();
        const auto target = homePose(slot_, *selected_);
        const float dt = std::chrono::duration<float>(now - last_).count();
        last_ = now;
        const float blend = dashboardMotionEnabled() ? std::min(1.f, dt * 18.f) : 1.f;
        pose_.offset += (target.offset - pose_.offset) * blend;
        pose_.side += (target.side - pose_.side) * blend;
        const float size_ = pose_.side, left = x + pose_.offset, top = y + h - size_;
        nvgSave(vg);
        if (focused_) drawXboxTileShadow(vg, left, top, size_, size_, 8.f);
        nvgBeginPath(vg);
        nvgRoundedRect(vg, left, top, size_, size_, 8);
        nvgFillColor(vg, nvgRGB(28, 28, 30));
        nvgFill(vg);
        const float gap = 4.f, cell = (size_ - gap * 3.f) * .5f;
        for (int i = 0; i < 4; ++i) {
            const float cx = left + gap + (i % 2) * (cell + gap);
            const float cy = top + gap + (i / 2) * (cell + gap);
            nvgBeginPath(vg);
            nvgRoundedRect(vg, cx, cy, cell, cell, 4);
            const int texture = i < int(covers_.size()) && covers_[size_t(i)] ? covers_[size_t(i)]->getTexture() : 0;
            if (texture > 0) nvgFillPaint(vg, nvgImagePattern(vg, cx, cy, cell, cell, 0, texture, 1));
            else nvgFillColor(vg, uiPalette().surface_alt);
            nvgFill(vg);
        }
        nvgBeginPath(vg);
        nvgRoundedRect(vg, left, top + size_ - 36, size_, 36, 8);
        nvgFillPaint(vg, nvgLinearGradient(vg, left, top + size_ - 36, left, top + size_,
            nvgRGBA(0, 0, 0, 0), nvgRGBA(0, 0, 0, 210)));
        nvgFill(vg);
        nvgFontFace(vg, uiFontFace());
        nvgFontSize(vg, 12);
        nvgFillColor(vg, nvgRGB(255, 255, 255));
        nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgText(vg, left + size_ * .5f, top + size_ - 16,
                brls::getStr("lunarnx/dashboard/my_games_apps").c_str(), nullptr);
        if (focused_) drawXboxAccentFocusRing(vg, left, top, size_, size_, 8.f);
        nvgRestore(vg);
    }
private:
    size_t slot_;
    std::shared_ptr<size_t> selected_;
    HomePose pose_;
    std::chrono::steady_clock::time_point last_ = std::chrono::steady_clock::now();
    bool focused_ = false;
    const std::vector<brls::Image*>& covers_;
};

// Reuse the visible covers for the wide dashboard artwork. No extra
// HTTP requests, texture uploads or retained copies of game posters.
class DashboardLink : public brls::Box {
    float emphasis_=0;
    bool active_=false;
    std::chrono::steady_clock::time_point last_=std::chrono::steady_clock::now();
    const std::vector<brls::Image*>& covers_;
    size_t index_;
public:
    void onFocusGained() override { Box::onFocusGained(); active_=true; }
    void onFocusLost() override { Box::onFocusLost(); active_=false; }
    DashboardLink(const std::vector<brls::Image*>& covers, size_t index)
        : Box(brls::Axis::COLUMN), covers_(covers), index_(index) {
        setHideHighlight(true);
        setHideHighlightBackground(true);
    }

    void draw(NVGcontext* vg, float x, float y, float w, float h,
              brls::Style style, brls::FrameContext* ctx) override {
        nvgSave(vg);
        nvgIntersectScissor(vg,x,y,w,h);
        const auto now=std::chrono::steady_clock::now();
        const float dt=std::chrono::duration<float>(now-last_).count();
        last_=now;
        emphasis_+=((active_?1.f:0.f)-emphasis_)*std::min(1.f,dt*16.f);
        const float zoom=dashboardMotionEnabled()?1.f+emphasis_*.055f:1.f;
        nvgTranslate(vg,x+w*.5f,y+h*.5f);
        nvgScale(vg,zoom,zoom);
        nvgTranslate(vg,-x-w*.5f,-y-h*.5f);
        (void)covers_;
        nvgBeginPath(vg);
        nvgRoundedRect(vg, x, y, w, h, 10);
        if (index_ == 0) {
            nvgFillPaint(vg, nvgLinearGradient(vg, x, y, x+w, y+h,
                nvgRGB(92, 62, 196), nvgRGB(48, 36, 128)));
        } else if (index_ == 3) {
            nvgFillColor(vg, uiPalette().accent);
        } else {
            nvgFillColor(vg, nvgRGBA(28, 28, 30, 228));
        }
        nvgFill(vg);
        if (index_ == 1 || index_ == 2) {
            nvgBeginPath(vg);
            nvgRoundedRect(vg, x, y, w, h, 10);
            nvgFillPaint(vg, nvgLinearGradient(vg, x, y, x, y + h * .46f,
                nvgRGBA(255, 255, 255, 22), nvgRGBA(255, 255, 255, 0)));
            nvgFill(vg);
        }
        nvgTranslate(vg, x+w/2, y+52);
        nvgStrokeColor(vg, uiPalette().text);
        nvgFillColor(vg, uiPalette().text);
        nvgStrokeWidth(vg, 2.4f);
        nvgLineCap(vg, NVG_ROUND);
        nvgLineJoin(vg, NVG_ROUND);
        nvgBeginPath(vg);
        if (index_ == 0) {
            nvgRoundedRect(vg,-16,-12,32,24,3);
            nvgMoveTo(vg,-8,-12); nvgLineTo(vg,-8,-18);
            nvgLineTo(vg,8,-18); nvgLineTo(vg,8,-12);
        } else if (index_ == 1) {
            nvgCircle(vg,-6,-6,6);
            nvgMoveTo(vg,-18,14); nvgQuadTo(vg,-18,2,-6,2); nvgQuadTo(vg,6,2,6,14);
            nvgCircle(vg,10,-10,5);
            nvgMoveTo(vg,4,14); nvgQuadTo(vg,16,8,18,14);
        } else if (index_ == 2) {
            nvgMoveTo(vg,-16,8);
            nvgBezierTo(vg,-24,2,-16,-8,-8,-6);
            nvgBezierTo(vg,-4,-16,14,-14,16,-4);
            nvgBezierTo(vg,24,-2,24,10,14,10);
            nvgClosePath(vg);
        } else {
            nvgMoveTo(vg,-10,-8); nvgLineTo(vg,10,-8); nvgLineTo(vg,10,8); nvgLineTo(vg,-10,8); nvgClosePath(vg);
            nvgMoveTo(vg,-4,-2); nvgLineTo(vg,6,-2);
            nvgMoveTo(vg,2,-6); nvgLineTo(vg,6,-2); nvgLineTo(vg,2,2);
        }
        nvgStroke(vg);
        nvgRestore(vg);
        Box::draw(vg, x, y, w, h, style, ctx);
        nvgBeginPath(vg);
        nvgRoundedRect(vg, x + .5f, y + .5f, w - 1, h - 1, 10);
        nvgStrokeColor(vg, nvgRGBA(255, 255, 255, index_ == 1 || index_ == 2 ? 46 : 32));
        nvgStrokeWidth(vg, 1);
        nvgStroke(vg);
        if (active_) drawXboxAccentFocusRing(vg, x, y, w, h, 10.f);
    }
};

class ColorSwatch final : public brls::Box {
    bool focused_ = false;
    bool selected_ = false;
public:
    explicit ColorSwatch(bool selected) : Box(brls::Axis::COLUMN), selected_(selected) {
        setWidth(176); setHeight(92); setMarginRight(12); setCornerRadius(8);
        setFocusable(true); setHideHighlight(true); setHideHighlightBackground(true);
    }
    void onFocusGained() override { Box::onFocusGained(); focused_ = true; }
    void onFocusLost() override { Box::onFocusLost(); focused_ = false; }
    void draw(NVGcontext* vg, float x, float y, float w, float h,
              brls::Style style, brls::FrameContext* ctx) override {
        Box::draw(vg, x, y, w, h, style, ctx);
        if (selected_) {
            const float cx = x + w - 22, cy = y + 22;
            nvgBeginPath(vg); nvgCircle(vg, cx, cy, 12);
            nvgFillColor(vg, nvgRGB(255, 255, 255)); nvgFill(vg);
            nvgBeginPath(vg);
            nvgMoveTo(vg, cx - 5, cy); nvgLineTo(vg, cx - 1.5f, cy + 4); nvgLineTo(vg, cx + 6, cy - 4);
            nvgStrokeColor(vg, nvgRGB(18, 18, 18)); nvgStrokeWidth(vg, 2.4f);
            nvgLineCap(vg, NVG_ROUND); nvgLineJoin(vg, NVG_ROUND); nvgStroke(vg);
        }
        if (focused_) drawXboxFocusRing(vg, x, y, w, h, 8.f);
    }
};

class AppearanceActivity final : public brls::Activity {
public:
    explicit AppearanceActivity(std::function<void(bool)> done, std::function<void()> preferences) : done_(std::move(done)), preferences_(std::move(preferences)) {}

    brls::View* createContentView() override {
        const auto& p = uiPalette();
        auto* page = new SettingsDeck();
        page->registerAction(brls::getStr("lunarnx/common/back"), brls::ControllerButton::BUTTON_B,
            [page](brls::View*) { return page->backToMenu() || brls::Application::popActivity(brls::TransitionAnimation::NONE); });
        auto* colors = new brls::Box(brls::Axis::COLUMN);
        std::vector<std::vector<brls::View*>> routes;
        for (int base = 0; base < kAccentCount; base += 6) {
            auto* row = new brls::Box(brls::Axis::ROW);
            row->setMarginTop(16);
            routes.emplace_back();
            for (int i = base; i < std::min(base + 6, kAccentCount); ++i) {
                auto* swatch = new ColorSwatch(i == accentIndex());
                swatch->setBackgroundColor(accentColor(i));
                swatch->registerClickAction([this, i](brls::View*) { return save(i, wallpaperUrl()); });
                row->addView(swatch);
                routes.back().push_back(swatch);
            }
            colors->addView(row);
        }
        wireVerticalGridNavigation(routes);
        auto* colorHint = new HintLegend();
        colorHint->setHeight(36); colorHint->setMarginTop(18);
        colorHint->setItems({{"A", brls::getStr("lunarnx/dashboard/hint_select")},
                             {"B", brls::getStr("lunarnx/common/back")}});
        colors->addView(colorHint);
        page->addSection(brls::getStr("lunarnx/dashboard/color"), "", UiIcon::Settings, colors);
        routes.clear();
        auto* wallpaperPane = new brls::Box(brls::Axis::COLUMN);
        const std::string ids[] = {"", kOrbitWallpaper, kAuroraWallpaper, kDuskWallpaper, kMidnightWallpaper, kAccentWallpaper, kRibbonWallpaper, kTideWallpaper, kPrismWallpaper};
        const char* names[] = {"default_preview", "orbit", "aurora", "dusk", "midnight", "accent_wallpaper", "ribbons", "tide", "prism"};
        auto* backgrounds = new brls::Box(brls::Axis::ROW);
        backgrounds->setMarginTop(10);
        routes.emplace_back();
        for (int i = 0; i < 9; ++i) {
            if(i==5) {
                wallpaperPane->addView(backgrounds);
                backgrounds=new brls::Box(brls::Axis::ROW);
                backgrounds->setMarginTop(12);
                routes.emplace_back();
            }
            auto* tile = new brls::Box(brls::Axis::COLUMN);
            tile->setWidth(214); tile->setHeight(158);
            tile->setMarginRight(12);
            tile->setCornerRadius(8);
            tile->setBackgroundColor(wallpaperUrl() == ids[i] ? p.accent_soft : nvgRGB(28, 28, 28));
            tile->setBorderThickness(1);
            tile->setBorderColor(nvgRGBA(255, 255, 255, 28));
            tile->setFocusable(true);
            tile->setHideHighlightBackground(true);
            auto* preview = new WallpaperPreview(ids[i]);
            preview->setHeight(99);
            tile->addView(preview);
            auto* label = makeMutedLabel(brls::getStr(std::string("lunarnx/dashboard/") + names[i]), 15);
            label->setHeight(32);
            label->setHorizontalAlign(brls::HorizontalAlign::CENTER);
            label->setSingleLine(true);
            tile->addView(label);
            if (wallpaperUrl() == ids[i]) {
                auto* selected = makeMutedLabel(brls::getStr("lunarnx/dashboard/selected"), 13);
                selected->setTextColor(p.accent);
                selected->setHorizontalAlign(brls::HorizontalAlign::CENTER);
                tile->addView(selected);
            }
            tile->registerClickAction([this, id = ids[i]](brls::View*) { return save(accentIndex(), id); });
            backgrounds->addView(tile);
            routes.back().push_back(tile);
        }
        wallpaperPane->addView(backgrounds);
        auto* hint = makeMutedLabel(brls::getStr("lunarnx/dashboard/wallpaper_hint"), 18);
        hint->setHeight(40);
        hint->setMarginTop(16);
        wallpaperPane->addView(hint);
        wireVerticalGridNavigation(routes);
        page->addSection(brls::getStr("lunarnx/dashboard/wallpaper"), "", UiIcon::Home, wallpaperPane);
        page->addTile(brls::getStr("lunarnx/dashboard/game_wallpaper"), UiIcon::Library, [done = done_] {
            return brls::Application::popActivity(brls::TransitionAnimation::NONE, [done] { done(true); });
        });
        page->addTile(brls::getStr("lunarnx/dashboard/home_preferences"), UiIcon::Settings, [action = preferences_] {
            return brls::Application::popActivity(brls::TransitionAnimation::NONE, action);
        });
        return makeAppFrame(brls::getStr("lunarnx/dashboard/personalize"), page);
    }

private:
    bool save(int index, const std::string& url) {
        if (!saveAppearance(index, url)) {
            brls::Application::notify(brls::getStr("lunarnx/dashboard/save_failed"));
            return true;
        }
        return brls::Application::popActivity(brls::TransitionAnimation::NONE,
            [done = done_] { done(false); });
    }
    std::function<void(bool)> done_;
    std::function<void()> preferences_;
};

struct DashboardEntry {
    std::string label;
    UiIcon icon;
    std::function<void()> action;
    std::string cover;
    std::function<void()> play;
};

// A stable snapshot keeps focus on the same game after a toggle. Only
// construct one page of controls even for very large collections.
class OwnershipSettings final : public brls::Activity {
    static constexpr size_t pageSize=8;
    size_t offset=0;
    brls::Label* range=nullptr;
    std::vector<brls::Button*> rows;
    void refresh() {
        const auto end=std::min(offset+pageSize,games.size());
        range->setText(std::to_string(offset+1)+" – "+std::to_string(end)+" / "+std::to_string(games.size()));
        for(size_t i=0;i<rows.size();++i) {
            auto* row=rows[i];
            row->setVisibility(offset+i<end?brls::Visibility::VISIBLE:brls::Visibility::GONE);
            if(offset+i>=end) continue;
            const auto& game=games[offset+i];
            const bool on=checked(game.second);
            row->setText(brls::getStr(on?"lunarnx/dashboard/mark_on":"lunarnx/dashboard/mark_off")+"      "+game.first);
            row->setBackgroundColor(on?uiPalette().accent_soft:uiPalette().card);
        }
    }
public:
    std::vector<std::pair<std::string,std::string>> games;
    std::function<bool(const std::string&)> checked;
    std::function<bool(const std::string&,bool)> save;
    brls::View* createContentView() override {
        auto* page=new brls::Box(brls::Axis::COLUMN);
        page->setBackgroundColor(uiPalette().background); page->setPadding(38,84,28,84);
        auto* title=makeMutedLabel(brls::getStr("lunarnx/dashboard/manage_owned"),32);
        title->setTextColor(uiPalette().text); title->setHeight(56); page->addView(title);
        auto* help=makeMutedLabel(brls::getStr("lunarnx/dashboard/owned_help"),18);
        help->setHeight(48); page->addView(help);
        for(size_t i=0;i<pageSize;++i) {
            auto* row=makeSidebarButton("",false,UiIcon::None);
            row->setPaddingLeft(22); row->setHeight(56); row->setMarginBottom(6);
            row->registerClickAction([this,i](brls::View*) {
                if(offset+i>=games.size()) return true;
                const auto& key=games[offset+i].second;
                if(save(key,!checked(key))) { menuAudio().play(Cue::Select); refresh(); }
                return true;
            });
            rows.push_back(row); page->addView(row);
        }
        range=makeMutedLabel("",17); range->setHeight(38); page->addView(range);
        if(games.size()>pageSize) {
            page->addView(makeMutedLabel(brls::getStr("lunarnx/dashboard/owned_pages"),16));
            for(int direction:{-1,1})
                page->registerAction("",direction<0?brls::ControllerButton::BUTTON_LT:brls::ControllerButton::BUTTON_RT,
                    [this,direction](brls::View*) {
                        if(direction<0 && offset) offset-=pageSize;
                        else if(direction>0 && offset+pageSize<games.size()) offset+=pageSize;
                        else return true;
                        brls::Application::giveFocus(rows.front());
                        refresh();
                        return true;
                    },true,false);
        }
        refresh();
        auto* ownedHints = new HintLegend();
        ownedHints->setHeight(34);
        ownedHints->setItems({{"A", brls::getStr("lunarnx/dashboard/hint_select")},
                              {"B", brls::getStr("lunarnx/common/back")}});
        page->addView(ownedHints);
        page->registerAction(brls::getStr("lunarnx/common/back"),brls::ControllerButton::BUTTON_B,
            [](brls::View*){return brls::Application::popActivity();});
        return page;
    }
};

class ConsoleSettings final : public brls::Activity {
public:
    struct Section {
        std::string name;
        std::vector<DashboardEntry> entries;
    };
    std::vector<Section> sections;
    std::string user;
    std::shared_ptr<const std::string> portrait;
    brls::View* createContentView() override {
        auto* root=new brls::Box(brls::Axis::ROW);
        root->setBackgroundColor(uiPalette().background);
        auto* side=new brls::Box(brls::Axis::COLUMN);
        side->setWidth(318);
        side->setBackgroundColor(uiPalette().surface);
        side->setPadding(42,0,0,0);
        auto* account=new brls::Box(brls::Axis::ROW);
        account->setPaddingLeft(32); account->setAlignItems(brls::AlignItems::CENTER);
        auto* gear=makeSidebarButton("",false,UiIcon::Settings);
        gear->setWidth(44); gear->setFocusable(false); account->addView(gear);
        auto* avatar=new brls::Image();
        avatar->setWidth(34); avatar->setHeight(34); avatar->setCornerRadius(17);
        avatar->setScalingType(brls::ImageScalingType::FILL);
        avatar->setImageFromRes("img/platform/xbox.png");
        if(portrait) {
            avatar->setFreeTexture(false);
            avatar->setImageFromMem(reinterpret_cast<const unsigned char*>(portrait->data()),static_cast<int>(portrait->size()));
            avatar->setFreeTexture(true);
        }
        account->addView(avatar);
        auto* profile=makeMutedLabel(user,17);
        profile->setMarginLeft(10); profile->setWidth(184);
        profile->setSingleLine(true);
        profile->setHeight(70);
        account->addView(profile); side->addView(account);
        root->addView(side);
        auto* border=new brls::Box();
        border->setWidth(1); border->setBackgroundColor(uiPalette().border);
        root->addView(border);
        auto* page=new brls::Box(brls::Axis::COLUMN);
        page->setPadding(42,46,36,46); page->setGrow(1);
        root->addView(page);
        title_=makeMutedLabel("",32);
        title_->setHeight(72); title_->setTextColor(uiPalette().text);
        page->addView(title_);
        grid_=new brls::Box(brls::Axis::COLUMN);
        page->addView(grid_);
        for(size_t i=0;i<sections.size();++i) {
            auto* button=makeSidebarButton(sections[i].name,false,UiIcon::None);
            button->setPaddingLeft(68);
            button->setHeight(48); button->setCornerRadius(0);
            button->getFocusEvent()->subscribe([this,i](brls::View*) {show(i);});
            button->registerClickAction([this,i](brls::View*) {
                show(i);
                if(auto* target=grid_->getDefaultFocus()) brls::Application::giveFocus(target);
                return true;
            });
            side->addView(button);
            buttons_.push_back(button);
        }
        show(0);
        auto* space=new brls::Box();
        space->setGrow(1); page->addView(space);
        auto* footer=new brls::Box(brls::Axis::ROW);
        footer->setHeight(36); footer->setAlignItems(brls::AlignItems::CENTER);
        auto* hints=new HintLegend();
        hints->setGrow(1); hints->setWidth(0); hints->setHeight(36);
        hints->setItems({{"A", brls::getStr("lunarnx/dashboard/hint_select")},
                         {"B", brls::getStr("lunarnx/common/back")}});
        footer->addView(hints);
        auto* version=makeMutedLabel(std::string("Xphere  ")+LUNARNX_VERSION,16);
        version->setHorizontalAlign(brls::HorizontalAlign::RIGHT);
        footer->addView(version);
        page->addView(footer);
        root->registerAction(brls::getStr("lunarnx/common/back"),brls::ControllerButton::BUTTON_B,
            [this](brls::View*) {
                if(grid_->isChildFocused()) {
                    brls::Application::giveFocus(buttons_[current_]);
                    return true;
                }
                return brls::Application::popActivity();
            });
        return root;
    }
private:
    std::vector<brls::Button*> buttons_;
    brls::Label* title_=nullptr;
    brls::Box* grid_=nullptr;
    size_t current_=size_t(-1);
    void show(size_t index) {
        if(index==current_) return;
        if(current_<buttons_.size())
            buttons_[current_]->setCustomNavigationRoute(brls::FocusDirection::RIGHT,buttons_[current_]);
        current_=index;
        grid_->clearViews();
        for(size_t i=0;i<buttons_.size();++i) {
            setSidebarButtonActive(buttons_[i],i==index);
            buttons_[i]->setBackgroundColor(i==index?uiPalette().accent_soft:uiPalette().surface);
        }
        const auto& section=sections[index];
        title_->setText(section.name);
        std::vector<std::vector<brls::View*>> rows;
        brls::Box* row=nullptr;
        for(const auto& item:section.entries) {
            if(!row || rows.back().size()==2) {
                row=new brls::Box(brls::Axis::ROW);
                row->setHeight(104);
                grid_->addView(row);
                rows.emplace_back();
            }
            auto* tile=makeSettingsTile(item.label,item.icon);
            tile->setWidth(368); tile->setHeight(92);
            tile->setBackgroundColor(uiPalette().card);
            tile->setBorderThickness(1);
            tile->setBorderColor(nvgRGBA(255, 255, 255, 28));
            tile->registerClickAction([action=item.action](brls::View*) {
                menuAudio().play(Cue::Select);
                return brls::Application::popActivity(brls::TransitionAnimation::NONE,action);
            });
            if(rows.back().empty()) tile->setCustomNavigationRoute(brls::FocusDirection::LEFT,buttons_[index]);
            row->addView(tile);
            rows.back().push_back(tile);
        }
        wireVerticalGridNavigation(rows);
        if(!rows.empty()) buttons_[index]->setCustomNavigationRoute(brls::FocusDirection::RIGHT,rows.front().front());
    }
};

class DashboardMenu final : public brls::Activity {
public:
    DashboardMenu(std::string title, std::string subtitle, std::vector<DashboardEntry> entries,
                  std::string cover = {})
        : cover_(std::move(cover)), title_(std::move(title)), subtitle_(std::move(subtitle)), entries_(std::move(entries)) {}

    brls::View* createContentView() override {
        auto* page = new brls::Box(brls::Axis::COLUMN);
        page->setPadding(36, 64, 32, 64);
        if (!cover_.empty()) {
            auto* art = new brls::Image();
            art->setWidth(208);
            art->setHeight(208);
            PosterLoader::instance().preview(art, cover_);
            if (art->getTexture() > 0) page->addView(art);
            else delete art;
        }
        if (!subtitle_.empty()) page->addView(makeSectionHeader(subtitle_));
        brls::Box* row = nullptr;
        std::vector<std::vector<brls::View*>> routes;
        for (size_t i = 0; i < entries_.size(); ++i) {
            if (i % 2 == 0) {
                row = new brls::Box(brls::Axis::ROW);
                row->setMarginTop(entries_.size()>6 ? 10 : 16);
                page->addView(row);
                routes.emplace_back();
            }
            const auto& entry = entries_[i];
            auto* tile = makeSettingsTile(entry.label, entry.icon);
            if(entries_.size()>6) tile->setHeight(76);
            tile->getFocusEvent()->subscribe([](brls::View*) { menuAudio().play(Cue::Move); });
            tile->registerClickAction([action = entry.action](brls::View*) {
                menuAudio().play(Cue::Select);
                return brls::Application::popActivity(brls::TransitionAnimation::NONE, action);
            });
            row->addView(tile);
            routes.back().push_back(tile);
        }
        wireVerticalGridNavigation(routes);
        page->registerAction(brls::getStr("lunarnx/common/back"), brls::ControllerButton::BUTTON_B,
            [](brls::View*) { menuAudio().play(Cue::Back); return brls::Application::popActivity(); });
        return makeAppFrame(title_, page);
    }
private:
    std::string cover_, title_, subtitle_;
    std::vector<DashboardEntry> entries_;
};

// The purchase is completed at the official Xbox site, never by Xphere.
class CloudPlaytimeActivity final : public brls::Activity {
public:
    explicit CloudPlaytimeActivity(std::function<void()> refresh) : refresh_(std::move(refresh)) {}
    brls::View* createContentView() override {
        auto* page = new brls::Box(brls::Axis::COLUMN);
        page->setPadding(30,64,30,64);
        auto* row = new brls::Box(brls::Axis::ROW);
        auto* info = new brls::Box(brls::Axis::COLUMN);
        info->setWidth(0); info->setGrow(1); info->setMarginRight(28);
        info->addView(makeSectionHeader(brls::getStr("lunarnx/dashboard/cloud_hours_buy")));
        for (const char* key : {"cloud_hours_scan","cloud_hours_account","cloud_hours_balance"}) {
            auto* label = makeMutedLabel(brls::getStr(std::string("lunarnx/dashboard/")+key), 21);
            label->setIsWrapping(true); label->setHeight(76); info->addView(label);
        }
        row->addView(info);
        auto* panel = new brls::Box(brls::Axis::COLUMN);
        panel->setWidth(292); panel->setPadding(16,16,16,16);
        panel->setBackgroundColor(nvgRGB(28, 28, 28)); panel->setCornerRadius(8);
        panel->setBorderThickness(1); panel->setBorderColor(nvgRGBA(255, 255, 255, 28));
        auto* qr = new QrCodeView(248);
        qr->setQrCode(makeQrCode("https://www.xbox.com/cloud-gaming"));
        panel->addView(qr);
        auto* domain = makeMutedLabel("xbox.com/cloud-gaming",18);
        domain->setHeight(44); panel->addView(domain);
        row->addView(panel); page->addView(row);
        auto* refresh = makeSettingsTile(brls::getStr("lunarnx/dashboard/cloud_hours_refresh"),UiIcon::Cloud);
        refresh->setMarginTop(24);
        refresh->registerClickAction([fn=refresh_](brls::View*) {
            return brls::Application::popActivity(brls::TransitionAnimation::NONE,fn);
        });
        page->addView(refresh);
        page->registerAction(brls::getStr("lunarnx/common/back"),brls::ControllerButton::BUTTON_B,
            [](brls::View*) {return brls::Application::popActivity();});
        return makeAppFrame(brls::getStr("lunarnx/dashboard/cloud_hours"),page);
    }
private:
    std::function<void()> refresh_;
};

// A dedicated, controller-first updater. The worker reports through a UI-owned
// state object, so leaving the dashboard cannot leave dangling view pointers.
class UpdateCanvas final : public brls::Box {
public:
    UpdateCanvas() : Box(brls::Axis::COLUMN) {}
    void draw(NVGcontext* vg,float x,float y,float w,float h,
              brls::Style style,brls::FrameContext* ctx) override {
        nvgSave(vg);
        nvgBeginPath(vg); nvgRect(vg,x,y,w,h);
        nvgFillPaint(vg,nvgRadialGradient(vg,x+w*.5f,y+h*.5f,0,w*.6f,
            nvgRGB(28,28,28),nvgRGB(18,18,18)));
        nvgFill(vg);
        const float cx=x+w*.79f, cy=y+h*.34f;
        nvgBeginPath(vg);
        nvgMoveTo(vg,cx,cy-60); nvgLineTo(vg,cx,cy+42);
        nvgMoveTo(vg,cx-36,cy+8); nvgLineTo(vg,cx,cy+44); nvgLineTo(vg,cx+36,cy+8);
        nvgMoveTo(vg,cx-38,cy+62); nvgLineTo(vg,cx+38,cy+62);
        nvgStrokeColor(vg,nvgRGB(250,250,250)); nvgStrokeWidth(vg,9); nvgStroke(vg);
        nvgRestore(vg);
        Box::draw(vg,x,y,w,h,style,ctx);
    }
};

class ReleaseUpdateActivity final : public brls::Activity {
public:
    explicit ReleaseUpdateActivity(std::shared_ptr<ReleaseUpdateState> state) : state_(std::move(state)) {}
    ~ReleaseUpdateActivity() { state_->changed = {}; }

    brls::View* createContentView() override {
        root_ = new UpdateCanvas();
        root_->setWidth(brls::Application::ORIGINAL_WINDOW_WIDTH);
        root_->setHeight(brls::Application::ORIGINAL_WINDOW_HEIGHT);
        root_->setPadding(142, 158, 34, 158);
        root_->setBackgroundColor(uiPalette().background);
        root_->setHideHighlight(true);
        root_->registerAction(brls::getStr("lunarnx/common/back"), brls::ControllerButton::BUTTON_B,
            [this](brls::View*) { return updateBusy(state_->phase) ? true : brls::Application::popActivity(); });
        root_->registerClickAction([](brls::View*) { return true; });
        auto* kicker = makeMutedLabel(brls::getStr("lunarnx/dashboard/software_updates"), 20);
        kicker->setTextColor(uiPalette().accent);
        root_->addView(kicker);

        title_ = makeMutedLabel("", 48);
        title_->setWidth(760); title_->setSingleLine(true);
        title_->setTextColor(uiPalette().text); title_->setMarginTop(24); title_->setHeight(64);
        root_->addView(title_);
        version_ = makeMutedLabel("", 21);
        version_->setHeight(40);
        root_->addView(version_);
        auto* space = new brls::Box(); space->setGrow(1); root_->addView(space);

        auto* stages = stage_row_ = new brls::Box(brls::Axis::ROW);
        stages->setHeight(72);
        const char* keys[] = {"lunarnx/dashboard/update_stage_download", "lunarnx/dashboard/update_stage_verify", "lunarnx/dashboard/update_stage_apply"};
        for (size_t i = 0; i < 3; ++i) {
            auto* card = new brls::Box(brls::Axis::COLUMN);
            card->setWidth(0); card->setGrow(1);
            card->setPadding(0); card->setMarginRight(i == 2 ? 0 : 6);
            card->setBackgroundColor(nvgRGBA(0,0,0,0));
            auto* label = makeMutedLabel(brls::getStr(keys[i]), 20);
            label->setTextColor(uiPalette().text); label->setHeight(36);
            card->addView(label);
            stages_[i] = makeMutedLabel("", 18);
            stages_[i]->setHeight(30); card->addView(stages_[i]);
            stages->addView(card);
        }
        root_->addView(stages);

        auto* track = track_ = new brls::Box(brls::Axis::ROW);
        track->setHeight(8);
        for(int i=0;i<3;++i) {
            auto* segment=new brls::Box(brls::Axis::ROW);
            segment->setWidth(318); segment->setHeight(8);
            segment->setBackgroundColor(nvgRGB(137,137,137));
            segment->setCornerRadius(4);
            if(i) segment->setMarginLeft(5);
            fills_[i]=new brls::Box();
            fills_[i]->setHeight(8); fills_[i]->setCornerRadius(4);
            fills_[i]->setBackgroundColor(uiPalette().accent);
            segment->addView(fills_[i]); track->addView(segment);
        }
        root_->addView(track);
        detail_ = makeMutedLabel("", 20);
        detail_->setIsWrapping(true); detail_->setHeight(64); detail_->setMarginTop(16);
        root_->addView(detail_);

        auto* controls = new brls::Box(brls::Axis::ROW); controls->setHeight(60);
        restart_ = makeSidebarButton(brls::getStr("lunarnx/dashboard/update_restart_now"), true, UiIcon::Resume);
        restart_->setWidth(280); restart_->setHeight(54); restart_->setMarginRight(14);
        restart_->registerClickAction([this](brls::View*) {
            if (!updateCanRestart(state_->phase)) return true;
            releaseRestartPath() = app::preferredUpdatePath(app::runningNroPath());
            brls::Application::quit();
            return true;
        });
        controls->addView(restart_);
        back_ = makeSidebarButton(brls::getStr("lunarnx/common/back"), false, UiIcon::Home);
        back_->setWidth(230); back_->setHeight(54);
        back_->registerClickAction([this](brls::View*) { return updateBusy(state_->phase) ? true : brls::Application::popActivity(); });
        controls->addView(back_); root_->addView(controls);
        state_->changed = [this] { refresh(true); };
        refresh(false);
        return root_;
    }
private:
    void refresh(bool focus) {
        auto phase = state_->phase;
        const bool busy = updateBusy(phase), ready = updateCanRestart(phase);
        const char* key = "lunarnx/dashboard/checking";
        if (phase == UpdatePhase::Downloading) key = "lunarnx/dashboard/update_stage_download";
        else if (phase == UpdatePhase::Verifying) key = "lunarnx/dashboard/update_stage_verify";
        else if (phase == UpdatePhase::Applying) key = "lunarnx/dashboard/update_stage_apply";
        else if (ready) key = "lunarnx/dashboard/update_ready";
        else if (phase == UpdatePhase::Current) key = "lunarnx/dashboard/update_up_to_date";
        else if (phase == UpdatePhase::Failed) key = "lunarnx/dashboard/update_failed_title";
        title_->setText(brls::getStr(key));
        version_->setText(std::string("Xphere v") + LUNARNX_VERSION +
            (state_->tag.empty() ? "" : "  →  " + state_->tag));
        int step = phase == UpdatePhase::Downloading ? 0 : phase == UpdatePhase::Verifying ? 1 :
            phase == UpdatePhase::Applying ? 2 : ready ? (phase == UpdatePhase::Deferred ? 2 : 3) : -1;
        // The measured download fraction fills the first segment. Verification
        // and installation only advance when their real checks complete.
        const bool show_stages = step >= 0;
        stage_row_->setVisibility(show_stages ? brls::Visibility::VISIBLE : brls::Visibility::GONE);
        track_->setVisibility(show_stages ? brls::Visibility::VISIBLE : brls::Visibility::GONE);
        const int download = updateDownloadPercent(state_->bytes, state_->total);
        for (int i = 0; i < 3; ++i) {
            const float fraction=i<step ? 1.f :
                (step==0 && i==0 ? std::clamp(download,0,100)/100.f : 0.f);
            fills_[i]->setWidth(318.f*fraction);
            auto status = i < step ? "lunarnx/dashboard/update_done" :
                i == step ? "lunarnx/dashboard/update_working" : "lunarnx/dashboard/update_waiting";
            if (i == 2 && phase == UpdatePhase::Deferred) status = "lunarnx/dashboard/update_pending_restart";
            stages_[i]->setText(i == 0 && step == 0 && download >= 0 ? std::to_string(download) + "%" : brls::getStr(status));
            stages_[i]->setTextColor(i <= step ? uiPalette().accent : uiPalette().text);
        }
        if (phase == UpdatePhase::Downloading) {
            const auto mib = [](size_t n) { return std::to_string(n / (1024 * 1024)) + "." + std::to_string((n % (1024 * 1024)) * 10 / (1024 * 1024)) + " MiB"; };
            detail_->setText(mib(state_->bytes) + (state_->total ? " / " + mib(state_->total) : "") + "  ·  " + brls::getStr("lunarnx/dashboard/update_keep_open"));
        } else detail_->setText(state_->detail.empty()
            ? brls::getStr("lunarnx/dashboard/update_keep_open") : brls::getStr(state_->detail));
        const bool became_terminal = was_busy_ && !busy;
        root_->setFocusable(busy);
        restart_->setVisibility(ready ? brls::Visibility::VISIBLE : brls::Visibility::GONE);
        back_->setVisibility(busy ? brls::Visibility::GONE : brls::Visibility::VISIBLE);
        back_->setText(brls::getStr(ready ? "lunarnx/dashboard/update_later" : "lunarnx/common/back"));
        was_busy_ = busy;
        if (focus && became_terminal) brls::Application::giveFocus(ready ? restart_ : back_);
    }
    std::shared_ptr<ReleaseUpdateState> state_;
    brls::Box *root_ = nullptr, *fills_[3]{}, *stage_row_ = nullptr, *track_ = nullptr;
    brls::Label *title_ = nullptr, *version_ = nullptr, *detail_ = nullptr, *stages_[3]{};
    brls::Button *restart_ = nullptr, *back_ = nullptr;
    bool was_busy_ = true;
};

brls::Box* makeAccountRow(const api::DashboardAccountRow&,bool,bool,brls::Image** source=nullptr);

std::string hubExcerpt(std::string text,size_t limit) {
    for(auto& c:text) if(c=='\r' || c=='\n' || c=='\t') c=' ';
    if(text.size()<=limit) return text;
    while(limit && (static_cast<unsigned char>(text[limit])&192)==128) --limit;
    return text.substr(0,limit)+"…";
}

// The spotlight borrows the selected row's texture. This avoids reassigning
// in-flight artwork to the wrong title during fast controller navigation.
class HubSpotlight final : public brls::Box {
public:
    brls::Image* source=nullptr;
    HubSpotlight():Box(brls::Axis::COLUMN) {}
    void draw(NVGcontext* vg,float x,float y,float w,float h,brls::Style style,brls::FrameContext* ctx) override {
        Box::draw(vg,x,y,w,h,style,ctx);
        if(!source || source->getTexture()<=0) return;
        const int texture=source->getTexture();
        int iw=0,ih=0;
        nvgImageSize(vg,texture,&iw,&ih);
        if(iw<=0 || ih<=0) return;
        float scale=std::min(w/iw,h/ih);
        float left=x+(w-iw*scale)/2;
        nvgSave(vg);
        nvgBeginPath(vg); nvgRoundedRect(vg,left,y,iw*scale,ih*scale,10);
        nvgFillPaint(vg,nvgImagePattern(vg,left,y,iw*scale,ih*scale,0,texture,1)); nvgFill(vg);
        nvgRestore(vg);
    }
};

class HubGallery final : public brls::Activity {
    std::string heading_;
    std::vector<api::DashboardAccountRow> rows_;
public:
    HubGallery(std::string heading,const std::vector<api::DashboardAccountRow>& rows)
        :heading_(std::move(heading)),rows_(rows) {}
    bool isTranslucent() override {return true;}
    brls::View* createContentView() override {
        auto* shade=new brls::Box(brls::Axis::COLUMN);
        shade->setBackgroundColor(nvgRGBA(0,0,0,173));
        shade->setPadding(76,98,76,98);
        auto* body=new brls::Box(brls::Axis::ROW);
        body->setBackgroundColor(nvgRGBA(20,20,20,250)); body->setCornerRadius(14);
        body->setBorderThickness(1); body->setBorderColor(nvgRGBA(255, 255, 255, 28));
        body->setHeight(568); body->setPadding(26,30,26,30); shade->addView(body);
        auto* column=new brls::Box(brls::Axis::COLUMN);
        column->setWidth(536); body->addView(column);
        auto* header=makeMutedLabel(heading_,24);
        header->setSingleLine(true); header->setTextColor(uiPalette().text); header->setHeight(48);
        column->addView(header);
        auto* scroll=new brls::ScrollingFrame();
        scroll->setHeight(458); column->addView(scroll);
        auto* list=new brls::Box(brls::Axis::COLUMN); list->setPadding(8,10,8,10); scroll->setContentView(list);
        auto* preview=new brls::Box(brls::Axis::COLUMN);
        preview->setWidth(452); preview->setMarginLeft(32); body->addView(preview);
        auto* art=new HubSpotlight(); art->setHeight(206); preview->addView(art);
        auto* name=makeMutedLabel("",23); name->setHeight(66); name->setIsWrapping(true);
        name->setTextColor(uiPalette().text); preview->addView(name);
        auto* detail=makeMutedLabel("",17); detail->setHeight(38); detail->setSingleLine(true);
        detail->setTextColor(uiPalette().accent); preview->addView(detail);
        auto* description=makeMutedLabel("",17); description->setHeight(158); description->setIsWrapping(true);
        preview->addView(description);
        auto* position=makeMutedLabel("",16); position->setHeight(28); preview->addView(position);
        auto* galleryHints=new HintLegend();
        galleryHints->setHeight(32);
        galleryHints->setItems({{"A", brls::getStr("lunarnx/dashboard/details")},
                                {"B", brls::getStr("lunarnx/common/back")}});
        preview->addView(galleryHints);
        for(size_t i=0;i<rows_.size();++i) {
            const auto& row=rows_[i];
            brls::Image* image=nullptr;
            auto* item=makeAccountRow(row,false,i<8,&image);
            auto select=[this,i,image,art,name,detail,description,position] {
                const auto& data=rows_[i];
                art->source=image;
                name->setText(hubExcerpt(data.name,55));
                detail->setText(data.detail);
                description->setText(hubExcerpt(data.description,188));
                position->setText(std::to_string(i+1)+" / "+std::to_string(rows_.size()));
            };
            if(!i) select();
            item->getFocusEvent()->subscribe([select](brls::View*) {select(); menuAudio().play(Cue::Move);});
            item->registerClickAction([this,i](brls::View*) {
                const auto& data=rows_[i];
                auto* dialog=new brls::Dialog(data.name+"\n"+data.detail+"\n\n"+hubExcerpt(data.description,500));
                dialog->addButton(brls::getStr("lunarnx/common/back"),[]{});
                dialog->open(); return true;
            });
            list->addView(item);
        }
        column->setDefaultFocusedIndex(1); body->setDefaultFocusedIndex(0);
        shade->registerAction(brls::getStr("lunarnx/common/back"),brls::ControllerButton::BUTTON_B,
            [](brls::View*) {menuAudio().play(Cue::Back); return brls::Application::popActivity(brls::TransitionAnimation::NONE);});
        return shade;
    }
};

struct HubCollection {
    std::vector<api::DashboardAccountRow> rows;
    std::string state="lunarnx/dashboard/loading";
};

brls::Image* hubImage(brls::Box* parent,const api::DashboardAccountRow& row,int size,PosterLoader::BatchId batch) {
    auto* image=new brls::Image();
    image->setWidth(size); image->setHeight(size); image->setCornerRadius(6);
    image->setScalingType(brls::ImageScalingType::FIT);
    image->setImageFromRes("img/platform/xbox.png");
    parent->addView(image);
    auto url=api::dashboardImageUrl(row.image);
    if(!url.empty()) PosterLoader::instance().load(image,url,batch,false,api::dashboardImageUrl(row.image_fallback));
    return image;
}

// The highlight is painted by its own action tile. No detached focus
// rectangle or focusable description between the grid and the action bar.
class HubAction final : public brls::Box {
    bool active_ = false;
public:
    static constexpr float actionHeight = 68;
    HubAction(const DashboardEntry& entry, float width, bool primary, HintLegend* hint, bool dismiss=true)
        : Box(brls::Axis::ROW) {
        setWidth(width); setHeight(actionHeight); setMarginRight(14);
        setFocusable(true); setHideHighlight(true); setHideHighlightBackground(true);
        auto* face=makeSidebarButton(primary || width>=160 ? entry.label : "",false,entry.icon);
        face->setFocusable(false); face->setWidth(width); face->setHeight(actionHeight);
        face->setBackgroundColor(primary ? uiPalette().accent : nvgRGBA(28,28,28,230));
        face->setFontSize(primary ? 22 : 18);
        if (primary) face->setTextColor(nvgRGB(18,18,18));
        addView(face);
        getFocusEvent()->subscribe([hint,label=entry.label](brls::View*) {
            hint->setActionHint(label);
            menuAudio().play(Cue::Move);
        });
        registerClickAction([fn=entry.action,dismiss](brls::View*) {
            if (!dismiss) { if (fn) fn(); return true; }
            return brls::Application::popActivity(brls::TransitionAnimation::NONE,fn);
        });
    }
    void onFocusGained() override { Box::onFocusGained(); active_=true; }
    void onFocusLost() override { Box::onFocusLost(); active_=false; }
    void draw(NVGcontext* vg,float x,float y,float w,float h,brls::Style style,brls::FrameContext* ctx) override {
        Box::draw(vg,x,y,w,h,style,ctx);
        if (!active_) return;
        nvgSave(vg);
        drawXboxFocusRing(vg, x, y, w, h, 8.f);
        nvgRestore(vg);
    }
};

// A single reusable, non-focusable notice per visible surface. No timers
// or network requests survive the activity. New actions replace the last.
class GameNotice final : public brls::Box {
    using Clock=std::chrono::steady_clock;
    Clock::time_point start_{};
    brls::Label* action_;
    brls::Label* game_;
public:
    GameNotice():Box(brls::Axis::COLUMN) {
        detach(); setDetachedPosition(414,634);
        setWidth(452); setHeight(70); setPadding(9,26,9,76);
        action_=makeMutedLabel("",18);
        game_=makeMutedLabel("",16);
        action_->setTextColor(nvgRGB(255,255,255)); game_->setTextColor(nvgRGB(222,222,222));
        for(auto* label:{action_,game_}) {
            label->setHeight(26); label->setSingleLine(true);
            label->setVerticalAlign(brls::VerticalAlign::CENTER); addView(label);
        }
    }
    void showGame(const std::string& name,const char* key) {
        menuAudio().play(Cue::Notify);
        action_->setText(brls::getStr(key)); game_->setText(name);
        start_=Clock::now();
    }
    void draw(NVGcontext* vg,float x,float y,float w,float h,brls::Style style,brls::FrameContext* ctx) override {
        const float age=std::chrono::duration<float>(Clock::now()-start_).count();
        if(start_==Clock::time_point{} || age>=3.f) return;
        const float t=dashboardMotionEnabled()?std::clamp(std::min(age,3.f-age)/.2f,0.f,1.f):1.f;
        const float shown=1.f-(1.f-t)*(1.f-t);
        const float width=h+(w-h)*shown;
        const float left=x+(w-width)*.5f;
        nvgSave(vg);
        nvgTranslate(vg,0,(1.f-shown)*90.f);
        nvgBeginPath(vg); nvgRoundedRect(vg,left,y,width,h,h*.5f);
        nvgFillColor(vg,nvgRGBA(22,22,24,249)); nvgFill(vg);
        nvgStrokeColor(vg,nvgRGBA(255,255,255,58)); nvgStrokeWidth(vg,1); nvgStroke(vg);
        const float cx=left+h*.5f,cy=y+h*.5f;
        nvgBeginPath(vg); nvgCircle(vg,cx,cy,24);
        nvgFillColor(vg,uiPalette().accent); nvgFill(vg);
        nvgBeginPath(vg); nvgMoveTo(vg,cx-10,cy); nvgLineTo(vg,cx-3,cy+7); nvgLineTo(vg,cx+11,cy-8);
        nvgStrokeColor(vg,nvgRGB(12,16,18)); nvgStrokeWidth(vg,3.5f);
        nvgLineCap(vg,NVG_ROUND); nvgStroke(vg);
        if(shown>.5f) {
            nvgIntersectScissor(vg,x+72,y,std::max(0.f,left+width-x-99),h);
            nvgGlobalAlpha(vg,2*shown-1);
            Box::draw(vg,x,y,w,h,style,ctx);
        }
        nvgRestore(vg);
    }
};

class DetailsSurface final : public brls::Box {
    using Clock=std::chrono::steady_clock;
    Clock::time_point first_{};
public:
    DetailsSurface():Box(brls::Axis::COLUMN) {}
    void draw(NVGcontext* vg,float x,float y,float w,float h,brls::Style style,brls::FrameContext* ctx) override {
        auto now=Clock::now();
        if(first_==Clock::time_point{}) first_=now;
        const float t=dashboardMotionEnabled()?std::min(1.f,std::chrono::duration<float>(now-first_).count()/.18f):1.f;
        nvgSave(vg);
        nvgTranslate(vg,0,40*(1-t)*(1-t));
        Box::draw(vg,x,y,w,h,style,ctx);
        nvgRestore(vg);
    }
};

// Plus opens a compact menu in front of the current shelf or library.
// The source activity retains its scroll offset, focus and artwork batch.
class GameOptions final : public brls::Activity {
    api::CloudTitle game_;
    std::vector<DashboardEntry> entries_;
public:
    GameOptions(api::CloudTitle game,std::vector<DashboardEntry> entries)
        :game_(std::move(game)),entries_(std::move(entries)) {}
    bool isTranslucent() override { return true; }
    brls::View* createContentView() override {
        auto* shade=new brls::Box(brls::Axis::COLUMN);
        shade->setAlignItems(brls::AlignItems::CENTER);
        shade->setJustifyContent(brls::JustifyContent::CENTER);
        shade->setBackgroundColor(nvgRGBA(0,0,0,154));
        auto* surface=new DetailsSurface();
        surface->setWidth(490);
        auto* menu=new brls::Box(brls::Axis::COLUMN);
        menu->setPadding(16,14,16,14); menu->setCornerRadius(10);
        menu->setBackgroundColor(nvgRGB(22, 22, 22));
        menu->setBorderThickness(1); menu->setBorderColor(nvgRGBA(255, 255, 255, 32));
        surface->addView(menu); shade->addView(surface);
        auto* header=new brls::Box(brls::Axis::ROW);
        header->setHeight(94); header->setPaddingLeft(10);
        header->setAlignItems(brls::AlignItems::CENTER);
        auto* art=new brls::Image();
        art->setWidth(72); art->setHeight(72); art->setCornerRadius(5);
        art->setScalingType(brls::ImageScalingType::FILL);
        art->setImageFromRes("img/platform/xbox.png");
        if(!game_.image_url.empty()) PosterLoader::instance().preview(art,game_.image_url);
        header->addView(art);
        auto* labels=new brls::Box(brls::Axis::COLUMN);
        labels->setWidth(346); labels->setMarginLeft(16);
        auto* name=makeMutedLabel(game_.name.empty()?game_.title_id:game_.name,21);
        name->setTextColor(uiPalette().text); name->setSingleLine(true); name->setHeight(34);
        labels->addView(name);
        auto* detail=makeMutedLabel(brls::getStr(api::cloudAccessKey(game_.access)),16);
        detail->setSingleLine(true); detail->setHeight(28); labels->addView(detail);
        header->addView(labels); menu->addView(header);
        auto* divider=new brls::Box(); divider->setHeight(1);
        divider->setBackgroundColor(uiPalette().border); divider->setMarginBottom(10);
        menu->addView(divider);
        std::vector<std::vector<brls::View*>> rows;
        for(const auto& entry:entries_) {
            auto* item=makeSidebarButton(entry.label,false,entry.icon);
            item->setHeight(52); item->setMarginBottom(4);
            item->getFocusEvent()->subscribe([item](brls::View*) {
                item->setBackgroundColor(uiPalette().card_muted);
                menuAudio().play(Cue::Move);
            });
            item->getFocusLostEvent()->subscribe([item](brls::View*) {
                item->setBackgroundColor(nvgRGBA(0,0,0,0));
            });
            item->registerClickAction([action=entry.action](brls::View*) {
                menuAudio().play(Cue::Select);
                return brls::Application::popActivity(brls::TransitionAnimation::NONE,action);
            });
            menu->addView(item); rows.push_back({item});
        }
        auto* optionHints = new HintLegend();
        optionHints->setHeight(32);
        optionHints->setItems({{"A", brls::getStr("lunarnx/dashboard/hint_select")},
                               {"B", brls::getStr("lunarnx/common/back")}});
        menu->addView(optionHints);
        menu->setDefaultFocusedIndex(2);
        wireVerticalGridNavigation(rows);
        auto close=[](brls::View*) {
            menuAudio().play(Cue::Back);
            return brls::Application::popActivity(brls::TransitionAnimation::NONE);
        };
        shade->registerAction(brls::getStr("lunarnx/common/back"),brls::ControllerButton::BUTTON_B,close);
        shade->registerAction("",brls::ControllerButton::BUTTON_START,close,true,false);
        return shade;
    }
};

class GameDetailsActivity final : public brls::Activity {
    api::CloudTitle title_;
    std::vector<DashboardEntry> actions_;
    std::shared_ptr<app::StreamController> ctrl_;
    std::shared_ptr<std::atomic_bool> alive_=std::make_shared<std::atomic_bool>(true);
public:
    std::function<bool()> mark_;
    GameDetailsActivity(api::CloudTitle title, std::vector<DashboardEntry> actions,
                        std::shared_ptr<app::StreamController> ctrl, std::function<bool()> mark)
        : title_(std::move(title)), actions_(std::move(actions)), ctrl_(std::move(ctrl)), mark_(std::move(mark)) {}
    bool isTranslucent() override { return true; }
    ~GameDetailsActivity() { alive_->store(false); }
    brls::View* createContentView() override {
        auto* root=new brls::Box(brls::Axis::COLUMN);
        // Keep the dashboard alive above and below the game panel. The
        // artwork is absolute, so constrain it independently of the panel.
        constexpr float panelHeight = 14 + 46 + 22 + 10 + 334 + 16 + HubAction::actionHeight + 14;
        root->setBackgroundColor(nvgRGBA(6,6,6,148));
        root->setJustifyContent(brls::JustifyContent::CENTER);
        auto* panelRoot=new DetailsSurface();
        panelRoot->setHeight(panelHeight);
        panelRoot->setWidth(brls::Application::ORIGINAL_WINDOW_WIDTH);
        panelRoot->setBackgroundColor(nvgRGBA(18,18,20,214));
        panelRoot->setBorderThickness(1);
        panelRoot->setBorderColor(nvgRGBA(255,255,255,28));
        root->addView(panelRoot);
        auto& loader=PosterLoader::instance();
        auto batch=loader.currentBatch();
        auto* hero=new GameArt(true);
        hero->setHeight(panelHeight);
        panelRoot->addView(hero);
        hero->load(title_.image_url,artworkSource(title_.product_id,title_.hero_url,title_.image_url),batch);
        auto* page=new brls::Box(brls::Axis::COLUMN);
        page->setHeight(panelHeight); page->setPadding(14,52,14,52);
        page->setBackgroundColor(nvgRGBA(18,18,20,168));
        panelRoot->addView(page);
        auto line=[](brls::Box* parent,const std::string& text,int size,int height) {
            auto* label=makeMutedLabel(text,size);
            label->setSingleLine(true); label->setHeight(height);
            label->setTextColor(uiPalette().text);
            parent->addView(label);
            return label;
        };
        auto* header=new brls::Box(brls::Axis::ROW);
        header->setHeight(46); header->setAlignItems(brls::AlignItems::FLEX_END);
        auto* name=makeMutedLabel(title_.name,32);
        name->setSingleLine(true); name->setHeight(42); name->setTextColor(uiPalette().text);
        name->setGrow(1); name->setWidth(0);
        header->addView(name);
        auto* meta=makeMutedLabel("",16);
        meta->setSingleLine(true); meta->setHeight(28); meta->setMarginLeft(14);
        meta->setShrink(0);
        meta->setTextColor(uiPalette().text_muted); header->addView(meta);
        auto* rating=makeMutedLabel("",13);
        rating->setHeight(24); rating->setMarginLeft(12);
        rating->setTextColor(uiPalette().text);
        rating->setBackgroundColor(nvgRGBA(255,255,255,22));
        rating->setCornerRadius(12);
        rating->setHorizontalAlign(brls::HorizontalAlign::CENTER);
        header->addView(rating);
        page->addView(header);
        auto* cloudNote=line(page,brls::getStr(title_.owned()?"lunarnx/dashboard/access_direct":api::cloudAccessKey(title_.access)),14,22);
        cloudNote->setTextColor(uiPalette().text_muted);
        auto* cards=new brls::Box(brls::Axis::ROW);
        cards->setHeight(334); cards->setMarginTop(10); page->addView(cards);
        auto panel=[cards](int width) {
            auto* box=new brls::Box(brls::Axis::COLUMN);
            box->setWidth(width); box->setHeight(334); box->setMarginRight(14);
            box->setBackgroundColor(nvgRGBA(28,28,30,214)); box->setCornerRadius(10);
            box->setBorderThickness(1); box->setBorderColor(nvgRGBA(255, 255, 255, 28));
            box->setPadding(16,16,16,16); cards->addView(box);
            return box;
        };
        auto* cover=panel(214);
        auto* art=new brls::Image();
        art->setWidth(182); art->setHeight(228); art->setCornerRadius(6);
        art->setScalingType(brls::ImageScalingType::FILL);
        art->setImageFromRes("img/platform/xbox.png");
        cover->addView(art);
        if (!title_.image_url.empty()) {
            loader.preview(art,title_.image_url); loader.load(art,title_.image_url,batch);
        }
        auto* access=line(cover,brls::getStr(title_.owned()?"lunarnx/dashboard/access_direct":api::cloudAccessKey(title_.access)),17,28);
        access->setVisibility(brls::Visibility::GONE);
        auto awards=std::make_shared<HubCollection>();
        auto extras=std::make_shared<HubCollection>();
        auto* stats=panel(318);
        line(stats,brls::getStr("lunarnx/dashboard/game_stats"),21,34);
        auto* playtime=line(stats,brls::getStr("lunarnx/dashboard/loading"),17,32);
        line(stats,brls::getStr("lunarnx/dashboard/game_gamerscore"),15,22);
        auto* scoreRow=new brls::Box(brls::Axis::ROW);
        scoreRow->setHeight(32); scoreRow->setAlignItems(brls::AlignItems::CENTER);
        auto* score=makeMutedLabel("—",22);
        score->setTextColor(uiPalette().accent); score->setGrow(1); score->setWidth(0);
        scoreRow->addView(score);
        auto* percent=makeMutedLabel("",16);
        percent->setTextColor(uiPalette().text); percent->setHorizontalAlign(brls::HorizontalAlign::RIGHT);
        scoreRow->addView(percent); stats->addView(scoreRow);
        auto* track=new brls::Box(brls::Axis::ROW);
        track->setHeight(7); track->setCornerRadius(3); track->setBackgroundColor(nvgRGBA(255,255,255,52));
        auto* fill=new brls::Box(brls::Axis::ROW); fill->setHeight(7); fill->setWidth(0);
        fill->setBackgroundColor(uiPalette().accent); fill->setCornerRadius(3); track->addView(fill); stats->addView(track);
        auto* status=line(stats,brls::getStr("lunarnx/dashboard/profile_achievements"),17,34);
        line(stats,brls::getStr("lunarnx/dashboard/recent_achievements"),14,22)->setTextColor(uiPalette().text_muted);
        auto* recent=new brls::Box(brls::Axis::ROW);
        recent->setHeight(72); recent->setAlignItems(brls::AlignItems::CENTER); stats->addView(recent);
        auto* latest=line(stats,"",15,24);
        line(stats,brls::getStr("lunarnx/dashboard/browse_awards"),15,26)->setTextColor(uiPalette().accent);
        auto* info=panel(292);
        line(info,brls::getStr("lunarnx/common/about"),21,40);
        auto* summary=makeMutedLabel("",17);
        summary->setIsWrapping(true); summary->setHeight(226); info->addView(summary);
        line(info,brls::getStr("lunarnx/dashboard/read_more"),15,36)->setTextColor(uiPalette().accent);
        auto description=std::make_shared<std::string>();
        auto update=[name,meta,summary,description,rating](const api::CloudTitle& game) {
            name->setText(game.name);
            std::string detail=game.publisher;
            if (!game.genre.empty()) detail+=(detail.empty()?"":"   ·   ")+game.genre;
            meta->setText(detail.empty()?brls::getStr("lunarnx/dashboard/catalog_access"):detail);
            rating->setText(game.genre.empty()?"":"  "+game.genre+"  ");
            rating->setVisibility(game.genre.empty()?brls::Visibility::GONE:brls::Visibility::VISIBLE);
            *description=game.description;
            summary->setText(description->empty()?brls::getStr("lunarnx/dashboard/catalog_no_description"):hubExcerpt(*description,210));
        };
        update(title_);
        if (title_.description.empty()) summary->setText(brls::getStr("lunarnx/dashboard/loading"));
        auto* store=panel(238);
        store->setMarginRight(0);
        auto* storeTitle=line(store,brls::getStr("lunarnx/dashboard/addons"),20,36);
        auto* tile=new brls::Box(brls::Axis::ROW); tile->setHeight(158);
        tile->setJustifyContent(brls::JustifyContent::CENTER); store->addView(tile);
        auto* dlc=makeMutedLabel(brls::getStr("lunarnx/dashboard/loading"),16);
        dlc->setHeight(74); dlc->setIsWrapping(true); dlc->setTextColor(uiPalette().text); store->addView(dlc);
        auto* browse=line(store,"",15,32); browse->setTextColor(uiPalette().accent);
        auto* bar=new brls::Box(brls::Axis::ROW);
        bar->setHeight(HubAction::actionHeight); bar->setMarginTop(16); page->addView(bar);
        auto* hint=new HintLegend();
        hint->setWidth(0); hint->setGrow(1); hint->setHeight(HubAction::actionHeight);
        hint->setActionHint(brls::getStr("lunarnx/dashboard/play"));
        if (title_.title_id.empty() || !api::canAttemptCloudLaunch(title_.access))
            actions_.insert(actions_.begin(),{brls::getStr("lunarnx/common/back"),UiIcon::Home,[]{}});

        auto enable=[hint,bar](brls::View* card,const std::string& label) {
            card->setFocusable(true); card->setHideHighlightBackground(true);
            card->setCustomNavigationRoute(brls::FocusDirection::DOWN,bar);
            card->getFocusEvent()->subscribe([hint,label](brls::View*) {
                hint->setActionHint(label);
                menuAudio().play(Cue::Move);
            });
        };
        auto gallery=[enable](brls::Box* card,const std::string& heading,std::shared_ptr<HubCollection> data) {
            enable(card,heading);
            card->registerClickAction([heading,data](brls::View*) {
                if(data->rows.empty()) {brls::Application::notify(brls::getStr(data->state)); return true;}
                menuAudio().play(Cue::Select);
                brls::Application::pushActivity(new HubGallery(heading,data->rows),brls::TransitionAnimation::NONE);
                return true;
            });
        };
        gallery(stats,brls::getStr("lunarnx/dashboard/profile_achievements"),awards);
        gallery(store,brls::getStr("lunarnx/dashboard/addons"),extras);
        enable(info,brls::getStr("lunarnx/common/about"));
        info->registerClickAction([description](brls::View*) {
            auto* dialog=new brls::Dialog(description->empty()?brls::getStr("lunarnx/dashboard/catalog_no_description"):hubExcerpt(*description,650));
            dialog->addButton(brls::getStr("lunarnx/common/back"),[]{}); dialog->open(); return true;
        });
        stats->setCustomNavigationRoute(brls::FocusDirection::RIGHT,info);
        info->setCustomNavigationRoute(brls::FocusDirection::LEFT,stats);
        info->setCustomNavigationRoute(brls::FocusDirection::RIGHT,store);
        store->setCustomNavigationRoute(brls::FocusDirection::LEFT,info);
        brls::View* previous=nullptr;
        brls::View* first=nullptr;
        for (size_t i=0;i<actions_.size();++i) {
            auto* button=new HubAction(actions_[i],i?88:284,i==0,hint);
            if(i==0) first=button;
            bar->addView(button);
            button->setCustomNavigationRoute(brls::FocusDirection::UP,i<3?stats:info);
            if (previous) {
                previous->setCustomNavigationRoute(brls::FocusDirection::RIGHT,button);
                button->setCustomNavigationRoute(brls::FocusDirection::LEFT,previous);
            }
            previous=button;
        }
        {
            auto* details=new HubAction({brls::getStr("lunarnx/dashboard/game_details"),UiIcon::Info,[description]{
                auto* dialog=new brls::Dialog(description->empty()?brls::getStr("lunarnx/dashboard/catalog_no_description"):hubExcerpt(*description,650));
                dialog->addButton(brls::getStr("lunarnx/common/back"),[]{}); dialog->open();
            }},168,false,hint,false);
            bar->addView(details);
            details->setCustomNavigationRoute(brls::FocusDirection::UP,info);
            if (previous) {
                previous->setCustomNavigationRoute(brls::FocusDirection::RIGHT,details);
                details->setCustomNavigationRoute(brls::FocusDirection::LEFT,previous);
            }
        }
        if (mark_) {
            auto* notice=new GameNotice();
            root->addView(notice);
            access->setVisibility(brls::Visibility::GONE);
            auto label=brls::getStr("lunarnx/dashboard/mark_owned");
            auto* mark=makeSidebarButton(label,false,UiIcon::Check);
            mark->setHeight(40); mark->setMarginTop(5);
            mark->setBackgroundColor(uiPalette().accent_soft);
            cover->addView(mark);
            enable(mark,label);
            mark->setCustomNavigationRoute(brls::FocusDirection::RIGHT,stats);
            stats->setCustomNavigationRoute(brls::FocusDirection::LEFT,mark);
            if(first) first->setCustomNavigationRoute(brls::FocusDirection::UP,mark);
            mark->registerClickAction([save=mark_,mark,access,stats,first,notice,name=title_.name](brls::View*) {
                if(!save()) return true;
                stats->setCustomNavigationRoute(brls::FocusDirection::LEFT,stats);
                if(first) first->setCustomNavigationRoute(brls::FocusDirection::UP,stats);
                brls::Application::giveFocus(stats);
                mark->setVisibility(brls::Visibility::GONE);
                access->setVisibility(brls::Visibility::VISIBLE);
                notice->showGame(name,"lunarnx/dashboard/marked_owned");
                return true;
            });
        }
        bar->addView(hint);
        bar->setDefaultFocusedIndex(0);
        page->setDefaultFocusedIndex(3);
        panelRoot->setDefaultFocusedIndex(1);
        root->setDefaultFocusedIndex(0);
        root->registerAction(brls::getStr("lunarnx/common/back"),brls::ControllerButton::BUTTON_B,
            [](brls::View*) { menuAudio().play(Cue::Back); return brls::Application::popActivity(brls::TransitionAnimation::NONE); });
        auto alive=alive_;
        if (!lunar::platform::startNetworkWorker("game-hub",[alive,ctrl=ctrl_,game=title_,update,art,hero,playtime,score,percent,status,recent,latest,fill,awards,batch]() mutable {
            auto cancel=[alive] {return !alive->load() || lunar::platform::networkWorkersShuttingDown();};
            if (!game.product_id.empty() && (game.image_url.empty() || game.description.empty())) {
                auto result=ctrl->hydrateCloudPage({game},cancel);
                if (cancel()) return;
                for (const auto& item : result) if (item.product_id==game.product_id) {
                    if (!item.name.empty()) game.name=item.name;
                    if (!item.description.empty()) game.description=item.description;
                    if (!item.xbox_title_id.empty()) game.xbox_title_id=item.xbox_title_id;
                    if (!item.publisher.empty()) game.publisher=item.publisher;
                    if (!item.genre.empty()) game.genre=item.genre;
                    if (!item.image_url.empty() && game.image_url.empty()) {
                        game.image_url=item.image_url;
                        brls::sync([alive,art,hero,game,item,batch] {
                            if (!alive->load()) return;
                            PosterLoader::instance().load(art,game.image_url,batch);
                            hero->load(game.image_url,artworkSource(game.product_id,item.hero_url,game.image_url),batch);
                        });
                    }
                    brls::sync([alive,update,game] { if (alive->load()) update(game); });
                    break;
                }
            }
            if (cancel()) return;
            if (game.description.empty() || game.xbox_title_id.empty()) {
                auto store=ctrl->fetchGameStore(game,cancel);
                if (cancel()) return;
                if (game.description.empty()) game.description=store.description;
                if (game.xbox_title_id.empty()) game.xbox_title_id=store.title_id;
            }
            brls::sync([alive,update,game] {if (alive->load()) update(game);});
            api::GameAwards results;
            auto totals=ctrl->fetchGameHubStats(game,results,cancel);
            if ((totals.earned < 0 || totals.possible <= 0) && !results.rows.empty())
                results.finish(totals);
            if (cancel()) return;
            if(results.rows.empty()) {
                auto data=ctrl->fetchDashboardAccount(api::AccountPage::Achievements,cancel,totals.title_id);
                if(cancel()) return;
                for(auto& row:data.rows) {
                    if(!totals.title_id.empty() && !row.game_title_id.empty()) {
                        if(row.game_title_id!=totals.title_id) continue;
                    } else if(row.game_name.empty() || row.game_name!=game.name) continue;
                    row.detail="earned";
                    results.rows.push_back(std::move(row));
                }
            }
            brls::sync([alive,totals,playtime,score,percent,status,fill,awards,recent,latest,batch,results=std::move(results)]() mutable {
                if(!alive->load()) return;
                auto fraction=[](long long value,long long max) -> std::string {
                    if(value<0) return brls::getStr("lunarnx/dashboard/stat_unavailable");
                    return std::to_string(value)+(max>0?" / "+std::to_string(max):"");
                };
                auto time=totals.minutes<0?brls::getStr("lunarnx/dashboard/stat_unavailable"):
                    brls::getStr("lunarnx/dashboard/playtime_format",totals.minutes/60,totals.minutes%60);
                playtime->setText(brls::getStr("lunarnx/dashboard/time_played")+"    "+time);
                score->setText(totals.earned<0?brls::getStr("lunarnx/dashboard/stat_unavailable"):
                    "G  "+fraction(totals.earned,totals.possible));
                if(totals.possible>0 && totals.earned>=0) {
                    fill->setWidth(286.0f*totals.earned/totals.possible);
                    percent->setText(std::to_string(static_cast<int>(totals.earned*100/totals.possible))+"%");
                }
                status->setText(brls::getStr("lunarnx/dashboard/profile_achievements")+"   "+fraction(totals.unlocked,totals.total));
                awards->rows=std::move(results.rows);
                awards->state="lunarnx/dashboard/stat_unavailable";
                unsigned shown=0;
                for(auto& row:awards->rows) {
                    const bool unlocked=row.detail=="earned";
                    if(row.name.empty()) row.name=brls::getStr("lunarnx/dashboard/secret_award");
                    row.detail=brls::getStr(unlocked?"lunarnx/dashboard/earned":"lunarnx/dashboard/locked");
                    if(!row.score.empty()) row.detail+="   ·   "+row.score+" G";
                    if(row.timestamp.size()>=10) row.detail+="   ·   "+row.timestamp.substr(0,10);
                    if(shown<2) {
                        hubImage(recent,row,64,batch)->setMarginRight(10);
                        if(!shown) latest->setText(row.name);
                        ++shown;
                    }
                }
                if(!shown) latest->setText(brls::getStr(awards->state));
            });
        })) {
            update(title_);
            awards->state="lunarnx/dashboard/stat_unavailable";
            playtime->setText(brls::getStr(awards->state));
        }
        if (!lunar::platform::startNetworkWorker("game-addons",[alive,ctrl=ctrl_,key=title_.product_id,extras,tile,dlc,browse,batch,storeTitle] {
            auto cancel=[alive] {return !alive->load() || lunar::platform::networkWorkersShuttingDown();};
            auto result=ctrl->fetchAddons(key,cancel);
            if(cancel()) return;
            brls::sync([alive,extras,tile,dlc,browse,batch,storeTitle,result=std::move(result)]() mutable {
                if(!alive->load()) return;
                extras->rows=std::move(result.rows);
                extras->state=result.available?"lunarnx/dashboard/no_addons":"lunarnx/dashboard/addons_unavailable";
                if(extras->rows.empty()) {
                    tile->setVisibility(brls::Visibility::GONE);
                    dlc->setText(brls::getStr(extras->state)); return;
                }
                const auto& first=extras->rows.front();
                hubImage(tile,first,152,batch);
                storeTitle->setText(brls::getStr("lunarnx/dashboard/addons")+"   "+std::to_string(extras->rows.size()));
                dlc->setText(hubExcerpt(first.name,52));
                browse->setText(brls::getStr("lunarnx/dashboard/browse_addons"));
            });
        })) {
            extras->state="lunarnx/dashboard/addons_unavailable";
            dlc->setText(brls::getStr(extras->state));
        }
        return root;
    }
};

// Account artwork requests share the bounded poster cache; a Guide never
// invalidates the Home batch, and detached images stay locked until completion.
brls::Box* makeAccountRow(const api::DashboardAccountRow& value, bool friend_row,
                           bool request_art,brls::Image** source) {
    auto* item = new brls::Box(brls::Axis::ROW);
    item->setPadding(8, 12, 8, 12);
    item->setHeight(66);
    item->setCornerRadius(6);
    item->setMarginBottom(4);
    item->setBackgroundColor(nvgRGBA(0, 0, 0, 0));
    item->setAlignItems(brls::AlignItems::CENTER);
    auto* image = new brls::Image();
    if(source) *source=image;
    image->setWidth(48);
    image->setHeight(48);
    image->setCornerRadius(friend_row ? 24 : 5);
    image->setMarginRight(12);
    image->setScalingType(brls::ImageScalingType::FIT);
    image->setBackgroundColor(uiPalette().surface_alt);
    image->setImageFromRes("img/platform/xbox.png");
    const auto fallback = api::dashboardImageUrl(value.image_fallback);
    const auto primary = api::dashboardThumbnailUrl(value.image);
    const auto url = primary.empty() ? (fallback.empty() ? api::dashboardImageUrl(value.image) : fallback) : primary;
    if (!url.empty()) {
        auto& posters = PosterLoader::instance();
        const auto placeholder = image->getTexture();
        posters.preview(image, url);
        if (request_art) posters.load(image, url, posters.currentBatch(), false, fallback);
        item->getFocusEvent()->subscribe([image, url, fallback, placeholder,
                last = std::chrono::steady_clock::time_point{}](brls::View*) mutable {
            const auto now = std::chrono::steady_clock::now();
            if (image->getTexture() != placeholder || now - last < std::chrono::seconds(8)) return;
            last = now;
            auto& loader = PosterLoader::instance();
            loader.load(image, url, loader.currentBatch(), false, fallback);
        });
    }
    item->addView(image);
    auto* info = new brls::Box(brls::Axis::COLUMN);
    info->setGrow(1);
    info->setWidth(0);
    auto* title = makeMutedLabel(value.name, 19);
    title->setTextColor(uiPalette().text);
    title->setSingleLine(true);
    title->setHeight(26);
    info->addView(title);
    auto* detail = makeMutedLabel(value.detail.empty() && friend_row
        ? brls::getStr("lunarnx/dashboard/presence_unknown") : value.detail, 15);
    detail->setTextColor(friend_row && value.online ? uiPalette().success : uiPalette().text_muted);
    detail->setSingleLine(true);
    detail->setHeight(23);
    info->addView(detail);
    item->addView(info);
    if (friend_row && !value.score.empty()) {
        auto* score = makeMutedLabel(value.score + " G", 15);
        score->setWidth(84);
        score->setSingleLine(true);
        score->setHorizontalAlign(brls::HorizontalAlign::RIGHT);
        score->setMarginRight(14);
        item->addView(score);
    }
    item->setFocusable(true);
    item->setHideHighlight(true);
    item->setHideHighlightBackground(true);
    item->getFocusEvent()->subscribe([item](brls::View*) {
        item->setBackgroundColor(nvgRGBA(255,255,255,24));
    });
    item->getFocusLostEvent()->subscribe([item](brls::View*) {
        item->setBackgroundColor(nvgRGBA(0, 0, 0, 0));
    });
    return item;
}

static std::string profileDesign(int index) {
    const std::string designs[]={kAccentWallpaper,kPrismWallpaper,kTideWallpaper,kAuroraWallpaper,kDuskWallpaper,kMidnightWallpaper};
    return designs[index>=0 && index<6?index:0];
}

class ProfileHero final : public WallpaperPreview {
public:
    explicit ProfileHero(std::string id) : WallpaperPreview(std::move(id)) {}
    void draw(NVGcontext* vg, float x, float y, float w, float h,
              brls::Style style, brls::FrameContext* ctx) override {
        const auto elapsed = std::chrono::duration<float>(std::chrono::steady_clock::now() - start_).count();
        drawBuiltinWallpaper(vg, x, y, w, h, id_, dashboardMotionEnabled() ? elapsed : 0);
        nvgBeginPath(vg);
        nvgRect(vg, x, y, w, h);
        nvgFillPaint(vg, nvgLinearGradient(vg, x, y, x + w * .62f, y,
            nvgRGBA(8, 8, 10, 168), nvgRGBA(8, 8, 10, 0)));
        nvgFill(vg);
        nvgBeginPath(vg);
        nvgRect(vg, x, y, w, h);
        nvgFillPaint(vg, nvgLinearGradient(vg, x, y + h * .18f, x, y + h,
            nvgRGBA(16, 16, 16, 56), nvgRGB(16, 16, 16)));
        nvgFill(vg);
        Box::draw(vg, x, y, w, h, style, ctx);
    }
};

class ProfilePortrait final : public brls::Box {
public:
    brls::Image* image = nullptr;
    ProfilePortrait() : Box(brls::Axis::COLUMN) {
        setWidth(118); setHeight(118);
        setAlignItems(brls::AlignItems::CENTER);
        setJustifyContent(brls::JustifyContent::CENTER);
        image = new brls::Image();
        image->setWidth(104); image->setHeight(104);
        image->setCornerRadius(52);
        image->setScalingType(brls::ImageScalingType::FILL);
        image->setImageFromRes("img/platform/xbox.png");
        addView(image);
    }
    void draw(NVGcontext* vg, float x, float y, float w, float h,
              brls::Style style, brls::FrameContext* ctx) override {
        const float cx = x + w * .5f, cy = y + h * .5f;
        nvgBeginPath(vg); nvgCircle(vg, cx, cy, 56);
        nvgStrokeColor(vg, nvgRGBA(255, 255, 255, 210)); nvgStrokeWidth(vg, 3.f); nvgStroke(vg);
        Box::draw(vg, x, y, w, h, style, ctx);
        nvgBeginPath(vg); nvgCircle(vg, x + w - 18, y + h - 18, 8);
        nvgFillColor(vg, nvgRGB(16, 124, 16)); nvgFill(vg);
        nvgBeginPath(vg); nvgCircle(vg, x + w - 18, y + h - 18, 8);
        nvgStrokeColor(vg, nvgRGB(16, 16, 16)); nvgStrokeWidth(vg, 2.f); nvgStroke(vg);
    }
};

class ProfileActivity final : public brls::Activity {
public:
    ProfileActivity(std::shared_ptr<app::StreamController> ctrl,
                    api::DashboardAccount profile,
                    std::shared_ptr<const std::string> gamerpic,
                    DashboardPreferences prefs, std::function<bool(const DashboardPreferences&)> save,
                    std::function<void(api::CloudTitle)> show_game)
        : ctrl_(std::move(ctrl)), profile_(std::move(profile)), gamerpic_(std::move(gamerpic)), prefs_(std::move(prefs)), save_(std::move(save)), show_game_(std::move(show_game)) {}
    ~ProfileActivity() { alive_->store(false); }
    brls::View* createContentView() override {
        auto* page = new brls::Box(brls::Axis::COLUMN);
        page->setBackgroundColor(nvgRGB(16, 16, 16));
        auto* banner = new ProfileHero(design());
        banner->setHeight(214);
        banner->setPadding(24, 48, 18, 48);
        auto* identity = new brls::Box(brls::Axis::ROW);
        identity->setAlignItems(brls::AlignItems::CENTER);
        identity->setGrow(1);
        auto* portrait = new ProfilePortrait();
        auto* avatar = portrait->image;
        if (gamerpic_) {
            avatar->setFreeTexture(false);
            avatar->setImageFromMem(reinterpret_cast<const unsigned char*>(gamerpic_->data()),
                                    static_cast<int>(gamerpic_->size()));
            avatar->setFreeTexture(true);
        }
        identity->addView(portrait);
        auto* copy = new brls::Box(brls::Axis::COLUMN);
        copy->setGrow(1); copy->setWidth(0); copy->setMarginLeft(22);
        auto* name = makeMutedLabel(ctrl_->getGamertag(), 32);
        name->setHeight(40); name->setSingleLine(true); name->setTextColor(uiPalette().text);
        copy->addView(name);
        auto* meta = new brls::Box(brls::Axis::ROW);
        meta->setHeight(28); meta->setAlignItems(brls::AlignItems::CENTER);
        auto* realName = makeMutedLabel("", 16);
        realName->setSingleLine(true); realName->setVisibility(brls::Visibility::GONE);
        meta->addView(realName);
        auto* tier = makeMutedLabel("", 16);
        tier->setMarginLeft(12); tier->setTextColor(uiPalette().accent);
        meta->addView(tier);
        copy->addView(meta);
        auto* scorePill = new brls::Box(brls::Axis::ROW);
        scorePill->setHeight(32); scorePill->setMarginTop(6); scorePill->setPadding(4, 12, 4, 12);
        scorePill->setCornerRadius(16); scorePill->setBackgroundColor(nvgRGBA(255, 255, 255, 22));
        scorePill->setAlignItems(brls::AlignItems::CENTER);
        auto* heroScore = makeMutedLabel("G  —", 18);
        heroScore->setTextColor(uiPalette().text); heroScore->setSingleLine(true);
        scorePill->addView(heroScore);
        copy->addView(scorePill);
        auto* location = makeMutedLabel("", 15);
        location->setHeight(22); location->setSingleLine(true); location->setVisibility(brls::Visibility::GONE);
        copy->addView(location);
        auto* bio = makeMutedLabel("", 15);
        bio->setIsWrapping(true); bio->setHeight(40); bio->setMarginTop(4);
        bio->setVisibility(brls::Visibility::GONE);
        copy->addView(bio);
        auto* motto = makeMutedLabel(prefs_.motto, 16);
        motto->setSingleLine(true); motto->setTextColor(uiPalette().accent); motto->setHeight(24);
        motto->setMarginTop(8);
        motto->setVisibility(prefs_.motto.empty()?brls::Visibility::GONE:brls::Visibility::VISIBLE);
        copy->addView(motto);
        identity->addView(copy);
        banner->addView(identity);
        page->addView(banner);

        auto* body = new brls::Box(brls::Axis::COLUMN);
        body->setGrow(1); body->setPadding(8, 48, 16, 48);
        auto* actions = new brls::Box(brls::Axis::ROW);
        actions->setHeight(42); actions->setMarginBottom(8);
        auto pill = [actions](const std::string& key, UiIcon icon) {
            auto* button = makeSidebarButton(brls::getStr(std::string("lunarnx/dashboard/") + key), false, icon);
            styleXboxPill(button);
            button->setMarginRight(10);
            button->setPaddingLeft(icon == UiIcon::None ? 16 : 42);
            actions->addView(button);
            return button;
        };
        auto* bannerBtn = pill("banner", UiIcon::Home);
        bannerBtn->registerClickAction([this, banner](brls::View*) {
            auto next = prefs_;
            next.banner = (next.banner + 1) % 6;
            if (save_(next)) { prefs_ = next; banner->setDesign(design()); }
            return true;
        });
        auto* mottoBtn = pill("motto", UiIcon::Account);
        mottoBtn->registerClickAction([this, motto](brls::View*) {
            brls::Application::getImeManager()->openForText([this, alive = alive_, motto](const std::string& value) {
                if (!alive->load()) return;
                if (!value.empty() && !validGroupName(value)) {
                    brls::Application::notify(brls::getStr("lunarnx/dashboard/save_failed"));
                    return;
                }
                auto next = prefs_;
                next.motto = value;
                if (save_(next)) {
                    prefs_ = next;
                    motto->setText(value);
                    motto->setVisibility(value.empty() ? brls::Visibility::GONE : brls::Visibility::VISIBLE);
                }
            }, brls::getStr("lunarnx/dashboard/motto"), "", 48, prefs_.motto, 0);
            return true;
        });
        auto* privacy = pill(prefs_.private_profile ? "reveal" : "conceal", UiIcon::Settings);
        auto* back = makeSidebarButton(brls::getStr("lunarnx/common/back"), false, UiIcon::None);
        styleXboxPill(back);
        back->setPaddingLeft(18);
        back->registerClickAction([](brls::View*) { return brls::Application::popActivity(); });
        actions->addView(back);
        body->addView(actions);

        auto* tabs = new brls::Box(brls::Axis::ROW);
        tabs->setHeight(44); tabs->setMarginBottom(10);
        auto* overviewTab = makeSidebarButton(brls::getStr("lunarnx/dashboard/profile_overview"), true, UiIcon::Home);
        auto* achievementTab = makeSidebarButton(brls::getStr("lunarnx/dashboard/profile_achievements"), false, UiIcon::Trophy);
        overviewTab->setWidth(200); achievementTab->setWidth(220);
        overviewTab->setHeight(42); achievementTab->setHeight(42);
        tabs->addView(overviewTab); tabs->addView(achievementTab);
        body->addView(tabs);

        auto* stats = new brls::Box(brls::Axis::ROW);
        stats->setHeight(78); stats->setMarginBottom(10);
        auto metric = [stats](const std::string& label, bool accent) {
            auto* card = new brls::Box(brls::Axis::COLUMN);
            card->setWidth(0); card->setGrow(1); card->setMarginRight(10);
            card->setPadding(8, 14, 8, 14);
            card->setCornerRadius(8); card->setBackgroundColor(nvgRGBA(36, 36, 36, 224));
            card->setBorderThickness(1); card->setBorderColor(nvgRGBA(255, 255, 255, 36));
            auto* value = makeMutedLabel("—", 26);
            value->setHeight(34);
            value->setTextColor(accent ? uiPalette().accent : uiPalette().text);
            card->addView(value);
            auto* caption = makeMutedLabel(label, 14);
            caption->setSingleLine(true); card->addView(caption);
            stats->addView(card);
            return value;
        };
        auto* score = metric(brls::getStr("lunarnx/dashboard/gamerscore"), true);
        auto* unlocked = metric(brls::getStr("lunarnx/dashboard/recent_unlocked"), false);
        auto* earned = metric(brls::getStr("lunarnx/dashboard/recent_score"), false);
        body->addView(stats);

        auto apply = [this, name, score, heroScore, tier, realName, location, bio](const api::DashboardAccount& profile) {
            realName->setVisibility(brls::Visibility::GONE);
            location->setVisibility(brls::Visibility::GONE);
            bio->setVisibility(brls::Visibility::GONE);
            if (!profile.gamertag.empty()) name->setText(profile.gamertag);
            if (!profile.gamerscore.empty()) {
                score->setText(profile.gamerscore + " G");
                heroScore->setText("G  " + profile.gamerscore);
            }
            if (!profile.account_tier.empty()) tier->setText(profile.account_tier);
            if (prefs_.private_profile) return;
            if (!profile.real_name.empty()) { realName->setText(profile.real_name); realName->setVisibility(brls::Visibility::VISIBLE); }
            if (!profile.location.empty()) { location->setText(profile.location); location->setVisibility(brls::Visibility::VISIBLE); }
            if (!profile.bio.empty()) { bio->setText(profile.bio); bio->setVisibility(brls::Visibility::VISIBLE); }
        };
        privacy->registerClickAction([this, privacy, apply](brls::View*) {
            auto next = prefs_;
            next.private_profile = !next.private_profile;
            if (save_(next)) {
                prefs_ = next;
                privacy->setText(brls::getStr(prefs_.private_profile ? "lunarnx/dashboard/reveal" : "lunarnx/dashboard/conceal"));
                apply(profile_);
            }
            return true;
        });
        apply(profile_);

        auto* highlight = new brls::Box(brls::Axis::ROW);
        highlight->setAlignItems(brls::AlignItems::CENTER);
        highlight->setBackgroundColor(nvgRGBA(36, 36, 36, 224));
        highlight->setBorderThickness(1); highlight->setBorderColor(nvgRGBA(255, 255, 255, 36));
        highlight->setCornerRadius(8);
        highlight->setHeight(64);
        highlight->setPadding(8, 14, 8, 0);
        auto* accentBar = new brls::Box();
        accentBar->setWidth(4); accentBar->setHeight(40); accentBar->setCornerRadius(2);
        accentBar->setBackgroundColor(uiPalette().accent); accentBar->setMarginRight(12);
        highlight->addView(accentBar);
        auto* spotlightText = new brls::Box(brls::Axis::COLUMN);
        spotlightText->setGrow(1); spotlightText->setWidth(0);
        auto* heading = makeMutedLabel(brls::getStr("lunarnx/dashboard/spotlight"), 14);
        heading->setHeight(22); heading->setTextColor(uiPalette().text_muted);
        spotlightText->addView(heading);
        auto* bestRow = new brls::Box(brls::Axis::ROW);
        bestRow->setAlignItems(brls::AlignItems::CENTER); bestRow->setHeight(30);
        auto* bestScore = makeMutedLabel("", 15);
        bestScore->setTextColor(uiPalette().text);
        bestScore->setBackgroundColor(nvgRGBA(255, 255, 255, 22));
        bestScore->setHeight(26);
        bestRow->addView(bestScore);
        auto* best = makeMutedLabel("", 18);
        best->setSingleLine(true); best->setHeight(28); best->setMarginLeft(10);
        best->setTextColor(uiPalette().text); best->setGrow(1); best->setWidth(0);
        bestRow->addView(best);
        spotlightText->addView(bestRow);
        highlight->addView(spotlightText);
        auto* resetFeatured = makeSidebarButton(brls::getStr("lunarnx/dashboard/profile_reset"), false, UiIcon::None);
        resetFeatured->setWidth(96); resetFeatured->setHeight(40); resetFeatured->setMarginLeft(8); resetFeatured->setMarginRight(10);
        highlight->addView(resetFeatured);
        highlight->setVisibility(brls::Visibility::GONE);
        body->addView(highlight);
        auto automatic = std::make_shared<std::string>();
        auto automaticScore = std::make_shared<std::string>();
        const auto updateSpotlight = [this, heading, best, bestScore, highlight, automatic, automaticScore, resetFeatured] {
            const bool featured = !prefs_.featured_achievement.empty();
            heading->setText(brls::getStr(featured ? "lunarnx/dashboard/profile_featured" : "lunarnx/dashboard/spotlight"));
            const std::string text = featured ? prefs_.featured_achievement : *automatic;
            std::string points = featured ? "" : *automaticScore;
            std::string title = text;
            const auto split = text.find(" G    ");
            if (split != std::string::npos) {
                points = text.substr(0, split) + " G";
                title = text.substr(split + 6);
            }
            bestScore->setText(points.empty() ? "" : "  " + points + "  ");
            bestScore->setVisibility(points.empty() ? brls::Visibility::GONE : brls::Visibility::VISIBLE);
            best->setText(title);
            resetFeatured->setVisibility(featured ? brls::Visibility::VISIBLE : brls::Visibility::GONE);
            highlight->setVisibility(featured || !automatic->empty() ? brls::Visibility::VISIBLE : brls::Visibility::GONE);
        };
        resetFeatured->registerClickAction([this, updateSpotlight, overviewTab](brls::View*) {
            auto next = prefs_;
            next.featured_achievement.clear();
            if (save_(next)) { prefs_ = next; brls::Application::giveFocus(overviewTab); updateSpotlight(); }
            return true;
        });
        updateSpotlight();

        auto* overview = new brls::Box(brls::Axis::COLUMN);
        overview->setGrow(1); overview->setHeight(0); overview->setMarginBottom(8);
        auto* recentTitle = makeMutedLabel(brls::getStr("lunarnx/dashboard/profile_recent_games"), 20);
        recentTitle->setHeight(32); recentTitle->setTextColor(uiPalette().text);
        overview->addView(recentTitle);
        auto* recentScroll = new brls::ScrollingFrame();
        recentScroll->setGrow(1); recentScroll->setHeight(0);
        auto* recentList = new brls::Box(brls::Axis::COLUMN);
        recentScroll->setContentView(recentList);
        overview->addView(recentScroll);
        const auto recent = ctrl_->getRecentCloudTitles();
        size_t recentCount = 0;
        brls::Box* recentRow = nullptr;
        constexpr int kRecentColumns = 6;
        constexpr int kRecentTile = 168;
        for (const auto& game : recent) {
            if (recentCount >= 12) break;
            if (recentCount % kRecentColumns == 0) {
                recentRow = new brls::Box(brls::Axis::ROW);
                recentRow->setHeight(kRecentTile); recentRow->setMarginBottom(10);
                recentList->addView(recentRow);
            }
            auto* item = new CloudGameCard(game, false, PosterLoader::instance().currentBatch(),
                [open = show_game_](const api::CloudTitle& selected) {
                    brls::Application::popActivity(brls::TransitionAnimation::NONE, [open, selected] { open(selected); });
                }, kRecentTile);
            if (recentCount % kRecentColumns == 0) item->setCustomNavigationRoute(brls::FocusDirection::LEFT, overviewTab);
            recentRow->addView(item);
            ++recentCount;
        }
        if (recent.empty()) recentList->addView(makeMutedLabel(brls::getStr("lunarnx/dashboard/empty"), 18));
        body->addView(overview);

        auto* achievementPane = new brls::Box(brls::Axis::COLUMN);
        achievementPane->setGrow(1); achievementPane->setHeight(0);
        achievementPane->setVisibility(brls::Visibility::GONE);
        auto* title = makeMutedLabel(brls::getStr("lunarnx/dashboard/achievements"), 20);
        title->setHeight(30); title->setTextColor(uiPalette().text);
        achievementPane->addView(title);
        auto* hint = makeMutedLabel(brls::getStr("lunarnx/dashboard/profile_feature_hint"), 14);
        hint->setHeight(24);
        achievementPane->addView(hint);
        auto* scroll = new brls::ScrollingFrame();
        scroll->setGrow(1); scroll->setHeight(0);
        auto* list = new brls::Box(brls::Axis::COLUMN);
        scroll->setContentView(list);
        achievementPane->addView(scroll);
        body->addView(achievementPane);

        auto select = [overview, achievementPane, overviewTab, achievementTab](bool achievements) {
            overview->setVisibility(achievements ? brls::Visibility::GONE : brls::Visibility::VISIBLE);
            achievementPane->setVisibility(achievements ? brls::Visibility::VISIBLE : brls::Visibility::GONE);
            setSidebarButtonActive(overviewTab, !achievements);
            setSidebarButtonActive(achievementTab, achievements);
        };
        overviewTab->registerClickAction([select](brls::View*) { select(false); return true; });
        achievementTab->registerClickAction([select](brls::View*) { select(true); return true; });
        auto* state = makeMutedLabel(brls::getStr("lunarnx/dashboard/loading"), 18);
        list->addView(state);
        page->addView(body);
        auto* footer = new brls::Box(brls::Axis::ROW);
        footer->setHeight(46);
        footer->setPadding(8, 48, 12, 48);
        footer->setAlignItems(brls::AlignItems::CENTER);
        footer->setBackgroundColor(nvgRGB(16, 16, 16));
        auto* profileHints = new HintLegend();
        profileHints->setHeight(30);
        profileHints->setItems({{"A", brls::getStr("lunarnx/dashboard/hint_select")},
                                {"B", brls::getStr("lunarnx/common/back")}});
        footer->addView(profileHints);
        page->addView(footer);
        page->setDefaultFocusedIndex(1);
        body->setDefaultFocusedIndex(1);
        auto alive = alive_;
        if (!lunar::platform::startNetworkWorker("profile-page", [this, alive, automatic, automaticScore, updateSpotlight, ctrl = ctrl_, apply, list, state, unlocked, earned, achievementTab, avatar] {
            auto cancel = [alive] { return !alive->load() || lunar::platform::networkWorkersShuttingDown(); };
            auto profile = ctrl->fetchDashboardAccount(api::AccountPage::ProfileDetails, cancel);
            brls::sync([this, alive, apply, avatar, profile = std::move(profile)] {
                if (alive->load() && profile.available) {
                    profile_ = profile;
                    apply(profile_);
                    const auto url = api::dashboardThumbnailUrl(profile.picture);
                    const auto fallback = api::dashboardImageUrl(profile.picture);
                    if (!gamerpic_ && (!url.empty() || !fallback.empty()))
                        PosterLoader::instance().load(avatar, url.empty() ? fallback : url, PosterLoader::instance().currentBatch(), false, fallback);
                }
            });
            if (cancel()) return;
            auto achievements = ctrl->fetchDashboardAccount(api::AccountPage::Achievements, cancel);
            brls::sync([this, alive, automatic, automaticScore, updateSpotlight, list, state, unlocked, earned, achievementTab, achievements = std::move(achievements)] {
                if (!alive->load()) return;
                if (!achievements.available) {
                    state->setText(brls::getStr("lunarnx/dashboard/unavailable"));
                    return;
                }
                unlocked->setText(std::to_string(achievements.rows.size()));
                unsigned total = 0, highest = 0;
                bool complete = true;
                for (const auto& row : achievements.rows) {
                    if (row.score.empty() || row.score.size() > 5 || row.score.find_first_not_of("0123456789") != std::string::npos)
                        complete = false;
                    else {
                        const auto points = static_cast<unsigned>(std::stoul(row.score));
                        total += points;
                        if (points > highest) {
                            highest = points;
                            *automaticScore = row.score;
                            *automatic = row.score + " G    " + row.name;
                        }
                    }
                }
                updateSpotlight();
                if (complete) earned->setText(std::to_string(total) + " G");
                if (achievements.rows.empty()) {
                    state->setText(brls::getStr("lunarnx/dashboard/empty"));
                    return;
                }
                state->setVisibility(brls::Visibility::GONE);
                size_t count = 0;
                for (const auto& row : achievements.rows) {
                    auto* item = makeAccountRow(row, false, count++ < 48);
                    item->setBackgroundColor(nvgRGB(22, 22, 22));
                    item->setBorderThickness(1);
                    item->setBorderColor(nvgRGBA(255, 255, 255, 24));
                    item->setCornerRadius(8);
                    item->setCustomNavigationRoute(brls::FocusDirection::LEFT, achievementTab);
                    item->registerClickAction([this, alive, row, updateSpotlight](brls::View*) {
                        std::string detail = row.name + "\n" + row.detail;
                        if (!row.description.empty()) detail += "\n\n" + row.description;
                        if (row.timestamp.size() >= 10) detail += "\n" + row.timestamp.substr(0, 10);
                        auto* dialog = new brls::Dialog(detail);
                        const auto feature = (row.score.empty() ? "" : row.score + " G    ") + row.name;
                        if (validFeaturedAchievement(feature)) {
                            const bool pinned = prefs_.featured_achievement == feature;
                            dialog->addButton(brls::getStr(pinned ? "lunarnx/dashboard/profile_unfeature" : "lunarnx/dashboard/profile_feature"), [this, alive, feature, pinned, updateSpotlight] {
                                if (!alive->load()) return;
                                auto next = prefs_;
                                next.featured_achievement = pinned ? "" : feature;
                                if (save_(next)) { prefs_ = next; updateSpotlight(); }
                            });
                        }
                        dialog->addButton(brls::getStr("lunarnx/common/back"), [] {});
                        dialog->open();
                        return true;
                    });
                    list->addView(item);
                }
            });
        })) state->setText(brls::getStr("lunarnx/dashboard/unavailable"));
        page->registerAction(brls::getStr("lunarnx/common/back"), brls::ControllerButton::BUTTON_B,
                             [](brls::View*) { return brls::Application::popActivity(); });
        return page;
    }
private:
    std::shared_ptr<app::StreamController> ctrl_;
    api::DashboardAccount profile_;
    std::shared_ptr<const std::string> gamerpic_;
    DashboardPreferences prefs_;
    std::function<bool(const DashboardPreferences&)> save_;
    std::function<void(api::CloudTitle)> show_game_;
    std::string design() const {
        return profileDesign(prefs_.banner);
    }
    std::shared_ptr<std::atomic<bool>> alive_ = std::make_shared<std::atomic<bool>>(true);
};

class ConversationActivity final : public brls::Activity {
public:
    ConversationActivity(std::shared_ptr<app::StreamController> controller,
                         std::string recipient, std::string name, std::string image = {})
        : controller_(std::move(controller)), recipient_(std::move(recipient)),
          name_(std::move(name)), image_(std::move(image)) {}
    ~ConversationActivity() { alive_->store(false); }
    bool isTranslucent() override { return true; }
    brls::View* createContentView() override {
        auto* shade = new brls::Box(brls::Axis::ROW);
        shade->setPadding(21,32,0,126);
        shade->setBackgroundColor(nvgRGBA(0,0,0,74));
        auto* dock = new brls::Box(brls::Axis::ROW);
        dock->setWidth(380); dock->setPadding(12,12,12,16);
        dock->setCornerRadius(10); dock->setBackgroundColor(nvgRGB(22, 22, 22));
        dock->setBorderThickness(1); dock->setBorderColor(nvgRGBA(255, 255, 255, 28));
        auto* page = new brls::Box(brls::Axis::COLUMN);
        page->setGrow(1); page->setWidth(0); page->setPadding(6, 6, 4, 0);
        auto* header = new brls::Box(brls::Axis::ROW);
        header->setHeight(56);
        header->setAlignItems(brls::AlignItems::CENTER);
        auto* avatar = new brls::Image();
        avatar->setWidth(44); avatar->setHeight(44);
        avatar->setCornerRadius(22); avatar->setMarginRight(12);
        avatar->setImageFromRes("img/platform/xbox.png");
        const auto url = api::dashboardThumbnailUrl(image_);
        const auto fallback = api::dashboardImageUrl(image_);
        if (!url.empty() || !fallback.empty()) {
            auto& loader = PosterLoader::instance();
            const auto& primary = url.empty() ? fallback : url;
            loader.preview(avatar, primary); loader.load(avatar, primary, loader.currentBatch(), false, fallback);
        }
        header->addView(avatar);
        auto* name = makeMutedLabel(name_, 23);
        name->setGrow(1); name->setWidth(0); name->setSingleLine(true);
        name->setTextColor(uiPalette().text);
        header->addView(name);
        page->addView(header);
        auto divider = [page] {
            auto* line = new brls::Box(brls::Axis::ROW);
            line->setHeight(1); line->setBackgroundColor(nvgRGB(54, 57, 64));
            page->addView(line);
        };
        divider();
        status_ = makeMutedLabel(brls::getStr("lunarnx/dashboard/loading"), 15);
        status_->setHeight(33); status_->setIsWrapping(true);
        page->addView(status_);
        auto* scroll = new brls::ScrollingFrame();
        scroll->setHeight(0); scroll->setGrow(1);
        list_ = new brls::Box(brls::Axis::COLUMN);
        scroll->setContentView(list_);
        page->addView(scroll);
        divider();
        auto* composer = new brls::Box(brls::Axis::COLUMN);
        composer->setPadding(8, 8, 6, 8);
        composer->setBackgroundColor(nvgRGB(28, 28, 28)); composer->setCornerRadius(8);
        composer->setBorderThickness(1); composer->setBorderColor(nvgRGBA(255, 255, 255, 24));
        composer->setMarginTop(6);
        draft_label_ = makeMutedLabel("", 15);
        draft_label_->setHeight(36); draft_label_->setIsWrapping(true);
        composer->addView(draft_label_);
        auto* actions = new brls::Box(brls::Axis::ROW);
        auto* compose = makeSidebarButton(brls::getStr("lunarnx/dashboard/reply"), false, UiIcon::Message);
        compose->setGrow(1); compose->setWidth(0); compose->setHeight(44);
        compose->setBackgroundColor(nvgRGB(28, 28, 28));
        compose->setBorderThickness(1);
        compose->setBorderColor(nvgRGBA(255, 255, 255, 28));
        compose->registerClickAction([this](brls::View*) {
            if (busy_) return true;
            auto alive = alive_;
            brls::Application::getImeManager()->openForText([this, alive](const std::string& value) {
                if (!alive->load()) return;
                draft_ = value;
                updateDraft();
            }, brls::getStr("lunarnx/dashboard/compose"), "", 256, draft_, 0);
            return true;
        });
        actions->addView(compose);
        draft_focus_ = compose;
        auto* send = makeSidebarButton(brls::getStr("lunarnx/dashboard/send"), false, UiIcon::None);
        send->setWidth(92); send->setHeight(44); send->setMarginLeft(8);
        send->setBackgroundColor(uiPalette().accent_soft);
        send->registerClickAction([this](brls::View*) { sendDraft(); return true; });
        compose->setCustomNavigationRoute(brls::FocusDirection::RIGHT, send);
        send->setCustomNavigationRoute(brls::FocusDirection::LEFT, compose);
        actions->addView(send);
        composer->addView(actions);
        page->addView(composer);
        auto* footer = new HintLegend();
        footer->setHeight(32);
        footer->setItems({
            {"X", brls::getStr("lunarnx/dashboard/retry")},
            {"Y", brls::getStr("lunarnx/dashboard/latest_message")},
            {"B", brls::getStr("lunarnx/common/back")},
        });
        page->addView(footer);
        updateDraft();
        shade->registerAction(brls::getStr("lunarnx/common/back"), brls::ControllerButton::BUTTON_B,
                             [](brls::View*) { return brls::Application::popActivity(); });
        shade->registerAction(brls::getStr("lunarnx/dashboard/retry"), brls::ControllerButton::BUTTON_X,
                             [this](brls::View*) { reload(); return true; });
        shade->registerAction(brls::getStr("lunarnx/dashboard/latest_message"), brls::ControllerButton::BUTTON_Y,
                             [this](brls::View*) {
                                 if (last_bubble_) brls::Application::giveFocus(last_bubble_);
                                 return true;
                             });
        dock->addView(page);
        shade->addView(dock);
        reload();
        return shade;
    }
private:
    void updateDraft() {
        draft_label_->setText(draft_.empty() ? brls::getStr("lunarnx/dashboard/draft_empty") :
            std::to_string(draft_.size()) + "/256  " + draft_);
    }
    void addBubble(const api::DashboardAccountRow& message) {
        auto* line = new brls::Box(brls::Axis::ROW);
        line->setJustifyContent(message.mine ? brls::JustifyContent::FLEX_END : brls::JustifyContent::FLEX_START);
        line->setMarginBottom(8);
        auto* bubble = new brls::Box(brls::Axis::COLUMN);
        bubble->setWidth(std::clamp(70.0f + static_cast<float>(message.detail.size()) * 7.0f, 102.0f, 300.0f));
        bubble->setPadding(8, 12, 8, 12);
        bubble->setCornerRadius(10);
        bubble->setBackgroundColor(message.mine ? nvgRGB(60,60,60) : nvgLerpRGBA(nvgRGB(38,38,38),uiPalette().accent,.60f));
        auto* text = makeMutedLabel(message.detail, 18);
        text->setTextColor(uiPalette().text);
        text->setIsWrapping(true);
        bubble->addView(text);
        if (message.timestamp.size() >= 16) {
            auto* timestamp = makeMutedLabel(message.timestamp.substr(5, 5) + "  " + message.timestamp.substr(11, 5), 12);
            timestamp->setHeight(18); timestamp->setHorizontalAlign(brls::HorizontalAlign::RIGHT);
            bubble->addView(timestamp);
        }
        bubble->setFocusable(true);
        bubble->setHideHighlightBackground(true);
        line->addView(bubble);
        list_->addView(line);
        last_bubble_ = bubble;
    }
    void reload() {
        if (busy_) return;
        busy_ = true;
        status_->setText(brls::getStr("lunarnx/dashboard/loading"));
        auto alive = alive_;
        if (!lunar::platform::startNetworkWorker("social-conversation", [this, alive, ctrl = controller_, recipient = recipient_] {
            auto result = ctrl->fetchDashboardAccount(api::AccountPage::Conversation,
                [alive] { return !alive->load() || lunar::platform::networkWorkersShuttingDown(); }, recipient);
            brls::sync([this, alive, result = std::move(result)] {
                if (!alive->load()) return;
                busy_ = false;
                if (!result.available) {
                    status_->setText(brls::getStr("lunarnx/dashboard/unavailable"));
                    return;
                }
                // Move focus outside the old message list before destroying it.
                if (auto* focus = draft_focus_) brls::Application::giveFocus(focus);
                last_bubble_ = nullptr;
                list_->clearViews();
                for (const auto& message : result.rows) addBubble(message);
                status_->setText(result.rows.empty() ? brls::getStr("lunarnx/dashboard/empty")
                    : "");
            });
        })) { busy_ = false; status_->setText(brls::getStr("lunarnx/dashboard/unavailable")); }
    }
    void sendDraft() {
        if (busy_ || draft_.empty()) return;
        if (api::dashboardMessagePayload(recipient_, draft_).empty()) {
            status_->setText(brls::getStr("lunarnx/dashboard/invalid_message")); return;
        }
        // The keyboard edits only; the separate Send action authorizes one POST.
        busy_ = true;
        status_->setText(brls::getStr("lunarnx/dashboard/sending"));
        auto alive = alive_;
        if (!lunar::platform::startNetworkWorker("social-send", [this, alive, ctrl = controller_, recipient = recipient_, text = draft_] {
            auto response = ctrl->sendDashboardMessage(recipient, text,
                [alive] { return !alive->load() || lunar::platform::networkWorkersShuttingDown(); });
            const bool sent = !response.network_error && response.status_code >= 200 && response.status_code < 300;
            brls::sync([this, alive, sent] {
                if (!alive->load()) return;
                busy_ = false;
                if (sent) { draft_.clear(); updateDraft(); reload(); }
                else status_->setText(brls::getStr("lunarnx/dashboard/send_uncertain"));
            });
        })) { busy_ = false; status_->setText(brls::getStr("lunarnx/dashboard/unavailable")); }
    }
    std::shared_ptr<app::StreamController> controller_;
    std::string recipient_, name_, image_, draft_;
    brls::Box* list_ = nullptr;
    brls::Label *status_ = nullptr, *draft_label_ = nullptr;
    brls::View* draft_focus_ = nullptr;
    brls::View* last_bubble_ = nullptr;
    bool busy_ = false;
    std::shared_ptr<std::atomic<bool>> alive_ = std::make_shared<std::atomic<bool>>(true);
};

class GuideRecentRow final : public brls::Box {
    bool focused_ = false;
public:
    GuideRecentRow() : Box(brls::Axis::ROW) {}
    void onFocusGained() override { Box::onFocusGained(); focused_ = true; }
    void onFocusLost() override { Box::onFocusLost(); focused_ = false; }
    void draw(NVGcontext* vg, float x, float y, float w, float h,
              brls::Style style, brls::FrameContext* ctx) override {
        Box::draw(vg, x, y, w, h, style, ctx);
        if (focused_) drawXboxFocusRing(vg, x, y, w, h, 8.f);
    }
};

class GuidePromptLine final : public brls::Box {
public:
    GuidePromptLine() : Box(brls::Axis::ROW) {}
    void draw(NVGcontext* vg, float x, float y, float w, float h,
              brls::Style, brls::FrameContext*) override {
        if (w <= 0 || h <= 0) return;
        const float cy = y + h * .5f;
        float cursor = x;
        nvgSave(vg);
        nvgIntersectScissor(vg, x, y, w, h);
        auto word = [&](const std::string& text) {
            nvgFontSize(vg, 14);
            nvgFontFace(vg, uiFontFace());
            nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
            nvgFillColor(vg, uiPalette().text);
            nvgText(vg, cursor, cy, text.c_str(), nullptr);
            float bounds[4]{};
            nvgTextBounds(vg, cursor, cy, text.c_str(), nullptr, bounds);
            cursor = bounds[2] + 12;
        };
        drawXboxButtonBadge(vg, cursor + 8, cy, 8, "A");
        cursor += 20;
        word(brls::getStr("lunarnx/dashboard/hint_details"));
        drawXboxButtonBadge(vg, cursor + 8, cy, 8, "X");
        cursor += 20;
        word(brls::getStr("lunarnx/dashboard/hint_play"));
        nvgRestore(vg);
    }
};

class GuideHintBar final : public brls::Box {
public:
    GuideHintBar() : Box(brls::Axis::ROW) {}
    void setHints(int mode, const std::string& fallback) {
        mode_ = mode;
        fallback_ = fallback;
    }
    void setText(const std::string& text) { setHints(3, text); }
    void draw(NVGcontext* vg, float x, float y, float w, float h,
              brls::Style, brls::FrameContext*) override {
        if (w <= 0 || h <= 0) return;
        const float cy = y + h * .5f;
        nvgSave(vg);
        nvgIntersectScissor(vg, x, y, w, h);
        if (mode_ == 3) {
            nvgFontSize(vg, 14);
            nvgFontFace(vg, uiFontFace());
            nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
            nvgFillColor(vg, uiPalette().text_muted);
            nvgText(vg, x + 2, cy, fallback_.c_str(), nullptr);
            nvgRestore(vg);
            return;
        }
        float cursor = x + 2;
        auto word = [&](const std::string& text) {
            nvgFontSize(vg, 13);
            nvgFontFace(vg, uiFontFace());
            nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
            nvgFillColor(vg, uiPalette().text);
            nvgText(vg, cursor, cy, text.c_str(), nullptr);
            float bounds[4]{};
            nvgTextBounds(vg, cursor, cy, text.c_str(), nullptr, bounds);
            cursor = std::max(cursor + 8.f, bounds[2]) + 14;
        };
        auto badge = [&](const char* label) {
            drawXboxButtonBadge(vg, cursor + 11, cy, 11, label);
            cursor += (label[0] == 'L' || label[0] == 'R') ? 30.f : 26.f;
        };
        badge("L"); badge("R");
        word(brls::getStr("lunarnx/dashboard/hint_tabs"));
        if (mode_ == 0) { badge("Y"); word(brls::getStr("lunarnx/dashboard/collections")); }
        else if (mode_ == 1) { badge("A"); word(brls::getStr("lunarnx/dashboard/hint_select")); }
        else { badge("X"); word(brls::getStr("lunarnx/dashboard/hint_retry")); }
        badge("B");
        word(brls::getStr("lunarnx/dashboard/hint_close"));
        nvgRestore(vg);
    }
private:
    int mode_ = 0;
    std::string fallback_;
};

class GuideHudScrim final : public brls::Box {
public:
    GuideHudScrim() : Box(brls::Axis::COLUMN) {
        setPositionType(brls::PositionType::ABSOLUTE);
        setPositionLeft(0);
        setPositionTop(0);
        setWidth(brls::Application::ORIGINAL_WINDOW_WIDTH);
        setHeight(brls::Application::ORIGINAL_WINDOW_HEIGHT);
        setHideHighlight(true);
    }
    void draw(NVGcontext* vg, float x, float y, float w, float h,
              brls::Style, brls::FrameContext*) override {
        nvgSave(vg);
        nvgIntersectScissor(vg, x, y, w, h);
        nvgBeginPath(vg);
        nvgRect(vg, x, y, w, h);
        nvgFillPaint(vg, nvgRadialGradient(vg, x + w - 36.f, y + 18.f, 24.f, 280.f,
            nvgRGBA(0, 0, 0, 168), nvgRGBA(0, 0, 0, 0)));
        nvgFill(vg);
        nvgBeginPath(vg);
        nvgRect(vg, x, y, w, 132.f);
        nvgFillPaint(vg, nvgLinearGradient(vg, x + w, y, x + w * .62f, y,
            nvgRGBA(0, 0, 0, 92), nvgRGBA(0, 0, 0, 0)));
        nvgFill(vg);
        nvgRestore(vg);
    }
};

class Guide final : public brls::Activity {
public:
    std::string account;
    std::string gamerscore;
    std::function<void()> collections;
    std::function<void(api::CloudTitle)> open_game;
    std::shared_ptr<const std::string> gamerpic;
    std::shared_ptr<app::StreamController> controller;
    std::vector<DashboardEntry> home, recent, system;
    bool in_game = false;
    std::shared_ptr<bool> cover_status;
    std::string banner=kOrbitWallpaper;
    ~Guide() { alive_->store(false); if(cover_status) *cover_status=false; }
    bool isTranslucent() override { return true; }

    brls::View* createContentView() override {
        auto* shade = new brls::Box(brls::Axis::ROW);
        shade->setBackgroundColor(nvgRGBA(8, 8, 8, 168));
        shade->setPadding(18, 28, 18, 28);
        shade->addView(new GuideHudScrim());
        auto* panel = new GuidePanel();
        panel->setWidth(386);
        panel->setPadding(10, 14, 18, 14);
        panel->setCornerRadius(12);
        auto* rail = new brls::Box(brls::Axis::ROW);
        rail->setHeight(60);
        rail->setAlignItems(brls::AlignItems::CENTER);
        const UiIcon icons[] = {UiIcon::Home, UiIcon::People, UiIcon::Message, UiIcon::Controller, UiIcon::None, UiIcon::Bell};
        // Keep account page IDs stable while putting the gamerpic last.
        tabs_.resize(6);
        for (int i : {0,1,2,3,5,4}) {
            auto* tab = makeSidebarButton("", i == 0, icons[i]);
            tab->setWidth(58);
            tab->setHeight(58);
            tab->setCornerRadius(12);
            tab->setHighlightCornerRadius(12);
            tab->setHideHighlight(true);
            tab->setHideHighlightBackground(true);
            tab->setMarginBottom(0);
            tab->setBorderThickness(1);
            tab->setBorderColor(nvgRGBA(0, 0, 0, 0));
            tabs_[i]=tab;
            if(i==4) {
                auto* image=makeGamerpic(34);
                image->detach(); image->setDetachedPosition(12,12);
                tab->addView(image);
            }
            tab->getFocusEvent()->subscribe([this, i](brls::View*) { select(i); });
            tab->registerClickAction([this, i](brls::View*) {
                select(i);
                if (auto* first = body_->getDefaultFocus()) brls::Application::giveFocus(first);
                return true;
            });
            rail->addView(tab);
        }
        panel->addView(rail);
        auto* content = new brls::Box(brls::Axis::COLUMN);
        content->setGrow(1);
        content->setHeight(0);
        auto* masthead = new brls::Box(brls::Axis::ROW);
        masthead->setHeight(40);
        masthead->setAlignItems(brls::AlignItems::CENTER);
        heading_ = makeMutedLabel("", 21);
        heading_->setTextColor(nvgRGB(246, 246, 248));
        heading_->setVerticalAlign(brls::VerticalAlign::CENTER);
        heading_->setGrow(1);
        heading_->setWidth(0);
        masthead->addView(heading_);

        content->addView(masthead);
        addDivider(content);
        body_ = new brls::Box(brls::Axis::COLUMN);
        body_->setGrow(1);
        body_->setHeight(0);
        body_->setMarginTop(8);
        content->addView(body_);
        addDivider(content);
        footer_ = new GuideHintBar();
        footer_->setHeight(44);
        footer_->setMarginBottom(4);
        content->addView(footer_);
        panel->addView(content);
        panel->setDefaultFocusedIndex(1);
        select(0);
        shade->addView(panel);
        auto* outside=new brls::Box(brls::Axis::COLUMN);
        outside->setGrow(1); outside->setWidth(0);
        outside->setAlignItems(brls::AlignItems::FLEX_END);
        outside->setPadding(28,34,0,0);
        auto* indicators=new brls::Box(brls::Axis::ROW);
        indicators->setAlignItems(brls::AlignItems::CENTER);
        if (!gamerscore.empty()) indicators->addView(makeMutedLabel("G  "+gamerscore+"    ",18));
        auto* platform=brls::Application::getPlatform();
        if(platform->canShowWirelessLevel()) indicators->addView(new brls::WirelessWidget());
        if(platform->canShowBatteryLevel()) indicators->addView(new brls::BatteryWidget());
        outside->addView(indicators);
        auto* clock=new DashboardClock();
        clock->setFontSize(48); clock->setHeight(64); clock->setTextColor(uiPalette().text);
        clock->setHorizontalAlign(brls::HorizontalAlign::RIGHT);
        outside->addView(clock);
        auto* identity=makeMutedLabel(account,18);
        identity->setTextColor(uiPalette().text);
        identity->setHorizontalAlign(brls::HorizontalAlign::RIGHT);
        outside->addView(identity);
        shade->addView(outside);
        auto close = [this](brls::View*) {
            if(!in_game) menuAudio().play(Cue::Back);
            return brls::Application::popActivity();
        };
        shade->registerAction(brls::getStr("lunarnx/common/back"), brls::ControllerButton::BUTTON_B, close);
        shade->registerAction(brls::getStr("lunarnx/dashboard/guide"), brls::ControllerButton::BUTTON_BACK, close);
        shade->registerAction(brls::getStr("lunarnx/dashboard/retry"), brls::ControllerButton::BUTTON_X,
            [this](brls::View*) {
                if ((selected_ < 1 || selected_ > 3) && selected_ != 5) return false;
                const int index = selected_;
                brls::Application::giveFocus(tabs_[index]);
                selected_ = -1;
                select(index);
                return true;
            });
        if (collections) shade->registerAction(brls::getStr("lunarnx/dashboard/collections"),
            brls::ControllerButton::BUTTON_Y,[this](brls::View*) {
                return brls::Application::popActivity(brls::TransitionAnimation::NONE,collections);
            });
        auto step = [this](int d) {
            constexpr int order[]={0,1,2,3,5,4};
            const int pos=selected_>=4 ? 9-selected_ : selected_;
            brls::Application::giveFocus(tabs_[order[(pos+d+6)%6]]);
            return true;
        };
        shade->registerAction(brls::getStr("lunarnx/about/previous_tab"), brls::ControllerButton::BUTTON_LB,
            [step](brls::View*) { return step(-1); });
        shade->registerAction(brls::getStr("lunarnx/about/next_tab"), brls::ControllerButton::BUTTON_RB,
            [step](brls::View*) { return step(1); });
        return shade;
    }
private:
    std::shared_ptr<std::atomic<bool>> alive_ = std::make_shared<std::atomic<bool>>(true);
    std::vector<brls::Button*> tabs_;
    brls::Box* body_ = nullptr;
    brls::Label* heading_ = nullptr;
    GuideHintBar* footer_ = nullptr;
    brls::Image* makeGamerpic(float size) {
        auto* image = new brls::Image();
        image->setWidth(size); image->setHeight(size);
        image->setCornerRadius(size / 2);
        image->setScalingType(brls::ImageScalingType::FILL);
        image->setImageFromRes("img/platform/xbox.png");
        auto bytes = gamerpic;
        if ((!bytes || bytes->empty()) && controller) {
            auto cached = controller->cachedGamerpic();
            if (api::dashboardSupportedImage(cached))
                bytes = std::make_shared<const std::string>(std::move(cached));
        }
        if (bytes && api::dashboardSupportedImage(*bytes)) {
            const int previous = image->getTexture();
            image->setFreeTexture(false);
            image->setImageFromMem(reinterpret_cast<const unsigned char*>(bytes->data()),
                                  static_cast<int>(bytes->size()));
            if (image->getTexture() > 0 && image->getTexture() != previous)
                image->setFreeTexture(true);
        }
        return image;
    }
    void addDivider(brls::Box* parent) {
        auto* line = new brls::Box(brls::Axis::ROW);
        line->setHeight(1);
        line->setBackgroundColor(uiPalette().border);
        parent->addView(line);
    }
    brls::Button* actionButton(const DashboardEntry& entry) {
        auto* button = makeSidebarButton(entry.label, false, entry.icon);
        button->setTextColor(nvgRGB(244, 246, 248));
        button->setBackgroundColor(nvgRGBA(0,0,0,0));
        button->setHeight(48);
        button->setFontSize(18);
        button->setCornerRadius(8);
        button->setHighlightCornerRadius(8);
        button->setMarginBottom(8);
        button->setCustomNavigationRoute(brls::FocusDirection::LEFT, tabs_[selected_]);
        button->getFocusEvent()->subscribe([this,button](brls::View*) {
            if(!in_game) menuAudio().play(Cue::Move);
            button->setBackgroundColor(nvgRGBA(255,255,255,22));
        });
        button->getFocusLostEvent()->subscribe([button](brls::View*) {
            button->setBackgroundColor(nvgRGBA(0,0,0,0));
        });
        button->registerClickAction([action = entry.action](brls::View*) {
            return brls::Application::popActivity(brls::TransitionAnimation::NONE, action);
        });
        return button;
    }
    void addProfileCard() {
        auto* summary = new WallpaperPreview(banner);
        summary->setHeight(216);
        summary->setPadding(22, 12, 14, 12);
        summary->setMarginBottom(14);
        summary->setCornerRadius(14);
        summary->setBackgroundColor(uiPalette().card);
        summary->setAlignItems(brls::AlignItems::CENTER);
        auto* picture=makeGamerpic(110);
        summary->addView(picture);
        auto* name = makeMutedLabel(account, 24);
        name->setHeight(40);
        name->setTextColor(uiPalette().text);
        name->setHorizontalAlign(brls::HorizontalAlign::CENTER);
        name->setSingleLine(true);
        summary->addView(name);
        auto* scoreRow = new brls::Box(brls::Axis::ROW);
        scoreRow->setHeight(30);
        scoreRow->setAlignItems(brls::AlignItems::CENTER);
        scoreRow->setJustifyContent(brls::JustifyContent::CENTER);
        auto* gBadge = makeMutedLabel("G", 12);
        gBadge->setWidth(20); gBadge->setHeight(20); gBadge->setCornerRadius(10);
        gBadge->setBackgroundColor(nvgRGBA(255, 255, 255, 42));
        gBadge->setTextColor(nvgRGB(255, 255, 255));
        gBadge->setHorizontalAlign(brls::HorizontalAlign::CENTER);
        gBadge->setVerticalAlign(brls::VerticalAlign::CENTER);
        scoreRow->addView(gBadge);
        auto* score = makeMutedLabel(gamerscore.empty() ? brls::getStr("lunarnx/dashboard/profile") :
            gamerscore, 18);
        score->setTextColor(nvgRGB(255, 255, 255));
        score->setHeight(30);
        score->setMarginLeft(8);
        score->setHorizontalAlign(brls::HorizontalAlign::LEFT);
        scoreRow->addView(score);
        summary->addView(scoreRow);
        body_->addView(summary);
        {
            request_=std::make_shared<std::atomic<bool>>(true);auto request=request_;auto alive=alive_;
            auto cached = controller ? controller->cachedDashboardAccount(api::AccountPage::Profile) : api::DashboardAccount{};
            if (cached.available) {
                if(!cached.gamertag.empty()) name->setText(cached.gamertag);
                if(!cached.gamerscore.empty()) score->setText(cached.gamerscore);
                auto url=api::dashboardImageUrl(cached.picture);
                if(!url.empty()) PosterLoader::instance().load(picture,url,PosterLoader::instance().currentBatch());
            }
            lunar::platform::startNetworkWorker("stream-profile",[alive,request,ctrl=controller,picture,name,score]{
                auto cancel=[alive,request]{return !alive->load()||!request->load()||lunar::platform::networkWorkersShuttingDown();};
                auto data=ctrl->fetchDashboardAccount(api::AccountPage::Profile,cancel);
                if(cancel())return;
                brls::sync([alive,request,picture,name,score,data=std::move(data)]{
                    if(!alive->load()||!request->load()||!data.available)return;
                    if(!data.gamertag.empty())name->setText(data.gamertag);
                    if(!data.gamerscore.empty())score->setText(data.gamerscore);
                    auto url=api::dashboardImageUrl(data.picture);if(!url.empty())PosterLoader::instance().load(picture,url,PosterLoader::instance().currentBatch());
                });
            });
        }
    }
    int selected_ = -1;
    void select(int index) {
        if (!body_ || selected_ == index) return;
        if(selected_>=0 && !in_game) menuAudio().play(Cue::Move);
        if (request_) request_->store(false);
        selected_ = index;
        body_->clearViews();
        for (int i = 0; i < 6; ++i) {
            setSidebarButtonActive(tabs_[i], i == index);
            tabs_[i]->setBackgroundColor(nvgRGBA(0,0,0,0));
            tabs_[i]->setBorderColor(nvgRGBA(0,0,0,0));
        }
        const char* names[] = {"lunarnx/dashboard/home", "lunarnx/dashboard/friends",
            "lunarnx/dashboard/messages", "lunarnx/dashboard/achievements", "lunarnx/dashboard/system", "lunarnx/dashboard/notifications"};
        heading_->setText(brls::getStr(names[index]));
        footer_->setHints((index >= 1 && index <= 3) || index == 5 ? 2 : 1,
            brls::getStr((index >= 1 && index <= 3) || index == 5 ?
            "lunarnx/dashboard/guide_controls" : "lunarnx/dashboard/guide_controls_basic"));
        if(index==0 && collections) footer_->setHints(0, brls::getStr("lunarnx/dashboard/guide_jump"));
        if ((index >= 1 && index <= 3) || index == 5) {
            auto* scroll = new brls::ScrollingFrame();
            scroll->setGrow(1);
            scroll->setHeight(0);
            auto* list = new brls::Box(brls::Axis::COLUMN);
            list->setPadding(0, 18, 4, 2);
            scroll->setContentView(list);
            body_->addView(scroll);
            auto* state = makeMutedLabel(brls::getStr("lunarnx/dashboard/loading"), 18);
            state->setTextColor(nvgRGB(175, 185, 198));
            list->addView(state);
            request_ = std::make_shared<std::atomic<bool>>(true);
            auto request = request_;
            auto alive = alive_;
            bool started = lunar::platform::startNetworkWorker("guide-account",
                [alive, request, index, ctrl = controller, list, state, tab = tabs_[index],open=open_game] {
                    auto page = index == 1 ? api::AccountPage::Friends :
                        (index == 2 || index == 5) ? api::AccountPage::Inbox : api::AccountPage::Achievements;
                    auto render = [alive, request, list, state, index, ctrl, tab, open](api::DashboardAccount result, bool live) {
                        if (index == 5) result.rows.erase(std::remove_if(result.rows.begin(),result.rows.end(),[](const auto& row){return !row.unread;}),result.rows.end());
                        brls::sync([alive, request, list, state, index, ctrl, tab, open, live, result = std::move(result)] {
                        if (!alive->load() || !request->load()) return;
                        if (!result.available || result.rows.empty()) {
                            if (!live) return;
                            state->setVisibility(brls::Visibility::VISIBLE);
                            state->setText(result.available ? brls::getStr("lunarnx/dashboard/empty") : brls::getStr("lunarnx/dashboard/unavailable") +
                                (result.http_status > 0 ? " (" + std::to_string(result.http_status) + ")" : ""));
                            state->setTextColor(nvgRGB(175, 185, 198));
                            return;
                        }
                        while (list->getChildren().size() > 1) list->removeView(list->getChildren().back());

                        if(index==1 || index==2 || index==5) {
                            const auto active=std::count_if(result.rows.begin(),result.rows.end(),
                                [index](const auto& row){return index==1?row.online:row.unread;});
                            state->setText(std::to_string(active)+"  "+brls::getStr(index==1?
                                "lunarnx/dashboard/online":"lunarnx/dashboard/unread"));
                            state->setTextColor(uiPalette().text);
                            state->setHeight(34);
                        } else state->setVisibility(brls::Visibility::GONE);
                        size_t count = 0;
                        for (const auto& value : result.rows) {
                            auto display = value;
                            if ((index == 2 || index == 5) && value.unread) display.name = "● " + display.name;
                            if ((index == 2 || index == 5) && display.detail.empty()) display.detail = brls::getStr("lunarnx/dashboard/message_attachment");
                            auto* row = makeAccountRow(display, index != 3, count++ < 48);
                            if(value.unread && (index==2 || index==5)) {
                                row->setBackgroundColor(uiPalette().card_muted);
                                auto* marker=new brls::Box();
                                marker->setWidth(4); marker->setHeight(62);
                                marker->setBackgroundColor(uiPalette().accent);
                                marker->detach(); marker->setDetachedPosition(0,2);
                                row->addView(marker);
                            }
                            if ((index == 1 || index == 2 || index == 5) && api::dashboardXuid(value.xuid))
                                row->registerClickAction([ctrl, value,index](brls::View*) {
                                    if(index==1) {
                                        std::vector<DashboardEntry> actions{{brls::getStr("lunarnx/dashboard/messages"),UiIcon::Message,[ctrl,value]{brls::Application::pushActivity(new ConversationActivity(ctrl,value.xuid,value.name,value.image));}}};
                                        auto detail=value.detail+(value.score.empty()?"":"  ·  "+value.score+" G");
                                        brls::Application::pushActivity(new DashboardMenu(value.name,detail,std::move(actions),value.image));
                                    } else brls::Application::pushActivity(new ConversationActivity(ctrl, value.xuid, value.name, value.image));
                                    return true;
                                });
                            if(index==3) row->registerClickAction([value,ctrl,open](brls::View*){
                                std::vector<DashboardEntry> buttons;
                                if(open) {
                                    const auto catalog=ctrl->getCloudTitles();
                                    if(auto* match=achievementGame(catalog,value.game_title_id,value.game_name)) {
                                        buttons.push_back({brls::getStr("lunarnx/dashboard/details"),UiIcon::Controller,
                                            [open,game=*match] {
                                                brls::Application::popActivity(brls::TransitionAnimation::NONE,
                                                    [open,game]{open(game);});
                                            }});
                                    }
                                }
                                buttons.push_back({brls::getStr("lunarnx/common/back"),UiIcon::Home,[]{}});
                                const auto detail=value.detail+(value.description.empty()?"":"\n"+value.description);
                                brls::Application::pushActivity(new DashboardMenu(value.name,detail,std::move(buttons),value.image));
                                return true;
                            });
                            row->setBackgroundColor(uiPalette().card);
                            row->setCornerRadius(10);
                            row->setCustomNavigationRoute(brls::FocusDirection::LEFT, tab);
                            list->addView(row);
                        }
                    });
                    };
                    render(ctrl->cachedDashboardAccount(page), false);
                    if (!alive->load() || !request->load()) return;
                    render(ctrl->fetchDashboardAccount(page, [alive, request] { return !alive->load() || !request->load() || lunar::platform::networkWorkersShuttingDown(); }), true);
                });
            if (!started) state->setText(brls::getStr("lunarnx/dashboard/unavailable"));
            return;
        }
        if (index == 4) {
            addProfileCard();
            for (const auto& entry : system) body_->addView(actionButton(entry));
            return;
        }
        std::vector<std::vector<brls::View*>> routes;
        for(size_t i=0;i<home.size() && i<2;++i) {
            auto* action=actionButton(home[i]);
            action->setHeight(56);
            body_->addView(action);
            routes.push_back({action});
        }
        addDivider(body_);
        if (!recent.empty()) {
            auto* label=makeMutedLabel(brls::getStr("lunarnx/main/filter_recent"),16);
            label->setHeight(38);
            label->setVerticalAlign(brls::VerticalAlign::CENTER);
            body_->addView(label);
            for (const auto& entry : recent) {
                const bool featured=&entry==&recent.front();
                const float side=featured ? 68.f : 56.f;
                auto* row=new GuideRecentRow();
                row->setHeight(side+12);
                row->setMarginBottom(6);
                row->setPadding(6,10,6,6);
                row->setAlignItems(brls::AlignItems::CENTER);
                row->setBackgroundColor(featured ? nvgLerpRGBA(uiPalette().card,uiPalette().accent,.12f)
                                                 : nvgRGBA(255,255,255,10));
                row->setCornerRadius(8);
                row->setFocusable(true);
                row->setHideHighlight(true);
                row->setHideHighlightBackground(true);
                row->setCustomNavigationRoute(brls::FocusDirection::LEFT,tabs_[0]);
                row->getFocusEvent()->subscribe([this,row](brls::View*) {
                    if(!in_game) menuAudio().play(Cue::Move);
                    row->setBackgroundColor(nvgRGBA(255,255,255,28));
                });
                row->getFocusLostEvent()->subscribe([row,featured](brls::View*) {
                    row->setBackgroundColor(featured ? nvgLerpRGBA(uiPalette().card,uiPalette().accent,.12f)
                                                     : nvgRGBA(255,255,255,10));
                });
                auto* art=new brls::Image();
                art->setWidth(side);
                art->setHeight(side);
                art->setMarginRight(14);
                art->setCornerRadius(7);
                art->setScalingType(brls::ImageScalingType::FILL);
                art->setImageFromRes("img/platform/xbox.png");
                PosterLoader::instance().preview(art, entry.cover);
                if (!entry.cover.empty()) PosterLoader::instance().load(art,entry.cover,PosterLoader::instance().currentBatch());
                row->addView(art);
                auto* copy=new brls::Box(brls::Axis::COLUMN);
                copy->setWidth(0);
                copy->setGrow(1);
                auto* title=makeMutedLabel(entry.label,featured ? 20 : 18);
                title->setTextColor(uiPalette().text);
                title->setHeight(featured ? 52 : 32);
                title->setIsWrapping(featured);
                title->setSingleLine(!featured);
                title->setVerticalAlign(brls::VerticalAlign::CENTER);
                copy->addView(title);
                if (featured) {
                    auto* play=new GuidePromptLine();
                    play->setHeight(24);
                    copy->addView(play);
                }
                row->addView(copy);
                if(entry.play) row->registerAction(brls::getStr("lunarnx/dashboard/play"),brls::ControllerButton::BUTTON_X,
                    [play=entry.play](brls::View*) {
                        return brls::Application::popActivity(brls::TransitionAnimation::NONE,play);
                    });
                row->registerClickAction([action=entry.action](brls::View*) {
                    return brls::Application::popActivity(brls::TransitionAnimation::NONE,action);
                });
                body_->addView(row);
                routes.push_back({row});
            }
        }
        if (home.size()>2) {
            auto* space=new brls::Box(brls::Axis::COLUMN);
            space->setGrow(1);
            body_->addView(space);
            auto* shortcuts=new brls::Box(brls::Axis::ROW);
            shortcuts->setHeight(62);
            routes.emplace_back();
            for(size_t i=2;i<home.size();++i) {
                auto* icon=makeSidebarButton("",false,home[i].icon);
                icon->setWidth(62); icon->setHeight(58);
                if(i>2) icon->setMarginLeft(10);
                icon->setBackgroundColor(nvgRGBA(8,8,8,168));
                icon->setCornerRadius(8);
                icon->getFocusEvent()->subscribe([this,label=home[i].label](brls::View*) {
                    if(!in_game) menuAudio().play(Cue::Move);
                    footer_->setText(label);
                });
                icon->getFocusLostEvent()->subscribe([this](brls::View*) {
                    if(selected_==0) footer_->setHints(0, brls::getStr("lunarnx/dashboard/guide_jump"));
                });
                if(i==2) icon->registerClickAction([this](brls::View*) {
                    brls::Application::giveFocus(tabs_[5]);
                    return true;
                });
                else icon->registerClickAction([action=home[i].action](brls::View*) {
                    return brls::Application::popActivity(brls::TransitionAnimation::NONE,action);
                });
                shortcuts->addView(icon);
                routes.back().push_back(icon);
            }
            body_->addView(shortcuts);
        }
        wireVerticalGridNavigation(routes);
        if(!routes.empty()) routes.front().front()->setCustomNavigationRoute(brls::FocusDirection::UP,tabs_[0]);
    }
    std::shared_ptr<std::atomic<bool>> request_;
};
}

brls::Activity* makeInGameAccountGuide(std::shared_ptr<app::StreamController> controller) {
    auto* guide = new Guide();
    guide->controller = controller;
    guide->account = controller->getGamertag();
    guide->in_game = true;
    guide->home = {{brls::getStr("lunarnx/stream/menu_resume"),UiIcon::Resume,[]{}}};
    guide->system = {{brls::getStr("lunarnx/stream/menu_resume"),UiIcon::Resume,[]{}}};
    return guide;
}

void MainActivity::applyWallpaper(PosterLoader::BatchId batch) {
    std::string tile;
    if (wallpaperUrl() == kLocalWallpaper) { static_cast<GameArt*>(wallpaper_)->loadLocal(); return; }
    if (isBuiltinWallpaper(wallpaperUrl())) {
        static_cast<GameArt*>(wallpaper_)->load("", "", batch);
        return;
    }
    if (!wallpaperUrl().empty()) {
        for (const auto& game : ctrl_->getCloudTitles()) {
            if (artworkSource(game.product_id, game.hero_url, game.image_url) == wallpaperUrl()) {
                tile = game.image_url;
                break;
            }
        }
    }
    static_cast<GameArt*>(wallpaper_)->load(tile, wallpaperUrl(), batch);
}

namespace {
bool writeDashboardText(const std::string& path, const std::string& text) {
    const auto temp = path + ".tmp", backup = path + ".bak";
    std::ofstream output(temp, std::ios::trunc);
    output << text; output.close();
    if (!output) { std::remove(temp.c_str()); return false; }
    // Recover a backup from an interrupted save before replacing it.
    if (!std::ifstream(path) && std::ifstream(backup)) std::rename(backup.c_str(), path.c_str());
    const bool has_primary = static_cast<bool>(std::ifstream(path));
    if (has_primary) {
        std::remove(backup.c_str());
        if (std::rename(path.c_str(), backup.c_str()) != 0) {
            std::remove(temp.c_str()); return false;
        }
    }
    if (std::rename(temp.c_str(), path.c_str()) != 0) {
        if (has_primary) std::rename(backup.c_str(), path.c_str());
        std::remove(temp.c_str()); return false;
    }
    std::remove(backup.c_str());
    return true;
}
bool saveDashboardCollection(const std::string& path, const std::set<std::string>& keys) {
    std::string text;
    for (const auto& key : keys) text += key + "\n";
    return writeDashboardText(path, text);
}
void saveLibraryPreferences(bool large, CloudLibrarySort sort) {
    if (!writeDashboardText(lunar::app::dataPath("library_prefs.txt").c_str(),
        std::to_string(large ? 1 : 0) + " " + std::to_string(static_cast<int>(sort)) + "\n"))
        brls::Application::notify(brls::getStr("lunarnx/dashboard/save_failed"));
}
} // namespace

namespace {
std::string groupLabel(const DashboardPreferences::Group& group,size_t index) {
    return group.name.empty() ? brls::getStr("lunarnx/dashboard/group_number",std::to_string(index+1)) : group.name;
}
class GroupShelfActivity final : public brls::Activity {
public:
    GroupShelfActivity(std::string name,std::vector<api::CloudTitle> titles,
        std::function<void(api::CloudTitle,bool)> action) : name_(std::move(name)),titles_(std::move(titles)),action_(std::move(action)) {}
    brls::View* createContentView() override {
        auto* page = new brls::Box(brls::Axis::COLUMN); page->setPadding(24,64,24,64);
        auto batch=PosterLoader::instance().currentBatch();
        std::vector<std::vector<brls::View*>> routes;
        for(size_t i=0;i<titles_.size();i+=4){
            auto* row=new brls::Box(brls::Axis::ROW); row->setMarginBottom(16); routes.emplace_back();
            for(size_t j=i;j<std::min(i+4,titles_.size());++j){
                auto* card=new CloudGameCard(titles_[j],false,batch,[action=action_](const api::CloudTitle& game){
                    brls::Application::popActivity(brls::TransitionAnimation::NONE,[action,game]{action(game,false);});
                },208,false);
                card->registerAction(brls::getStr("lunarnx/dashboard/details"),brls::ControllerButton::BUTTON_START,[action=action_,game=titles_[j]](brls::View*){
                    return brls::Application::popActivity(brls::TransitionAnimation::NONE,[action,game]{action(game,true);});
                });
                row->addView(card);routes.back().push_back(card);
            }page->addView(row);
        }
        if(titles_.empty()) page->addView(makeMutedLabel(brls::getStr("lunarnx/dashboard/group_empty"),20));
        auto* back=makeSidebarButton(brls::getStr("lunarnx/common/back"),false,UiIcon::Home);
        styleXboxPill(back); back->setHeight(42);
        back->registerClickAction([](brls::View*){return brls::Application::popActivity();}); page->addView(back);routes.push_back({back});
        wireVerticalGridNavigation(routes);
        page->registerAction(brls::getStr("lunarnx/common/back"),brls::ControllerButton::BUTTON_B,[](brls::View*){return brls::Application::popActivity();});
        return makeAppFrame(name_,page);
    }
private:
    std::string name_; std::vector<api::CloudTitle> titles_; std::function<void(api::CloudTitle,bool)> action_;
};
}

bool MainActivity::persistDashboard(const DashboardPreferences& next) {
    const auto encoded=encodeDashboardPreferences(next,ctrl_->getGamertag());
    if(encoded.empty() || !writeDashboardText(dashboardPreferencesPath(ctrl_->getGamertag()),encoded)) {
        brls::Application::notify(brls::getStr("lunarnx/dashboard/save_failed"));return false;
    }
    dashboard_prefs_=next;
    setDashboardVisualPreferences(next.motion,next.dim);
    return true;
}
void MainActivity::gameNotice(const api::CloudTitle& game,const char* key) {
    if(game_notice_ && dashboard_active_)
        static_cast<GameNotice*>(game_notice_)->showGame(game.name,key);
    else brls::Application::notify(brls::getStr(key));
}

void MainActivity::togglePin(const api::CloudTitle& title) {
    auto next=dashboard_prefs_;
    if(!toggleDashboardKey(next.pins,cloudFavoriteKey(title),next.max_pins)) {
        brls::Application::notify(brls::getStr("lunarnx/dashboard/pin_full"));return;
    }
    if(persistDashboard(next)) {
        const bool pinned=std::find(next.pins.begin(),next.pins.end(),cloudFavoriteKey(title))!=next.pins.end();
        gameNotice(title,pinned?"lunarnx/dashboard/pinned_notice":"lunarnx/dashboard/unpinned_notice");
        if(home_->getVisibility()==brls::Visibility::VISIBLE) refreshShelf();
    }
}
void MainActivity::promotePin(const api::CloudTitle& title) {
    auto next=dashboard_prefs_;
    if(promoteDashboardPin(next,cloudFavoriteKey(title)) && persistDashboard(next)) {
        if(home_->getVisibility()==brls::Visibility::VISIBLE) refreshShelf();
        brls::Application::notify(brls::getStr("lunarnx/dashboard/saved"));
    }
}
void MainActivity::editGameGroups(const api::CloudTitle& title) {
    std::vector<DashboardEntry> entries;
    const auto key=cloudFavoriteKey(title);
    for(size_t i=0;i<dashboard_prefs_.groups.size();++i) {
        const auto& group=dashboard_prefs_.groups[i];
        const bool member=std::find(group.titles.begin(),group.titles.end(),key)!=group.titles.end();
        entries.push_back({brls::getStr(member?"lunarnx/dashboard/group_remove":"lunarnx/dashboard/group_add",groupLabel(group,i)),UiIcon::Library,[this,i,key]{
            auto next=dashboard_prefs_;
            if(!toggleDashboardKey(next.groups[i].titles,key,next.max_group)) brls::Application::notify(brls::getStr("lunarnx/dashboard/group_full"));
            else if(persistDashboard(next)) brls::Application::notify(brls::getStr("lunarnx/dashboard/saved"));
        }});
    }
    brls::Application::pushActivity(new DashboardMenu(brls::getStr("lunarnx/dashboard/edit_groups"),title.name,std::move(entries)));
}
void MainActivity::openGroups() {
    std::vector<DashboardEntry> entries;
    for(size_t i=0;i<dashboard_prefs_.groups.size();++i) {
        const auto name=groupLabel(dashboard_prefs_.groups[i],i);
        entries.push_back({name+" ("+std::to_string(dashboard_prefs_.groups[i].titles.size())+")",UiIcon::Library,[this,i]{openGroup(i);}});
        entries.push_back({brls::getStr("lunarnx/dashboard/rename_group",name),UiIcon::Settings,[this,i,name]{
            auto alive=alive_;
            brls::Application::getImeManager()->openForText([this,alive,i](const std::string& value){
                if(!alive->load()||!validGroupName(value))return;
                auto next=dashboard_prefs_;next.groups[i].name=value;
                if(persistDashboard(next)) openGroups();
            },brls::getStr("lunarnx/dashboard/groups"),"",48,name,0);
        }});
    }
    brls::Application::pushActivity(new DashboardMenu(brls::getStr("lunarnx/dashboard/groups"),"",std::move(entries)));
}
void MainActivity::openGroup(size_t index) {
    if(index>=dashboard_prefs_.groups.size())return;
    const auto& group=dashboard_prefs_.groups[index];const auto all=ctrl_->getCloudTitles();std::vector<api::CloudTitle> titles;
    for(const auto& key:group.titles){auto it=std::find_if(all.begin(),all.end(),[&](const auto& item){return cloudFavoriteKey(item)==key;}); if(it!=all.end())titles.push_back(*it);}
    brls::Application::pushActivity(new GroupShelfActivity(groupLabel(group,index),std::move(titles),[this](api::CloudTitle game,bool){
        openGameDetails(game);
    }));
}
void MainActivity::openHomePreferences() {
    std::vector<DashboardEntry> entries;
    entries.push_back({brls::getStr(dashboard_prefs_.motion?"lunarnx/dashboard/motion_on":"lunarnx/dashboard/motion_off"),UiIcon::Settings,[this]{auto next=dashboard_prefs_;next.motion=!next.motion;persistDashboard(next);openHomePreferences();}});
    entries.push_back({brls::getStr("lunarnx/dashboard/dim",std::to_string(dashboard_prefs_.dim)),UiIcon::Settings,[this]{auto next=dashboard_prefs_;next.dim=(next.dim+20)%80;persistDashboard(next);openHomePreferences();}});
    entries.push_back({brls::getStr("lunarnx/dashboard/local_wallpaper"),UiIcon::Home,[this]{
        if(readDashboardWallpaper().empty()||!saveAppearance(accentIndex(),kLocalWallpaper)) {brls::Application::notify(brls::getStr("lunarnx/dashboard/local_wallpaper_help"));return;}
        showHome();
    }});
    entries.push_back({brls::getStr("lunarnx/dashboard/prism"),UiIcon::Home,[this]{if(saveAppearance(accentIndex(),kPrismWallpaper))showHome();}});
    entries.push_back({brls::getStr("lunarnx/dashboard/tide"),UiIcon::Home,[this]{if(saveAppearance(accentIndex(),kTideWallpaper))showHome();}});
    entries.push_back({brls::getStr(dashboard_prefs_.pins_only?"lunarnx/dashboard/home_pins_only":"lunarnx/dashboard/home_mixed"),UiIcon::Home,[this]{
        auto next=dashboard_prefs_;next.pins_only=!next.pins_only;
        if(persistDashboard(next)) refreshShelf();
        openHomePreferences();
    }});
    entries.push_back({brls::getStr("lunarnx/dashboard/clear_pins"),UiIcon::Home,[this]{auto next=dashboard_prefs_;next.pins.clear();if(persistDashboard(next))showHome();}});
    entries.push_back({brls::getStr("lunarnx/dashboard/clear_history"),UiIcon::Recent,[this]{auto next=dashboard_prefs_;next.recent.clear();if(persistDashboard(next)){session_recents_.clear();showHome();}}});
    brls::Application::pushActivity(new DashboardMenu(brls::getStr("lunarnx/dashboard/home_preferences"),"",std::move(entries)));
}

void MainActivity::showUpdateScreen() {
    if (update_state_ && !update_state_->changed)
        brls::Application::pushActivity(new ReleaseUpdateActivity(update_state_));
}

void MainActivity::checkForUpdate(bool automatic) {
    if (update_installed_ || update_check_running_) {
        if (!automatic) showUpdateScreen();
        return;
    }
    update_check_running_=true;
    update_state_ = std::make_shared<ReleaseUpdateState>();
    if (!automatic) showUpdateScreen();
    auto alive=alive_;
    auto state=update_state_;
    const auto target=app::preferredUpdatePath(app::runningNroPath());
    if (!lunar::platform::startNetworkWorker("release-check",[this,alive,automatic,target,state] {
        auto report = [this,alive,automatic,state](UpdatePhase phase, std::string tag, size_t bytes=0, size_t total=0) {
            brls::sync([this,alive,automatic,state,phase,tag=std::move(tag),bytes,total] {
                if (!alive->load()) return;
                state->phase=phase; state->tag=tag;
                if (phase == UpdatePhase::Downloading) { state->bytes=bytes; state->total=total; }
                if (state->changed) state->changed();
                else if (automatic && phase == UpdatePhase::Downloading && bytes == 0) {
                    // Never interrupt playback or another activity with an automatic update screen.
                    if (dashboard_active_ && !connecting_->load()) showUpdateScreen();
                    else brls::Application::notify(brls::getStr("lunarnx/dashboard/downloading"));
                }
            });
        };
        auto cancel=[alive]{return !alive->load() || lunar::platform::networkWorkersShuttingDown();};
        api::HttpClient client;
        auto get=[&](const std::string& url,const char* label,size_t limit) {
            auto reply=client.getSensitive(url,label,{{"User-Agent","Xphere"}},cancel,limit);
            lunar::persistentEventLog("updater","%s http=%d network_error=%d bytes=%zu",
                label,reply.status_code,reply.network_error,reply.body.size());
            if (reply.network_error || reply.status_code!=200) return std::string{};
            return std::move(reply.body);
        };
        std::string tag;
        size_t expected_bytes = 0;
        bool valid=false, newer=false, installed=false, deferred=false;
        const char* failure="lunarnx/dashboard/update_download_failed";
        try {
            auto json=get("https://api.github.com/repos/gavin02031/Xphere/releases/latest","release metadata",256*1024);
            auto* root=cJSON_Parse(json.c_str());
            auto* value=cJSON_GetObjectItemCaseSensitive(root,"tag_name");
            if (cJSON_IsString(value) && value->valuestring &&
                cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(root,"prerelease")) &&
                cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(root,"draft"))) tag=value->valuestring;
            const cJSON* asset;
            cJSON_ArrayForEach(asset,cJSON_GetObjectItemCaseSensitive(root,"assets")) {
                const auto* name=cJSON_GetObjectItemCaseSensitive(asset,"name");
                const auto* size=cJSON_GetObjectItemCaseSensitive(asset,"size");
                if (cJSON_IsString(name) && std::string(name->valuestring)=="LunarNX.nro" &&
                    cJSON_IsNumber(size) && size->valuedouble>0 && size->valuedouble<=kMaxReleaseBytes)
                    expected_bytes=static_cast<size_t>(size->valuedouble);
            }
            cJSON_Delete(root);
            valid=stableReleaseTag(tag);
            if (!valid) tag.clear();
            newer=valid && dashboardVersionNewer(tag,LUNARNX_VERSION);
            if (newer && !cancel()) {
                report(UpdatePhase::Downloading,tag,0,expected_bytes);
                const auto base="https://github.com/gavin02031/Xphere/releases/download/"+tag+"/";
                // All updater workers share this guard, even if the dashboard is rebuilt.
                std::lock_guard<std::mutex> update_guard(releaseInstallMutex());
                auto& pending=pendingRelease();
                if (!pending.path.empty()) {
                    deferred=true;
                } else if (!std::ifstream(target,std::ios::binary)) {
                    failure="lunarnx/dashboard/update_path_failed";
                    lunar::persistentEventLog("updater","running NRO not readable errno=%d",errno);
                } else if (!cancel()) {
                    auto sums=get(base+"SHA256SUMS","release checksums",4096);
                    auto expected=releaseExpectedDigest(sums);
                    if (expected.empty()) {
                        failure=sums.empty() ? "lunarnx/dashboard/update_download_failed" : "lunarnx/dashboard/update_verify_failed";
                    } else if (!cancel()) {
                        const auto stage=target+".new";
                        std::unique_ptr<FILE,decltype(&std::fclose)> file(std::fopen(stage.c_str(),"wb"),&std::fclose);
                        if (!file) {
                            failure="lunarnx/dashboard/update_storage_failed";
                            lunar::persistentEventLog("updater","open staging file failed errno=%d",errno);
                        } else {
                            auto last=std::chrono::steady_clock::time_point{};
                            auto reply=client.getToFile(base+"LunarNX.nro","release binary",file.get(),kMaxReleaseBytes,cancel,
                                [&](size_t bytes) {
                                    const auto now=std::chrono::steady_clock::now();
                                    if (now-last>=std::chrono::milliseconds(150) || (expected_bytes && bytes==expected_bytes)) {
                                        last=now; report(UpdatePhase::Downloading,tag,bytes,expected_bytes);
                                    }
                                });
                            const bool write_ok=std::ferror(file.get())==0;
                            const bool close_ok=std::fclose(file.release())==0;
                            lunar::persistentEventLog("updater","binary http=%d network_error=%d write_ok=%d close_ok=%d",
                                reply.status_code,reply.network_error,write_ok,close_ok);
                            if (!write_ok || !close_ok) failure="lunarnx/dashboard/update_storage_failed";
                            else if (reply.network_error || reply.status_code!=200 || cancel())
                                failure="lunarnx/dashboard/update_download_failed";
                            else {
                                report(UpdatePhase::Verifying,tag);
                                if (!verifyStagedRelease(stage,expected)) failure="lunarnx/dashboard/update_verify_failed";
                                else if (!cancel()) {
                                    report(UpdatePhase::Applying,tag);
                                    const auto result=replaceStagedRelease(target);
                                    lunar::persistentEventLog("updater","replace result=%d errno=%d",static_cast<int>(result),errno);
                                    if (result==ReleaseReplace::Installed) installed=true;
                                    else if (result==ReleaseReplace::RetryOnExit) {
                                        pending={target,expected};
                                        deferred=true;
                                    } else failure="lunarnx/dashboard/update_storage_failed";
                                    // On rollback failure retain both recoverable files.
                                    if (result==ReleaseReplace::RollbackFailed)
                                        failure="lunarnx/dashboard/update_recovery_failed";
                                }
                            }
                            if (!installed && !deferred &&
                                std::string(failure)!="lunarnx/dashboard/update_recovery_failed")
                                std::remove(stage.c_str());
                        }
                    }
                }
            }
        } catch (...) {
            lunar::persistentEventLog("updater","unexpected update exception");
            failure="lunarnx/dashboard/update_storage_failed";
        }
        lunar::persistentEventLog("updater","check complete valid=%d newer=%d installed=%d deferred=%d status=%s",
            valid,newer,installed,deferred,failure);
        brls::sync([this,alive,automatic,state,tag,valid,newer,installed,deferred,failure] {
            if (!alive->load()) return;
            update_check_running_=false;
            update_installed_=installed || deferred;
            state->tag=tag;
            state->phase=installed ? UpdatePhase::Ready : deferred ? UpdatePhase::Deferred :
                valid && !newer ? UpdatePhase::Current : UpdatePhase::Failed;
            state->detail=installed ? "lunarnx/dashboard/update_restart_help" : deferred ? "lunarnx/dashboard/update_deferred_help" :
                valid && !newer ? "lunarnx/dashboard/update_current_help" : failure;
            if (state->changed) { state->changed(); return; }
            if (installed) brls::Application::notify(brls::getStr("lunarnx/dashboard/restart"));
            else if (deferred) brls::Application::notify(brls::getStr("lunarnx/dashboard/update_on_exit"));
            else if (newer) brls::Application::notify(brls::getStr(failure));
            else if (!automatic) brls::Application::notify(valid ?
                brls::getStr("lunarnx/dashboard/update_current",tag) : brls::getStr("lunarnx/dashboard/unavailable"));
        });
    })) {
        update_check_running_=false;
        state->phase=UpdatePhase::Failed;
        state->detail="lunarnx/dashboard/unavailable";
        if (state->changed) state->changed();
        else if (!automatic) brls::Application::notify(brls::getStr("lunarnx/dashboard/unavailable"));
    }
}

void MainActivity::toggleFavorite(const api::CloudTitle& title) {
    const auto key = cloudFavoriteKey(title);
    if (key.empty()) return;
    auto next = favorites_;
    if (!next.erase(key)) next.insert(key);
    if (next.size() > 4096 || !saveDashboardCollection(lunar::app::dataPath("favorites.txt").c_str(), next)) {
        brls::Application::notify(brls::getStr("lunarnx/dashboard/save_failed"));
        return;
    }
    favorites_ = std::move(next);
    if(home_->getVisibility()==brls::Visibility::VISIBLE) refreshShelf();
    gameNotice(title,favorites_.count(key)
        ? "lunarnx/dashboard/favorite_added" : "lunarnx/dashboard/favorite_removed");
    if (cloud_filter_ == CloudLibraryFilter::Favorites && library_->getVisibility() == brls::Visibility::VISIBLE)
        rebuildCloudList();
}

void MainActivity::togglePlayLater(const api::CloudTitle& title) {
    const auto key = cloudFavoriteKey(title);
    if (key.empty()) return;
    auto next = play_later_;
    if (!next.erase(key)) {
        if (next.size() >= 4096) return;
        next.insert(key);
    }
    if (!saveDashboardCollection(lunar::app::dataPath("play_later.txt").c_str(), next)) {
        brls::Application::notify(brls::getStr("lunarnx/dashboard/save_failed"));
        return;
    }
    play_later_ = std::move(next);
    if(home_->getVisibility()==brls::Visibility::VISIBLE) refreshShelf();
    gameNotice(title,play_later_.count(key) ?
        "lunarnx/dashboard/play_later_added" : "lunarnx/dashboard/play_later_removed");
    if (cloud_filter_ == CloudLibraryFilter::PlayLater && library_->getVisibility() == brls::Visibility::VISIBLE)
        rebuildCloudList();
}

void MainActivity::openGameDetails(const api::CloudTitle& title) {
    menuAudio().play(Cue::Select);
    std::vector<DashboardEntry> actions;
    if (!title.title_id.empty() && api::canAttemptCloudLaunch(title.access))
        actions.push_back({brls::getStr("lunarnx/dashboard/play"), UiIcon::Resume, [this, title] { startCloudTitleStream(title); }});
    const auto key = cloudFavoriteKey(title);
    if (!key.empty()) {
        actions.push_back({brls::getStr(favorites_.count(key) ? "lunarnx/dashboard/favorite_remove" : "lunarnx/dashboard/favorite_add"),
            UiIcon::Library, [this, title] { toggleFavorite(title); }});
        const bool pinned=std::find(dashboard_prefs_.pins.begin(),dashboard_prefs_.pins.end(),key)!=dashboard_prefs_.pins.end();
        actions.push_back({brls::getStr(pinned?"lunarnx/dashboard/unpin":"lunarnx/dashboard/pin"),UiIcon::Home,[this,title]{togglePin(title);}});
        actions.push_back({brls::getStr("lunarnx/dashboard/edit_groups"),UiIcon::Library,[this,title]{editGameGroups(title);}});
        actions.push_back({brls::getStr(play_later_.count(key) ? "lunarnx/dashboard/play_later_remove" : "lunarnx/dashboard/play_later_add"),
            UiIcon::Recent, [this, title] { togglePlayLater(title); }});
    }
    if(!title.genre.empty() || !title.publisher.empty())
        actions.push_back({brls::getStr("lunarnx/dashboard/related"),UiIcon::Search,
            [this,title]{changeChannel(HomeChannel::Related,title);}});
    std::function<bool()> mark;
    if (!title.owned() && !ownership_user_.empty() && validDashboardKey(key) && !marked_owned_.count(key))
        mark=[this,key]{return setMarkedOwned(key,true);};
    brls::Application::pushActivity(new GameDetailsActivity(title, std::move(actions),ctrl_,std::move(mark)),brls::TransitionAnimation::NONE);
}

void MainActivity::openCatalog() {
    browse(CloudLibraryFilter::Catalog);
}

std::vector<api::CloudTitle> MainActivity::effectiveRecentTitles() const {
    auto recents = session_recents_;
    const auto all = ctrl_->getCloudTitles();
    for(auto& recent:recents) {
        const auto key=cloudFavoriteKey(recent);
        if(key.empty()) continue;
        auto current=std::find_if(all.begin(),all.end(),[&](const auto& item){return cloudFavoriteKey(item)==key;});
        if(current!=all.end()) {
            recent.ownership=current->ownership;
            recent.access=current->access;
        }
    }
    for (const auto& key : dashboard_prefs_.recent) {
        const auto it = std::find_if(all.begin(),all.end(),[&](const auto& item){return cloudFavoriteKey(item)==key;});
        if (it != all.end() && std::none_of(recents.begin(),recents.end(),[&](const auto& item){return cloudFavoriteKey(item)==key;})) recents.push_back(*it);
    }
    return mergeRecentTitles(recents, ctrl_->getRecentCloudTitles());
}

brls::Button* MainActivity::selectedCloudTab() const {
    switch (cloud_filter_) {
        case CloudLibraryFilter::Recent: return cloud_recent_tab_;
        case CloudLibraryFilter::New: return cloud_new_tab_;
        case CloudLibraryFilter::Favorites: return favorites_tab_;
        case CloudLibraryFilter::PlayLater: return play_later_tab_;
        case CloudLibraryFilter::Catalog: return catalog_tab_;
        default: return cloud_all_tab_;
    }
}

void MainActivity::bindWallpaper(brls::View* tile, const api::CloudTitle& title) {
    tile->registerAction(brls::getStr("lunarnx/dashboard/options"),
        brls::ControllerButton::BUTTON_START, [this, base = title](brls::View* view) {
            auto* card = dynamic_cast<CloudGameCard*>(view);
            const auto title = card ? card->title() : base;
            const auto url = artworkSource(title.product_id, title.hero_url, title.image_url);
            std::vector<DashboardEntry> entries{
                {brls::getStr("lunarnx/dashboard/details"), UiIcon::Info, [this, title] { openGameDetails(title); }},
                {brls::getStr("lunarnx/dashboard/wallpaper"), UiIcon::Home, [this, url] {
                    if (url.empty() || !saveAppearance(accentIndex(), url)) {
                        brls::Application::notify(brls::getStr("lunarnx/dashboard/save_failed"));
                        return;
                    }
                    showHome();
                    brls::Application::notify(brls::getStr("lunarnx/dashboard/saved"));
                }}
            };
            if (!title.title_id.empty() && api::canAttemptCloudLaunch(title.access)) entries.insert(entries.begin(), {brls::getStr("lunarnx/dashboard/play"), UiIcon::Resume, [this, title] { startCloudTitleStream(title); }});
            if (!cloudFavoriteKey(title).empty()) entries.push_back({
                brls::getStr(favorites_.count(cloudFavoriteKey(title))
                    ? "lunarnx/dashboard/favorite_remove" : "lunarnx/dashboard/favorite_add"),
                UiIcon::Library, [this, title] { toggleFavorite(title); }});
            if (!cloudFavoriteKey(title).empty()) entries.push_back({
                brls::getStr(play_later_.count(cloudFavoriteKey(title))
                    ? "lunarnx/dashboard/play_later_remove" : "lunarnx/dashboard/play_later_add"),
                UiIcon::Recent, [this, title] { togglePlayLater(title); }});
            if (!cloudFavoriteKey(title).empty()) {
                const auto key = cloudFavoriteKey(title);
                const bool pinned = std::find(dashboard_prefs_.pins.begin(),dashboard_prefs_.pins.end(),key)!=dashboard_prefs_.pins.end();
                entries.push_back({brls::getStr(pinned ? "lunarnx/dashboard/unpin" : "lunarnx/dashboard/pin"),UiIcon::Home,[this,title]{togglePin(title);}});
                if (pinned && !dashboard_prefs_.pins.empty() && dashboard_prefs_.pins.front()!=key)
                    entries.push_back({brls::getStr("lunarnx/dashboard/pin_first"),UiIcon::Home,[this,title]{promotePin(title);}});
                entries.push_back({brls::getStr("lunarnx/dashboard/edit_groups"),UiIcon::Library,[this,title]{editGameGroups(title);}});
            }
            menuAudio().play(Cue::Select);
            brls::Application::pushActivity(new GameOptions(title,std::move(entries)),brls::TransitionAnimation::NONE);
            return true;
        });
}

void MainActivity::openAppearance() {
    brls::Application::pushActivity(new AppearanceActivity([this](bool library) {
        if (library) browse(CloudLibraryFilter::Catalog);
        else showHome();
        updateCloudToolbar();
    }, [this] { openHomePreferences(); }), brls::TransitionAnimation::NONE);
}

void MainActivity::openGuide() {
    menuAudio().play(Cue::Guide);
    auto* guide = new Guide();
    guide->account = ctrl_->getGamertag();
    if (guide->account.empty()) guide->account = "Xbox";
    guide->controller = ctrl_;
    guide->gamerscore = profile_.gamerscore;
    guide->gamerpic = gamerpic_;
    guide->banner=profileDesign(dashboard_prefs_.banner);
    guide->cover_status=guide_visible_;
    *guide_visible_=true;
    guide->collections = [this] { chooseChannel(); };
    guide->open_game = [this](api::CloudTitle game){openGameDetails(game);};
    guide->home = {
        {brls::getStr("lunarnx/dashboard/home"), UiIcon::Home, [this] { showHome(); }},
        {brls::getStr("lunarnx/dashboard/my_games"), UiIcon::Library, [this] { browse(CloudLibraryFilter::All); }},
        {brls::getStr("lunarnx/dashboard/notifications"), UiIcon::Bell, {}},
        {brls::getStr("lunarnx/dashboard/groups"), UiIcon::Library, [this] { openGroups(); }},
        {brls::getStr("lunarnx/dashboard/catalog"), UiIcon::Store, [this] { openCatalog(); }},
        {brls::getStr("lunarnx/dashboard/search"), UiIcon::Search, [this] { browse(CloudLibraryFilter::Catalog, true); }},
        {brls::getStr("lunarnx/common/settings"), UiIcon::Settings, [this] { openDashboardSettings(); }}
    };
    for (const auto& game : effectiveRecentTitles()) {
        if (game.title_id.empty() || !api::canAttemptCloudLaunch(game.access)) continue;
        guide->recent.push_back({game.name, UiIcon::Resume, [this, game] { openGameDetails(game); }, game.image_url, [this,game]{quickPlay(game);}});
        if (guide->recent.size() == 3) break;
    }
    guide->system = {
        {brls::getStr("lunarnx/dashboard/collections"), UiIcon::Library, [this]{chooseChannel();}},
        {brls::getStr("lunarnx/dashboard/profile"), UiIcon::Account, [this] { openProfile(); }},
        {brls::getStr("lunarnx/common/settings"), UiIcon::Settings, [this] { openDashboardSettings(); }},
        {brls::getStr("lunarnx/dashboard/personalize"), UiIcon::Controller, [this] { openAppearance(); }},
        {brls::getStr("lunarnx/common/sign_out"), UiIcon::SignOut, [this] { confirmSignOut(); }}
    };
    brls::Application::pushActivity(guide);
}

void MainActivity::openProfile() {
    brls::Application::pushActivity(new ProfileActivity(ctrl_, profile_, gamerpic_, dashboard_prefs_,
        [this,alive=alive_](const DashboardPreferences& prefs){return alive->load() && persistDashboard(prefs);},
        [this,alive=alive_](api::CloudTitle game){ if (alive->load()) openGameDetails(game); }));
}

void MainActivity::browse(CloudLibraryFilter filter, bool search) {
    home_->setVisibility(brls::Visibility::GONE);
    library_->setVisibility(brls::Visibility::VISIBLE);
    brls::Application::giveFocus(cloud_all_tab_);
    PosterLoader::instance().beginBatch();
    covers_.clear();
    shelf_->clearViews();
    cloud_search_query_.clear();
    updateCloudSearchButtonLabel();
    selectCloudTab(filter);
    if (search) promptCloudSearch();
}

void MainActivity::quickPlay(const api::CloudTitle& title) {
    if (!quickLaunchable(title)) {
        brls::Application::notify(brls::getStr("lunarnx/dashboard/access_unavailable"));
        return;
    }
    if(fetching_cloud_->load()) {
        brls::Application::notify(brls::getStr("lunarnx/main/loading_cloud"));
        return;
    }
    startCloudTitleStream(title);
}

void MainActivity::chooseChannel() {
    std::vector<DashboardEntry> entries;
    for(auto channel:{HomeChannel::Home,HomeChannel::Owned,HomeChannel::Recent,HomeChannel::Favorites,
                      HomeChannel::Later,HomeChannel::New,HomeChannel::Shuffle}) {
        auto icon=channel==HomeChannel::Home?UiIcon::Home:channel==HomeChannel::Recent?UiIcon::Recent:
            channel==HomeChannel::Shuffle?UiIcon::Controller:channel==HomeChannel::New?UiIcon::Cloud:UiIcon::Library;
        entries.push_back({brls::getStr(channelKey(channel)),icon,[this,channel]{changeChannel(channel);}});
    }
    brls::Application::pushActivity(new DashboardMenu(brls::getStr("lunarnx/dashboard/collections"),"",std::move(entries)));
}

void MainActivity::changeChannel(HomeChannel channel, api::CloudTitle source) {
    if(fetching_cloud_->load() || connecting_->load()) {
        brls::Application::notify(brls::getStr("lunarnx/main/loading_cloud"));
        return;
    }
    channel_=channel;
    related_source_=std::move(source);
    home_slot_=home_page_=0;
    shuffle_seed_=static_cast<unsigned>(std::chrono::steady_clock::now().time_since_epoch().count());
    menuAudio().play(Cue::Move);
    if(home_->getVisibility()!=brls::Visibility::VISIBLE) {
        library_->setVisibility(brls::Visibility::GONE);
        home_->setVisibility(brls::Visibility::VISIBLE);
        brls::Application::giveFocus(home_button_);
        PosterLoader::instance().beginBatch();
        prepareConsoleListForReplacement(home_button_);
    }
    refreshShelf();
    if (auto* first = shelf_->getDefaultFocus()) brls::Application::giveFocus(first);
    else brls::Application::giveFocus(home_button_);
}

void MainActivity::pageShelf(int direction) {
    if(fetching_cloud_->load() || connecting_->load()) return;
    if(homePageCount(channel_games_.size())<2) {
        if(channel_==HomeChannel::Shuffle) changeChannel(channel_);
        return;
    }
    home_page_=stepHomePage(home_page_,channel_games_.size(),direction);
    menuAudio().play(Cue::Move);
    renderShelf(true);
}

void MainActivity::showHome() {
    channel_=HomeChannel::Home;
    related_source_={};
    home_slot_=home_page_=0;
    library_->setVisibility(brls::Visibility::GONE);
    home_->setVisibility(brls::Visibility::VISIBLE);
    brls::Application::giveFocus(home_button_);
    PosterLoader::instance().beginBatch();
    prepareConsoleListForReplacement(home_button_);
    if (fetching_cloud_->load()) return;
    refreshShelf();
    if (auto* first = shelf_->getDefaultFocus()) brls::Application::giveFocus(first);
}

void MainActivity::refreshShelf() {
    const auto all=ctrl_->getCloudTitles();
    if(channel_!=HomeChannel::Home) {
        channel_games_=homeCollection(channel_,all,effectiveRecentTitles(),ctrl_->getNewCloudTitles(),
                                      favorites_,play_later_,related_source_,shuffle_seed_,marked_owned_);
    } else {
        auto games = buildCloudLibraryViewModel(all,
            effectiveRecentTitles(), ctrl_->getNewCloudTitles(), "",
            CloudLibraryFilter::Playable, CloudLibrarySort::RecentFirst, homeGameSlots);
        std::vector<api::CloudTitle> ordered;
        for (const auto& key : dashboard_prefs_.pins) {
            auto it = std::find_if(all.begin(), all.end(), [&](const auto& item) { return cloudFavoriteKey(item) == key && !item.title_id.empty() && api::canAttemptCloudLaunch(item.access); });
            if (it != all.end()) ordered.push_back(*it);
        }
        if (!dashboard_prefs_.pins_only) for (const auto& item : games.items) {
            if (ordered.size() >= homeGameSlots) break;
            if (!quickLaunchable(item)) continue;
            if (std::none_of(ordered.begin(),ordered.end(),[&](const auto& old){return cloudFavoriteKey(old)==cloudFavoriteKey(item);})) ordered.push_back(item);
        }
        channel_games_=std::move(ordered);
    }
    renderShelf(shelf_->isChildFocused());
}

void MainActivity::renderShelf(bool restore) {
    if (shelf_->isChildFocused()) brls::Application::giveFocus(home_button_);
    auto batch = PosterLoader::instance().beginBatch();
    covers_.clear();
    shelf_->clearViews();
    applyWallpaper(batch);
    const auto pages=homePageCount(channel_games_.size());
    home_page_=std::min(home_page_,pages?pages-1:size_t{0});
    const size_t begin=home_page_*homeGameSlots;
    const size_t end=std::min(begin+homeGameSlots,channel_games_.size());
    CloudLibraryViewModel games;
    games.items.assign(channel_games_.begin()+begin,channel_games_.begin()+end);
    const size_t librarySlot=games.items.size();
    home_slot_=std::min(home_slot_, librarySlot);
    std::string label=brls::getStr(channelKey(channel_));
    if(channel_==HomeChannel::Related) label+="  ·  "+related_source_.name;
    channel_label_->setText("ZL   "+hubExcerpt(label,24)+"   ZR");
    shortcut_label_->setText(pages>1 ? "L    "+std::to_string(home_page_+1)+" / "+std::to_string(pages)+"    R" :
        "Y   "+brls::getStr("lunarnx/dashboard/search"));
    const char* empty=channel_==HomeChannel::Home?(dashboard_prefs_.pins_only?"lunarnx/dashboard/home_pins_empty":"lunarnx/main/no_cloud_found"):
        channel_==HomeChannel::Owned?"lunarnx/dashboard/no_owned_games":
        channel_==HomeChannel::Favorites || channel_==HomeChannel::Later?"lunarnx/dashboard/save_prompt":"lunarnx/dashboard/discover_empty";
    home_status_->setText(games.items.empty()?brls::getStr(empty):"");
    home_status_->setVisibility(games.items.empty() ? brls::Visibility::VISIBLE : brls::Visibility::GONE);
    brls::View* target=nullptr;
    *home_focus_slot_=home_slot_;
    auto selected=home_focus_slot_;
    const bool standard = channel_ == HomeChannel::Home && pages <= 1;
    channel_label_->setVisibility(standard ? brls::Visibility::GONE : brls::Visibility::VISIBLE);
    shortcut_label_->setVisibility(standard ? brls::Visibility::GONE : brls::Visibility::VISIBLE);
    for (const auto& game : games.items) {
        const size_t slot=covers_.size();
        auto* tile = new HomeGameTile(game.name.empty()?game.title_id:game.name,slot,selected);
        if(slot) tile->setMarginLeft(homeGap);
        if(slot==home_slot_) target=tile;
        const auto key=cloudFavoriteKey(game);
        tile->badges(favorites_.count(key)!=0,play_later_.count(key)!=0);
        tile->getFocusEvent()->subscribe([this,slot,game](brls::View*) {
            home_slot_=slot;
            *home_focus_slot_=slot;
            *home_focus_title_=game.name.empty()?game.title_id:game.name;
            std::string prompts=quickLaunchable(game)?"X   "+brls::getStr("lunarnx/dashboard/play")+"     ":"";
            if(homePageCount(channel_games_.size())>1)
                prompts+="L   "+std::to_string(home_page_+1)+" / "+std::to_string(homePageCount(channel_games_.size()))+"   R";
            else prompts+="+   "+brls::getStr("lunarnx/dashboard/options");
            shortcut_label_->setText(prompts);
        });
        auto* overlay = static_cast<GameArt*>(highlight_art_);
        tile->getFocusEvent()->subscribe([overlay, coverUrl=game.image_url,
                hero=artworkSource(game.product_id,game.hero_url,game.image_url)](brls::View*) {
            menuAudio().play(Cue::Move);
            if (immersion().artwork) overlay->highlight(coverUrl,hero);
        });
        tile->getFocusLostEvent()->subscribe([this,overlay](brls::View*) {
            shortcut_label_->setText("Y   "+brls::getStr("lunarnx/dashboard/search"));
            overlay->highlight("", "");
        });
        auto* cover = tile->cover();
        covers_.push_back(cover);
        if (!game.image_url.empty()) {
            PosterLoader::instance().load(cover,game.image_url,batch);
        }
        tile->registerClickAction([this, game](brls::View*) {
            openGameDetails(game);
            return true;
        });
        bindWallpaper(tile, game);
        shelf_->addView(tile);

    }
    auto* libraryTile=new HomeLibraryTile(librarySlot, selected, covers_);
    if(librarySlot) libraryTile->setMarginLeft(homeGap);
    if(home_slot_==librarySlot) target=libraryTile;
    libraryTile->getFocusEvent()->subscribe([this,librarySlot](brls::View*) {
        home_slot_=librarySlot;
        *home_focus_slot_=librarySlot;
        *home_focus_title_=brls::getStr("lunarnx/dashboard/my_games_apps");
        shortcut_label_->setText("A   "+brls::getStr("lunarnx/dashboard/my_games"));
        menuAudio().play(Cue::Move);
    });
    libraryTile->registerClickAction([this](brls::View*) {
        browse(CloudLibraryFilter::All);
        return true;
    });
    shelf_->addView(libraryTile);
    if(home_slot_<games.items.size()) {
        const auto& focused=games.items[home_slot_];
        *home_focus_title_=focused.name.empty()?focused.title_id:focused.name;
    } else {
        *home_focus_title_=brls::getStr("lunarnx/dashboard/my_games_apps");
    }
    if(restore) brls::Application::giveFocus(target?target:home_button_);
}

brls::View* MainActivity::createContentView() {
    lunar::persistentEventLog("startup", "dashboard construction begin");
    ownership_user_=ctrl_->getGamertag();
    selectProfileAppearance(ownership_user_.empty()?std::string{}:dashboardPreferencesPath(ownership_user_)+".appearance");

    const auto& p = uiPalette();

    auto* workspace = new brls::Box(brls::Axis::COLUMN);
    workspace->setBackgroundColor(p.background);
    workspace->registerAction(brls::getStr("lunarnx/common/back"),
        brls::ControllerButton::BUTTON_B,
        [this](brls::View*) -> bool {
            if(home_->getVisibility()==brls::Visibility::VISIBLE && channel_!=HomeChannel::Home) {
                changeChannel(HomeChannel::Home); return true;
            }
            if (home_->getVisibility() != brls::Visibility::VISIBLE && !cloud_search_query_.empty()) {
                cloud_search_query_.clear();
                cloud_visible_limit_ = 20;
                cloud_page_start_ = 0;
                updateCloudSearchButtonLabel();
                rebuildCloudList();
                return true;
            }
            if (home_->getVisibility() != brls::Visibility::VISIBLE) {
                showHome();
                return true;
            }
            brls::Application::popActivity(brls::TransitionAnimation::NONE);
            return true;
        });
    workspace->registerAction(brls::getStr("lunarnx/main/search_library"),
        brls::ControllerButton::BUTTON_Y,
        [this](brls::View*) -> bool {
            if (home_->getVisibility() == brls::Visibility::VISIBLE)
                browse(CloudLibraryFilter::Catalog, true);
            else promptCloudSearch();
            return true;
        }, true, false);
    workspace->registerAction("", brls::ControllerButton::BUTTON_LT,
        [this](brls::View*) -> bool {
            if (home_->getVisibility() == brls::Visibility::VISIBLE) {
                changeChannel(stepChannel(channel_,-1)); return true;
            }
            stepCloudTab(-1);
            return true;
        }, true, false);
    workspace->registerAction("", brls::ControllerButton::BUTTON_RT,
        [this](brls::View*) -> bool {
            if (home_->getVisibility() == brls::Visibility::VISIBLE) {
                changeChannel(stepChannel(channel_,1)); return true;
            }
            stepCloudTab(1);
            return true;
        }, true, false);
    workspace->registerAction("", brls::ControllerButton::BUTTON_X,
        [this](brls::View*) -> bool {
            if (home_->getVisibility() == brls::Visibility::VISIBLE) {
                const size_t pageBegin=home_page_*homeGameSlots;
                const size_t pageCount=std::min(homeGameSlots, channel_games_.size()>pageBegin?channel_games_.size()-pageBegin:size_t{0});
                const auto index=pageBegin+home_slot_;
                if(shelf_->isChildFocused() && home_slot_<pageCount && index<channel_games_.size()) {
                    auto selected=channel_games_[index];
                    quickPlay(selected);
                } else refreshCurrentSource();
                return true;
            }
            if (fetching_cloud_->load()) return true;
            const auto model = buildCloudLibraryViewModel(
                ctrl_->getCloudTitles(), effectiveRecentTitles(),
                ctrl_->getNewCloudTitles(), cloud_search_query_, cloud_filter_,
                cloud_sort_, cloud_visible_limit_, favorites_, play_later_, marked_owned_, marked_only_);
            if (model.total_matches > model.items.size()) loadMoreCloudTitles();
            else refreshCurrentSource();
            return true;
        }, true, false);

    auto* art = new GameArt(true);
    home_ = new Dashboard(art);
    home_->setGrow(1);
    home_->setPadding(28, 68, 22, 68);
    workspace->addView(home_);
    wallpaper_ = art;
    home_->addView(wallpaper_);
    highlight_art_ = new GameArt(true);
    home_->addView(highlight_art_);
    auto* bar = new brls::Box(brls::Axis::ROW);
    bar->setAlignItems(brls::AlignItems::CENTER);
    auto* avatar = new brls::Image();
    avatar_ = avatar;
    avatar->setWidth(40);
    avatar->setHeight(40);
    avatar->setCornerRadius(20);
    avatar->setBackgroundColor(p.accent_soft);
    avatar->setScalingType(brls::ImageScalingType::FILL);
    avatar->setImageFromRes("img/platform/xbox.png");
    avatar->setFocusable(true);
    avatar->setHideHighlightBackground(true);
    avatar->registerClickAction([this](brls::View*) { openProfile(); return true; });
    bar->addView(avatar);
    gamer_tag_ = new brls::Label();
    auto* identity = new brls::Box(brls::Axis::COLUMN);
    identity->setWidth(318); identity->setMarginLeft(12);
    identity->setHeight(48);
    identity->setJustifyContent(brls::JustifyContent::CENTER);
    auto* nameRow = new brls::Box(brls::Axis::ROW);
    nameRow->setHeight(24); nameRow->setAlignItems(brls::AlignItems::CENTER);
    gamer_tag_->setHeight(24);
    gamer_tag_->setSingleLine(true);
    gamer_tag_->setFontSize(18);
    gamer_tag_->setTextColor(p.text);
    nameRow->addView(gamer_tag_);
    home_tier_ = makeMutedLabel("", 11);
    home_tier_->setHeight(18); home_tier_->setMarginLeft(8);
    home_tier_->setTextColor(nvgRGB(18,18,18));
    home_tier_->setBackgroundColor(nvgRGBA(236,236,236,230));
    home_tier_->setCornerRadius(9);
    home_tier_->setHorizontalAlign(brls::HorizontalAlign::CENTER);
    home_tier_->setVerticalAlign(brls::VerticalAlign::CENTER);
    home_tier_->setVisibility(brls::Visibility::GONE);
    nameRow->addView(home_tier_);
    identity->addView(nameRow);
    auto* scoreRow = new brls::Box(brls::Axis::ROW);
    scoreRow->setHeight(20); scoreRow->setAlignItems(brls::AlignItems::CENTER);
    auto* gBadge = makeMutedLabel("G", 11);
    gBadge->setWidth(18); gBadge->setHeight(18); gBadge->setCornerRadius(9);
    gBadge->setBackgroundColor(nvgRGBA(255,255,255,36));
    gBadge->setTextColor(p.text);
    gBadge->setHorizontalAlign(brls::HorizontalAlign::CENTER);
    gBadge->setVerticalAlign(brls::VerticalAlign::CENTER);
    scoreRow->addView(gBadge);
    home_score_=makeMutedLabel("",15);
    home_score_->setTextColor(p.text);
    home_score_->setHeight(20);
    home_score_->setMarginLeft(6);
    scoreRow->addView(home_score_);
    identity->addView(scoreRow);
    bar->addView(identity);
    auto* leftSpacer = new brls::Box(brls::Axis::ROW);
    leftSpacer->setGrow(1);
    bar->addView(leftSpacer);
    auto* tooltip=makeMutedLabel("",17);
    tooltip->detach(); tooltip->setWidth(236); tooltip->setHeight(36);
    tooltip->setHorizontalAlign(brls::HorizontalAlign::CENTER);
    tooltip->setVerticalAlign(brls::VerticalAlign::CENTER);
    tooltip->setCornerRadius(5); tooltip->setTextColor(nvgRGB(252,252,252));
    tooltip->setBackgroundColor(nvgRGBA(15,15,15,218));
    tooltip->setVisibility(brls::Visibility::GONE);
    int shortcutSlot=0;
    auto quick = [bar,tooltip,&shortcutSlot](UiIcon icon, const char* key, std::function<void()> fn) {
        auto* button = makeSidebarButton("", false, icon);
        button->setWidth(40);
        button->setHeight(40);
        button->setPadding(0);
        button->setCornerRadius(20);
        button->setHighlightCornerRadius(20);
        button->setMarginRight(16);
        button->setBackgroundColor(nvgRGBA(8, 8, 10, 214));
        button->setBorderThickness(1);
        button->setBorderColor(nvgRGBA(255, 255, 255, 42));
        button->setHideHighlight(true);
        button->getFocusEvent()->subscribe([tooltip,key,slot=shortcutSlot++](brls::View*) {
            menuAudio().play(Cue::Move);
            tooltip->setText(brls::getStr(key));
            tooltip->setDetachedPosition(430+slot*56,92);
            tooltip->setVisibility(brls::Visibility::VISIBLE);
        });
        button->getFocusLostEvent()->subscribe([tooltip](brls::View*) {tooltip->setVisibility(brls::Visibility::GONE);});
        button->registerClickAction([fn](brls::View*) { menuAudio().play(Cue::Select); fn(); return true; });
        bar->addView(button);
        return button;
    };
    home_button_ = quick(UiIcon::Library, "lunarnx/dashboard/my_games", [this] { browse(CloudLibraryFilter::All); });
    quick(UiIcon::Store, "lunarnx/dashboard/catalog", [this] { openCatalog(); });
    quick(UiIcon::Cloud, "lunarnx/dashboard/game_pass", [this] { openCatalog(); });
    quick(UiIcon::Search, "lunarnx/dashboard/search", [this] { browse(CloudLibraryFilter::Catalog, true); });
    quick(UiIcon::Settings, "lunarnx/common/settings", [this] { openDashboardSettings(); });
    auto* spacer = new brls::Box(brls::Axis::ROW);
    spacer->setGrow(1);
    bar->addView(spacer);
    auto* platform = brls::Application::getPlatform();
    auto* indicators=new HomeIndicators();
    guide_visible_=indicators->covered;
    indicators->setAlignItems(brls::AlignItems::CENTER);
    if (platform->canShowWirelessLevel()) indicators->addView(new brls::WirelessWidget());
    if (platform->canShowBatteryLevel()) indicators->addView(new brls::BatteryWidget());
    auto* clock = new DashboardClock();
    clock->setWidth(108);
    clock->setHorizontalAlign(brls::HorizontalAlign::RIGHT);
    indicators->addView(clock);
    bar->addView(indicators);
    home_->addView(bar);
    auto* breathingRoom = new brls::Box(brls::Axis::COLUMN);
    breathingRoom->setGrow(1);
    home_->addView(breathingRoom);
    home_status_ = makeMutedLabel("", 18);
    home_status_->setBackgroundColor(nvgRGBA(16, 16, 16, 188));
    home_status_->setCornerRadius(8);
    home_status_->setMarginBottom(14);
    home_status_->setHeight(40);
    home_status_->setVisibility(brls::Visibility::GONE);
    home_status_->setVerticalAlign(brls::VerticalAlign::CENTER);
    home_status_->setSingleLine(true);
    home_status_->setTextColor(p.text);
    home_status_->setHorizontalAlign(brls::HorizontalAlign::CENTER);
    home_->addView(home_status_);
    home_->addView(new HomeFocusCaption(home_focus_title_, home_focus_slot_, guide_visible_));

    shelf_ = new brls::Box(brls::Axis::ROW);
    shelf_->setWidth(1144);
    shelf_->setHeight(homeWide);
    shelf_->setShrink(0);
    shelf_->setAlignItems(brls::AlignItems::FLEX_END);
    home_->addView(shelf_);
    home_->setDefaultFocusedIndex(6);
    auto* links = new brls::Box(brls::Axis::ROW);
    links->setMarginTop(21);
    int index = 0;
    auto link = [this, links, &index](std::string title, std::function<void()> fn) {
        const NVGcolor colors[] = {nvgRGB(21, 96, 36), nvgRGB(23, 67, 80),
            nvgRGB(67, 44, 95), nvgRGB(22, 24, 27)};
        auto* tile = new DashboardLink(covers_, index);
        tile->setWidth(274);
        tile->setHeight(132);
        tile->setShrink(0);
        tile->setMarginRight(index == 3 ? 0 : 16);
        tile->setCornerRadius(10);
        tile->setHideHighlight(true);
        tile->setHideHighlightBackground(true);
        tile->setPadding(14, 12, 12, 12);
        tile->setFocusable(true);
        tile->setBackgroundColor(colors[index++]);
        tile->setJustifyContent(brls::JustifyContent::FLEX_END);
        auto* caption = makeMutedLabel(title, 15);
        caption->setSingleLine(true);
        caption->setTextColor(uiPalette().text);
        tile->addView(caption);
        tile->getFocusEvent()->subscribe([this,linkIndex=index-1](brls::View*) {
            menuAudio().play(Cue::Move);
            if(!immersion().artwork || (linkIndex!=0 && linkIndex!=2)) return;
            const size_t pos=home_page_*homeGameSlots+(linkIndex==0?0:4);
            if(pos>=channel_games_.size()) return;
            const auto& game=channel_games_[pos];
            static_cast<GameArt*>(highlight_art_)->highlight(game.image_url,
                artworkSource(game.product_id,game.hero_url,game.image_url));
        });
        tile->getFocusLostEvent()->subscribe([this](brls::View*) {
            static_cast<GameArt*>(highlight_art_)->highlight("","");
        });
        tile->registerClickAction([fn](brls::View*) { menuAudio().play(Cue::Select); fn(); return true; });
        links->addView(tile);
    };
    link(brls::getStr("lunarnx/dashboard/browse_catalog"), [this] { openCatalog(); });
    link(brls::getStr("lunarnx/dashboard/friends_activity"), [this] { openGuide(); });
    link(brls::getStr("lunarnx/dashboard/free_to_play"), [this] { browse(CloudLibraryFilter::Catalog); });
    link(brls::getStr("lunarnx/dashboard/share_captures"), [this] { openProfile(); });
    home_->addView(links);
    auto* strip=new brls::Box(brls::Axis::ROW);
    strip->detach();
    strip->setDetachedPosition(68,288);
    strip->setWidth(1144);
    strip->setHeight(40); strip->setCornerRadius(7);
    strip->setBackgroundColor(nvgRGBA(0,0,0,0));
    strip->setAlignItems(brls::AlignItems::CENTER);
    auto field=[strip](float width) {
        auto* item=makeMutedLabel("",16);
        item->setWidth(width); item->setSingleLine(true);
        item->setTextColor(uiPalette().text);
        item->setHorizontalAlign(brls::HorizontalAlign::CENTER);
        strip->addView(item);
        return item;
    };
    channel_label_=field(308);
    channel_label_->setBackgroundColor(nvgLerpRGBA(p.surface,p.accent,.28f));
    channel_label_->setHeight(40); channel_label_->setCornerRadius(7);
    channel_label_->setVerticalAlign(brls::VerticalAlign::CENTER);
    field(0)->setGrow(1);
    shortcut_label_=field(290);
    home_->addView(strip);
    home_->addView(tooltip);
    home_->registerAction("",brls::ControllerButton::BUTTON_LB,[this](brls::View*){pageShelf(-1);return true;},true,false);
    home_->registerAction("",brls::ControllerButton::BUTTON_RB,[this](brls::View*){pageShelf(1);return true;},true,false);
    workspace->registerAction(brls::getStr("lunarnx/dashboard/guide"), brls::ControllerButton::BUTTON_BACK,
        [this](brls::View*) { openGuide(); return true; });

    library_ = new brls::Box(brls::Axis::COLUMN);
    library_->setGrow(1);
    library_->setPadding(0, 28, 12, 0);
    const auto charcoal=uiPalette().background;
    library_->setBackgroundColor(charcoal);
    workspace->addView(library_);
    auto* scroll = new brls::ScrollingFrame();
    scroll_frame_ = scroll;
    scroll->setHeight(0);
    scroll->setGrow(1.0f);
    scroll->setBackgroundColor(charcoal);
    scroll->setScrollingBehavior(brls::ScrollingBehavior::CENTERED);
    auto* root = new brls::Box(brls::Axis::COLUMN);
    root->setPadding(8, 0, 12, 8);
    root->setBackgroundColor(charcoal);
    scroll->setContentView(root);


    const bool signed_in = ctrl_->hasCredentials();
    if (ctrl_->isMockMode()) {
        gamer_tag_->setText(brls::getStr("lunarnx/common/mock_mode"));
    } else if (signed_in) {
        refreshGamerpic();
        std::string gamertag = ctrl_->getGamertag();
        gamer_tag_->setText(gamertag.empty()
            ? brls::getStr("lunarnx/common/signed_in_microsoft")
            : gamertag);
    } else {
        gamer_tag_->setText(brls::getStr("lunarnx/common/not_signed_in"));
    }



    auto* content_header = new brls::Box(brls::Axis::ROW);
    content_header->setHeight(74);
    content_header->setAlignItems(brls::AlignItems::CENTER);
    auto* content_labels = new brls::Box(brls::Axis::COLUMN);
    content_labels->setGrow(1.0f);
    content_title_ = new brls::Label();
    content_title_->setFontSize(31);
    content_title_->setHeight(42);
    content_title_->setSingleLine(true);
    content_title_->setTextColor(p.text);
    content_labels->addView(content_title_);
    content_subtitle_ = makeMutedLabel("", 15);
    content_subtitle_->setHeight(25);
    content_subtitle_->setSingleLine(true);
    content_subtitle_->setHorizontalAlign(brls::HorizontalAlign::RIGHT);
    content_header->addView(content_labels);

    auto* refreshBtn = new brls::Button();
    refresh_btn_ = refreshBtn;
    styleSecondaryButton(refreshBtn);
    refreshBtn->setWidth(166);
    refreshBtn->setFontSize(16);
    updateRefreshButtonLabel();
    refreshBtn->registerClickAction([this](brls::View*) -> bool {
        refreshCurrentSource();
        return true;
    });
    content_header->addView(refreshBtn);

    auto* searchBtn = new brls::Button();
    cloud_search_btn_ = searchBtn;
    styleSecondaryButton(searchBtn);
    searchBtn->setWidth(178);
    searchBtn->setFontSize(16);
    searchBtn->setMarginLeft(10);
    updateCloudSearchButtonLabel();
    searchBtn->registerClickAction([this](brls::View*) -> bool {
        promptCloudSearch();
        return true;
    });
    content_header->addView(searchBtn);


    auto* body = new brls::Box(brls::Axis::ROW);
    body->setGrow(1);
    body->setHeight(0);
    auto* side = new brls::Box(brls::Axis::COLUMN);
    side->setWidth(282);
    side->setPadding(28,0,12,18);
    side->setMarginRight(0);
    body->addView(side);
    auto* divider = new brls::Box();
    divider->setWidth(1);
    divider->setBackgroundColor(uiPalette().border);
    body->addView(divider);
    auto* main = new brls::Box(brls::Axis::COLUMN);
    main->setMarginLeft(16);
    main->setWidth(0); main->setGrow(1);
    body->addView(main);
    cloud_toolbar_ = new brls::Box(brls::Axis::ROW);
    cloud_toolbar_->setHeight(50);
    auto shortcut=[side](const std::string& label,UiIcon icon,std::function<void()> action) {
        auto* button=makeSidebarButton(label,false,icon);
        setSidebarAccentEdge(button, true);
        button->registerClickAction([action](brls::View*) {action(); return true;});
        side->addView(button);
        return button;
    };
    auto* user=shortcut(ctrl_->getGamertag().empty()?"Xbox":ctrl_->getGamertag(),UiIcon::None,[this]{openProfile();});
    user->setPaddingLeft(64);
    library_avatar_=new brls::Image();
    library_avatar_->setWidth(38); library_avatar_->setHeight(38); library_avatar_->setCornerRadius(19);
    library_avatar_->setScalingType(brls::ImageScalingType::FILL);
    library_avatar_->detach(); library_avatar_->setDetachedPosition(13,7);
    library_avatar_->setImageFromRes("img/platform/xbox.png");
    user->addView(library_avatar_);
    user->setMarginBottom(38);
    library_games_=shortcut(brls::getStr("lunarnx/dashboard/games"),UiIcon::Recent,[this]{selectCloudTab(CloudLibraryFilter::Recent);});

    auto add_cloud_tab = [this](brls::Button*& tab, CloudLibraryFilter filter) {
        tab = makeSidebarButton(brls::getStr(cloudLibraryFilterKey(filter)), false, UiIcon::None);
        tab->setWidth(0); tab->setGrow(1);
        tab->setJustifyContent(brls::JustifyContent::CENTER);
        tab->setPadding(0); tab->setFontSize(15);
        tab->setMarginRight(4);
        tab->setBorderThickness(0);
        tab->setBackgroundColor(nvgRGBA(0,0,0,0));
        setSidebarTabStyle(tab, true);
        tab->getFocusEvent()->subscribe([](brls::View*){ menuAudio().play(Cue::Move); });
        tab->registerClickAction([this, filter](brls::View*) -> bool {
            selectCloudTab(filter);
            return true;
        });
        cloud_toolbar_->addView(tab);
    };
    add_cloud_tab(cloud_all_tab_, CloudLibraryFilter::All);
    add_cloud_tab(cloud_recent_tab_, CloudLibraryFilter::Recent);
    add_cloud_tab(cloud_new_tab_, CloudLibraryFilter::New);
    add_cloud_tab(favorites_tab_, CloudLibraryFilter::Favorites);
    add_cloud_tab(play_later_tab_, CloudLibraryFilter::PlayLater);
    add_cloud_tab(catalog_tab_, CloudLibraryFilter::Catalog);
    {
        std::ifstream input(lunar::app::dataPath("play_later.txt").c_str());
        if (!input) input.open(lunar::app::dataPath("play_later.txt.bak").c_str());
        std::string key;
        while (play_later_.size() < 4096 && std::getline(input, key))
            if (key.size() <= 128 && key.size() > 2 && (key.rfind("p:", 0) == 0 || key.rfind("t:", 0) == 0))
                play_later_.insert(key);
    }
    {
        std::ifstream input(lunar::app::dataPath("favorites.txt").c_str());
        if (!input) input.open(lunar::app::dataPath("favorites.txt.bak").c_str());
        std::string key;
        while (favorites_.size() < 4096 && std::getline(input, key)) {
            if (key.size() <= 128 && key.size() > 2 &&
                (key.rfind("p:", 0) == 0 || key.rfind("t:", 0) == 0)) favorites_.insert(key);
        }
    }

    shortcut(brls::getStr("lunarnx/dashboard/groups"),UiIcon::Library,[this]{openGroups();});
    shortcut(brls::getStr("lunarnx/dashboard/play_history"),UiIcon::Recent,[this]{selectCloudTab(CloudLibraryFilter::Recent);});
    library_full_=shortcut(brls::getStr("lunarnx/dashboard/full_library"),UiIcon::Library,[this]{selectCloudTab(CloudLibraryFilter::All);});
    apps_tab_ = makeSidebarButton(brls::getStr("lunarnx/dashboard/apps"), false, UiIcon::Console);
    setSidebarAccentEdge(apps_tab_, true);
    apps_tab_->registerClickAction([this](brls::View*) {
        showAppsLibrary();
        return true;
    });
    side->addView(apps_tab_);
    auto* dividerLine=new brls::Box();
    dividerLine->setHeight(1); dividerLine->setMarginTop(12); dividerLine->setMarginBottom(12);
    dividerLine->setBackgroundColor(nvgRGBA(255,255,255,28));
    side->addView(dividerLine);
    shortcut(brls::getStr("lunarnx/dashboard/manage"),UiIcon::Settings,[this]{openDashboardSettings();});
    {
        std::ifstream input(lunar::app::dataPath("library_prefs.txt").c_str());
        if (!input) input.open(lunar::app::dataPath("library_prefs.txt.bak").c_str());
        int density = 0, sort = 0;
        if (input >> density >> sort) {
            large_covers_ = density == 1;
            if (sort >= 0 && sort <= static_cast<int>(CloudLibrarySort::RecentFirst))
                cloud_sort_ = static_cast<CloudLibrarySort>(sort);
        }
    }
    density_tab_ = makeSidebarButton(brls::getStr(large_covers_ ? "lunarnx/dashboard/compact" : "lunarnx/dashboard/large"), false, UiIcon::Library);
    setSidebarAccentEdge(density_tab_, true);
    density_tab_->registerClickAction([this](brls::View*) {
        large_covers_ = !large_covers_;
        saveLibraryPreferences(large_covers_, cloud_sort_);
        density_tab_->setText(large_covers_ ? brls::getStr("lunarnx/dashboard/compact") : brls::getStr("lunarnx/dashboard/large"));
        rebuildCloudList();
        return true;
    });
    side->addView(density_tab_);
    auto* sideGrow=new brls::Box(); sideGrow->setGrow(1); side->addView(sideGrow);
    auto* ring=new StorageRing();
    ring->setFill(std::min(1.f, ctrl_->getCloudTitles().size()/80.f));
    side->addView(ring);

    cloud_sort_btn_ = new brls::Button();
    styleSecondaryButton(cloud_sort_btn_);
    cloud_sort_btn_->setWidth(228);
    cloud_sort_btn_->setFontSize(16);
    cloud_sort_btn_->setHeight(40);
    cloud_sort_btn_->registerClickAction([this](brls::View*) -> bool {
        cycleCloudSort();
        return true;
    });
    library_tools_=new brls::Box(brls::Axis::ROW);
    library_tools_->setHeight(54); library_tools_->setAlignItems(brls::AlignItems::CENTER);
    library_tools_->addView(cloud_sort_btn_);
    content_subtitle_->setGrow(1); content_subtitle_->setWidth(0);
    content_subtitle_->setMarginRight(18); content_subtitle_->setFontSize(17);
    library_tools_->addView(content_subtitle_);
    ownership_filter_=makeSidebarButton(brls::getStr("lunarnx/dashboard/show_marked"),false,UiIcon::Filter);
    ownership_filter_->setHeight(40); ownership_filter_->setWidth(218);
    ownership_filter_->registerClickAction([this](brls::View*) {
        marked_only_=!marked_only_;
        cloud_visible_limit_=20; cloud_page_start_=0;
        rebuildCloudList();
        return true;
    });
    library_tools_->addView(ownership_filter_);
    for(auto* button:{refresh_btn_,cloud_search_btn_,cloud_sort_btn_,ownership_filter_}) {
        button->setCornerRadius(4); button->setHighlightCornerRadius(5);
        button->setBorderThickness(1);
        button->setBorderColor(nvgRGBA(255, 255, 255, 28));
        button->setBackgroundColor(nvgRGB(28, 28, 28));
    }
    main->addView(content_header);
    main->addView(cloud_toolbar_);
    main->addView(library_tools_);
    main->addView(scroll);
    library_->addView(body);
    updateCloudToolbar();

    console_list_ = new brls::Box(brls::Axis::COLUMN);
    console_list_->setMarginBottom(18);
    root->addView(console_list_);


    status_ = new brls::Label();
    status_->setText("");
    status_->setFontSize(16);
    status_->setTextColor(p.text_muted);
    status_->setHeight(34);
    status_->setHorizontalAlign(brls::HorizontalAlign::CENTER);
    status_->setVerticalAlign(brls::VerticalAlign::CENTER);
    auto* libraryFooter = new brls::Box(brls::Axis::ROW);
    libraryFooter->setHeight(42);
    libraryFooter->setAlignItems(brls::AlignItems::CENTER);
    libraryFooter->setJustifyContent(brls::JustifyContent::FLEX_END);
    status_->setGrow(1); status_->setWidth(0);
    libraryFooter->addView(status_);
    auto* hintPill=new brls::Box(brls::Axis::ROW);
    hintPill->setHeight(36); hintPill->setPadding(4,14,4,14);
    hintPill->setCornerRadius(18);
    hintPill->setBackgroundColor(nvgRGBA(16,16,18,214));
    hintPill->setBorderThickness(1); hintPill->setBorderColor(nvgRGBA(255,255,255,28));
    auto* libraryHints = new HintLegend();
    libraryHints->setWidth(420); libraryHints->setHeight(28);
    libraryHints->setItems({{"-", brls::getStr("lunarnx/dashboard/guide")},
                            {"+", brls::getStr("lunarnx/dashboard/options")},
                            {"A", brls::getStr("lunarnx/dashboard/hint_select")},
                            {"B", brls::getStr("lunarnx/common/back")}});
    hintPill->addView(libraryHints);
    libraryFooter->addView(hintPill);
    library_->addView(libraryFooter);
    game_notice_=new GameNotice();
    workspace->addView(game_notice_);
    installStateCallback();

    {
        const std::string path = dashboardPreferencesPath(ownership_user_);
        if (!ownership_user_.empty()) {
            std::ifstream marks(path+".owned");
            if (!marks) marks.open(path+".owned.bak");
            std::string key;
            while (marked_owned_.size()<4096 && std::getline(marks,key))
                if (validDashboardKey(key)) marked_owned_.insert(key);
        }
        std::ifstream in(path, std::ios::binary | std::ios::ate);
        if (!in) in.open(path + ".bak", std::ios::binary | std::ios::ate);
        const auto size = in ? in.tellg() : std::streampos(-1);
        if (size > 0 && size <= 16384) {
            std::string data(static_cast<size_t>(size), '\0'); in.seekg(0); in.read(data.data(),data.size());
            if (in) dashboard_prefs_ = decodeDashboardPreferences(data,ctrl_->getGamertag());
        }
        setDashboardVisualPreferences(dashboard_prefs_.motion,dashboard_prefs_.dim);
    }
    library_->setVisibility(brls::Visibility::GONE);
    lunar::persistentEventLog("startup", "dashboard views constructed");
    if (!ctrl_->getCloudTitles().empty() || ctrl_->restoreCloudTitlesFromCache()) {
        if (ctrl_->cloudArtworkRefreshNeeded()) refreshCurrentSource();
        else refreshShelf();
    } else
        refreshCurrentSource();
    lunar::persistentEventLog("startup", "dashboard construction complete");
    if (dashboard_prefs_.auto_update && !ctrl_->isMockMode()) checkForUpdate(true);
    return workspace;
}

void MainActivity::refreshGamerpic() {
    if (!avatar_ || gamerpic_loading_ || ctrl_->isMockMode() || !ctrl_->hasCredentials()) return;
    auto apply = [this](const std::shared_ptr<const std::string>& bytes) {
        if (!bytes || !avatar_) return;
        const int previous = avatar_->getTexture();
        avatar_->setFreeTexture(false);
        avatar_->setImageFromMem(reinterpret_cast<const unsigned char*>(bytes->data()),
                                 static_cast<int>(bytes->size()));
        if (avatar_->getTexture() > 0 && avatar_->getTexture() != previous) {
            avatar_->setFreeTexture(true);
            gamerpic_ = bytes;
            if(library_avatar_) {
                library_avatar_->setFreeTexture(false);
                library_avatar_->setImageFromMem(
                    reinterpret_cast<const unsigned char*>(bytes->data()),static_cast<int>(bytes->size()));
                library_avatar_->setFreeTexture(true);
            }
        }
    };
    if (!gamerpic_) {
        auto cached = ctrl_->cachedGamerpic();
        if (api::dashboardSupportedImage(cached))
            apply(std::make_shared<const std::string>(std::move(cached)));
        auto profile = ctrl_->cachedDashboardAccount(api::AccountPage::Profile);
        if (profile.available) {
            profile_ = profile;
            if (home_score_ && !profile.gamerscore.empty())
                home_score_->setText(formatGamerscore(profile.gamerscore));
            if (home_tier_) {
                auto tier = profile.account_tier;
                for (auto& c : tier) if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
                if (tier.find("ULTIMATE") != std::string::npos) tier = "ULTIMATE";
                else if (tier.find("GAME PASS") != std::string::npos || tier.find("GAMEPASS") != std::string::npos) tier = "GAME PASS";
                else if (tier.find("GOLD") != std::string::npos) tier = "GOLD";
                home_tier_->setText(tier.empty() ? "" : "  " + tier + "  ");
                home_tier_->setVisibility(tier.empty() ? brls::Visibility::GONE : brls::Visibility::VISIBLE);
            }
        }
    }
    gamerpic_loading_ = true;
    if (!lunar::platform::startNetworkWorker("account-picture", [this, alive = alive_, ctrl = ctrl_] {
        auto cancel = [alive] { return !alive->load() || lunar::platform::networkWorkersShuttingDown(); };
        const auto profile = ctrl->fetchDashboardAccount(api::AccountPage::Profile, cancel);
        if(!cancel()) ctrl->restoreOpenHistory(cancel);
        std::shared_ptr<const std::string> bytes;
        const auto picture = api::dashboardImageUrl(profile.picture);
        if (!cancel() && !picture.empty()) {
            api::HttpClient images;
            auto thumbnail = api::dashboardThumbnailUrl(picture);
            auto response = images.getSensitive(thumbnail, "Xbox gamerpic", {{"Accept", "image/png,image/jpeg"}}, cancel, 1024 * 1024);
            const auto jpeg = api::dashboardThumbnailUrl(picture, true);
            if (!cancel() && jpeg != thumbnail && jpeg != picture &&
                (response.network_error || response.status_code != 200 || !api::dashboardSupportedImage(response.body)))
                response = images.getSensitive(jpeg, "Xbox gamerpic JPEG", {{"Accept", "image/jpeg,image/png"}}, cancel, 1024 * 1024);
            if (!cancel() && thumbnail != picture && (response.network_error || response.status_code != 200 || !api::dashboardSupportedImage(response.body)))
                response = images.getSensitive(picture, "Xbox gamerpic fallback", {{"Accept", "image/png,image/jpeg"}}, cancel, 4 * 1024 * 1024);
            if (!cancel() && (response.network_error || response.status_code != 200 || !api::dashboardSupportedImage(response.body)))
                response = images.getSensitive(thumbnail.empty() ? picture : thumbnail, "Xbox gamerpic retry", {{"Accept", "image/png,image/jpeg"}}, cancel, 1024 * 1024);
            if (!response.network_error && response.status_code == 200 && api::dashboardSupportedImage(response.body)) {
                bytes = std::make_shared<const std::string>(std::move(response.body));
                ctrl->saveGamerpic(*bytes);
            }
        }
        if (!bytes) {
            auto cached = ctrl->cachedGamerpic();
            if (api::dashboardSupportedImage(cached))
                bytes = std::make_shared<const std::string>(std::move(cached));
        }
        brls::sync([this, alive, bytes, profile] {
            if (!alive->load()) return;
            gamerpic_loading_ = false;
            if (profile.available) {
                profile_ = profile;
                home_score_->setText(profile.gamerscore.empty() ? "" : formatGamerscore(profile.gamerscore));
                if (home_tier_) {
                    auto tier = profile.account_tier;
                    for (auto& c : tier) if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
                    if (tier.find("ULTIMATE") != std::string::npos) tier = "ULTIMATE";
                    else if (tier.find("GAME PASS") != std::string::npos || tier.find("GAMEPASS") != std::string::npos) tier = "GAME PASS";
                    else if (tier.find("GOLD") != std::string::npos) tier = "GOLD";
                    home_tier_->setText(tier.empty() ? "" : "  " + tier + "  ");
                    home_tier_->setVisibility(tier.empty() ? brls::Visibility::GONE : brls::Visibility::VISIBLE);
                }
            }
            if (!bytes) return;
            const int previous = avatar_->getTexture();
            avatar_->setFreeTexture(false);
            avatar_->setImageFromMem(reinterpret_cast<const unsigned char*>(bytes->data()),
                                     static_cast<int>(bytes->size()));
            if (avatar_->getTexture() > 0 && avatar_->getTexture() != previous) {
                avatar_->setFreeTexture(true);
                gamerpic_ = bytes;
                if(library_avatar_) {
                    library_avatar_->setFreeTexture(false);
                    library_avatar_->setImageFromMem(
                        reinterpret_cast<const unsigned char*>(bytes->data()),static_cast<int>(bytes->size()));
                    library_avatar_->setFreeTexture(true);
                }
            }
        });
    })) gamerpic_loading_ = false;
}

void MainActivity::onResume() {
    dashboard_active_=true;
    installStateCallback();
    refreshGamerpic();
    if (recent_dirty_ && !connecting_->load() && ctrl_->getState() != app::StreamState::Streaming &&
            ctrl_->getState() != app::StreamState::Connecting) {
        recent_dirty_ = false;
        if (home_->getVisibility() == brls::Visibility::VISIBLE) refreshShelf();
        else if (!apps_mode_) rebuildCloudList();
    }
}

void MainActivity::installStateCallback() {
    auto alive = alive_;
    auto* status = status_;
    ctrl_->setStateCallback([alive, status](app::StreamState state,
                                            const std::string& info) {
        brls::sync([alive, status, text = streamStateText(state, info)]() {
            if (!alive->load() || !status) return;
            status->setText(text);
        });
    });
}

void MainActivity::openImmersion() {
    std::vector<DashboardEntry> options;
    auto setting = [this,&options](const char* key, UiIcon icon, bool Immersion::*field) {
        auto label = brls::getStr(key) + "  ·  " + brls::getStr(immersion().*field ?
            "lunarnx/dashboard/feature_on" : "lunarnx/dashboard/feature_off");
        options.push_back({label,icon,[this,field] {
            auto next = immersion();
            next.*field = !(next.*field);
            if (writeDashboardText(app::dataPath("immersion.txt"),next.encode())) {
                immersion() = next;
                if (!next.sound) menuAudio().stop();
                if (!next.artwork) static_cast<GameArt*>(highlight_art_)->highlight("","");
            } else brls::Application::notify(brls::getStr("lunarnx/dashboard/save_failed"));
            openImmersion();
        }});
    };
    setting("lunarnx/dashboard/boot_intro",UiIcon::Resume,&Immersion::intro);
    setting("lunarnx/dashboard/menu_sound",UiIcon::Controller,&Immersion::sound);
    options.push_back({brls::getStr("lunarnx/dashboard/menu_volume")+"   "+std::to_string(immersion().volume*25)+"%",
        UiIcon::Settings,[this] {
            auto next=immersion();
            next.volume=next.volume%4+1;
            if(writeDashboardText(app::dataPath("immersion.txt"),next.encode())) {
                immersion()=next;
                menuAudio().play(Cue::Notify);
            } else brls::Application::notify(brls::getStr("lunarnx/dashboard/save_failed"));
            openImmersion();
        }});
    setting("lunarnx/dashboard/focus_art",UiIcon::Home,&Immersion::artwork);
    brls::Application::pushActivity(new DashboardMenu(brls::getStr("lunarnx/dashboard/immersion"),
        "Xphere",std::move(options)));
}

void MainActivity::openPower() {
    if (update_check_running_) { showUpdateScreen(); return; }
    std::vector<DashboardEntry> options{
        {brls::getStr("lunarnx/common/back"),UiIcon::Home,[]{}},
        {brls::getStr("lunarnx/dashboard/sleep_device"),UiIcon::Console,[this] {
            if (update_check_running_) { showUpdateScreen(); return; }
            menuAudio().stop();
            if (R_FAILED(appletRequestToSleep()))
                brls::Application::notify(brls::getStr("lunarnx/dashboard/sleep_manual"));
        }},
        {brls::getStr("lunarnx/dashboard/restart_app"),UiIcon::Recent,[this] {
            if (update_check_running_) { showUpdateScreen(); return; }
            const auto path = update_installed_ ? app::preferredUpdatePath(app::runningNroPath()) : app::runningNroPath();
            if (!app::existsFile(path) && pendingRelease().path!=path) {
                brls::Application::notify(brls::getStr("lunarnx/dashboard/restart_missing"));
                return;
            }
            releaseRestartPath() = path;
            brls::Application::quit();
        }},
        {brls::getStr("lunarnx/dashboard/exit_app"),UiIcon::SignOut,[this] {
            if (update_check_running_) { showUpdateScreen(); return; }
            brls::Application::quit();
        }}
    };
    brls::Application::pushActivity(new DashboardMenu(brls::getStr("lunarnx/dashboard/power"),
        "Xphere",std::move(options)));
}

namespace {
std::string openXblStatus(api::OpenXbl::State state) {
    using S=api::OpenXbl::State;
    const char* id="off";
    switch(state) {
        case S::Off: break;
        case S::Linked: id="linked"; break;
        case S::Saved: id="saved"; break;
        case S::Limited: id="limited"; break;
        case S::Rejected: id="rejected"; break;
        case S::WrongAccount: id="mismatch"; break;
        case S::Offline: id="offline"; break;
        case S::Storage: id="storage"; break;
        case S::XboxSession: id="session"; break;
        case S::XboxProfile: id="verify"; break;
        case S::InvalidProfile: id="invalid"; break;
        case S::Transport: id="network"; break;
        case S::Worker: id="worker"; break;
        case S::Partial: id="partial"; break;
    }
    return brls::getStr(std::string("lunarnx/dashboard/ox_")+id);
}
}

void MainActivity::openOpenXbl() {
    auto status=ctrl_->openXblState();
    std::vector<DashboardEntry> options{
        {brls::getStr("lunarnx/dashboard/ox_enter"),UiIcon::Account,[this] {
            SwkbdConfig config{};
            if(R_FAILED(swkbdCreate(&config,0))) {
                brls::Application::notify(brls::getStr("lunarnx/dashboard/ox_keyboard"));
                return;
            }
            swkbdConfigMakePresetPassword(&config);
            swkbdConfigSetHeaderText(&config,"OpenXBL");
            swkbdConfigSetGuideText(&config,brls::getStr("lunarnx/dashboard/ox_enter").c_str());
            swkbdConfigSetStringLenMax(&config,128);
            swkbdConfigSetDicFlag(&config,0);
            char input[512]{};
            const auto result=swkbdShow(&config,input,sizeof(input));
            swkbdClose(&config);
            if(R_SUCCEEDED(result) && input[0]) runOpenXblSync(input,false);
            std::fill(std::begin(input),std::end(input),0);
        }}
    };
    if(status!=api::OpenXbl::State::Off) {
        options.push_back({brls::getStr("lunarnx/dashboard/ox_sync"),UiIcon::Recent,[this] {
            runOpenXblSync("",false);
        }});
        options.push_back({brls::getStr("lunarnx/dashboard/ox_remove"),UiIcon::SignOut,[this] {
            auto* dialog=new brls::Dialog(brls::getStr("lunarnx/dashboard/ox_confirm"));
            dialog->addButton(brls::getStr("lunarnx/common/back"),[]{});
            dialog->addButton(brls::getStr("lunarnx/dashboard/ox_remove"),[this,alive=alive_] {
                if(alive->load()) runOpenXblSync("",true);
            });
            dialog->open();
        }});
    }
    brls::Application::pushActivity(new DashboardMenu("OpenXBL",openXblStatus(status),std::move(options)));
}

void MainActivity::runOpenXblSync(std::string key,bool remove) {
    if(open_sync_) {brls::Application::notify(brls::getStr("lunarnx/dashboard/ox_busy"));return;}
    open_sync_=true;
    auto alive=alive_;
    brls::Application::notify(brls::getStr("lunarnx/dashboard/ox_busy"));
    if(!lunar::platform::startNetworkWorker("openxbl-sync",[this,alive,ctrl=ctrl_,key=std::move(key),remove] {
        auto stop=[alive]{return !alive->load() || lunar::platform::networkWorkersShuttingDown();};
        if(stop()) return;
        using S=api::OpenXbl::State;
        const auto state=remove?(ctrl->disconnectOpenXbl()?S::Off:S::Storage):ctrl->syncOpenXbl(key,stop);
        if(stop()) return;
        brls::sync([this,alive,state] {
            if(!alive->load()) return;
            open_sync_=false;
            brls::Application::notify(openXblStatus(state));
            if(state==api::OpenXbl::State::Off || state==api::OpenXbl::State::Saved || state==api::OpenXbl::State::Partial) {
                gamerpic_.reset();
                profile_={};
                recent_dirty_=true;
                if(dashboard_active_) refreshGamerpic();
            }
        });
    })) {
        open_sync_=false;
        brls::Application::notify(openXblStatus(api::OpenXbl::State::Worker));
    }
}

void MainActivity::openDashboardSettings() {
    auto* settings=new ConsoleSettings();
    settings->portrait=gamerpic_;
    settings->user=ctrl_->getGamertag().empty()?"Xbox":ctrl_->getGamertag();
    auto entry=[this](const char* key,UiIcon icon,void (MainActivity::*method)()) {
        return DashboardEntry{brls::getStr(key),icon,[this,method]{(this->*method)();}};
    };
    const auto stream=entry("lunarnx/dashboard/stream",UiIcon::Controller,&MainActivity::openStreamSettings);
    const auto appearance=entry("lunarnx/dashboard/personalize",UiIcon::Home,&MainActivity::openAppearance);
    const auto experience=entry("lunarnx/dashboard/immersion",UiIcon::Console,&MainActivity::openImmersion);
    const auto home=entry("lunarnx/dashboard/home_preferences",UiIcon::Home,&MainActivity::openHomePreferences);
    const auto power=entry("lunarnx/dashboard/power",UiIcon::SignOut,&MainActivity::openPower);
    settings->sections={
        {brls::getStr("lunarnx/dashboard/section_general"),{appearance,stream,experience,power}},
        {brls::getStr("lunarnx/dashboard/section_account"),{
            entry("lunarnx/dashboard/profile",UiIcon::Account,&MainActivity::openProfile),
            entry("lunarnx/dashboard/manage_owned",UiIcon::Check,&MainActivity::openOwnedSettings),
            entry("lunarnx/dashboard/cloud_hours",UiIcon::Cloud,&MainActivity::openCloudPlaytime),
            {"OpenXBL",UiIcon::Link,[this]{openOpenXbl();}},
            entry("lunarnx/common/sign_out",UiIcon::SignOut,&MainActivity::confirmSignOut)}},
        {brls::getStr("lunarnx/dashboard/section_system"),{
            entry("lunarnx/dashboard/software_updates",UiIcon::Info,&MainActivity::openUpdateSettings),
            entry("lunarnx/dashboard/library_status",UiIcon::Library,&MainActivity::openLibraryStatus),power}},
        {brls::getStr("lunarnx/dashboard/section_preferences"),{home,experience,appearance,
            entry("lunarnx/dashboard/groups",UiIcon::Library,&MainActivity::openGroups)}},
        {brls::getStr("lunarnx/dashboard/section_access"),{
            {brls::getStr(dashboard_prefs_.motion?"lunarnx/dashboard/motion_on":"lunarnx/dashboard/motion_off"),
                UiIcon::Resume,[this]{auto next=dashboard_prefs_; next.motion=!next.motion; persistDashboard(next);}},
            {brls::getStr("lunarnx/dashboard/dim",std::to_string(dashboard_prefs_.dim)),UiIcon::Home,
                [this]{auto next=dashboard_prefs_; next.dim=(next.dim+20)%80; persistDashboard(next);}},
            {brls::getStr(large_covers_?"lunarnx/dashboard/compact":"lunarnx/dashboard/large"),UiIcon::Library,
                [this]{large_covers_=!large_covers_; saveLibraryPreferences(large_covers_,cloud_sort_);
                    density_tab_->setText(brls::getStr(large_covers_?"lunarnx/dashboard/compact":"lunarnx/dashboard/large"));
                    if(library_->getVisibility()==brls::Visibility::VISIBLE) rebuildCloudList();}},
            experience}}
    };
    brls::Application::pushActivity(settings);
}

void MainActivity::openCloudPlaytime() {
    brls::Application::pushActivity(new CloudPlaytimeActivity([this] {
        browse(CloudLibraryFilter::Catalog);
        refreshCurrentSource();
    }));
}

bool MainActivity::setMarkedOwned(const std::string& key, bool owned) {
    auto next=marked_owned_;
    if (owned) next.insert(key);
    else next.erase(key);
    if (ownership_user_.empty() || ownership_user_!=ctrl_->getGamertag() ||
        !validDashboardKey(key) || next.size()>4096 ||
        !saveDashboardCollection(dashboardPreferencesPath(ownership_user_)+".owned",next)) {
        brls::Application::notify(brls::getStr("lunarnx/dashboard/save_failed"));
        return false;
    }
    marked_owned_=std::move(next);
    if (home_->getVisibility()==brls::Visibility::VISIBLE)
        recent_dirty_=recent_dirty_ || channel_==HomeChannel::Owned;
    else if (!apps_mode_ && (cloud_filter_==CloudLibraryFilter::All || marked_only_)) recent_dirty_=true;
    return true;
}

void MainActivity::openOwnedSettings() {
    if (marked_owned_.empty()) {
        auto* dialog=new brls::Dialog(brls::getStr("lunarnx/dashboard/no_owned_games"));
        dialog->addButton(brls::getStr("lunarnx/common/back"),[]{});
        dialog->open();
        return;
    }
    auto* manager=new OwnershipSettings();
    std::set<std::string> missing=marked_owned_;
    for (const auto& game:ctrl_->getCloudTitles()) {
        auto key=cloudFavoriteKey(game);
        if (missing.erase(key)) manager->games.emplace_back(game.name.empty()?key:game.name,key);
    }
    for (const auto& key:missing) manager->games.emplace_back(key,key);
    std::sort(manager->games.begin(),manager->games.end());
    manager->checked=[this](const std::string& key){return marked_owned_.count(key)!=0;};
    manager->save=[this](const std::string& key,bool value){return setMarkedOwned(key,value);};
    brls::Application::pushActivity(manager);
}

void MainActivity::openLibraryStatus() {
    const auto titles=ctrl_->getCloudTitles();
    const auto owned=std::count_if(titles.begin(),titles.end(),[](const auto& title){
        return title.owned();
    });
    const auto state=fetching_cloud_->load()?"lunarnx/dashboard/library_sync_busy":
        !ctrl_->getCloudTitleFetchError().empty()?"lunarnx/dashboard/library_sync_failed":
        titles.empty()?"lunarnx/dashboard/library_sync_empty":"lunarnx/dashboard/library_sync_available";
    std::vector<DashboardEntry> options{
        {brls::getStr("lunarnx/dashboard/catalog_total",titles.size()),UiIcon::Cloud,[this]{browse(CloudLibraryFilter::Catalog);}},
        {brls::getStr("lunarnx/dashboard/manage_owned")+"  ·  "+std::to_string(marked_owned_.size()),UiIcon::Check,[this]{openOwnedSettings();}},
        {owned?brls::getStr("lunarnx/dashboard/owned_total",owned):brls::getStr("lunarnx/dashboard/ownership_unconfirmed"),UiIcon::Library,[this]{browse(CloudLibraryFilter::All);}},
        {brls::getStr("lunarnx/dashboard/cloud_hours_refresh"),UiIcon::Recent,[this]{browse(CloudLibraryFilter::Catalog);refreshCurrentSource();}}
    };
    using Check=app::StreamController::InventoryStatus;
    auto check=ctrl_->inventoryStatus();
    auto inventory=brls::getStr(check==Check::Checked?"lunarnx/dashboard/inventory_checked":
        check==Check::Partial?"lunarnx/dashboard/inventory_partial":
        check==Check::Cached?"lunarnx/dashboard/inventory_cached":"lunarnx/dashboard/inventory_failed");
    brls::Application::pushActivity(new DashboardMenu(brls::getStr("lunarnx/dashboard/library_status"),
        brls::getStr(state)+"   ·   "+inventory,std::move(options)));
}

void MainActivity::openUpdateSettings() {
    std::vector<DashboardEntry> options{
        {brls::getStr(update_installed_ ? "lunarnx/dashboard/update_restart_now" :
            update_check_running_ ? "lunarnx/dashboard/update_view_progress" : "lunarnx/dashboard/update_check"),
            UiIcon::Info,[this]{checkForUpdate();}},
        {brls::getStr(dashboard_prefs_.auto_update ? "lunarnx/dashboard/auto_on" : "lunarnx/dashboard/auto_off"),
            UiIcon::Settings,[this] {
                auto next=dashboard_prefs_; next.auto_update=!next.auto_update;
                persistDashboard(next);
                openUpdateSettings();
            }}
    };
    brls::Application::pushActivity(new DashboardMenu(brls::getStr("lunarnx/dashboard/software_updates"),
        std::string("Xphere v")+LUNARNX_VERSION,std::move(options)));
}

void MainActivity::openStreamSettings() {
    StreamSettingsSnapshot snapshot;
    snapshot.width = stream_width_;
    snapshot.height = stream_height_;
    snapshot.bitrate_kbps = stream_bitrate_kbps_;
    snapshot.preferred_game_language = preferred_game_language_;
    snapshot.video_backend = video_backend_;
    snapshot.post_process_mode = post_process_mode_;
    snapshot.dithering_enabled = dithering_enabled_;
    snapshot.vibration_enabled = vibration_enabled_;
    snapshot.rumble_strength_percent = rumble_strength_percent_;

    auto alive = alive_;
    brls::Application::pushActivity(
        new StreamSettingsActivity(
            ctrl_, snapshot,
            [this, alive](const StreamSettingsSnapshot& updated) {
                if (!alive->load()) return;
                const bool game_language_changed =
                    preferred_game_language_ != updated.preferred_game_language;
                stream_width_ = updated.width;
                stream_height_ = updated.height;
                stream_bitrate_kbps_ = updated.bitrate_kbps;
                preferred_game_language_ = updated.preferred_game_language;
                ctrl_->setPreferredGameLanguage(
                    resolvePreferredGameLanguage(preferred_game_language_));
                video_backend_ = updated.video_backend;
                post_process_mode_ = updated.post_process_mode;
                dithering_enabled_ = updated.dithering_enabled;
                vibration_enabled_ = updated.vibration_enabled;
                rumble_strength_percent_ = updated.rumble_strength_percent;
                if (status_) {
                    status_->setText(brls::getStr(
                        "lunarnx/main/settings_ready",
                        stream_height_,
                        stream::videoBackendOverlayName(video_backend_)));
                }
                if (game_language_changed) {
                    refreshCurrentSource();
                }
            }, StreamSettingsScope::Dashboard,
            [this, alive] { if (alive->load()) openAppearance(); },
            [this, alive] { if (alive->load()) confirmSignOut(); }),
        brls::TransitionAnimation::NONE);
}

void MainActivity::refreshCurrentSource() {
    if (fetching_cloud_->load()) return;

    lunar::diagnosticLog(
        "ui-main", "Find xCloud click has_credentials=%s cloud=%s fetching=%s",
        ctrl_->hasCredentials() ? "true" : "false",
        ctrl_->hasCloudAccess() ? "true" : "false",
        fetching_cloud_->load() ? "true" : "false");
    if (!ctrl_->hasCredentials()) {
        home_status_->setText(brls::getStr("lunarnx/main/sign_in_cloud"));
        home_status_->setVisibility(brls::Visibility::VISIBLE);
        return;
    }
    if (fetching_cloud_->exchange(true)) return;

    // Leave focus on a persistent control. A Guide or Settings overlay can
    // retain that focus while the network worker replaces game covers.
    if (shelf_->isChildFocused()) brls::Application::giveFocus(home_button_);
    covers_.clear();
    shelf_->clearViews();
    home_status_->setText(brls::getStr("lunarnx/main/loading_cloud"));
    home_status_->setVisibility(brls::Visibility::VISIBLE);
    setFetchControlsEnabled(false);
    setListLoading(
        ctrl_->hasCloudAccess()
            ? brls::getStr("lunarnx/main/loading_cloud_library")
            : brls::getStr("lunarnx/main/refreshing_cloud_access"),
        brls::getStr("lunarnx/main/cloud_fetch_detail"));

    auto alive = alive_;
    auto ctrl = ctrl_;
    auto fetching = fetching_cloud_;
    auto* self = this;
    bool started = lunar::platform::startNetworkWorker(
        "find-xcloud", [alive, ctrl, fetching, self]() {
            bool ok = ctrl->fetchCloudTitles(true);
            std::string error = ctrl->getCloudTitleFetchError();
            const bool used_cached_fallback = ok && !error.empty();
            const bool restored_cache = !ok && ctrl->restoreCloudTitlesFromCache();
            brls::sync([self, alive, fetching, ok, used_cached_fallback,
                        restored_cache,
                        error = std::move(error)]() {
                fetching->store(false);
                if (!alive->load()) return;
                self->setFetchControlsEnabled(true);
                lunar::diagnosticLog("ui-main", "Find xCloud UI update ok=%s",
                                     ok ? "true" : "false");

                if (ok || restored_cache) {
                    self->refreshCloudTitles();
                    if ((used_cached_fallback || restored_cache) &&
                        self->status_) {
                        self->status_->setText(brls::getStr(
                            "lunarnx/main/cloud_cache_refresh_failed"));
                    }
                } else {
                    if (self->status_) {
                        self->status_->setText(
                            brls::getStr("lunarnx/main/load_cloud_failed"));
                    }
                    self->setConsoleListMessage(
                        error.empty()
                            ? brls::getStr("lunarnx/main/cloud_entitlement_failed")
                            : error);
                }
            });
        });
    if (!started) {
        fetching_cloud_->store(false);
        setFetchControlsEnabled(true);
        if (status_) {
            status_->setText(brls::getStr("lunarnx/main/cloud_request_failed"));
        }
        setConsoleListMessage(brls::getStr("lunarnx/main/network_worker_failed"));
    }
}

void MainActivity::setConsoleListMessage(const std::string& message) {
    if (!console_list_) return;
    home_status_->setText(message);
    home_status_->setVisibility(brls::Visibility::VISIBLE);
    console_list_->setVisibility(brls::Visibility::VISIBLE);
    PosterLoader::instance().beginBatch();
    prepareConsoleListForReplacement(
        selectedCloudTab());

    const auto& p = uiPalette();
    auto* card = makeUiCard(brls::Axis::COLUMN);
    card->setHeight(160);
    card->setJustifyContent(brls::JustifyContent::CENTER);
    card->setAlignItems(brls::AlignItems::CENTER);

    auto* eyebrow = new brls::Label();
    eyebrow->setText(brls::getStr("lunarnx/main/cloud_section"));
    eyebrow->setFontSize(12);
    eyebrow->setHeight(28);
    eyebrow->setTextColor(p.accent);
    eyebrow->setHorizontalAlign(brls::HorizontalAlign::CENTER);
    card->addView(eyebrow);

    auto* label = new brls::Label();
    label->setText(message);
    label->setHeight(52);
    label->setWidth(820);
    label->setIsWrapping(true);
    label->setFontSize(16);
    label->setTextColor(p.text_muted);
    label->setHorizontalAlign(brls::HorizontalAlign::CENTER);
    card->addView(label);
    console_list_->addView(card);
}

void MainActivity::setListLoading(const std::string& title,
                                  const std::string& detail) {
    if (!console_list_) return;
    console_list_->setVisibility(brls::Visibility::VISIBLE);
    PosterLoader::instance().beginBatch();
    prepareConsoleListForReplacement(
        selectedCloudTab());

    const auto& p = uiPalette();
    auto* card = makeUiCard(brls::Axis::ROW);
    card->setHeight(168);
    card->setPadding(24, 30, 24, 30);
    card->setAlignItems(brls::AlignItems::CENTER);

    auto* spinner = new brls::ProgressSpinner();
    spinner->setWidth(76);
    spinner->setHeight(76);
    card->addView(spinner);

    auto* copy = new brls::Box(brls::Axis::COLUMN);
    copy->setGrow(1.0f);
    copy->setPadding(8, 0, 8, 28);

    auto* eyebrow = new brls::Label();
    eyebrow->setText(brls::getStr("lunarnx/main/cloud_section"));
    eyebrow->setFontSize(12);
    eyebrow->setTextColor(p.accent);
    copy->addView(eyebrow);

    auto* title_label = new brls::Label();
    title_label->setText(title);
    title_label->setFontSize(20);
    title_label->setTextColor(p.text);
    copy->addView(title_label);

    auto* detail_label = new brls::Label();
    detail_label->setText(detail);
    detail_label->setFontSize(13);
    detail_label->setTextColor(p.text_muted);
    copy->addView(detail_label);

    card->addView(copy);
    console_list_->addView(card);
}

void MainActivity::setFetchControlsEnabled(bool enabled) {
    const auto state = enabled
        ? brls::ButtonState::ENABLED
        : brls::ButtonState::DISABLED;
    if (refresh_btn_) refresh_btn_->setState(state);
    if (cloud_search_btn_) cloud_search_btn_->setState(state);
}

void MainActivity::prepareConsoleListForReplacement(brls::View* preferred_focus) {
    if (page_request_) page_request_->store(false);
    if (!console_list_) return;

    if (console_list_->isChildFocused()) {
        brls::View* stable_focus = preferred_focus;
        if (!stable_focus) {
            stable_focus = cloud_all_tab_;
        }
        if (stable_focus) brls::Application::giveFocus(stable_focus);
    }

    // Persistent controls can retain raw custom routes into the dynamic list.
    // Rewire them to persistent peers before any card is queued for deletion.
    wireVerticalGridNavigation({{refresh_btn_,cloud_search_btn_},
        {cloud_all_tab_,cloud_recent_tab_,cloud_new_tab_,favorites_tab_,play_later_tab_,catalog_tab_},
        {cloud_sort_btn_,ownership_filter_}});
    cloud_sort_btn_->setCustomNavigationRoute(brls::FocusDirection::LEFT,library_full_);
    apps_tab_->setCustomNavigationRoute(brls::FocusDirection::RIGHT,refresh_btn_);
    cloud_all_tab_->setCustomNavigationRoute(brls::FocusDirection::LEFT,library_full_);
    refresh_btn_->setCustomNavigationRoute(brls::FocusDirection::LEFT,library_full_);
    // Reset the empty-results button route before destroying that button.
    for(auto* tab : {cloud_all_tab_,cloud_recent_tab_,cloud_new_tab_,favorites_tab_,play_later_tab_,catalog_tab_})
        tab->setCustomNavigationRoute(brls::FocusDirection::DOWN,tab==cloud_all_tab_ || tab==cloud_recent_tab_ || tab==cloud_new_tab_ ? cloud_sort_btn_:ownership_filter_);

    console_list_->clearViews();
    cloud_more_btn_ = nullptr;
    cloud_prev_sentinel_ = nullptr;
    cloud_rendered_count_ = 0;
    cloud_navigation_rows_.clear();
}

void MainActivity::confirmSignOut() {
    auto* dialog = new brls::Dialog(
        brls::getStr("lunarnx/common/sign_out_confirm_message"));
    dialog->addButton(brls::getStr("lunarnx/common/cancel"), []() {});
    dialog->addButton(brls::getStr("lunarnx/common/sign_out"),
        [this]() { resetToAuthActivity(); });
    dialog->open();
}

void MainActivity::resetToAuthActivity() {
    if (fetching_cloud_->load()) {
        brls::Application::notify(brls::getStr("lunarnx/main/loading_cloud"));
        return;
    }
    if (signout_running_.exchange(true)) return;
    alive_->store(false);
    if (status_) status_->setText(brls::getStr("lunarnx/main/signing_out"));

    auto ctrl = ctrl_;
    bool started = lunar::platform::startNetworkWorker("sign-out", [ctrl]() {
        ctrl->signOut();
        brls::sync([]() {
            // Return from the Xbox account scope to platform selection.
            brls::Application::popActivity(brls::TransitionAnimation::NONE);
        });
    });
    if (!started) {
        alive_->store(true);
        signout_running_ = false;
        if (status_) {
            status_->setText(brls::getStr("lunarnx/main/sign_out_worker_failed"));
        }
    }
}



void MainActivity::updateRefreshButtonLabel() {
    refresh_btn_->setText(brls::getStr("lunarnx/main/refresh_library"));
    content_title_->setText(brls::getStr("lunarnx/dashboard/full_library"));
    content_subtitle_->setText(brls::getStr("lunarnx/dashboard/library_hint"));
}

void MainActivity::updateCloudSearchButtonLabel() {
    if (!cloud_search_btn_) return;
    cloud_search_btn_->setVisibility(brls::Visibility::VISIBLE);
    if (cloud_search_query_.empty()) {
        cloud_search_btn_->setText(brls::getStr("lunarnx/main/search_library"));
    } else {
        cloud_search_btn_->setText(
            brls::getStr("lunarnx/main/search_query", cloud_search_query_));
    }
}

void MainActivity::showAppsLibrary() {
    if (!console_list_) return;
    apps_mode_ = true;
    PosterLoader::instance().beginBatch();
    prepareConsoleListForReplacement(apps_tab_);
    scroll_frame_->setContentOffsetY(0, false);
    console_list_->setVisibility(brls::Visibility::VISIBLE);
    content_title_->setText(brls::getStr("lunarnx/dashboard/apps"));
    content_subtitle_->setText(brls::getStr("lunarnx/dashboard/library_hint"));
    updateCloudToolbar();
    const std::vector<DashboardEntry> entries{
        {brls::getStr("lunarnx/common/settings"), UiIcon::Settings, [this] { openDashboardSettings(); }},
        {brls::getStr("lunarnx/dashboard/personalize"), UiIcon::Home, [this] { openAppearance(); }},
        {brls::getStr("lunarnx/dashboard/profile"), UiIcon::Account, [this] { openProfile(); }},
        {brls::getStr("lunarnx/dashboard/guide"), UiIcon::Controller, [this] { openGuide(); }},
        {brls::getStr("lunarnx/dashboard/stream"), UiIcon::Console, [this] { openStreamSettings(); }},
        {brls::getStr("lunarnx/dashboard/catalog"), UiIcon::Cloud, [this] { openCatalog(); }}
    };
    brls::Box* row = nullptr;
    std::vector<std::vector<brls::View*>> routes;
    for (size_t i = 0; i < entries.size(); ++i) {
        if (i % 3 == 0) {
            row = new brls::Box(brls::Axis::ROW);
            row->setHeight(146);
            console_list_->addView(row);
            routes.push_back({});
        }
        const auto& entry = entries[i];
        auto* tile = makeSidebarButton(entry.label, false, entry.icon);
        tile->setWidth(280);
        tile->setHeight(132);
        tile->setMarginRight(12);
        tile->setBackgroundColor(uiPalette().card);
        tile->registerClickAction([action = entry.action](brls::View*) { action(); return true; });
        row->addView(tile);
        routes.back().push_back(tile);
    }
    wireVerticalGridNavigation(routes);
    if (!routes.empty()) {
        apps_tab_->setCustomNavigationRoute(brls::FocusDirection::RIGHT, routes.front().front());
        for(auto* tab:{cloud_all_tab_,cloud_recent_tab_,cloud_new_tab_,favorites_tab_,play_later_tab_,catalog_tab_})
            tab->setCustomNavigationRoute(brls::FocusDirection::DOWN,routes.front().front());
        for(auto* tile:routes.front()) tile->setCustomNavigationRoute(brls::FocusDirection::UP,cloud_all_tab_);
        for (const auto& r : routes) r.front()->setCustomNavigationRoute(brls::FocusDirection::LEFT, apps_tab_);
    }
    if (status_) status_->setText(brls::getStr("lunarnx/dashboard/apps"));
}

void MainActivity::updateCloudToolbar() {
    if (!cloud_toolbar_) return;
    library_tools_->setVisibility(apps_mode_?brls::Visibility::GONE:brls::Visibility::VISIBLE);
    ownership_filter_->setText(brls::getStr(marked_only_?"lunarnx/dashboard/marked_only":"lunarnx/dashboard/show_marked"));
    ownership_filter_->setBackgroundColor(marked_only_?uiPalette().accent_soft:uiPalette().card_muted);
    const auto update_tab = [this](brls::Button* tab, CloudLibraryFilter filter) {
        if (!tab) return;
        tab->setText(brls::getStr(cloudLibraryFilterKey(filter)));
        setSidebarButtonActive(tab, !apps_mode_ && cloud_filter_ == filter);
        tab->setHeight(42);
        tab->setCornerRadius(0);
        tab->setHighlightCornerRadius(0);
        tab->setBackgroundColor(nvgRGBA(0,0,0,0));
        tab->setBorderThickness(0);
        setSidebarTabStyle(tab, true);
    };
    update_tab(cloud_all_tab_, CloudLibraryFilter::All);
    update_tab(cloud_recent_tab_, CloudLibraryFilter::Recent);
    update_tab(cloud_new_tab_, CloudLibraryFilter::New);
    update_tab(favorites_tab_, CloudLibraryFilter::Favorites);
    update_tab(play_later_tab_, CloudLibraryFilter::PlayLater);
    update_tab(catalog_tab_, CloudLibraryFilter::Catalog);
    setSidebarButtonActive(apps_tab_, apps_mode_);
    setSidebarButtonActive(library_games_, !apps_mode_ && cloud_filter_==CloudLibraryFilter::Recent);
    setSidebarButtonActive(library_full_, !apps_mode_ && cloud_filter_!=CloudLibraryFilter::Recent);
    if (cloud_sort_btn_) {
        cloud_sort_btn_->setText(brls::getStr(
            "lunarnx/main/sort_by", brls::getStr(cloudLibrarySortKey(cloud_sort_))));
    }
}

void MainActivity::selectCloudTab(CloudLibraryFilter filter, bool focus_tab) {
    apps_mode_ = false;
    cloud_filter_ = filter;
    marked_only_=false;
    content_title_->setText(brls::getStr("lunarnx/dashboard/full_library"));
    brls::Button* selected = selectedCloudTab();
    if (focus_tab && selected) brls::Application::giveFocus(selected);
    cloud_visible_limit_ = 20;
    cloud_page_start_ = 0;
    rebuildCloudList();
}

void MainActivity::stepCloudTab(int direction) {
    const CloudLibraryFilter filters[] = {CloudLibraryFilter::All, CloudLibraryFilter::Recent,
        CloudLibraryFilter::New, CloudLibraryFilter::Favorites, CloudLibraryFilter::PlayLater, CloudLibraryFilter::Catalog};
    int index = 0;
    for (int i = 0; i < 6; ++i) if (cloud_filter_ == filters[i]) index = i;
    selectCloudTab(filters[(index + (direction < 0 ? 5 : 1)) % 6]);
}

void MainActivity::cycleCloudSort() {
    if (cloud_sort_btn_) brls::Application::giveFocus(cloud_sort_btn_);
    cloud_sort_ = nextCloudLibrarySort(cloud_sort_);
    saveLibraryPreferences(large_covers_, cloud_sort_);
    cloud_visible_limit_ = 20;
    cloud_page_start_ = 0;
    rebuildCloudList();
}

void MainActivity::loadMoreCloudTitles() {
    cloud_page_start_ += 20;
    cloud_visible_limit_ = cloud_page_start_ + 20;
    lunar::diagnosticLog("ui-main", "cloud next page start=%zu end=%zu",
                         cloud_page_start_, cloud_visible_limit_);
    rebuildCloudList();
    const size_t first_card_row = cloud_prev_sentinel_ ? 2 : 1;
    if (cloud_navigation_rows_.size() > first_card_row &&
        !cloud_navigation_rows_[first_card_row].empty()) {
        brls::Application::giveFocus(cloud_navigation_rows_[first_card_row][0]);
    }
}

void MainActivity::loadPreviousCloudTitles() {
    if (cloud_page_start_ == 0) return;
    cloud_page_start_ = cloud_page_start_ >= 20 ? cloud_page_start_ - 20 : 0;
    cloud_visible_limit_ = cloud_page_start_ + 20;
    lunar::diagnosticLog("ui-main", "cloud previous window start=%zu end=%zu",
                         cloud_page_start_, cloud_visible_limit_);
    rebuildCloudList();
    if (cloud_navigation_rows_.size() > 1) {
        auto& last_card_row = cloud_navigation_rows_.back();
        if (!last_card_row.empty()) brls::Application::giveFocus(last_card_row.back());
    }
}

brls::View* MainActivity::appendCloudCards(
    const std::vector<api::CloudTitle>& items, size_t start_index) {
    if (!console_list_ || start_index >= items.size()) return nullptr;

    std::set<std::string> new_ids;
    for (const auto& title : ctrl_->getNewCloudTitles()) {
        new_ids.insert(title.product_id.empty() ? title.title_id : title.product_id);
    }
    brls::View* first_new_card = nullptr;
    std::vector<api::CloudTitle> missing;
    std::vector<CloudGameCard*> cards;
    const size_t columns = large_covers_ ? 4 : 6;
    const int cover_size = large_covers_ ? 208 : 142;
    for (size_t start = start_index; start < items.size(); start += columns) {
        auto* row = new brls::Box(brls::Axis::ROW);
        row->setHeight(cover_size + 14);
        std::vector<brls::View*> navigation_row;
        const size_t end = std::min(start + columns, items.size());
        for (size_t index = start; index < end; ++index) {
            const auto& title = items[index];
            const std::string key = title.product_id.empty()
                ? title.title_id : title.product_id;
            auto* card = new CloudGameCard(
                title, new_ids.count(key) != 0, cloud_poster_batch_,
                [this](const lunar::api::CloudTitle& selected) {
                    openGameDetails(selected);
                }, cover_size, cloud_filter_ == CloudLibraryFilter::Catalog);
            if (!title.product_id.empty() && (title.image_url.empty() || title.name == title.title_id)) {
                missing.push_back(title); cards.push_back(card);
            }
            card->getFocusEvent()->subscribe([](brls::View*){ menuAudio().play(Cue::Move); });
            bindWallpaper(card, title);
            row->addView(card);
            navigation_row.push_back(card);
            if (!first_new_card) first_new_card = card;
        }
        console_list_->addView(row);
        cloud_navigation_rows_.push_back(std::move(navigation_row));
    }
    cloud_rendered_count_ = items.size();
    if (!missing.empty()) {
        if (page_request_) page_request_->store(false);
        page_request_ = std::make_shared<std::atomic<bool>>(true);
        auto request = page_request_;
        auto alive = alive_;
        auto ctrl = ctrl_;
        auto batch = cloud_poster_batch_;
        lunar::platform::startNetworkWorker("catalog-page", [request, alive, ctrl, batch,
                missing = std::move(missing), cards = std::move(cards)] {
            auto cancel = [request, alive] { return !request->load() || !alive->load() ||
                lunar::platform::networkWorkersShuttingDown(); };
            auto metadata = ctrl->hydrateCloudPage(missing, cancel);
            if (cancel()) return;
            brls::sync([request, alive, batch, cards, metadata = std::move(metadata)] {
                if (!request->load() || !alive->load() || PosterLoader::instance().currentBatch() != batch) return;
                for (auto* card : cards) for (const auto& item : metadata)
                    if (card->title().product_id == item.product_id) card->applyMetadata(item, batch);
            });
        });
    }
    return first_new_card;
}

void MainActivity::attachCloudMoreButton(size_t remaining) {
    if (!console_list_ || remaining == 0) return;
    (void) remaining;
    auto alive = alive_;
    cloud_more_btn_ = new CloudPageSentinel([this, alive]() {
        if (!alive->load()) return;
        loadMoreCloudTitles();
    });
    console_list_->addView(cloud_more_btn_);
    rewireCloudNavigation();
}

void MainActivity::attachCloudPreviousSentinel() {
    if (!console_list_ || cloud_page_start_ == 0) return;
    auto alive = alive_;
    cloud_prev_sentinel_ = new CloudPageSentinel([this, alive]() {
        if (!alive->load()) return;
        loadPreviousCloudTitles();
    });
    console_list_->addView(cloud_prev_sentinel_);
    cloud_navigation_rows_.push_back({cloud_prev_sentinel_});
}

void MainActivity::rewireCloudNavigation() {
    auto rows = cloud_navigation_rows_;
    if(rows.empty()) return;
    if (cloud_more_btn_) rows.push_back({cloud_more_btn_});
    rows.front()={cloud_sort_btn_,ownership_filter_};
    wireVerticalGridNavigation(rows);
    for(auto* tool : rows.front()) tool->setCustomNavigationRoute(brls::FocusDirection::UP,selectedCloudTab());
    // Enter the first actual game, skipping the previous-page sentinel.
    const size_t first = cloud_prev_sentinel_ ? 2 : 1;
    if (first >= cloud_navigation_rows_.size()) return;
    for(size_t i=0;i<rows.front().size();++i)
        rows.front()[i]->setCustomNavigationRoute(brls::FocusDirection::DOWN,
            rows[first][i==0?0:rows[first].size()-1]);
    auto* active = library_full_;
    for (size_t i = first; i < cloud_navigation_rows_.size(); ++i)
        rows[i].front()->setCustomNavigationRoute(brls::FocusDirection::LEFT, active);
}

void MainActivity::rebuildCloudList() {
    lunar::diagnosticLog("ui-main", "rebuildCloudList begin");
    if (!console_list_) {
        lunar::diagnosticLog("ui-main", "rebuildCloudList missing console_list");
        return;
    }

    if (apps_mode_) { showAppsLibrary(); return; }
    if (fetching_cloud_->load()) {
        updateCloudToolbar();
        setListLoading(brls::getStr("lunarnx/main/loading_cloud_library"),
                       brls::getStr("lunarnx/main/cloud_fetch_detail"));
        return;
    }
    cloud_poster_batch_ = PosterLoader::instance().beginBatch();
    brls::Button* selected_tab = selectedCloudTab();
    if (scroll_frame_) scroll_frame_->setContentOffsetY(0, false);
    prepareConsoleListForReplacement(selected_tab);
    cloud_navigation_rows_.push_back({cloud_sort_btn_,ownership_filter_});
    console_list_->setVisibility(brls::Visibility::VISIBLE);

    auto titles = ctrl_->getCloudTitles();
    auto recent = effectiveRecentTitles();
    auto newly = ctrl_->getNewCloudTitles();
    lunar::diagnosticLog("ui-main", "rebuildCloudList data all=%zu recent=%zu new=%zu",
                         titles.size(), recent.size(), newly.size());

    auto view_model = buildCloudLibraryViewModel(
        titles, recent, newly, cloud_search_query_, cloud_filter_, cloud_sort_,
        cloud_visible_limit_, favorites_, play_later_, marked_owned_, marked_only_);
    if (cloud_page_start_ >= view_model.total_matches) {
        cloud_page_start_ = 0;
        cloud_visible_limit_ = 20;
        view_model = buildCloudLibraryViewModel(
            titles, recent, newly, cloud_search_query_, cloud_filter_, cloud_sort_,
            cloud_visible_limit_, favorites_, play_later_, marked_owned_, marked_only_);
    }
    if (content_subtitle_) content_subtitle_->setText(brls::getStr(
        cloud_search_query_.empty()
            ? "lunarnx/main/library_count" : "lunarnx/main/search_count", view_model.total_matches));
    if (status_) status_->setText(brls::getStr(
        cloud_search_query_.empty()
            ? "lunarnx/main/library_count"
            : "lunarnx/main/search_count",
        view_model.total_matches));
    updateCloudToolbar();

    if (view_model.items.empty()) {
        if (cloud_filter_ == CloudLibraryFilter::All && cloud_search_query_.empty()) {

            if (status_) status_->setText("");
        }
        if (marked_only_) {
            setConsoleListMessage(brls::getStr("lunarnx/dashboard/marked_empty"));
            return;
        }
        setConsoleListMessage(cloud_search_query_.empty()
            ? brls::getStr(cloud_filter_ == CloudLibraryFilter::All ?
                (ctrl_->inventoryStatus()==app::StreamController::InventoryStatus::Checked
                    ? "lunarnx/dashboard/inventory_no_matches" : "lunarnx/dashboard/no_owned_games") : "lunarnx/main/no_cloud_titles")
            : brls::getStr("lunarnx/main/no_search_matches", cloud_search_query_));
        if (cloud_filter_ != CloudLibraryFilter::Catalog && (cloud_filter_ == CloudLibraryFilter::All || !cloud_search_query_.empty())) {
            auto* browse = makeSidebarButton(brls::getStr(cloudLibraryFilterKey(CloudLibraryFilter::Catalog)), true, UiIcon::Cloud);
            browse->setWidth(320);
            browse->setMarginTop(14);
            browse->registerClickAction([this](brls::View*) { selectCloudTab(CloudLibraryFilter::Catalog); return true; });
            console_list_->addView(browse);
            if(auto* selected=selectedCloudTab()) {
                for(auto* tool:{cloud_sort_btn_,ownership_filter_})
                    tool->setCustomNavigationRoute(brls::FocusDirection::DOWN,browse);
                browse->setCustomNavigationRoute(brls::FocusDirection::UP,cloud_sort_btn_);
                browse->setCustomNavigationRoute(brls::FocusDirection::LEFT,selected);
            }
        }
        return;
    }

    attachCloudPreviousSentinel();

    const size_t page_end = std::min(view_model.items.size(), cloud_page_start_ + 20);
    std::vector<api::CloudTitle> page_items(
        view_model.items.begin() + static_cast<std::ptrdiff_t>(cloud_page_start_),
        view_model.items.begin() + static_cast<std::ptrdiff_t>(page_end));
    appendCloudCards(page_items, 0);

    if (status_) status_->setText(brls::getStr("lunarnx/dashboard/page_range",
        cloud_page_start_ + 1, page_end, view_model.total_matches));
    if (view_model.total_matches > page_end) {
        attachCloudMoreButton(view_model.total_matches - page_end);
    } else {
        rewireCloudNavigation();
    }

    lunar::diagnosticLog("ui-main", "rebuildCloudList done");
}

void MainActivity::refreshCloudTitles() {
    if (home_->getVisibility() == brls::Visibility::VISIBLE) {
        refreshShelf();
        return;
    }
    if (!console_list_) {
        lunar::diagnosticLog("ui-main", "refreshCloudTitles missing console_list");
        return;
    }
    auto titles = ctrl_->getCloudTitles();
    lunar::diagnosticLog("ui-main", "refreshCloudTitles titles=%zu", titles.size());
    if (titles.empty()) {
        setConsoleListMessage(ctrl_->getCloudTitleFetchError().empty()
            ? brls::getStr("lunarnx/main/no_cloud_found")
            : ctrl_->getCloudTitleFetchError());
        return;
    }
    rebuildCloudList();
    lunar::diagnosticLog("ui-main", "refreshCloudTitles end");
}

void MainActivity::promptCloudSearch() {
    if (apps_mode_) selectCloudTab(CloudLibraryFilter::Catalog);
    // Swkbd on Switch; plain empty-clear if dialog cancelled.
    auto alive = alive_;
    brls::Application::getImeManager()->openForText(
        [this, alive](const std::string& text) {
            if (!alive->load()) return;
            cloud_search_query_ = text;
            // trim
            while (!cloud_search_query_.empty() &&
                   std::isspace(static_cast<unsigned char>(cloud_search_query_.front()))) {
                cloud_search_query_.erase(cloud_search_query_.begin());
            }
            while (!cloud_search_query_.empty() &&
                   std::isspace(static_cast<unsigned char>(cloud_search_query_.back()))) {
                cloud_search_query_.pop_back();
            }
            cloud_visible_limit_ = 20;
            cloud_page_start_ = 0;
            updateCloudSearchButtonLabel();
            refreshCloudTitles();
        },
        brls::getStr("lunarnx/main/search_ime_title"),
        brls::getStr("lunarnx/main/search_ime_hint"),
        64,
        cloud_search_query_,
        0);
}

void MainActivity::startCloudTitleStream(const api::CloudTitle& game) {
    const auto& title_id = game.title_id;
    const auto& title_name = game.name.empty() ? title_id : game.name;
    lunar::diagnosticLog("ui-main", "startCloudTitleStream begin id=%s name=%s",
                         title_id.c_str(), title_name.c_str());
    if (!status_) return;
    if (connecting_->exchange(true)) {
        lunar::diagnosticLog("ui-main", "xCloud Play ignored: startup already active");
        return;
    }
    const auto stream_state = ctrl_->getState();
    if (fetching_cloud_->load() || stream_state == app::StreamState::Connecting ||
        stream_state == app::StreamState::Streaming) {
        connecting_->store(false);
        return;
    }

    menuAudio().stop();
    if (page_request_) page_request_->store(false);
    PosterLoader::instance().beginBatch();

    status_->setText(brls::getStr("lunarnx/main/starting_xcloud", title_name));

    StreamLaunchRequest request;
    request.target = StreamLaunchTarget::CloudTitle;
    request.target_id = title_id;
    request.display_name = title_name;
    request.tile_url = game.image_url;
    request.hero_url = artworkSource(game.product_id, game.hero_url, game.image_url);
    request.width = stream_width_;
    request.height = stream_height_;
    request.bitrate_kbps = stream_bitrate_kbps_;
    request.options.video_backend = video_backend_;
    request.options.post_process_mode = post_process_mode_;
    request.options.dithering_enabled = dithering_enabled_;

    auto alive = alive_;
    auto connecting = connecting_;
    auto* status = status_;
    auto completion = [this, alive, connecting, status, title_name, game](
                          StreamLaunchResult result, const std::string& detail) {
        connecting->store(false);
        if (!alive->load() || !status) return;
        if (result == StreamLaunchResult::Started) {
            promoteRecentTitle(session_recents_, game);
            auto next = dashboard_prefs_;
            recordDashboardRecent(next, cloudFavoriteKey(game));
            persistDashboard(next);
            recent_dirty_ = true;
            status->setText(brls::getStr("lunarnx/main/streaming_title", title_name));
        } else if (result == StreamLaunchResult::Cancelled) {
            status->setText(brls::getStr("lunarnx/main/xcloud_cancelled"));
        } else {
            status->setText(detail.empty()
                ? brls::getStr("lunarnx/main/xcloud_failed", title_name)
                : brls::getStr("lunarnx/main/retry_detail", detail));
        }
    };

    brls::Application::pushActivity(
        new StreamLoadingActivity(ctrl_, std::move(request), std::move(completion)),
        brls::TransitionAnimation::NONE);
}

} // namespace lunar::ui
#endif
