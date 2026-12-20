#pragma once
#ifdef __SWITCH__

#include <borealis.hpp>
#include <chrono>

namespace lunar::ui {

class PlatformActivity : public brls::Activity {
public:
    PlatformActivity();

    brls::View* createContentView() override;
    void onResume() override;
    void openXbox();

private:
    std::chrono::steady_clock::time_point exit_navigation_ready_at_{};
};

} // namespace lunar::ui
#endif
