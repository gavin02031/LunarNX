#pragma once
#ifdef __SWITCH__
#include "poster_loader.h"
#include "ui_style.h"
#include <algorithm>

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
        if (texture <= 0 && wallpaper_) return;
        nvgSave(vg);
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
        nvgFillPaint(vg, nvgLinearGradient(vg, x, y, x, y+h*(wallpaper_ ? .46f : .32f),
            nvgRGBA(0,0,0,wallpaper_ ? 204 : 35), nvgRGBA(0,0,0,0)));
        nvgFill(vg);
        nvgFillPaint(vg, nvgLinearGradient(vg, x, y+h*(wallpaper_ ? .3f : .62f), x, y+h,
            nvgRGBA(0,0,0,0), nvgRGBA(0,0,0,225)));
        nvgFill(vg);
        if (wallpaper_ && dashboardDimPercent() > 0) {
            nvgFillColor(vg, nvgRGBA(0,0,0, dashboardDimPercent()*255/100));
            nvgFill(vg);
        }
        nvgRestore(vg);
    }
private:
    bool wallpaper_;
    std::string source_;
    brls::Image* preview_ = nullptr;
    brls::Image* full_ = nullptr;
};

} // namespace lunar::ui
#endif
