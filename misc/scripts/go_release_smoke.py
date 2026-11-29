#!/usr/bin/env python3
"""Test downloaded release archives, not build-tree binaries or installed Godot.

Linux can require a disconnected network namespace. Windows uses an isolated
user profile but does not claim OS-enforced network isolation. This is not a
manual Project Manager/approval-dialog acceptance test.
"""

# Copyright (c) 2026 SampleCraft / GO. Game Engine contributors
# SPDX-License-Identifier: MIT

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import shutil
import socket
import stat
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path, PurePosixPath

import go_plugin_startup_smoke as plugins
from go_export_smoke import run_step

SCRIPTS = Path(__file__).resolve().parent
CORE_CANDIDATES = ("dialogic", "phantom_camera", "godot_state_charts")


def digest(path: Path) -> str:
    result = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            result.update(chunk)
    return result.hexdigest()


def verify_checksums(artifacts: Path) -> list[Path]:
    sums = list(artifacts.glob("*SHA256SUMS.txt"))
    if len(sums) != 1:
        raise ValueError("Expected exactly one platform checksum manifest")
    verified = []
    for line in sums[0].read_text(encoding="utf-8").splitlines():
        match = re.fullmatch(r"([0-9a-f]{64})  ([A-Za-z0-9_.-]+)", line)
        if not match:
            raise ValueError("Unsafe or malformed checksum record")
        path = artifacts / match[2]
        if path in verified or path.is_symlink() or not path.is_file() or digest(path) != match[1]:
            raise ValueError(f"Duplicate, missing or mismatched archive: {path.name}")
        verified.append(path)
    if len(verified) != 2 or sorted(p.suffix for p in verified) != [".tpz", ".zip"]:
        raise ValueError("Expected one release ZIP and one template TPZ")
    return verified


def extract_release(archive: Path, destination: Path) -> None:
    if destination.exists():
        raise ValueError("Extraction destination must not already exist")
    with zipfile.ZipFile(archive) as source:
        entries = source.infolist()
        if len(entries) > 30000 or sum(e.file_size for e in entries) > 2 * 1024**3:
            raise ValueError("Oversized release archive")
        seen = set()
        for entry in entries:
            # ZipInfo normalizes backslashes on Windows; validate the raw name
            # as well, before any platform-dependent extraction semantics apply.
            path = PurePosixPath(entry.orig_filename)
            if (
                path.is_absolute()
                or ".." in path.parts
                or ":" in entry.filename
                or "\\" in entry.orig_filename
                or stat.S_ISLNK(entry.external_attr >> 16)
                or not path.parts
                or path.as_posix().casefold() in seen
            ):
                raise ValueError("Unsafe or duplicate release archive entry")
            seen.add(path.as_posix().casefold())
        destination.mkdir(parents=True)
        for entry in entries:
            target = destination / entry.filename
            if entry.is_dir():
                target.mkdir(parents=True, exist_ok=True)
            else:
                target.parent.mkdir(parents=True, exist_ok=True)
                with source.open(entry) as src, target.open("wb") as dst:
                    shutil.copyfileobj(src, dst)


def isolated_env(root: Path) -> dict[str, str]:
    env = os.environ.copy()
    for key in ("HOME", "APPDATA", "LOCALAPPDATA", "XDG_DATA_HOME", "XDG_CONFIG_HOME", "XDG_CACHE_HOME"):
        directory = root / key.lower()
        directory.mkdir(parents=True, exist_ok=True)
        env[key] = str(directory)
    return env


def run_export_pipeline(command: list[str], root: Path, env: dict[str, str], logs: Path) -> None:
    result = subprocess.run(command, cwd=root, env=env, capture_output=True, text=True, errors="replace", timeout=900)
    text = result.stdout + result.stderr
    (logs / "unpacked-player-exports.log").write_text(text, encoding="utf-8")
    print(text[-12000:])
    if result.returncode:
        raise RuntimeError(f"Unpacked player/export pipeline failed: {result.returncode}")


