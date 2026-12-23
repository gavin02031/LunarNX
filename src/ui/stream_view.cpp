#ifdef __SWITCH__
#include "stream_view.h"
#include "main_activity.h"
#include "button_mapping_activity.h"
#include "stream_overlay.h"
#include "perf_overlay.h"
#include "stream_settings_activity.h"
#include "ui_style.h"
#include "../diagnostics.h"
#include "../platform/network_worker.h"
#include "../stream/media_pipeline.h"
#include "../stream/software_video_frame.h"
#include <switch.h>
#include <algorithm>
#include <chrono>
#include <exception>
#include <sstream>
#include <utility>

namespace lunar::ui {
namespace {

u64 heldButtons() {
    PadState pad{};
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);
    padUpdate(&pad);
    return padGetButtons(&pad);
}

constexpr float kQuickMenuEdgeWidth = 96.0f;
constexpr float kQuickMenuSwipeDistance = 120.0f;
constexpr auto kQuickDisconnectConfirmWindow = std::chrono::seconds(3);
constexpr auto kSlowStreamStopThreshold = std::chrono::seconds(3);

class SoftwareVideoView : public brls::View {
public:
    ~SoftwareVideoView() override {
        if (nvg_image_ >= 0) {
            nvgDeleteImage(brls::Application::getNVGContext(), nvg_image_);
            nvg_image_ = -1;
        }
    }

    void draw(NVGcontext* vg,
              float x,
              float y,
              float width,
              float height,
              brls::Style style,
              brls::FrameContext* ctx) override {
        (void)style;
        (void)ctx;

        nvgBeginPath(vg);
        nvgRect(vg, x, y, width, height);
        nvgFillColor(vg, nvgRGBA(0, 0, 0, 255));
        nvgFill(vg);

        auto frame = stream::SoftwareVideoFrameSink::instance().snapshot();
        if (frame.empty()) return;

        if (nvg_image_ < 0 ||
            frame.width != image_width_ ||
            frame.height != image_height_) {
            if (nvg_image_ >= 0) {
                nvgDeleteImage(vg, nvg_image_);
            }
            nvg_image_ = nvgCreateImageRGBA(vg,
                                            frame.width,
                                            frame.height,
                                            0,
                                            frame.rgba.data());
            image_width_ = frame.width;
            image_height_ = frame.height;
            last_generation_ = frame.generation;
        } else if (last_generation_ != frame.generation) {
            nvgUpdateImage(vg, nvg_image_, frame.rgba.data());
            last_generation_ = frame.generation;
        }

        if (nvg_image_ < 0) return;

        const float scale = std::min(width / static_cast<float>(frame.width),
                                     height / static_cast<float>(frame.height));
        const float draw_w = static_cast<float>(frame.width) * scale;
        const float draw_h = static_cast<float>(frame.height) * scale;
        const float draw_x = x + (width - draw_w) * 0.5f;
        const float draw_y = y + (height - draw_h) * 0.5f;
        NVGpaint image = nvgImagePattern(vg,
                                         draw_x,
                                         draw_y,
                                         draw_w,
                                         draw_h,
                                         0.0f,
                                         nvg_image_,
                                         1.0f);
        nvgBeginPath(vg);
        nvgRect(vg, draw_x, draw_y, draw_w, draw_h);
        nvgFillPaint(vg, image);
        nvgFill(vg);
    }

private:
    int nvg_image_ = -1;
    int image_width_ = 0;
    int image_height_ = 0;
    uint64_t last_generation_ = 0;
};

class HardwareVideoView : public brls::View {
public:
    HardwareVideoView(std::shared_ptr<app::IStreamRuntime> runtime,
                      std::shared_ptr<std::atomic<bool>> terminal_stop)
        : runtime_(std::move(runtime)), terminal_stop_(std::move(terminal_stop)) {}

    void draw(NVGcontext*, float, float, float, float,
              brls::Style, brls::FrameContext*) override {
        // The stopping overlay leaves this view in the tree. Stop presenting
        // before its worker begins tearing down the runtime.
        if (terminal_stop_->load()) return;
        runtime_->presentVideoFrame();
    }

private:
    std::shared_ptr<app::IStreamRuntime> runtime_;
    std::shared_ptr<std::atomic<bool>> terminal_stop_;
};


}

