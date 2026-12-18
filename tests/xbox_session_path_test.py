#!/usr/bin/env python3

from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def require(condition: bool, message: str) -> None:
    if not condition:
        raise SystemExit(f"FAIL: {message}")


def main() -> None:
    source = (ROOT / "src/api/xbox_api_client.cpp").read_text()
    header = (ROOT / "src/api/xbox_api_client.h").read_text()
    resolver = (ROOT / "src/api/gssv_session_path.h").read_text()

    require('#include "gssv_session_path.h"' in source,
            "Xbox API client must use the session path resolver")
    require("session_path_ = session_path;" in source,
            "session creation must retain the server-returned sessionPath")
    require("session_id == session_id_ ? session_path_ : std::string{}" in source,
            "only the current matching session may use its returned route")
    require("sessionResourceUrl(session_id, \"state\")" in source,
            "session state must use the returned session route")
    require("sessionResourceUrl(session_id, \"configuration\")" in source,
            "session configuration must use the returned session route")
    require(source.count("sessionResourceUrl(session_id, \"sdp\")") == 2,
            "both SDP requests must use the returned session route")
    require(source.count("sessionResourceUrl(session_id, \"ice\")") == 2,
            "both ICE requests must use the returned session route")
    require("sessionResourceUrl(session_id, \"connect\")" in source,
            "cloud connect must use the returned session route")
    require("sessionResourceUrl(session_id, \"keepalive\")" in source,
            "keepalive must use the returned session route")
    require("sessionResourceUrl(session_id, \"\")" in source,
            "session deletion must use the returned session route")
    require("std::string session_path_;" in header,
            "Xbox API client must retain the route for the active session")
    require('path.rfind("https://", 0) == 0' in resolver and
            'path.rfind("http://", 0) == 0' in resolver,
            "absolute regional session paths must preserve their host")
    require('"/v5/sessions/" + session_kind + "/" + session_id' in resolver,
            "sessionId-only responses must retain the legacy URL fallback")

    print("Xbox GSSV session path tests passed")


if __name__ == "__main__":
    main()
