#!/usr/bin/env python3
"""Capture a real Linux editor window under Xvfb; not a manual visual acceptance."""

# Copyright (c) 2026 SampleCraft / GO. Game Engine contributors
# SPDX-License-Identifier: MIT

from __future__ import annotations

import argparse
import re
import subprocess
import time
from pathlib import Path


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--editor", type=Path, required=True)
    parser.add_argument("--project", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--player", action="store_true", help="Capture the running project, not the editor")
    parser.add_argument(
        "--allow-live-synthetic-chat",
        action="store_true",
        help="Explicitly send one fixed synthetic chat through the native editor UI; no tools",
    )
    parser.add_argument("--allow-live-synthetic-commit", action="store_true")
    args = parser.parse_args()
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.unlink(missing_ok=True)
    log_path = args.output.with_suffix(".log")
    wait_for_scene = not args.player and (args.project / ".go_agent_acceptance").is_file()
    with log_path.open("w", encoding="utf-8") as log:
        process = subprocess.Popen(
            [
                str(args.editor.resolve()),
                *([] if args.player else ["--editor"]),
                "--path",
                str(args.project.resolve()),
                "--display-driver",
                "x11",
                "--rendering-method",
                "gl_compatibility",
                "--rendering-driver",
                "opengl3",
                "--audio-driver",
                "Dummy",
                *([] if args.player else ["--resolution", "1560x960", "--position", "20,20", "res://player.tscn"]),
                *(["--", "--go-ui-acceptance"] if wait_for_scene else []),
            ],
            stdout=log,
            stderr=subprocess.STDOUT,
        )
        try:
            window = subprocess.run(
                ["xdotool", "search", "--sync", "--onlyvisible", "--pid", str(process.pid)],
                capture_output=True,
                text=True,
                timeout=60,
                check=True,
            )
            if not window.stdout.strip():
                raise RuntimeError("No visible editor window")
            if wait_for_scene:
                deadline = time.monotonic() + 60
                while "GO_EDITOR_UI_READY:" not in log_path.read_text(encoding="utf-8", errors="replace"):
                    if process.poll() is not None or time.monotonic() >= deadline:
                        raise RuntimeError("Editor did not confirm the loaded 2D player scene")
                    time.sleep(0.1)
            # Never force an X11 resize after the engine validated its layout.
            # Respect the native minimum size; reject an off-screen window rather
            # than capturing a cropped desktop and calling it UI acceptance.
            time.sleep(3)
            for window_id in window.stdout.splitlines():
                result = subprocess.run(
                    ["xwininfo", "-id", window_id],
                    capture_output=True,
                    text=True,
                    timeout=15,
                    check=True,
                )
                # xdotool's translated Y can double-count WM frame decoration.
                # xwininfo reports absolute client coordinates directly.
                geometry = {}
                for key, label in (
                    ("X", "Absolute upper-left X"),
                    ("Y", "Absolute upper-left Y"),
                    ("WIDTH", "Width"),
                    ("HEIGHT", "Height"),
                ):
                    match = re.search(rf"{label}:\s*(-?\d+)", result.stdout)
                    if match is None:
                        raise RuntimeError("Missing native window geometry")
                    geometry[key] = int(match[1])
                display = subprocess.run(
                    ["xdotool", "getdisplaygeometry"],
                    capture_output=True,
                    text=True,
                    timeout=15,
                    check=True,
                )
                screen_width, screen_height = map(int, display.stdout.split())
                x, y, width, height = (int(geometry[key]) for key in ("X", "Y", "WIDTH", "HEIGHT"))
                print(f"GO_CAPTURE_GEOMETRY: window={x},{y},{width},{height} screen={screen_width},{screen_height}")
                if x < 0 or y < 0 or x + width > screen_width or y + height > screen_height:
                    raise RuntimeError("Visible window extends beyond the capture display")
            if process.poll() is not None:
                raise RuntimeError("Editor exited before screenshot capture")
            log.flush()
            if re.search(r"(?m)^(?:SCRIPT ERROR|ERROR):", log_path.read_text(encoding="utf-8", errors="replace")):
                raise RuntimeError("Editor reported runtime errors before screenshot capture")
            if args.allow_live_synthetic_commit:
                if args.player or not wait_for_scene or len(window.stdout.splitlines()) != 1:
                    raise RuntimeError("Live commit requires exactly one acceptance editor window")
                # The screenshot fixture owns the dock's PROCESS notification
                # and deliberately does not run live tools. Restart the same
                # binary normally before exercising the real agent loop.
                command = list(process.args)
                if command[-2:] != ["--", "--go-ui-acceptance"]:
                    raise RuntimeError("Unexpected fixture launch arguments")
                process.terminate()
                process.wait(timeout=15)
                print("GO_LIVE_PRODUCTION_RESTART: normal editor, no acceptance command-line hooks", flush=True)
                process = subprocess.Popen(command[:-2] + ["--maximized"], stdout=log, stderr=subprocess.STDOUT)
                live_window = subprocess.check_output(
                    ["xdotool", "search", "--sync", "--onlyvisible", "--pid", str(process.pid)], text=True, timeout=60
                ).splitlines()
                if len(live_window) != 1:
                    raise RuntimeError("Expected exactly one normal editor window")
                time.sleep(8)
                native = subprocess.check_output(["xwininfo", "-id", live_window[0]], text=True, timeout=15)
                actual = []
                for label in ("Absolute upper-left X", "Absolute upper-left Y", "Width", "Height"):
                    match = re.search(rf"{label}:\s*(-?\d+)", native)
                    if match is None:
                        raise RuntimeError("Missing normal editor geometry")
                    actual.append(int(match[1]))
                if actual != [x, y, width, height]:
                    raise RuntimeError(f"Normal editor layout differs from reviewed fixture: {actual}")
                from go_live_commit_ui import exercise as commit_exercise

                commit_exercise(args.project.resolve(), log_path, (x, y))
                log.flush()
                if re.search(r"(?m)^(?:SCRIPT ERROR|ERROR):", log_path.read_text(encoding="utf-8", errors="replace")):
                    raise RuntimeError("Normal editor reported runtime errors during live interactions")
            if args.allow_live_synthetic_chat:
                if args.player or not wait_for_scene or len(window.stdout.splitlines()) != 1:
                    raise RuntimeError("Live chat requires exactly one acceptance editor window")
                from go_live_editor_interaction import exercise

                exercise(args.project.resolve(), log_path, (x, y))
            subprocess.run(["scrot", str(args.output.resolve())], timeout=30, check=True)
            if not args.output.is_file() or args.output.stat().st_size < 1024:
                raise RuntimeError("Missing or empty editor screenshot")
            print(
                ("GO_PLAYER_UI_CAPTURED" if args.player else "GO_EDITOR_UI_CAPTURED")
                + ": actual X11 window; manual visual review remains required"
            )
        except (OSError, RuntimeError, subprocess.SubprocessError):
            log.flush()
            diagnostic = log_path.read_text(encoding="utf-8", errors="replace")[-12000:]
            print(diagnostic.encode("ascii", errors="backslashreplace").decode("ascii"))
            raise
        finally:
            if process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=15)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait(timeout=10)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
