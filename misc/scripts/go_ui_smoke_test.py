#!/usr/bin/env python3
"""Mocked UI capture sequencing tests; not visual editor acceptance."""

# Copyright (c) 2026 SampleCraft / GO. Game Engine contributors
# SPDX-License-Identifier: MIT

import subprocess
import tempfile
import unittest
from pathlib import Path
from unittest.mock import MagicMock, Mock, patch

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

    def test_live_chat_rejects_nonfixture_before_any_input(self):
        import go_live_editor_interaction as live

        with tempfile.TemporaryDirectory() as temporary, patch.object(live.subprocess, "run") as run:
            root = Path(temporary)
            with self.assertRaises(RuntimeError):
                live.exercise(root, root / "editor.log", (0, 0))
            run.assert_not_called()

    def test_live_commit_rejects_nonfixture_before_any_input(self):
        import go_live_commit_ui as live

        with tempfile.TemporaryDirectory() as temporary, patch.object(live.subprocess, "run") as run:
            root = Path(temporary)
            with self.assertRaises(RuntimeError):
                live.exercise(root, root / "editor.log", (0, 0))
            with self.assertRaises(RuntimeError):
                live.prepare(root)
            run.assert_not_called()

    def test_live_commit_refuses_external_remote(self):
        import go_live_commit_ui as live

        with (
            tempfile.TemporaryDirectory() as temporary,
            patch.object(live, "git", return_value="https://example.invalid/repo"),
            patch.object(live.subprocess, "run") as click,
        ):
            root = Path(temporary)
            (root / ".go_agent_acceptance").write_text("fixture")
            with self.assertRaises(RuntimeError):
                live.exercise(root, root / "editor.log", (0, 0))
            click.assert_not_called()

    def test_live_chat_rejects_changed_geometry_before_any_input(self):
        import go_live_editor_interaction as live

        with tempfile.TemporaryDirectory() as temporary, patch.object(live.subprocess, "run") as run:
            root = Path(temporary)
            (root / ".go_agent_acceptance").write_text("fixture")
            (root / "project.godot").write_text('config/name="GO. Agent Acceptance"')
            log = root / "editor.log"
            log.write_text("GO_EDITOR_DOCK_BOUNDS: GO_ Code Agentics [P: (1.0, 2.0), S: (300.0, 400.0)]")
            with self.assertRaises(RuntimeError):
                live.exercise(root, log, (0, 0))
            run.assert_not_called()


class LiveToolResultTests(unittest.TestCase):
    def check_result(self, text, expected):
        from go_live_commit_ui import approved_tool_completed

        entries = [
            {"role": "You", "text": "Synthetic file request"},
            {"role": "Tool create_script", "text": text},
            {"role": "Assistant", "text": "GO_LIVE_APPROVAL_DONE"},
        ]
        self.assertEqual(approved_tool_completed(entries), expected)

    def test_requires_json_boolean_true_at_top_level(self):
        for text in ('{"ok": true, "result": "Applied"}', '{"result":"Applied", "ok":true}'):
            with self.subTest(text=text):
                self.check_result(text, True)
        for text in (
            '{"ok":false,"example":{"ok":true}}',
            '{"ok":"true"}',
            '{"ok":1}',
            '[{"ok":true}]',
            'not JSON: "ok":true',
            None,
        ):
            with self.subTest(text=text):
                self.check_result(text, False)

    def test_assistant_marker_is_not_a_successful_tool_result(self):
        from go_live_commit_ui import approved_tool_completed

        self.assertFalse(approved_tool_completed([{"role": "Assistant", "text": "GO_LIVE_APPROVAL_DONE"}]))
        self.assertFalse(
            approved_tool_completed([
                {"role": "Assistant", "text": "GO_LIVE_APPROVAL_DONE"},
                {"role": "Tool create_script", "text": '{"ok":true}'},
            ])
        )

    def test_previous_request_success_does_not_pass_new_request(self):
        from go_live_commit_ui import approved_tool_completed

        previous = [
            {"role": "Tool create_script", "text": '{"ok":true}'},
            {"role": "Assistant", "text": "GO_LIVE_APPROVAL_DONE"},
            {"role": "You", "text": "New request"},
        ]
        self.assertFalse(approved_tool_completed(previous))
        self.assertFalse(approved_tool_completed(previous + [{"role": "Assistant", "text": "GO_LIVE_APPROVAL_DONE"}]))

    def test_quoted_marker_and_failed_tool_do_not_pass(self):
        from go_live_commit_ui import approved_tool_completed

        success = {"role": "Tool create_script", "text": '{"ok":true}'}
        self.assertFalse(approved_tool_completed([success, {"role": "Assistant", "text": "Not GO_LIVE_APPROVAL_DONE"}]))
        self.assertFalse(
            approved_tool_completed([
                success,
                {"role": "Tool create_script", "text": '{"ok":false}'},
                {"role": "Assistant", "text": "GO_LIVE_APPROVAL_DONE"},
            ])
        )


class ApprovalControlTests(unittest.TestCase):
    def exercise(self, *, height=600, windows="42\n", ambiguous=False):
        import go_project_dialog_ui as dialog

        geometry = f"Absolute upper-left X: 100\nAbsolute upper-left Y: 100\nWidth: 800\nHeight: {height}\n"
        # Tesseract TSV is not CSV-quoted. An isolated quote must not consume
        # following rows, including the actual Apply button.
        header = "block_num\tpar_num\tline_num\tleft\ttop\twidth\theight\ttext\n"
        tsv = header + '1\t1\t1\t0\t0\t10\t10\t"\n' + "2\t1\t1\t100\t800\t60\t24\tApply\n"
        if ambiguous:
            tsv += "3\t1\t1\t200\t800\t60\t24\tApply\n"
        with (
            tempfile.TemporaryDirectory() as temporary,
            patch.dict("sys.modules", {"PIL": MagicMock()}),
            patch.object(dialog.subprocess, "run"),
            patch.object(
                dialog.subprocess, "check_output", side_effect=[windows, geometry, "1920 1200\n", tsv]
            ) as read,
            patch.object(dialog, "input_command") as click,
            patch.object(dialog.time, "sleep"),
        ):
            if height > 1100 or windows != "42\n" or ambiguous:
                with self.assertRaises(RuntimeError):
                    dialog.click_text(
                        Path(temporary) / "actual.png", {"apply"}, exact=True, title="Code Agentics: Confirm Change"
                    )
                click.assert_not_called()
                if height > 1100:
                    self.assertEqual(read.call_count, 3)  # No OCR of a clipped dialog.
            else:
                dialog.click_text(
                    Path(temporary) / "actual.png", {"apply"}, exact=True, title="Code Agentics: Confirm Change"
                )
                click.assert_called_once_with("mousemove", "--sync", "158", "506", "click", "1")

    def test_clipped_approval_refuses_all_input(self):
        self.exercise(height=1600)

    def test_duplicate_approval_windows_refuse_input(self):
        self.exercise(windows="42\n43\n")

    def test_ambiguous_apply_labels_refuse_input(self):
        self.exercise(ambiguous=True)

    def test_visible_apply_uses_native_origin_and_raw_tsv(self):
        self.exercise()


if __name__ == "__main__":
    unittest.main()
