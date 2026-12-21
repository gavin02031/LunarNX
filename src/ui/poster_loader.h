#pragma once

#include <cstdint>
#include <string>

#ifdef __SWITCH__
#include <borealis.hpp>
#endif

namespace lunar::ui {

// Serial poster loader: one download at a time, next starts after previous finishes.
class PosterLoader {
public:
    using BatchId = uint32_t;

    static PosterLoader& instance();

#ifdef __SWITCH__
    BatchId beginBatch();
    BatchId currentBatch();
    void load(brls::Image* view, const std::string& url, BatchId batch,
              bool landscape = false, const std::string& fallback = {});
    // A preview comes from RAM only. The full image uses the serial worker.
    void preview(brls::Image* view, const std::string& tile);
    void clear(brls::Image* view);
#endif
    void shutdown();
};

} // namespace lunar::ui
