#!/usr/bin/env python3
"""Mocked plugin-startup orchestration tests, not editor/runtime acceptance."""

# Copyright (c) 2026 SampleCraft / GO. Game Engine contributors
# SPDX-License-Identifier: MIT

import io
import json
import subprocess
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest.mock import patch

import go_plugin_startup_smoke as smoke


class StartupTests(unittest.TestCase):
    def check_result(self, output, expected, phases, exit_code=0):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            bundle = root / "go_bundled_plugins"
            addon = bundle / "fixture/addons/fixture"
            addon.mkdir(parents=True)
            (addon / "plugin.cfg").write_text('[plugin]\nname="Fixture"\n', encoding="utf-8")
            (bundle / "plugins.json").write_text(
                json.dumps({"plugins": [{"id": "fixture", "type": "gdscript", "addon_path": "addons/fixture"}]}),
                encoding="utf-8",
            )
            args = [
                "smoke",
                "--editor",
                str(root / "editor"),
                "--extensions-dir",
                str(root),
                "--output",
                str(root / "results"),
            ]
            with (
                patch.object(smoke, "ROOT", root),
                patch("sys.argv", args),
                patch.object(
                    smoke.subprocess, "run", return_value=subprocess.CompletedProcess([], exit_code, output, "")
                ) as run,
            ):
                with redirect_stdout(io.StringIO()) as captured:
                    self.assertEqual(smoke.main(), expected)
                self.assertEqual(run.call_count, phases)
                for call in run.call_args_list:
                    command = call.args[0]
                    project = Path(command[command.index("--path") + 1])
                    self.assertFalse(project.is_relative_to(root))
                if expected:
                    if exit_code:
                        self.assertIn(f"GO_PLUGIN_PROCESS_EXIT: {exit_code}", captured.getvalue())
                    else:
                        self.assertIn("SCRIPT ERROR: broken addon", captured.getvalue())
            summary = json.loads((root / "results/summary.json").read_text(encoding="utf-8"))
            self.assertEqual(bool(summary["failures"]), bool(expected))

    def test_link_map_relocates_only_the_engine_frames(self):
        with tempfile.TemporaryDirectory() as tmp:
            editor = Path(tmp) / "editor"
            editor.with_name("go-editor.map").write_text(
                "  0x00001000 Cleanup::release()\n  0x00002000 Cleanup::finish()\n", encoding="utf-8"
            )
            trace = f"0x55550000 0x55554000 0x4000 0x0 r-xp {editor}\n#0  0x55551008 in ?? ()\n#1  0x77771000 in external ()\n"
            resolved = smoke.resolve_link_map(trace, editor)
            self.assertIn("Cleanup::release() + 0x8", resolved)
            self.assertNotIn("#1", resolved)
            self.assertIn("refusing to guess", smoke.resolve_link_map("#0 0x55551008", editor))
            self.assertIn("Cleanup::release()", smoke.backtrace_summary(resolved + trace))

    def test_backtrace_keeps_timeout_and_never_uses_shell(self):
        with (
            patch.object(smoke.shutil, "which", return_value="/usr/bin/gdb"),
            patch.object(smoke.subprocess, "run", side_effect=subprocess.TimeoutExpired(["gdb"], 180)) as run,
        ):
            self.assertIn(
                "original plugin failure remains unresolved", smoke.capture_backtrace(["editor", "--import"], {})
            )
            self.assertNotIn("shell", run.call_args.kwargs)
            self.assertEqual(run.call_args.args[0][-3:], ["--args", "editor", "--import"])

    def test_nonzero_native_exit_is_not_accepted_without_error_text(self):
        self.check_result("Editor layout loaded", 1, 1, exit_code=-11)

    def test_import_then_enabled_startup(self):
        self.check_result("Editor started", 0, 2)

    def test_script_error_fails_even_with_zero_exit(self):
        self.check_result("\x1b[31mSCRIPT ERROR: broken addon\x1b[0m\n" + "import progress\n" * 1000, 1, 1)


if __name__ == "__main__":
    unittest.main()