StreamView::StreamView(std::shared_ptr<app::IStreamRuntime> runtime, brls::Box* artwork)
    : runtime_(std::move(runtime)), artwork_(artwork) {
    brls::Application::getPlatform()->disableScreenDimming(true);
    focus_subscription_ =
        brls::Application::getWindowFocusChangedEvent()->subscribe(
            [this](bool focused) { handleWindowFocusChanged(focused); });
}

StreamView::~StreamView() {
    alive_->store(false);
    capture_hint_ = nullptr;
    setCaptureShortcutEnabled(false);
    if (capture_hook_registered_) appletUnhook(&capture_hook_);
    terminal_stop_->store(true);
    lifecycle_generation_->invalidate();
    runtime_->setVideoPresentationSuspended(false);
    runtime_->requestStop();
    running_ = false;
    brls::Application::getWindowFocusChangedEvent()->unsubscribe(
        focus_subscription_);
    brls::Application::getPlatform()->disableScreenDimming(false);
    runtime_->inputRouter().setOwner(input::StreamInputOwner::Game);
    if (update_thread_.joinable()) update_thread_.join();
    if (!stop_started_.load()) {
        auto runtime = runtime_;
        lunar::platform::startNetworkWorker("stop-stream-fallback", [runtime]() {
            runtime->stopStream(false);
        });
    }
}

// libnx delivers the short-press notification through the normal applet loop.
void StreamView::onAppletHook(AppletHookType type, void* param) {
    if (type != AppletHookType_OnCaptureButtonShortPressed) return;
    auto* self = static_cast<StreamView*>(param);
    auto alive = self->alive_;
    brls::sync([self, alive]() {
        if (!alive->load() || !self->capture_shortcut_enabled_ ||
            self->child_activity_visible_ || self->backgrounded_.load() ||
            self->foreground_recovery_running_.load() ||
            self->exit_pending_.load() || self->terminal_stop_->load()) return;
        self->setQuickMenuVisible(!self->quick_menu_visible_);
    });
}

void StreamView::setCaptureShortcutEnabled(bool enabled) {
    if (enabled && (!capture_hook_registered_ || !quick_menu_ ||
        terminal_stop_->load() || child_activity_visible_ || backgrounded_.load() ||
        foreground_recovery_running_.load())) return;
    if (capture_shortcut_enabled_ != enabled) {
        const Result rc = appletSetRequiresCaptureButtonShortPressedMessage(enabled);
        if (R_SUCCEEDED(rc)) capture_shortcut_enabled_ = enabled;
        else lunar::diagnosticLog("stream-view", "Capture shortcut request failed: 0x%x",
                                  static_cast<unsigned>(rc));
    }
    if (capture_hint_) capture_hint_->setText(brls::getStr(capture_shortcut_enabled_
        ? "lunarnx/stream/menu_capture_hint" : "lunarnx/stream/menu_close_hint"));
}

void StreamView::handleWindowFocusChanged(bool focused) {
    lunar::diagnosticLog("stream-view", "window focus changed focused=%s",
                         focused ? "true" : "false");
    if (!focused) {
        backgrounded_ = true;
        setCaptureShortcutEnabled(false);
        updateInputOwnership();
        return;
    }

    if (!backgrounded_.load()) return;
    if (terminal_stop_->load() || stop_started_.load()) return;
    if (foreground_recovery_running_.exchange(true)) return;
    backgrounded_ = false;

    auto runtime = runtime_;
    auto alive = alive_;
    auto terminal_stop = terminal_stop_;
    auto lifecycle_generation = lifecycle_generation_;
    const auto recovery_ticket = lifecycle_generation->capture();
    auto cancelled = [terminal_stop, lifecycle_generation, recovery_ticket]() {
        return terminal_stop->load() ||
            !lifecycle_generation->isCurrent(recovery_ticket);
    };
    const bool started = lunar::platform::startNetworkWorker(
        "resume-stream", [this, runtime, alive, cancelled]() {
            const bool recovered = !cancelled() &&
                runtime->resumeAfterForeground(cancelled);
            brls::sync([this, runtime, alive, cancelled, recovered]() {
                if (!alive->load() || cancelled()) return;
                foreground_recovery_running_ = false;
                if (recovered) {
                    setCaptureShortcutEnabled(true);
                    updateInputOwnership();
                    brls::Application::notify(
                        brls::getStr("lunarnx/stream/resumed"));
                    return;
                }
                lunar::diagnosticLog("stream-view",
                                     "foreground stream recovery failed");
                brls::Application::notify(
                    brls::getStr("lunarnx/stream/resume_failed"));
                stopAndReturn();
            });
        });
    if (!started) {
        foreground_recovery_running_ = false;
        stopAndReturn();
    }
}

