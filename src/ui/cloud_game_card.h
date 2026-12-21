#pragma once

#ifdef __SWITCH__
#include "../api/xbox_api_client.h"
#include "poster_loader.h"

#include <borealis.hpp>
#include <functional>

namespace lunar::ui {

class CloudGameCard : public brls::Box {
public:
    using SelectHandler = std::function<void(const api::CloudTitle&)>;

    CloudGameCard(api::CloudTitle title, bool is_new,
                  PosterLoader::BatchId poster_batch,
                  SelectHandler on_select, int cover_size = 176, bool catalog_mode = false);

    const api::CloudTitle& title() const { return title_; }
    void applyMetadata(const api::CloudTitle& metadata, PosterLoader::BatchId batch);
    void onFocusGained() override;
    void onFocusLost() override;

private:
    void updateChrome(bool focused);

    api::CloudTitle title_;
    brls::Label* caption_ = nullptr;
    brls::Image* image_ = nullptr;
};

} // namespace lunar::ui
#endif
