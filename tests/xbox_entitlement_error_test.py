#!/usr/bin/env python3
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def require(condition, message):
    if not condition:
        raise SystemExit(f"FAIL: {message}")


def main():
    api = (ROOT / "src/api/xbox_api_client.cpp").read_text()
    header = (ROOT / "src/api/xbox_service_error.h").read_text()
    source = (ROOT / "src/api/xbox_service_error.cpp").read_text()
    workflow = (ROOT / ".github/workflows/build-switch.yml").read_text()

    require('#include "xbox_service_error.h"' in api,
            "Xbox session API must use the shared error classifier")
    require("classifyXboxServiceError(body, http_status)" in api,
            "HTTP session errors must use the shared classifier")
    for category in ("Entitlement", "Authentication", "AccessDenied", "RegionRestriction",
                     "CloudCapacity", "UnsupportedClient", "TransientService"):
        require(f"XboxServiceErrorCategory::{category}" in source,
                f"classifier must recognize {category}")
    require("classifyXboxServiceError" in header,
            "classifier API must be declared")
    require(api.count("serviceErrorMessage(resp.body, resp.status_code)") >= 9,
            "session lifecycle HTTP failures must share structured diagnostics")
    require("make -f Makefile.desktop xcloud_session_support_test" in workflow,
            "the real C++ classification tests must run in CI")
    require("owned by this Microsoft account" in source,
            "entitlement guidance must explain account ownership")
    require("does not by itself indicate a problem with the Switch" in source,
            "transient service errors must not blame the console")

    print("Xbox entitlement and cloud service diagnostics tests passed")


if __name__ == "__main__":
    main()