brls::View* StreamView::createContentView() {
    const auto& p = uiPalette();
    auto* root = new brls::Box(brls::Axis::COLUMN);
    content_root_ = root;
    root->setFocusable(true);
    root->setHideHighlight(true);

    // Touch shortcut inspired by XStreaming's in-stream options menu. A
    // leftward swipe beginning at the right edge opens it; a rightward swipe
    // closes it without consuming a controller button used by the game.
    root->addGestureRecognizer(new brls::PanGestureRecognizer(
        [this](brls::PanGestureStatus status, brls::Sound*) {
            if (status.state == brls::GestureState::UNSURE) {
                swipe_start_x_ = status.position.x;
                return;
            }
            if (status.state != brls::GestureState::END) return;
            const float distance = status.position.x - swipe_start_x_;
            if (!quick_menu_visible_ &&
                swipe_start_x_ >= brls::Application::ORIGINAL_WINDOW_WIDTH - kQuickMenuEdgeWidth &&
                distance <= -kQuickMenuSwipeDistance) {
                setQuickMenuVisible(true);
            } else if (quick_menu_visible_ &&
                       distance >= kQuickMenuSwipeDistance) {
                setQuickMenuVisible(false);
            }
        },
        brls::PanAxis::HORIZONTAL));

    // Minus + Plus: stop with double-press confirmation. Keep single Minus as Xbox View.
    auto shortcut = [this](brls::View*) -> bool {
        const auto buttons = heldButtons();
        if (!(buttons & HidNpadButton_Minus)) return false;
        if (!(buttons & HidNpadButton_Plus)) {
            if (!(buttons & HidNpadButton_L)) return false;
            if (!exit_pending_.load() && !stop_started_.load()) setQuickMenuVisible(true);
            return true;
        }
        auto now = std::chrono::steady_clock::now();
        const bool confirmed = exit_pending_.load() &&
            std::chrono::duration_cast<std::chrono::seconds>(
                now - exit_press_time_).count() < 3;
        exit_pending_ = true;
        updateInputOwnership();
        if (confirmed) {
            running_ = false;
            stopAndReturn();
            return true;
        }
        exit_press_time_ = now;
        if (confirm_box_) confirm_box_->setVisibility(brls::Visibility::VISIBLE);
        return true;
    };
    root->registerAction(brls::getStr("lunarnx/stream/stop_action_plus"),
        brls::ControllerButton::BUTTON_START, shortcut);
    root->registerAction(brls::getStr("lunarnx/stream/stop_action_minus"),
        brls::ControllerButton::BUTTON_BACK, shortcut);

    // Listen to either press order without taking away single-button View or LB.
    root->registerAction("", brls::ControllerButton::BUTTON_LB,
        [this](brls::View*) {
            const auto buttons = heldButtons();
            if (!(buttons & HidNpadButton_Minus) || (buttons & HidNpadButton_Plus)) return false;
            if (!exit_pending_.load() && !stop_started_.load()) setQuickMenuVisible(true);
            return true;
        }, true);

    if (stream::usesZeroCopyRender(runtime_->getDefaultVideoBackend())) {
        auto* hardware_video = new HardwareVideoView(runtime_, terminal_stop_);
        hardware_video->setWidth(brls::Application::ORIGINAL_WINDOW_WIDTH);
        hardware_video->setHeight(brls::Application::ORIGINAL_WINDOW_HEIGHT);
        hardware_video->setDetachedPosition(0, 0);
        root->addView(hardware_video);
    } else {
        root->setBackgroundColor(nvgRGBA(0, 0, 0, 255));
        auto* software_video = new SoftwareVideoView();
        software_video->setWidth(brls::Application::ORIGINAL_WINDOW_WIDTH);
        software_video->setHeight(brls::Application::ORIGINAL_WINDOW_HEIGHT);
        software_video->setDetachedPosition(0, 0);
        root->addView(software_video);
    }

    if (artwork_) {
        root->addView(artwork_);
    }

    // Top status bar
    overlay_ = new StreamOverlay(&runtime_->getPerfStats(), runtime_->getStreamPlatform());
    overlay_->detach();
    overlay_->setDetachedPosition(0, 0);
    root->addView(overlay_);

    // Detailed stats overlay (starts hidden)
    perf_overlay_ = new PerfOverlay(&runtime_->getPerfStats(), runtime_->getStreamPlatform());
    perf_overlay_->detach();
    perf_overlay_->setDetachedPosition(10, 76);
    root->addView(perf_overlay_);

    // The menu remains detached and hidden until the button chord is pressed.
    quick_menu_ = new GuidePanel();
    quick_menu_->setWidth(514);
    quick_menu_->setHeight(676);
    quick_menu_->setPadding(22, 24, 18, 24);
    quick_menu_->setBorderThickness(1);
    quick_menu_->setBorderColor(p.border);
    quick_menu_->setCornerRadius(8);
    quick_menu_->setVisibility(brls::Visibility::GONE);
    quick_menu_->detach();
    quick_menu_->setDetachedPosition(50, 22);
    quick_menu_->registerAction(brls::getStr("lunarnx/stream/menu_close"),
        brls::ControllerButton::BUTTON_B,
        [this](brls::View*) -> bool {
            setQuickMenuVisible(false);
            return true;
        });

    quick_menu_->addView(makeGuideHeader(brls::getStr("lunarnx/dashboard/guide")));

    auto* session_label = makeMutedLabel(brls::getStr("lunarnx/stream/menu_session"), 16);
    session_label->setHeight(26);
    quick_menu_->addView(session_label);

    auto guide_button = [](const char* key, UiIcon icon, bool primary = false) {
        auto* button = makeSidebarButton(brls::getStr(key), primary, icon);
        button->setHeight(58);
        button->setMarginBottom(5);
        if (!primary) button->setBackgroundColor(nvgRGBA(255, 255, 255, 12));
        return button;
    };

    resume_button_ = guide_button("lunarnx/stream/menu_resume", UiIcon::Resume, true);
    resume_button_->registerClickAction([this](brls::View*) -> bool {
        setQuickMenuVisible(false);
        return true;
    });
    quick_menu_->addView(resume_button_);

    auto* platform_button = guide_button("lunarnx/stream/menu_xbox_button", UiIcon::Console);
    platform_button->registerClickAction([this](brls::View*) -> bool {
        setQuickMenuVisible(false);
        runtime_->requestPlatformHomeButton();
        return true;
    });
    quick_menu_->addView(platform_button);
    if (auto xbox = std::dynamic_pointer_cast<app::StreamController>(runtime_)) {
        auto* social = guide_button("lunarnx/dashboard/social_guide", UiIcon::People);
        social->registerClickAction([this,xbox](brls::View*) {
            child_activity_visible_=true;
            runtime_->setVideoPresentationSuspended(true);
            setQuickMenuVisible(false);
            brls::Application::pushActivity(makeInGameAccountGuide(xbox),brls::TransitionAnimation::NONE);
            return true;
        });
        quick_menu_->addView(social);
    }

    auto* controls_label = makeMutedLabel(brls::getStr("lunarnx/stream/menu_controls"), 16);
    controls_label->setHeight(26);
    controls_label->setMarginTop(10);
    quick_menu_->addView(controls_label);
    performance_button_ = guide_button("lunarnx/stream/menu_show_performance", UiIcon::Info);
    performance_button_->registerClickAction([this](brls::View*) -> bool {
        performance_visible_ = !performance_visible_;
        updatePerformanceVisibility();
        return true;
    });
    quick_menu_->addView(performance_button_);

    auto* settings_button = guide_button("lunarnx/stream/menu_stream_settings", UiIcon::Settings);
    settings_button->registerClickAction([this](brls::View*) -> bool {
        child_activity_visible_ = true;
        runtime_->setVideoPresentationSuspended(true);
        setQuickMenuVisible(false);
        brls::Application::pushActivity(
            new StreamSettingsActivity(nullptr, loadStreamSettings(), {},
                StreamSettingsScope::Xbox),
            brls::TransitionAnimation::NONE);
        return true;
    });
    quick_menu_->addView(settings_button);

    auto* mapping_button = guide_button("lunarnx/stream/menu_button_mapping", UiIcon::Controller);
    mapping_button->registerClickAction([this](brls::View*) -> bool {
        child_activity_visible_ = true;
        runtime_->setVideoPresentationSuspended(true);
        setQuickMenuVisible(false);
        brls::Application::pushActivity(new ButtonMappingActivity(
                input::ButtonMappingProfile::Xbox),
            brls::TransitionAnimation::NONE);
        return true;
    });
    quick_menu_->addView(mapping_button);

    auto* spacer = new brls::Box(brls::Axis::COLUMN);
    spacer->setGrow(1.0f);
    quick_menu_->addView(spacer);

    disconnect_button_ = guide_button("lunarnx/stream/menu_disconnect", UiIcon::SignOut);
    disconnect_button_->setTextColor(p.error);
    disconnect_button_->registerClickAction([this](brls::View*) -> bool {
        handleQuickDisconnect();
        return true;
    });
    quick_menu_->addView(disconnect_button_);

    auto* close_hint = new brls::Label();
    capture_hint_ = close_hint;
    close_hint->setText(brls::getStr("lunarnx/stream/menu_close_hint"));
    close_hint->setFontSize(16);
    close_hint->setTextColor(p.text_muted);
    close_hint->setHeight(36);
    close_hint->setSingleLine(true);
    close_hint->setHorizontalAlign(brls::HorizontalAlign::CENTER);
    quick_menu_->addView(close_hint);
    root->addView(quick_menu_);
    appletHook(&capture_hook_, &StreamView::onAppletHook, this);
    capture_hook_registered_ = true;
    setCaptureShortcutEnabled(true);
    updatePerformanceVisibility();

    // Exit confirmation — absolutely positioned at center
    confirm_box_ = new brls::Box(brls::Axis::COLUMN);
    confirm_box_->setBackgroundColor(p.stream_overlay);
    confirm_box_->setBorderThickness(1);
    confirm_box_->setBorderColor(p.accent);
    confirm_box_->setCornerRadius(8);
    confirm_box_->setPadding(24, 20, 24, 20);
    confirm_box_->setWidth(420);
    confirm_box_->setHeight(110);
    confirm_box_->setVisibility(brls::Visibility::GONE);
    confirm_box_->detach();
    int sw = brls::Application::ORIGINAL_WINDOW_WIDTH;
    int sh = brls::Application::ORIGINAL_WINDOW_HEIGHT;
    confirm_box_->setDetachedPosition(
        sw / 2 - 210,  // center X
        sh / 2 - 55    // center Y
    );

    auto* confirm_title = new brls::Label();
    confirm_title->setText(brls::getStr("lunarnx/stream/stop_title"));
    confirm_title->setFontSize(12);
    confirm_title->setTextColor(p.accent);
    confirm_title->setHorizontalAlign(brls::HorizontalAlign::CENTER);
    confirm_box_->addView(confirm_title);

    auto* confirm_text = new brls::Label();
    confirm_text->setText(brls::getStr("lunarnx/stream/stop_confirm"));
    confirm_text->setFontSize(18);
    confirm_text->setTextColor(nvgRGBA(255, 255, 255, 255));
    confirm_text->setHorizontalAlign(brls::HorizontalAlign::CENTER);
    confirm_text->setVerticalAlign(brls::VerticalAlign::CENTER);
    confirm_box_->addView(confirm_text);

    auto* confirm_hint = new brls::Label();
    confirm_hint->setText(brls::getStr("lunarnx/stream/stop_cancel_hint"));
    confirm_hint->setFontSize(12);
    confirm_hint->setTextColor(nvgRGBA(140, 140, 140, 255));
    confirm_hint->setHorizontalAlign(brls::HorizontalAlign::CENTER);
    confirm_box_->addView(confirm_hint);
    root->addView(confirm_box_);

    auto schedule_stop = [this]() noexcept {
        try {
            auto alive = alive_;
            brls::sync([this, alive]() {
                if (alive->load()) stopAndReturn();
            });
        } catch (...) {
            terminal_stop_->store(true);
            try { runtime_->requestStop(); } catch (...) {}
        }
    };
    running_ = true;
    bool thread_started = false;
    try {
        update_thread_ = std::thread([this, schedule_stop]() {
            try {
                runLoop();
            } catch (const std::exception& e) {
                lunar::diagnosticLog("stream-view", "update thread failed: %s", e.what());
                running_ = false;
                schedule_stop();
            } catch (...) {
                lunar::diagnosticLog("stream-view", "update thread failed: unknown exception");
                running_ = false;
                schedule_stop();
            }
        });
        thread_started = true;
    } catch (const std::exception& e) {
        running_ = false;
        lunar::diagnosticLog("stream-view", "update thread start failed: %s", e.what());
    } catch (...) {
        running_ = false;
        lunar::diagnosticLog("stream-view", "update thread start failed: unknown exception");
    }
    if (!thread_started) {
        schedule_stop();
    }

    return root;
}

