#!/usr/bin/env python3
"""Offline archive-validation regressions; not native extension startup tests."""

# Copyright (c) 2026 SampleCraft / GO. Game Engine contributors
# SPDX-License-Identifier: MIT

import hashlib
import io
import json
import tempfile
import unittest
import zipfile
from pathlib import Path

from go_bundle_extensions import apply_release_patches, unpack


class ArchiveTests(unittest.TestCase):
    def archive(self, extra=None):
        stream = io.BytesIO()
        with zipfile.ZipFile(stream, "w") as archive:
            for name, value in {
                "package/addons/example/example.gdextension": "[configuration]",
                "package/addons/example/bin/example.so": "fixture",
                "package/addons/example/LICENSE": "fixture license",
                **(extra or {}),
            }.items():
                archive.writestr(name, value)
        return stream.getvalue()

    def plugin(self, data):
        return {
            "id": "example",
            "addon_path": "addons/example",
            "license_file": "addons/example/LICENSE",
            "release_asset": {"sha256": hashlib.sha256(data).hexdigest()},
        }

    def test_terrain_dock_patch_records_source_and_keeps_panel_owner(self):
        with tempfile.TemporaryDirectory() as tmp:
            destination = Path(tmp)
            source = destination / "src/asset_dock.gd"
            source.parent.mkdir()
            original = (
                b"# Upstream copyright\nfunc remove_dock(p_force: bool = false) -> void:\n\tplugin.remove_dock(_dock)\n"
            )
            source.write_bytes(original)
            plugin = {"id": "terrain_3d", "tag": "v1.0.2-stable"}
            apply_release_patches(plugin, destination)
            patched = source.read_bytes()
            self.assertTrue(patched.startswith(b"# Upstream copyright\n"))
            self.assertIn(b"_dock.remove_child(self)\n\t_dock.queue_free()", patched)
            records = json.loads((destination / "go-release-patches.json").read_text())
            self.assertEqual(records[0]["before_sha256"], hashlib.sha256(original).hexdigest())
            self.assertEqual(records[0]["after_sha256"], hashlib.sha256(patched).hexdigest())
            with self.assertRaises(ValueError):
                apply_release_patches(plugin, destination)
            self.assertEqual(source.read_bytes(), patched)

    def test_terrain_patch_refuses_changed_source_or_version(self):
        with tempfile.TemporaryDirectory() as tmp:
            destination = Path(tmp)
            source = destination / "src/asset_dock.gd"
            source.parent.mkdir()
            source.write_text("changed upstream", encoding="utf-8")
            for tag in ("v1.0.2-stable", "different-version"):
                with self.assertRaises(ValueError):
                    apply_release_patches({"id": "terrain_3d", "tag": tag}, destination)
            self.assertEqual(source.read_text(), "changed upstream")

    def test_valid_bundle_and_no_overwrite(self):
        data = self.archive()
        with tempfile.TemporaryDirectory() as tmp:
            output = Path(tmp)
            unpack(data, self.plugin(data), output, "linux")
            self.assertTrue((output / "example/.release-origin.json").is_file())
            with self.assertRaises(ValueError):
                unpack(data, self.plugin(data), output, "linux")

    def test_hash_mismatch(self):
        data = self.archive()
        with tempfile.TemporaryDirectory() as tmp, self.assertRaises(ValueError):
            unpack(data + b"changed", self.plugin(data), Path(tmp), "linux")

    def test_traversal(self):
        data = self.archive({"../outside": "bad"})
        with tempfile.TemporaryDirectory() as tmp, self.assertRaises(ValueError):
            unpack(data, self.plugin(data), Path(tmp), "linux")

    def test_platform_binary_required(self):
        data = self.archive()
        with tempfile.TemporaryDirectory() as tmp, self.assertRaises(ValueError):
            unpack(data, self.plugin(data), Path(tmp), "windows")

    def test_ambiguous_addon(self):
        data = self.archive({"other/example/example.gdextension": "ambiguous"})
        with tempfile.TemporaryDirectory() as tmp, self.assertRaises(ValueError):
            unpack(data, self.plugin(data), Path(tmp), "linux")


if __name__ == "__main__":
    unittest.main()
