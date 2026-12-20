#!/usr/bin/env python3
from pathlib import Path
import re


source = Path("src/app/xbox_stream_session.cpp").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise SystemExit(f"FAIL: {message}")


ownership = re.search(
    r"(?P<route>gamepad_state = input_router_\.route\(gamepad_state\);)\s*"
    r"input_accumulator_\.publish\(gamepad_state, input_delivery_ready_\.load\(\)\);",
    source,
    re.DOTALL,
)
require(ownership is not None,
        "Xbox must route input before publishing it to the network thread")
require("xinput_.encode(input_snapshot->state)" in source and
        "input_accumulator_.peekTransition(" in source and
        "input_accumulator_.peekLatest()" in source,
        "the encoder must use routed snapshots from the accumulator")
require("input_suppressed" not in source,
        "Xbox must not retain a second boolean suppression path")

print("Xbox input ownership test passed")