void StreamView::showStoppingOverlay() {
    if (stopping_overlay_) {
        stopping_overlay_->setVisibility(brls::Visibility::VISIBLE);
        return;
    }
    if (!content_root_) return;

    const auto& p = uiPalette();
    stopping_overlay_ = new brls::Box(brls::Axis::COLUMN);
    stopping_overlay_->setWidth(brls::Application::ORIGINAL_WINDOW_WIDTH);
    stopping_overlay_->setHeight(brls::Application::ORIGINAL_WINDOW_HEIGHT);
    stopping_overlay_->setBackgroundColor(nvgRGBA(0, 0, 0, 176));
    stopping_overlay_->setAlignItems(brls::AlignItems::CENTER);
    stopping_overlay_->setJustifyContent(brls::JustifyContent::CENTER);
    stopping_overlay_->setVisibility(brls::Visibility::GONE);
    stopping_overlay_->detach();
    stopping_overlay_->setDetachedPosition(0, 0);

    auto* stopping_card = new brls::Box(brls::Axis::COLUMN);
    stopping_card->setWidth(480);
    stopping_card->setHeight(220);
    stopping_card->setPadding(28, 30, 28, 30);
    stopping_card->setBackgroundColor(p.card);
    stopping_card->setBorderThickness(1);
    stopping_card->setBorderColor(p.accent);
    stopping_card->setCornerRadius(8);
    stopping_card->setAlignItems(brls::AlignItems::CENTER);
    stopping_card->setJustifyContent(brls::JustifyContent::CENTER);

    auto* stopping_spinner =
        new brls::ProgressSpinner(brls::ProgressSpinnerSize::LARGE);
    stopping_spinner->setWidth(72);
    stopping_spinner->setHeight(72);
    stopping_spinner->setMarginBottom(20);
    stopping_card->addView(stopping_spinner);

    auto* stopping_label = new brls::Label();
    stopping_label->setWidth(420);
    stopping_label->setHeight(48);
    stopping_label->setText(brls::getStr("lunarnx/stream/stopping"));
    stopping_label->setFontSize(20);
    stopping_label->setTextColor(p.text);
    stopping_label->setHorizontalAlign(brls::HorizontalAlign::CENTER);
    stopping_label->setVerticalAlign(brls::VerticalAlign::CENTER);
    stopping_card->addView(stopping_label);

    stopping_overlay_->addView(stopping_card);
    content_root_->addView(stopping_overlay_,
                           content_root_->getChildren().size());
    stopping_overlay_->setVisibility(brls::Visibility::VISIBLE);
}

