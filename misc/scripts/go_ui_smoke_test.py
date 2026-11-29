#!/usr/bin/env python3
"""Mocked UI capture sequencing tests; not visual editor acceptance."""

# Copyright (c) 2026 SampleCraft / GO. Game Engine contributors
# SPDX-License-Identifier: MIT

import subprocess
import tempfile
import unittest
from pathlib import Path
from unittest.mock import Mock, patch

import go_ui_smoke as smoke


class CaptureTests(unittest.TestCase):
    def exercise(self, ready, offscreen=False, runtime_error=False):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / ".go_agent_acceptance").write_text("fixture", encoding="utf-8")
            output = root / "capture.png"
            process = Mock(pid=123, poll=Mock(return_value=None if ready else 1))
            launches = []
            commands = []

            def launch(command, **kwargs):
                launches.append(command)
                if ready:
                    kwargs["stdout"].write("GO_EDITOR_UI_READY: fixture\n")
                    if runtime_error:
                        kwargs["stdout"].write("ERROR: renderer fixture failed\n")
                    kwargs["stdout"].flush()
                return process

            def run(command, **kwargs):
                commands.append(command)
                if command[0] == "scrot":
                    Path(command[1]).write_bytes(b"mock capture" * 200)
                text = "99\n"
                if command[0] == "xwininfo":
                    text = f"Absolute upper-left X: 20\nAbsolute upper-left Y: 20\nWidth: {2000 if offscreen else 1560}\nHeight: 960\n"
                elif "getdisplaygeometry" in command:
                    text = "1920 1200\n"
                return subprocess.CompletedProcess(command, 0, text, "")

            with (
                patch(
                    "sys.argv",
                    ["capture", "--editor", str(root / "editor"), "--project", str(root), "--output", str(output)],
                ),
                patch.object(smoke.subprocess, "Popen", side_effect=launch),
                patch.object(smoke.subprocess, "run", side_effect=run),
                patch.object(smoke.time, "sleep"),
            ):
                if ready and not offscreen and not runtime_error:
                    self.assertEqual(smoke.main(), 0)
                else:
                    with self.assertRaises(RuntimeError):
                        smoke.main()
            self.assertIn("--go-ui-acceptance", launches[0])
            self.assertIn("1560x960", launches[0])
            self.assertFalse(any("windowsize" in c or "windowmove" in c for c in commands))
            self.assertEqual(any(c[0] == "scrot" for c in commands), ready and not offscreen and not runtime_error)
            self.assertEqual(output.exists(), ready and not offscreen and not runtime_error)

    def test_ready_scene_is_captured_without_forcing_native_resize(self):
        self.exercise(True)

    def test_offscreen_window_refuses_capture(self):
        self.exercise(True, offscreen=True)

    def test_runtime_error_refuses_capture_even_when_geometry_is_ready(self):
        self.exercise(True, runtime_error=True)

    def test_missing_scene_readiness_refuses_capture(self):
        self.exercise(False)


if __name__ == "__main__":
    unittest.main()
