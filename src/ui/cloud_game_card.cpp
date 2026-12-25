#ifdef __SWITCH__
#include "cloud_game_card.h"

#include "ui_style.h"
#include "cloud_library_model.h"

#include <utility>
#include <algorithm>

namespace lunar::ui {

CloudGameCard::CloudGameCard(api::CloudTitle title, bool is_new,
                             PosterLoader::BatchId poster_batch,
                             SelectHandler on_select, int cover_size, bool catalog_mode)
    : brls::Box(brls::Axis::COLUMN), title_(std::move(title)) {
    const auto& palette = uiPalette();
    setWidth(cover_size);
    setHeight(cover_size);
    setMarginRight(10);
    setCornerRadius(8);
    setHighlightCornerRadius(8);
    setFocusable(!title_.title_id.empty() || !officialStoreUrl(title_.product_id).empty());
    setHideHighlight(true);

    auto* image = image_ = new brls::Image();
    image->setWidth(cover_size);
    image->setHeight(cover_size);
    image->setCornerRadius(8);
    image->setBackgroundColor(palette.surface_alt);
    image->setScalingType(brls::ImageScalingType::FIT);
    image->setImageFromRes("img/platform/xbox.png");
    addView(image);

    caption_ = new brls::Label();
    caption_->setText(title_.name.empty() ? title_.title_id : title_.name);
    caption_->setFontSize(17);
    caption_->setSingleLine(true);
    caption_->setHorizontalAlign(brls::HorizontalAlign::CENTER);
    caption_->setTextColor(palette.text);
    caption_->setBackgroundColor(nvgRGBA(0, 0, 0, 212));
    caption_->setWidth(cover_size);
    caption_->setHeight(38);
    caption_->setVerticalAlign(brls::VerticalAlign::CENTER);
    caption_->detach();
    caption_->setDetachedPosition(0, cover_size - 38);
    addView(caption_);
    if (catalog_mode) {
        auto* badge = makeMutedLabel(brls::getStr(api::cloudAccessKey(title_.access)), 12);
        badge->setTextColor(palette.text);
        badge->setBackgroundColor(nvgRGBA(0,0,0,210));
        badge->setHeight(22);
        badge->detach();
        badge->setDetachedPosition(5, 5);
        addView(badge);
    } else if (is_new && !title_.is_recent) {
        auto* badge = makeMutedLabel(brls::getStr("lunarnx/main/badge_new"), 13);
        badge->setTextColor(palette.text);
        badge->setBackgroundColor(palette.accent_soft);
        badge->setHeight(24);
        badge->detach();
        badge->setDetachedPosition(8, 8);
        addView(badge);
    }

    if (!title_.image_url.empty()) {
        PosterLoader::instance().load(image, title_.image_url, poster_batch);
    }

    registerClickAction([this, on_select = std::move(on_select)](brls::View*) {
        if (on_select) on_select(title_);
        return true;
    });
    updateChrome(false);
}

void CloudGameCard::applyMetadata(const api::CloudTitle& metadata, PosterLoader::BatchId batch) {
    if (metadata.product_id != title_.product_id) return;
    if (!metadata.name.empty()) { title_.name = metadata.name; caption_->setText(title_.name); }
    if (!metadata.publisher.empty()) title_.publisher = metadata.publisher;
    if (!metadata.hero_url.empty()) title_.hero_url = metadata.hero_url;
    if (!metadata.description.empty()) title_.description = metadata.description;
    if (!metadata.genre.empty()) title_.genre = metadata.genre;
    if (!metadata.xbox_title_id.empty()) title_.xbox_title_id=metadata.xbox_title_id;
    if (!metadata.image_url.empty() && metadata.image_url != title_.image_url) {
        title_.image_url = metadata.image_url;
        PosterLoader::instance().load(image_, title_.image_url, batch);
        // Don't mutate layout or focus while the page is being hydrated.
    }
}

void CloudGameCard::onFocusGained() {
    brls::Box::onFocusGained();
    updateChrome(true);
}

void CloudGameCard::onFocusLost() {
    brls::Box::onFocusLost();
    updateChrome(false);
}

void CloudGameCard::draw(NVGcontext* vg,float x,float y,float w,float h,brls::Style style,brls::FrameContext* ctx) {
    const auto now=std::chrono::steady_clock::now();
    const float dt=std::chrono::duration<float>(now-last_).count();
    last_=now;
    if(w<=0 || h<=0) return;
    const float goal=focused_?1.f:0.f;
    lift_+=(goal-lift_)*(dashboardMotionEnabled()?std::min(1.f,dt*20.f):1.f);
    auto paintBadges=[&](float left, float top, float width, float height) {
        nvgBeginPath(vg); nvgRoundedRect(vg, left+6, top+height-24, 28, 18, 4);
        nvgFillColor(vg, nvgRGBA(8,8,10,210)); nvgFill(vg);
        nvgFontFace(vg, uiFontFace()); nvgFontSize(vg, 10);
        nvgFillColor(vg, nvgRGB(255,255,255));
        nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgText(vg, left+20, top+height-15, "X|S", nullptr);
        nvgBeginPath(vg); nvgRoundedRect(vg, left+width-26, top+height-24, 20, 18, 4);
        nvgFillColor(vg, nvgRGBA(8,8,10,210)); nvgFill(vg);
        nvgStrokeColor(vg, nvgRGB(255,255,255)); nvgStrokeWidth(vg, 1.4f);
        nvgBeginPath(vg);
        nvgMoveTo(vg, left+width-22, top+height-12);
        nvgBezierTo(vg, left+width-24, top+height-16, left+width-20, top+height-20, left+width-16, top+height-18);
        nvgBezierTo(vg, left+width-14, top+height-22, left+width-8, top+height-20, left+width-8, top+height-15);
        nvgBezierTo(vg, left+width-5, top+height-14, left+width-6, top+height-10, left+width-10, top+height-10);
        nvgLineTo(vg, left+width-22, top+height-10);
        nvgStroke(vg);
    };
    if(!focused_ && lift_<.005f) {
        Box::draw(vg,x,y,w,h,style,ctx);
        paintBadges(x,y,w,h);
        return;
    }
    // Zoom inside the existing gutters. Controller hit boxes stay stationary.
    const float pad=dashboardMotionEnabled()?std::min(3.f,w*.023f)*lift_:0.f;
    nvgSave(vg);
    nvgTranslate(vg,x-pad,y-pad);
    nvgScale(vg,1+2*pad/w,1+2*pad/h);
    nvgTranslate(vg,-x,-y);
    Box::draw(vg,x,y,w,h,style,ctx);
    nvgRestore(vg);
    paintBadges(x-pad, y-pad, w+2*pad, h+2*pad);
    if(!focused_) return;
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x-pad, y-pad+h+2*pad-40, w+2*pad, 40, 8);
    nvgFillPaint(vg, nvgLinearGradient(vg, x, y+h-40, x, y+h,
        nvgRGBA(0,0,0,0), nvgRGBA(0,0,0,210)));
    nvgFill(vg);
    if (caption_) {
        nvgFontFace(vg, uiFontFace());
        nvgFontSize(vg, 14);
        nvgFillColor(vg, nvgRGB(255,255,255));
        nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgSave(vg);
        nvgIntersectScissor(vg, x-pad+8, y-pad+h+2*pad-36, w+2*pad-16, 32);
        const auto label = ellipsizeToWidth(vg, title_.name.empty() ? title_.title_id : title_.name, w+2*pad-20);
        nvgText(vg, x + w*.5f, y + h - 16, label.c_str(), nullptr);
        nvgRestore(vg);
    }
    drawXboxAccentFocusRing(vg, x-pad, y-pad, w+2*pad, h+2*pad, 8.f);
}

void CloudGameCard::updateChrome(bool focused) {
    focused_=focused;
    caption_->setVisibility(brls::Visibility::GONE);
}

} // namespace lunar::ui
#endif