void StreamView::stopAndReturn() {
    setCaptureShortcutEnabled(false);
    if (child_activity_visible_) {
        if (!deferred_stop_.exchange(true)) {
            lunar::diagnosticLog(
                "stream-view",
                "deferring stream exit until child activity closes");
        }
        terminal_stop_->store(true);
        lifecycle_generation_->invalidate();
        runtime_->requestStop();
        running_ = false;
        return;
    }
    if (stop_started_.exchange(true)) return;
    terminal_stop_->store(true);
    lifecycle_generation_->invalidate();
    runtime_->requestStop();
    if (confirm_box_) confirm_box_->setVisibility(brls::Visibility::GONE);
    showStoppingOverlay();
    brls::Application::blockInputs();
    running_ = false;
    runtime_->inputRouter().setOwner(input::StreamInputOwner::Game);
    auto runtime = runtime_;
    auto alive = alive_;
    const auto state = runtime_->getState();
    const bool report_disconnect =
        state != app::StreamState::Disconnected && state != app::StreamState::Error;
    const bool started = lunar::platform::startNetworkWorker(
        "stop-stream", [runtime, alive, report_disconnect]() {
            const auto stop_started_at = std::chrono::steady_clock::now();
            lunar::persistentEventLog("stream-view", "stop stream worker begin");
            runtime->stopStream(report_disconnect);
            const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - stop_started_at);
            lunar::persistentEventLog(
                "stream-view",
                "stop stream worker complete total_ms=%lld slow=%s",
                static_cast<long long>(elapsed.count()),
                elapsed >= kSlowStreamStopThreshold ? "true" : "false");
            brls::sync([alive]() {
                brls::Application::unblockInputs();
                if (!alive->load()) return;
                brls::Application::popActivity(
                    brls::TransitionAnimation::NONE);
            });
        });
    if (!started) {
        // requestStop() is terminal: once it has been issued the runtime
        // cannot safely be presented as live again. Thread creation failure is
        // exceptional, so finish cleanup synchronously instead of reviving a
        // half-cancelled stream.
        lunar::diagnosticLog(
            "stream-view", "stop worker unavailable; cleaning up inline");
        runtime->stopStream(report_disconnect);
        if (stopping_overlay_) {
            stopping_overlay_->setVisibility(brls::Visibility::GONE);
        }
        brls::Application::unblockInputs();
        if (alive_->load()) {
            brls::Application::popActivity(
                brls::TransitionAnimation::NONE);
        }
    }
}

