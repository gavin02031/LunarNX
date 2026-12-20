#ifdef __SWITCH__
#include "cloud_game_card.h"

#include "ui_style.h"

#include <utility>

namespace lunar::ui {

CloudGameCard::CloudGameCard(api::CloudTitle title, bool is_new,
                             PosterLoader::BatchId poster_batch,
                             SelectHandler on_select)
    : brls::Box(brls::Axis::COLUMN), title_(std::move(title)) {
    const auto& palette = uiPalette();
    setWidth(220);
    setHeight(220);
    setMarginRight(16);
    setCornerRadius(5);
    setHighlightCornerRadius(6);
    setFocusable(!title_.title_id.empty());
    setHideHighlightBackground(true);

    auto* image = new brls::Image();
    image->setWidth(220);
    image->setHeight(220);
    image->setCornerRadius(5);
    image->setBackgroundColor(palette.surface_alt);
    image->setScalingType(brls::ImageScalingType::FILL);
    image->setImageFromRes("img/platform/xbox.png");
    addView(image);

    caption_ = new brls::Label();
    caption_->setText(title_.name.empty() ? title_.title_id : title_.name);
    caption_->setFontSize(17);
    caption_->setSingleLine(true);
    caption_->setHorizontalAlign(brls::HorizontalAlign::CENTER);
    caption_->setTextColor(palette.text);
    caption_->setBackgroundColor(nvgRGBA(0, 0, 0, 212));
    caption_->setWidth(220);
    caption_->setHeight(38);
    caption_->setVerticalAlign(brls::VerticalAlign::CENTER);
    caption_->detach();
    caption_->setDetachedPosition(0, 182);
    addView(caption_);
    if (is_new && !title_.is_recent) {
        auto* badge = makeMutedLabel(brls::getStr("lunarnx/main/badge_new"), 13);
        badge->setTextColor(palette.text);
        badge->setBackgroundColor(nvgRGBA(10, 73, 23, 240));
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

void CloudGameCard::onFocusGained() {
    brls::Box::onFocusGained();
    updateChrome(true);
}

void CloudGameCard::onFocusLost() {
    brls::Box::onFocusLost();
    updateChrome(false);
}

void CloudGameCard::updateChrome(bool focused) {
    caption_->setVisibility(focused || title_.image_url.empty()
        ? brls::Visibility::VISIBLE : brls::Visibility::GONE);
}

} // namespace lunar::ui
#endif
