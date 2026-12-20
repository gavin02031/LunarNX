#!/usr/bin/env python3
from pathlib import Path


def require(condition, message):
    if not condition:
        raise SystemExit(f"FAIL: {message}")


def main():
    main_source = Path("src/main.cpp").read_text()
    platform_source = Path("src/ui/platform_activity.cpp").read_text()
    platform_header = Path("src/ui/platform_activity.h").read_text()
    auth_source = Path("src/ui/auth_activity.cpp").read_text()
    build = Path("Makefile.switch").read_text()

    require("entry->openXbox();" in main_source and
            "new lunar::ui::PlatformActivity()" in main_source,
            "direct Xbox startup must retain a Back destination")
    require("openPlayStation" not in platform_header + platform_source and
            "src/ps/" not in build and "libchiaki.a" not in build,
            "the Switch client must exclude PlayStation sessions")
    xbox_body = platform_source.split("void PlatformActivity::openXbox()", 1)[1]
    require("new AuthActivity" in xbox_body and "new MainActivity(ctrl)" in xbox_body,
            "Xbox startup must support both new and returning users")
    require("loadConsoleCache" not in xbox_body, "cloud startup must skip console discovery")

    require("new MainActivity(ctrl)" in auth_source,
            "successful Xbox auth must enter the Xbox page")
    require("new PlatformActivity(ctrl)" not in auth_source,
            "Xbox auth must not own platform selection navigation")

    print("Platform-first startup tests passed")


if __name__ == "__main__":
    main()