void StreamView::setQuickMenuVisible(bool visible) {
    if (!quick_menu_ || quick_menu_visible_ == visible) return;
    quick_menu_visible_ = visible;
    if(visible) static_cast<GuidePanel*>(quick_menu_)->restartEntrance();
    quick_menu_->setVisibility(
        visible ? brls::Visibility::VISIBLE : brls::Visibility::GONE);
    updateInputOwnership();

    disconnect_armed_ = false;
    if (disconnect_button_) {
        disconnect_button_->setText(brls::getStr("lunarnx/stream/menu_disconnect"));
    }
    if (visible && resume_button_) {
        brls::Application::giveFocus(resume_button_);
    } else if (!visible && content_root_) {
        brls::Application::giveFocus(content_root_);
    }
}

void StreamView::updateInputOwnership() {
    const bool ui_owns_input = quick_menu_visible_ || child_activity_visible_ ||
        exit_pending_.load() || backgrounded_.load() ||
        foreground_recovery_running_.load();
    runtime_->inputRouter().setOwner(ui_owns_input
        ? input::StreamInputOwner::Ui
        : input::StreamInputOwner::Game);
}

void StreamView::onPause() {
    setCaptureShortcutEnabled(false);
    if (child_activity_visible_) {
        runtime_->setVideoPresentationSuspended(true);
        updateInputOwnership();
    }
}

