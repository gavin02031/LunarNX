#ifdef __SWITCH__
#include "cloud_game_card.h"

#include "ui_style.h"
#include "cloud_library_model.h"

#include <utility>

namespace lunar::ui {

CloudGameCard::CloudGameCard(api::CloudTitle title, bool is_new,
                             PosterLoader::BatchId poster_batch,
                             SelectHandler on_select, int cover_size, bool catalog_mode)
    : brls::Box(brls::Axis::COLUMN), title_(std::move(title)) {
    const auto& palette = uiPalette();
    setWidth(cover_size);
    setHeight(cover_size);
    setMarginRight(14);
    setCornerRadius(5);
    setHighlightCornerRadius(6);
    setFocusable(!title_.title_id.empty() || !officialStoreUrl(title_.product_id).empty());
    setHideHighlightBackground(true);

    auto* image = image_ = new brls::Image();
    image->setWidth(cover_size);
    image->setHeight(cover_size);
    image->setCornerRadius(5);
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

void CloudGameCard::updateChrome(bool focused) {
    caption_->setVisibility(focused || title_.image_url.empty()
        ? brls::Visibility::VISIBLE : brls::Visibility::GONE);
}

} // namespace lunar::ui
#endif
