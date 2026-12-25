#pragma once
#ifdef __SWITCH__
#include "poster_loader.h"
#include "ui_style.h"
#include <algorithm>
#include <chrono>

namespace lunar::ui {

// The small cached cover is visible while the full-size key art loads.
// Both images belong to the view tree and follow PosterLoader's lifetime rules.
class GameArt final : public brls::Box {
public:
    explicit GameArt(bool wallpaper) : Box(brls::Axis::COLUMN), wallpaper_(wallpaper) {
        setWidth(brls::Application::ORIGINAL_WINDOW_WIDTH);
        setHeight(brls::Application::ORIGINAL_WINDOW_HEIGHT);
        // Borealis inserts normal siblings at the Yoga child count. Detached
        // backgrounds end up painted last, obscuring Home and launch controls.
        setPositionType(brls::PositionType::ABSOLUTE);
        setPositionLeft(0);
        setPositionTop(0);
    }

    void load(const std::string& tile, const std::string& hero, PosterLoader::BatchId batch) {
        const auto& source = hero.empty() ? tile : hero;
        if (full_ && source == source_ && full_->getTexture() > 0) return;
        clearViews();
        preview_ = full_ = nullptr;
        source_ = source;
        if (source.empty()) return;
        auto image = [this]() {
            auto* view = new brls::Image();
            view->setVisibility(brls::Visibility::GONE);
            addView(view);
            return view;
        };
        preview_ = image();
        full_ = image();
        auto& loader = PosterLoader::instance();
        loader.preview(preview_, tile);
        loader.load(full_, source, batch, true, tile);
    }

    // Independent temporary layer. A fresh image isolates late worker replies
    // from the next selection, even when both are in the same poster batch.
    void highlight(const std::string& tile, const std::string& hero) {
        if (focus_) PosterLoader::instance().clear(focus_);
        clearViews();
        focus_ = nullptr;
        waiting_ = false;
        if (hero.empty()) return;
        focus_ = new brls::Image();
        focus_->setVisibility(brls::Visibility::GONE);
        addView(focus_);
        source_ = hero;
        fallback_ = tile;
        waiting_ = true;
        ready_ = false;
        due_ = Clock::now() + std::chrono::milliseconds(240);
    }

    void loadLocal() {
        if (source_ == kLocalWallpaper && full_ && full_->getTexture() > 0) return;
        clearViews(); preview_ = full_ = nullptr; source_ = kLocalWallpaper;
        const auto bytes = readDashboardWallpaper();
        if (bytes.empty()) return;
        full_ = new brls::Image(); full_->setVisibility(brls::Visibility::GONE); addView(full_);
        full_->setImageFromMem(reinterpret_cast<const unsigned char*>(bytes.data()),static_cast<int>(bytes.size()));
        if(full_->getTexture()>0) full_->setFreeTexture(true);
    }
    bool hasArtwork() const {
        return (full_ && full_->getTexture() > 0) || (preview_ && preview_->getTexture() > 0);
    }

    void draw(NVGcontext* vg, float x, float y, float w, float h,
              brls::Style, brls::FrameContext*) override {
        int texture = full_ ? full_->getTexture() : 0;
        if (texture <= 0 && preview_) texture = preview_->getTexture();
        float opacity = 1.f;
        if (focus_) {
            auto now = Clock::now();
            if (waiting_ && now >= due_) {
                waiting_ = false;
                auto& loader = PosterLoader::instance();
                loader.load(focus_,source_,loader.currentBatch(),true,fallback_);
            }
            texture = focus_->getTexture();
            if (texture > 0 && dashboardMotionEnabled()) {
                if (!ready_) { ready_ = true; due_ = now; }
                opacity = std::min(1.f,std::chrono::duration<float>(now-due_).count()/.24f);
            }
        }
        if (texture <= 0 && wallpaper_) return;
        nvgSave(vg);
        if (focus_) nvgGlobalAlpha(vg,opacity);
        nvgBeginPath(vg);
        nvgRect(vg, x, y, w, h);
        int iw = 0, ih = 0;
        if (texture > 0) nvgImageSize(vg, texture, &iw, &ih);
        if (iw > 0 && ih > 0) {
            const float scale = std::max(w / iw, h / ih);
            nvgFillPaint(vg, nvgImagePattern(vg, x + (w-iw*scale)/2,
                y + (h-ih*scale)/2, iw*scale, ih*scale, 0, texture, 1));
        } else {
            nvgFillPaint(vg, nvgLinearGradient(vg, x, y, x+w, y+h,
                uiPalette().accent_soft, uiPalette().background));
        }
        nvgFill(vg);
        nvgFillPaint(vg, nvgLinearGradient(vg, x, y, x, y+(wallpaper_ ? 176.f : h*.22f),
            nvgRGBA(8,8,10,wallpaper_ ? 214 : 28), nvgRGBA(8,8,10,0)));
        nvgFill(vg);
        if (wallpaper_) {
            nvgFillPaint(vg, nvgLinearGradient(vg, x, y, x, y+72.f,
                nvgRGBA(0,0,0,118), nvgRGBA(0,0,0,0)));
            nvgFill(vg);
        }
        nvgFillPaint(vg, nvgLinearGradient(vg, x, y+h*(wallpaper_ ? .50f : .70f), x, y+h,
            nvgRGBA(0,0,0,0), nvgRGBA(8,8,10,wallpaper_ ? 204 : 210)));
        nvgFill(vg);
        if (wallpaper_) {
            nvgFillPaint(vg, nvgLinearGradient(vg, x, y, x+w*.10f, y,
                nvgRGBA(0,0,0,48), nvgRGBA(0,0,0,0)));
            nvgFill(vg);
            nvgFillPaint(vg, nvgLinearGradient(vg, x+w, y, x+w*.90f, y,
                nvgRGBA(0,0,0,48), nvgRGBA(0,0,0,0)));
            nvgFill(vg);
        }
        if (wallpaper_ && dashboardDimPercent() > 0) {
            nvgFillColor(vg, nvgRGBA(0,0,0, dashboardDimPercent()*255/100));
            nvgFill(vg);
        }
        nvgRestore(vg);
    }
private:
    using Clock = std::chrono::steady_clock;
    Clock::time_point due_{};
    bool waiting_ = false, ready_ = false;
    brls::Image* focus_ = nullptr;
    std::string fallback_;
    bool wallpaper_;
    std::string source_;
    brls::Image* preview_ = nullptr;
    brls::Image* full_ = nullptr;
};

} // namespace lunar::ui
#endif