def check_combined_core(package: Path, editor: Path, root: Path, logs: Path) -> None:
    """Test proposed defaults together without changing the shipped manifest."""
    project = root / "combined-core"
    project.mkdir()
    manifest = json.loads((package / "go_bundled_plugins/plugins.json").read_text(encoding="utf-8"))
    selected = [p for p in manifest["plugins"] if p["id"] in CORE_CANDIDATES]
    if {p["id"] for p in selected} != set(CORE_CANDIDATES):
        raise ValueError("Missing proposed core addon")
    enabled = []
    for plugin in manifest["plugins"]:
        # Project creation copies all source addons, not only the active three.
        # Keep the inactive dialogue alternative present during the cold scan.
        if plugin.get("type", "gdscript") != "gdscript":
            continue
        addon = plugin["addon_path"]
        shutil.copytree(package / "go_bundled_plugins" / plugin["id"] / addon, project / addon)
        if plugin["id"] in CORE_CANDIDATES:
            enabled.append(json.dumps(f"res://{addon}/plugin.cfg"))
    base = (
        'config_version=5\n[application]\nconfig/name="GO. Combined Core Acceptance"\n'
        '[rendering]\nrenderer/rendering_method="gl_compatibility"\n'
        '[autoload]\nDialogic="*res://addons/dialogic/Core/DialogicGameHandler.gd"\n'
    )
    config = project / "project.godot"
    # Exercise a genuinely new project: defaults are enabled before the first
    # scan, not just after a preparatory import has populated the UID cache.
    configuration = base + "[editor_plugins]\nenabled=PackedStringArray(" + ", ".join(enabled) + ")\n"
    config.write_text(configuration, encoding="utf-8")
    env = isolated_env(root / "combined-profile")
    run_step(
        "combined-core-import", [str(editor), "--headless", "--path", str(project), "--import"], project, env, logs
    )
    config.write_text(configuration, encoding="utf-8")
    run_step(
        "combined-core-startup",
        [str(editor), "--headless", "--path", str(project), "--editor", "--quit-after", "120"],
        project,
        env,
        logs,
    )


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--artifacts", type=Path, required=True)
    parser.add_argument("--platform", choices=("linux", "windows"), required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--require-offline-network", action="store_true")
    args = parser.parse_args()
    logs = args.output.resolve()
    logs.mkdir(parents=True, exist_ok=True)
    report: dict[str, object] = {"passed": False, "platform": args.platform, "network_isolated": False}
    try:
        if args.require_offline_network:
            if args.platform != "linux" or {name for _, name in socket.if_nameindex()} != {"lo"}:
                raise RuntimeError("Expected a Linux network namespace with no external interfaces")
            report["network_isolated"] = True
        verified = verify_checksums(args.artifacts.resolve())
        archive = next(p for p in verified if p.suffix == ".zip")
        template_archive = next(p for p in verified if p.suffix == ".tpz")
        report["archive_sha256"] = digest(archive)
        with tempfile.TemporaryDirectory(prefix="go-unpacked-release-") as temporary:
            root = Path(temporary)
            package = root / "package"
            extract_release(archive, package)
            for name in (
                "LICENSE.txt",
                "AUTHORS.md",
                "README.md",
                "INSTALL.md",
                "THIRD_PARTY_LICENSES.txt",
                "go_project_template/splash.png",
            ):
                if not (package / name).is_file():
                    raise RuntimeError(f"Missing packaged file: {name}")
            if "WARNING: license file missing" in (package / "THIRD_PARTY_LICENSES.txt").read_text(encoding="utf-8"):
                raise RuntimeError("Incomplete packaged license bundle")
            if digest(package / "export_templates.tpz") != digest(template_archive):
                raise RuntimeError("Embedded template archive differs from the separately shipped TPZ")
            versions = list((package / "templates").glob("*/version.txt"))
            if len(versions) != 1 or versions[0].read_text().strip() != versions[0].parent.name:
                raise RuntimeError("Invalid packaged template directory/version")
            template_dir = versions[0].parent
            if args.platform == "linux":
                editor = package / "go.linuxbsd.editor.x86_64"
                debug, release = (template_dir / f"linux_{kind}.x86_64" for kind in ("debug", "release"))
            else:
                editor = package / "GO. Game Engine.exe"
                debug, release = (template_dir / f"windows_{kind}_x86_64.exe" for kind in ("debug", "release"))
            for binary in (editor, debug, release):
                if not binary.is_file():
                    raise RuntimeError(f"Missing packaged executable: {binary.name}")
                binary.chmod(0o755)
            env = isolated_env(root / "profile")
            run_step(
                "unpacked-editor",
                [sys.executable, str(SCRIPTS / "go_editor_smoke.py"), "--editor", str(editor)],
                root,
                env,
                logs,
            )
            run_export_pipeline(
                [
                    sys.executable,
                    str(SCRIPTS / "go_export_smoke.py"),
                    "--agent-created",
                    "--platform",
                    args.platform,
                    "--editor",
                    str(editor),
                    "--debug-template",
                    str(debug),
                    "--release-template",
                    str(release),
                    "--output-dir",
                    str(logs / "exports"),
                ],
                root,
                env,
                logs,
            )
            original_root, original_argv = plugins.ROOT, sys.argv
            try:
                plugins.ROOT = package
                sys.argv = [
                    "packaged-plugins",
                    "--editor",
                    str(editor),
                    "--extensions-dir",
                    str(package / "go_bundled_plugins"),
                    "--output",
                    str(logs / "plugins"),
                ]
                if plugins.main():
                    raise RuntimeError("Packaged plugin startup failed")
            finally:
                plugins.ROOT, sys.argv = original_root, original_argv
            check_combined_core(package, editor, root, logs)
            report["combined_core_candidates"] = list(CORE_CANDIDATES)
            report["passed"] = True
    except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as error:
        report["error"] = str(error)
        print(str(error), file=sys.stderr)
    (logs / "release-acceptance.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
