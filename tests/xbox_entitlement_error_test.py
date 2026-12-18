#!/usr/bin/env python3
from pathlib import Path


def require(condition, message):
    if not condition:
        raise SystemExit(f"FAIL: {message}")


def main():
    source = Path("src/api/xbox_api_client.cpp").read_text()
    classifier_start = source.find("std::string serviceErrorMessage")
    classifier_end = source.find("\n}\n", classifier_start)
    require(classifier_start >= 0 and classifier_end > classifier_start,
            "Xbox service error classifier must exist")
    classifier = source[classifier_start:classifier_end]

    require('normalized_code.find("noentitlement")' in classifier,
            "NoEntitlement errors must be recognized case-insensitively")
    require('normalized_code.find("notentitled")' in classifier,
            "NotEntitled errors must be recognized case-insensitively")
    require("Device settings cannot grant game entitlement." in classifier,
            "Entitlement guidance must not imply device spoofing can unlock a title")
    require("decoder" not in classifier.lower() or "network" not in classifier.lower(),
            "Entitlement guidance must remain distinct from transport troubleshooting")

    print("Xbox entitlement diagnostics tests passed")


if __name__ == "__main__":
    main()