void StreamView::onResume() {
    child_activity_visible_ = false;
    runtime_->setVideoPresentationSuspended(false);
    updateInputOwnership();
    if (deferred_stop_.exchange(false)) {
        auto alive = alive_;
        brls::sync([this, alive]() {
            if (alive->load()) stopAndReturn();
        });
        return;
    }
    setCaptureShortcutEnabled(true);
    if (content_root_) brls::Application::giveFocus(content_root_);
}

void StreamView::updatePerformanceVisibility() {
    if (overlay_) {
        overlay_->setVisibility(performance_visible_
            ? brls::Visibility::VISIBLE : brls::Visibility::GONE);
    }
    if (!performance_visible_ && perf_overlay_) {
        perf_overlay_->setVisible(false);
    }
    if (performance_button_) {
        performance_button_->setText(brls::getStr(performance_visible_
            ? "lunarnx/stream/menu_hide_performance"
            : "lunarnx/stream/menu_show_performance"));
    }
}

void StreamView::handleQuickDisconnect() {
    const auto now = std::chrono::steady_clock::now();
    if (disconnect_armed_.load()) {
        const auto armed_at = std::chrono::steady_clock::time_point(
            std::chrono::steady_clock::duration(disconnect_arm_ticks_.load()));
        if (now - armed_at < kQuickDisconnectConfirmWindow) {
            stopAndReturn();
            return;
        }
    }

    disconnect_arm_ticks_ = now.time_since_epoch().count();
    disconnect_armed_ = true;
    if (disconnect_button_) {
        disconnect_button_->setText(
            brls::getStr("lunarnx/stream/menu_disconnect_confirm"));
    }
}

