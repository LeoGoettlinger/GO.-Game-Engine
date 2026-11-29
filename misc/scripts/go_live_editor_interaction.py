#!/usr/bin/env python3
"""Explicit synthetic-only native-editor chat UI acceptance, not agent/commit acceptance."""

# Copyright (c) 2026 SampleCraft / GO. Game Engine contributors
# SPDX-License-Identifier: MIT

import json
import re
import subprocess
import time
from pathlib import Path

PROMPT = "This is a synthetic UI acceptance check. Reply with exactly GO_LIVE_EDITOR_CHAT_OK. Do not request tools or perform actions."


def exercise(project: Path, log_path: Path, origin: tuple[int, int]) -> None:
    if not (project / ".go_agent_acceptance").is_file() or 'config/name="GO. Agent Acceptance"' not in (
        project / "project.godot"
    ).read_text(encoding="utf-8"):
        raise RuntimeError("Live UI request is restricted to the disposable acceptance fixture")
    text = log_path.read_text(encoding="utf-8", errors="replace")
    match = re.search(
        r"GO_EDITOR_DOCK_BOUNDS: GO_ Code Agentics \[P: \(([\d.]+), ([\d.]+)\), S: \(([\d.]+), ([\d.]+)\)\]", text
    )
    if match is None:
        raise RuntimeError("No source-verified Agentics dock geometry")
    x, y, width, height = map(float, match.groups())
    # Fail closed on a changed fixture layout. Coordinates are only for this
    # known 180px dock at the reviewed 1920x1200 desktop, never arbitrary projects.
    if not (175 <= width <= 185 and 1080 <= height <= 1100):
        raise RuntimeError("Live fixture geometry changed; review before sending")
    click_x = int(origin[0] + x + 40)
    click_y = int(origin[1] + y + height - 290)
    for command in (
        ["xdotool", "mousemove", "--sync", str(click_x), str(click_y), "click", "1"],
        ["xdotool", "type", "--clearmodifiers", "--delay", "2", PROMPT],
        ["xdotool", "key", "--clearmodifiers", "Return"],
    ):
        subprocess.run(command, check=True, timeout=15)
    history = project / ".godot/editor/go_chat_history.json"
    deadline = time.monotonic() + 90
    user_seen = False
    while time.monotonic() < deadline:
        try:
            entries = [
                entry for session in json.loads(history.read_text(encoding="utf-8"))["sessions"] for entry in session
            ]
        except (OSError, ValueError, KeyError):
            time.sleep(0.2)
            continue
        user_seen = any(e.get("role") == "You" and e.get("text") == PROMPT for e in entries)
        if user_seen and any(
            e.get("role") == "Assistant" and "GO_LIVE_EDITOR_CHAT_OK" in e.get("text", "") for e in entries
        ):
            print(
                "GO_LIVE_EDITOR_CHAT_OK: actual input events, native Kilo client and persisted assistant reply; project tools remained off"
            )
            return
        if user_seen and any("Kilo request failed:" in e.get("text", "") for e in entries):
            raise RuntimeError("Native editor gateway request failed; no synthetic success substituted")
        time.sleep(0.2)
    raise RuntimeError(f"Live editor chat did not complete; input delivery confirmed={user_seen}")
