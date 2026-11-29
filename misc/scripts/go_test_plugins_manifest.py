#!/usr/bin/env python3
"""Small standard-library unit tests for the plugin manifest."""

# Copyright (c) 2026 SampleCraft / GO. Game Engine contributors
# SPDX-License-Identifier: MIT

from __future__ import annotations

import json
import unittest
from pathlib import Path
from typing import Any, ClassVar

ROOT = Path(__file__).resolve().parents[2]
MANIFEST = ROOT / "go_bundled_plugins/plugins.json"


class PluginManifestTests(unittest.TestCase):
    manifest: ClassVar[dict[str, Any]]

    @classmethod
    def setUpClass(cls) -> None:
        cls.manifest = json.loads(MANIFEST.read_text(encoding="utf-8"))

    def test_schema_and_nonempty(self) -> None:
        self.assertEqual(self.manifest["schema_version"], 1)
        self.assertGreater(len(self.manifest["plugins"]), 0)

    def test_all_entries_are_pinned_and_mit(self) -> None:
        for plugin in self.manifest["plugins"]:
            with self.subTest(plugin=plugin["id"]):
                self.assertEqual(len(plugin["commit"]), 40)
                self.assertNotIn("latest", plugin["tag"].lower())
                self.assertEqual(plugin["license"], "MIT")

    def test_only_cold_start_verified_pins_are_default_enabled(self) -> None:
        # Compiled Windows/Linux cold-start evidence: 46245817273 and
        # 46246338528 (all eight source addons present). Not a blanket opt-in.
        expected = {
            "dialogic": "e301e1bb5e62e6de22c6b7748c4372d0570bb4a7",
            "phantom_camera": "cb6e0966ac305202c47f1d1a81c105966e29da96",
            "godot_state_charts": "76d226a3efac66a72aea825382b320c94808f409",
        }
        enabled = {p["id"]: p["commit"] for p in self.manifest["plugins"] if p["default_enabled"]}
        self.assertEqual(enabled, expected)
        for plugin in self.manifest["plugins"]:
            if plugin["default_enabled"]:
                with self.subTest(plugin=plugin["id"]):
                    self.assertTrue(plugin["bundled"])
                    self.assertEqual(plugin["type"], "gdscript")
                    self.assertFalse(set(plugin.get("mutually_exclusive_with", [])) & enabled.keys())

    def test_mutual_exclusion_is_symmetric(self) -> None:
        by_id = {plugin["id"]: plugin for plugin in self.manifest["plugins"]}
        for plugin in self.manifest["plugins"]:
            for other_id in plugin.get("mutually_exclusive_with", []):
                self.assertIn(other_id, by_id)
                self.assertIn(plugin["id"], by_id[other_id].get("mutually_exclusive_with", []))


if __name__ == "__main__":
    unittest.main()
