#!/usr/bin/env python3
"""Capture the real Windows desktop containing the compiled synthetic GO. fixture.

Requires an interactive desktop. Never substitute generated imagery or accept a
blank/locked runner desktop as visual acceptance. No gateway requests are made.
"""

# Copyright (c) 2026 SampleCraft / GO. Game Engine contributors
# SPDX-License-Identifier: MIT

import argparse
import os
import re
import subprocess
import time
from pathlib import Path


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--editor", type=Path, required=True)
    parser.add_argument("--project", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if os.name != "nt":
        raise RuntimeError("Windows desktop capture requires Windows")
    import ctypes
    from ctypes import wintypes

    # Use physical pixels consistently for Win32 geometry and Pillow capture.
    ctypes.windll.user32.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))
    from PIL import ImageGrab, ImageStat
    from pywinauto import Application

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.unlink(missing_ok=True)
    log_path = args.output.with_suffix(".log")
    with log_path.open("w", encoding="utf-8") as log:
        process = subprocess.Popen(
            [
                str(args.editor.resolve()),
                "--editor",
                "--path",
                str(args.project.resolve()),
                "--rendering-method",
                "mobile",
                "--rendering-driver",
                "vulkan",
                "--audio-driver",
                "Dummy",
                "res://player.tscn",
                "--",
                "--go-ui-acceptance",
            ],
            stdout=log,
            stderr=subprocess.STDOUT,
        )
        try:
            deadline = time.monotonic() + 90
            while "GO_EDITOR_UI_READY:" not in log_path.read_text(encoding="utf-8", errors="replace"):
                if process.poll() is not None or time.monotonic() >= deadline:
                    raise RuntimeError("Windows editor did not confirm scene and dock geometry")
                time.sleep(0.2)
            app = Application(backend="win32").connect(process=process.pid, timeout=15)
            window = app.top_window()
            window.set_focus()
            time.sleep(2)
            if process.poll() is not None or not window.is_visible():
                raise RuntimeError("Editor window is not visible")
            bounds = window.rectangle()
            image = ImageGrab.grab()
            if bounds.left < 0 or bounds.top < 0 or bounds.right > image.width or bounds.bottom > image.height:
                # Maximized Windows frames can have invisible resize borders.
                # Validate the actual client rectangle instead of those borders.
                client = wintypes.RECT()
                point = wintypes.POINT(0, 0)
                handle = wintypes.HWND(window.handle)
                if not ctypes.windll.user32.GetClientRect(
                    handle, ctypes.byref(client)
                ) or not ctypes.windll.user32.ClientToScreen(handle, ctypes.byref(point)):
                    raise RuntimeError("Native client geometry unavailable")
                x, y = point.x, point.y
                print(f"GO_WINDOWS_CLIENT: {x},{y},{client.right},{client.bottom}; desktop={image.size}", flush=True)
                if x < 0 or y < 0 or x + client.right > image.width or y + client.bottom > image.height:
                    raise RuntimeError("Editor client extends outside the captured desktop")
            if max(ImageStat.Stat(image.convert("RGB")).stddev) < 5:
                raise RuntimeError("Blank/locked desktop is not editor evidence")
            log.flush()
            text = log_path.read_text(encoding="utf-8", errors="replace")
            if re.search(r"(?m)^(?:SCRIPT ERROR|ERROR):", text):
                raise RuntimeError("Editor reported runtime errors before Windows capture")
            image.save(args.output)
            print(f"GO_WINDOWS_CAPTURE_GEOMETRY: {bounds}; desktop={image.size}")
            print("GO_EDITOR_UI_CAPTURED: actual Windows desktop; visual review still required")
        except Exception:
            log.flush()
            print(log_path.read_text(encoding="utf-8", errors="replace")[-12000:])
            # Diagnostic only; never present a failed capture as acceptance.
            try:
                ImageGrab.grab().save(args.output.with_name("failed-desktop.png"))
            except Exception:
                pass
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
