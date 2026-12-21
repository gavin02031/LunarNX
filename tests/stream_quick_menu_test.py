#!/usr/bin/env python3
from pathlib import Path


def require(condition, message):
    if not condition:
        raise SystemExit(f"FAIL: {message}")


def main():
    view = Path("src/ui/stream_view.cpp").read_text()
    header = Path("src/ui/stream_view.h").read_text()
    runtime = Path("src/app/stream_runtime.h").read_text()
    controller_h = Path("src/app/stream_controller.h").read_text()
    controller = Path("src/app/stream_controller.cpp").read_text()
    media_h = Path("src/stream/media_pipeline.h").read_text()
    media = Path("src/stream/media_pipeline.cpp").read_text()
    session = Path("src/app/xbox_stream_session.cpp").read_text()
    perf = Path("src/ui/perf_overlay.cpp").read_text()
    zh = Path("romfs/i18n/zh-Hans/lunarnx.json").read_text()
    en = Path("romfs/i18n/en-US/lunarnx.json").read_text()

    require("PanGestureRecognizer" in view and
            "ORIGINAL_WINDOW_WIDTH - kQuickMenuEdgeWidth" in view and
            "distance <= -kQuickMenuSwipeDistance" in view,
            "stream menu must open from a deliberate right-edge left swipe")
    require("quick_menu_->setDetachedPosition(50, 22)" in view and
            "new GuidePanel()" in view, "stream Guide must open on the left")
    reader = Path("src/input/gamepad_reader.cpp").read_text()
    require("BUTTON_LB" in view and "BUTTON_BACK" in view and
            "btns &= ~(HidNpadButton_Minus | HidNpadButton_L)" in reader,
            "the local Guide chord must be handled locally in either order")
    require("menu_handle_" not in view and "menu_handle_" not in header,
            "stream view must not permanently cover video with a menu handle")
    require("quick_menu_->setVisibility" in view and
            "input::StreamInputOwner::Ui" in view and
            "input::StreamInputOwner::Game" in view,
            "open menu must visibly transfer input ownership away from the game")
    require("giveFocus(content_root_)" in view,
            "closing the menu must restore focus to the stream view")
    require("BUTTON_RSB" not in view and "toggle_stats" not in view,
            "R3 must remain exclusively available to the streamed game")
    require("menu_hide_performance" in view and
            "overlay_->setVisibility" in view and
            "perf_overlay_->setVisible(false)" in view,
            "menu must hide both compact and detailed performance overlays")
    require("menu_xbox_button" in view and "requestPlatformHomeButton()" in view,
            "the remote Xbox button must stay available")
    require("menu_stream_settings" in view and
            "new PsSettingsActivity" not in view and
            "new StreamSettingsActivity" in view,
            "stream menu must open settings for the active platform")
    require("menu_button_mapping" in view and
            "ButtonMappingProfile::PlayStation" not in view and
            "ButtonMappingProfile::Xbox" in view,
            "stream menu must open the active platform button mapping")
    require("menu_resume" in view and "setQuickMenuVisible(false)" in view,
            "stream menu must expose an explicit Resume action")
    require("child_activity_visible_ = true" in view and
            "updateInputOwnership()" in view and
            "void StreamView::onResume()" in view and
            "child_activity_visible_ = false" in view,
            "settings and mapping activities must keep UI input ownership until resume")
    require("setVideoPresentationSuspended(true)" in view and
            "setVideoPresentationSuspended(false)" in view,
            "opaque stream child activities must suspend presentation watchdog checks")
    require("setVideoPresentationSuspended" in runtime and
            "setVideoPresentationSuspended(bool suspended) override" in controller_h and
            "media_->setVideoPresentationSuspended(suspended)" in controller and
            "presentation_suspended" in media_h and
            "video_presentation_suspended_.exchange" in media and
            "media_health.presentation_suspended" in session,
            "presentation suspension must reach the Xbox video watchdog")
    stop = view[view.index("void StreamView::stopAndReturn()"):
                view.index("void StreamView::setQuickMenuVisible")]
    resume = view[view.index("void StreamView::onResume()"):
                  view.index("void StreamView::updatePerformanceVisibility")]
    require("child_activity_visible_" in stop and
            "deferred_stop_" in stop and
            stop.index("child_activity_visible_") < stop.index("stop_started_.exchange") and
            "deferred_stop_.exchange(false)" in resume and
            "stopAndReturn()" in resume,
            "stream teardown must wait until child activities return to StreamView")
    require("kQuickDisconnectConfirmWindow" in view and
            "menu_disconnect_confirm" in view and
            "std::atomic<bool> disconnect_armed_" in header,
            "touch disconnect must require a second confirmation tap")
    require("quick_menu_" in header and "performance_visible_ = false" in header,
            "StreamView must own quick-menu visibility state")
    require("void PerfOverlay::setVisible" in perf,
            "detailed performance visibility must remain internally consistent")
    for text in (zh, en):
        for key in ("menu_title", "menu_hint", "menu_open", "menu_xbox_button",
                    "menu_ps_button", "menu_stream_settings",
                    "menu_button_mapping", "menu_resume",
                    "menu_hide_performance",
                    "menu_show_performance", "menu_disconnect",
                    "menu_disconnect_confirm"):
            require(f'"{key}"' in text, f"missing localized stream key: {key}")

    # Native applet notification, not privileged capture HID or gamepad polling.
    require("AppletHookType_OnCaptureButtonShortPressed" in view and
            "appletSetRequiresCaptureButtonShortPressedMessage(enabled)" in view and
            "R_SUCCEEDED(rc)" in view and "appletUnhook(&capture_hook_)" in view,
            "Capture shortcut must use a scoped applet notification")
    hook = view[view.index("void StreamView::onAppletHook"):
                view.index("void StreamView::setCaptureShortcutEnabled")]
    require("self->setQuickMenuVisible(!self->quick_menu_visible_)" in hook and
            "self->terminal_stop_->load()" in hook and
            "self->child_activity_visible_" in hook and "alive->load()" in hook,
            "Capture must toggle the same input-owned Guide with lifecycle guards")
    for lifecycle in ("~StreamView()", "onPause()", "stopAndReturn()"):
        require("setCaptureShortcutEnabled(false)" in
                view[view.index("StreamView::" + lifecycle):].split("\n}", 1)[0],
                f"Capture must be restored in {lifecycle}")
    require('makeSidebarButton("", false' not in view,
            "text rows must not be created in icon-only mode")
    home = Path("src/ui/main_activity.cpp").read_text()
    require("home_status_->setVisibility(games.items.empty()" in home and
            "home_status_->setText(name)" not in home,
            "Home must suppress the focused-game title strip but retain empty-state messages")
    for text in (zh, en):
        for key in ("menu_capture_hint", "menu_session", "menu_controls"):
            require(f'"{key}"' in text, f"missing localized Guide key: {key}")

    print("stream quick menu tests passed")


if __name__ == "__main__":
    main()