void StreamView::runLoop() {
    using namespace std::chrono;
    auto last_stats = steady_clock::now();
    uint32_t last_frames = 0;
    // Only poll at frame cadence during handoff. The normal stats loop
    // sleeps for 500 ms, which would leave a cover over live gameplay.
    const auto deadline = steady_clock::now() + seconds(10);
    bool waiting_for_video = artwork_ != nullptr;
    while (running_) {
        std::this_thread::sleep_for(milliseconds(waiting_for_video ? 16 : 500));
        const auto now = steady_clock::now();
        if (waiting_for_video) {
            if (runtime_->getPerfStats().video_frames.load() != 0 || now >= deadline) {
                waiting_for_video = false;
                brls::sync([this, alive = alive_]() {
                    if (!alive->load() || !artwork_) return;
                    content_root_->removeView(artwork_);
                    artwork_ = nullptr;
                });
            }
            if (now - last_stats < milliseconds(500)) continue;
        }

        auto& p = runtime_->getPerfStats();
        uint32_t frames = p.video_frames.load();
        float sec = duration<float>(now - last_stats).count();
        float fps = (frames - last_frames) / (sec > 0 ? sec : 1.0f);
        last_frames = frames;
        last_stats = now;

        if (disconnect_armed_.load()) {
            const auto disconnect_arm_ticks = disconnect_arm_ticks_.load();
            const auto disconnect_armed_at = steady_clock::time_point(
                steady_clock::duration(disconnect_arm_ticks));
            if (now - disconnect_armed_at >= kQuickDisconnectConfirmWindow) {
                auto alive = alive_;
                brls::sync([alive, this, disconnect_arm_ticks]() {
                    if (!alive->load() || !disconnect_armed_.load() ||
                        disconnect_arm_ticks_.load() != disconnect_arm_ticks) return;
                    disconnect_armed_ = false;
                    if (disconnect_button_) {
                        disconnect_button_->setText(
                            brls::getStr("lunarnx/stream/menu_disconnect"));
                    }
                });
            }
        }

        // Clear exit confirmation after timeout
        if (exit_pending_.load()) {
            auto alive = alive_;
            brls::sync([alive, this]() {
                if (!alive->load()) return;
                auto now = std::chrono::steady_clock::now();
                if (exit_pending_.load() &&
                    std::chrono::duration_cast<std::chrono::seconds>(
                        now - exit_press_time_).count() >= 3) {
                    exit_pending_ = false;
                    updateInputOwnership();
                    if (confirm_box_) confirm_box_->setVisibility(brls::Visibility::GONE);
                }
            });
        }

        // Update overlays
        int w = runtime_->getStreamWidth();
        int h = runtime_->getStreamHeight();
        std::string res = std::to_string(w) + "x" + std::to_string(h);
        std::string video_backend = stream::videoBackendOverlayName(
            runtime_->getDefaultVideoBackend());
        std::string video_codec = stream::videoCodecOverlayName(
            runtime_->getVideoCodec());
        auto alive = alive_;
        brls::sync([alive, this, fps, res, video_backend, video_codec]() {
            if (!alive->load()) return;
            if (overlay_) overlay_->update(fps, res, video_codec);
            if (perf_overlay_) {
                perf_overlay_->update(fps, res, video_backend, video_codec);
            }
        });

        // Detect disconnect/error
        auto state = runtime_->getState();
        if (!backgrounded_.load() &&
            !foreground_recovery_running_.load() &&
            (state == app::StreamState::Disconnected ||
             state == app::StreamState::Error)) {
            running_ = false;
            auto alive = alive_;
            brls::sync([alive, this]() {
                if (!alive->load()) return;
                stopAndReturn();
            });
            return;
        }
    }
}

} // namespace lunar::ui
#endif
