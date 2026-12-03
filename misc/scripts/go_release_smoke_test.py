#!/usr/bin/env python3
"""Release verification harness tests; not compiled-editor acceptance."""

# Copyright (c) 2026 SampleCraft / GO. Game Engine contributors
# SPDX-License-Identifier: MIT

import hashlib
import json
import stat
import tempfile
import unittest
import zipfile
from pathlib import Path
from unittest.mock import patch

import go_release_smoke as smoke


class ReleaseTests(unittest.TestCase):
    def test_checksums_cover_both_archives_and_detect_tampering(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            paths = [root / "release.zip", root / "templates.tpz"]
            for path in paths:
                path.write_bytes(b"fixture")
            sums = root / "SHA256SUMS.txt"
            sums.write_text("".join(f"{smoke.digest(p)}  {p.name}\n" for p in paths), encoding="utf-8")
            self.assertEqual(smoke.verify_checksums(root), paths)
            paths[0].write_bytes(b"changed")
            with self.assertRaises(ValueError):
                smoke.verify_checksums(root)

    def test_checksum_paths_cannot_escape_artifact_directory(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / "SHA256SUMS.txt").write_text(hashlib.sha256(b"").hexdigest() + "  ../outside\n")
            with self.assertRaises(ValueError):
                smoke.verify_checksums(root)

    def test_extract_refuses_unsafe_duplicate_and_linked_entries_before_writing(self):
        for names in (["../escape"], ["/absolute"], ["C:/drive"], ["a\\b"], ["FILE", "file"], ["linked"]):
            with self.subTest(names=names), tempfile.TemporaryDirectory() as temporary:
                root = Path(temporary)
                archive = root / "release.zip"
                with zipfile.ZipFile(archive, "w") as output:
                    for name in names:
                        entry = zipfile.ZipInfo(name)
                        # ZipInfo normalizes backslashes on Windows. Preserve
                        # malicious raw member names for the extraction test.
                        entry.filename = name
                        if name == "linked":
                            entry.external_attr = (stat.S_IFLNK | 0o777) << 16
                        output.writestr(entry, "fixture")
                with self.assertRaises(ValueError):
                    smoke.extract_release(archive, root / "unpacked")
                self.assertFalse((root / "unpacked").exists())

    def test_extract_keeps_contents_and_refuses_existing_destination(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            archive = root / "release.zip"
            with zipfile.ZipFile(archive, "w") as output:
                output.writestr("nested/file.txt", "fixture")
            smoke.extract_release(archive, root / "unpacked")
            self.assertEqual((root / "unpacked/nested/file.txt").read_text(), "fixture")
            with self.assertRaises(ValueError):
                smoke.extract_release(archive, root / "unpacked")

    def test_combined_candidate_configuration_is_explicit_and_offline(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            package = root / "package"
            bundle = package / "go_bundled_plugins"
            entries = []
            for name in (*smoke.CORE_CANDIDATES, "dialogue_manager"):
                addon = bundle / name / "addons" / name
                addon.mkdir(parents=True)
                (addon / "plugin.cfg").write_text("[plugin]\n")
                entries.append({"id": name, "addon_path": f"addons/{name}"})
            (bundle / "plugins.json").write_text(json.dumps({"plugins": entries}))
            configurations = []

            def run(name, command, project, env, logs):
                configurations.append((project / "project.godot").read_text())
                self.assertIn("--headless", command)
                self.assertTrue((project / "addons/dialogue_manager/plugin.cfg").is_file())
                self.assertTrue(Path(env["HOME"]).is_relative_to(root))

            with patch.object(smoke, "run_step", side_effect=run):
                smoke.check_combined_core(package, package / "editor", root, root)
            self.assertIn("[editor_plugins]", configurations[0])
            self.assertEqual(configurations[0], configurations[1])
            self.assertIn("[editor_plugins]", configurations[1])
            self.assertIn('Dialogic="*res://addons/dialogic/Core/DialogicGameHandler.gd"', configurations[1])
            self.assertNotIn("dialogue_manager", configurations[1])
            for name in smoke.CORE_CANDIDATES:
                self.assertIn(f"res://addons/{name}/plugin.cfg", configurations[1])


if __name__ == "__main__":
    unittest.main()
