#!/usr/bin/env python3
"""Start each bundled addon independently in a disposable compiled GO. editor project."""

# Copyright (c) 2026 SampleCraft / GO. Game Engine contributors
# SPDX-License-Identifier: MIT

from __future__ import annotations

import argparse
import bisect
import json
import os
import re
import shutil
import subprocess
import tempfile
from pathlib import Path

from go_annotate_build_log import ANSI, escape_command, summarize

ROOT = Path(__file__).resolve().parents[2]


def resolve_link_map(trace: str, editor: Path) -> str:
    """Nearest linker symbols for PIE engine addresses; not source-line proof."""
    map_path = editor.with_name("go-editor.map")
    if not map_path.is_file():
        return "Link map unavailable; engine addresses remain unresolved.\n"
    ranges = []
    for line in trace.splitlines():
        parts = line.split()
        if len(parts) >= 5 and parts[-1] == str(editor) and all(p.startswith("0x") for p in parts[:4]):
            start, end, _, offset = (int(p, 16) for p in parts[:4])
            ranges.append((start, end, start - offset))
    if not ranges:
        return "Engine load mappings unavailable; refusing to guess relocation.\n"
    symbols = []
    with map_path.open(encoding="utf-8", errors="replace") as stream:
        for line in stream:
            match = re.match(r"^\s+0x([0-9a-fA-F]+)\s+(.+)$", line)
            if match:
                name = match[2].strip()
                if name and not name.startswith(("0x", ".", "*", "PROVIDE", "LOAD")) and " = " not in name:
                    symbols.append((int(match[1], 16), name))
    symbols.sort()
    addresses = [s[0] for s in symbols]
    result = ["Nearest linker symbols (no source-line information):"]
    for frame, address in re.findall(r"(?m)^(#\d+)\s+(0x[0-9a-fA-F]+)", trace):
        pc = int(address, 16)
        for start, end, base in ranges:
            if start <= pc < end:
                relative = pc - base
                index = bisect.bisect_right(addresses, relative) - 1
                if index >= 0:
                    value, name = symbols[index]
                    result.append(f"{frame} engine+{relative:#x}: {name} + {relative - value:#x}")
                break
    return "\n".join(result) + "\n"


def backtrace_summary(trace: str) -> str:
    frames = [line for line in trace.splitlines() if line.startswith("#") or "received signal" in line]
    return "\n".join(frames)[:10000] if frames else trace[-5000:]


def capture_backtrace(command: list[str], env: dict[str, str]) -> str:
    """Diagnostic rerun only: it must never turn the original failure into a pass."""
    debugger = shutil.which("gdb")
    if debugger is None:
        return "GDB unavailable; original plugin failure remains unresolved\n"
    try:
        result = subprocess.run(
            [
                debugger,
                "--batch",
                "--quiet",
                "--nx",
                "--nh",
                "-iex",
                "set auto-load off",
                "-ex",
                "set debuginfod enabled off",
                "-ex",
                "set pagination off",
                "-ex",
                "set print thread-events off",
                "-ex",
                "run",
                "-ex",
                "bt 40",
                "-ex",
                "info sharedlibrary",
                "-ex",
                "info proc mappings",
                "--args",
                *command,
            ],
            env=env,
            capture_output=True,
            text=True,
            errors="replace",
            timeout=180,
        )
        trace = str(ANSI.sub("", result.stdout + result.stderr))
        return resolve_link_map(trace, Path(command[0])) + trace[-32000:]
    except subprocess.TimeoutExpired:
        return "GDB diagnostic exceeded 180 seconds; original plugin failure remains unresolved\n"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--editor", type=Path, required=True)
    parser.add_argument("--extensions-dir", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument(
        "--backtrace", action="store_true", help="Rerun failed native fixtures under GDB for diagnostics"
    )
    args = parser.parse_args()
    editor = args.editor.resolve()
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    manifest = json.loads((ROOT / "go_bundled_plugins/plugins.json").read_text(encoding="utf-8"))
    failures = []
    # Keep fixtures outside the engine checkout. Otherwise Git walks to the
    # parent repository and GO. reads its status as though it were this project.
    with tempfile.TemporaryDirectory(prefix="go-plugin-startup-") as temporary:
        for plugin in manifest["plugins"]:
            project = Path(temporary) / plugin["id"]
            if project.exists():
                raise ValueError(f"Refusing existing smoke project: {project}")
            project.mkdir()
            base = args.extensions_dir.resolve() if plugin["type"] == "gdextension" else ROOT / "go_bundled_plugins"
            source = base / plugin["id"] / plugin["addon_path"]
            shutil.copytree(source, project / plugin["addon_path"])
            config = (
                'config_version=5\n[application]\nconfig/name="GO. Plugin Startup Smoke"\n'
                '[rendering]\nrenderer/rendering_method="gl_compatibility"\n'
            )
            if plugin["id"] == "dialogic":
                config += '[autoload]\nDialogic="*res://addons/dialogic/Core/DialogicGameHandler.gd"\n'
            (project / "project.godot").write_text(config, encoding="utf-8")
            env = os.environ.copy()
            for key in ("HOME", "LOCALAPPDATA", "XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_CACHE_HOME", "APPDATA"):
                home = project / key.lower()
                home.mkdir()
                env[key] = str(home)
            for phase in ("import", "startup"):
                if phase == "startup" and (project / plugin["addon_path"] / "plugin.cfg").is_file():
                    enabled = plugin["addon_path"] + "/plugin.cfg"
                    (project / "project.godot").write_text(
                        config + f'[editor_plugins]\nenabled=PackedStringArray("res://{enabled}")\n', encoding="utf-8"
                    )
                command = [str(editor), "--headless", "--path", str(project)]
                command += ["--import"] if phase == "import" else ["--editor", "--quit-after", "120"]
                try:
                    result = subprocess.run(
                        command, env=env, capture_output=True, text=True, errors="replace", timeout=180
                    )
                    text = ANSI.sub("", result.stdout + result.stderr)
                    failed = result.returncode != 0 or bool(re.search(r"(?m)^(?:SCRIPT ERROR|ERROR):", text))
                    # Some native loaders terminate without an ERROR line. Keep
                    # the exact return code in both artifact and annotation.
                    text = f"GO_PLUGIN_PROCESS_EXIT: {result.returncode}\n" + text
                except subprocess.TimeoutExpired:
                    text = "Editor startup timed out after 180 seconds"
                    failed = True
                (output / f"{plugin['id']}-{phase}.log").write_text(text, encoding="utf-8")
                if failed:
                    failures.append(plugin["id"] + ":" + phase)
                    summary, _ = summarize(text)
                    message = escape_command(failures[-1] + "\n" + text.splitlines()[0] + "\n" + summary[:12000])
                    print(f"::error title=Plugin startup smoke::{message}", flush=True)
                    if args.backtrace and plugin["type"] == "gdextension":
                        # Reproduce first discovery, not a cached second launch.
                        # This directory belongs exclusively to this disposable fixture.
                        if phase == "import":
                            shutil.rmtree(project / ".godot", ignore_errors=True)
                        trace = capture_backtrace(command, env)
                        (output / f"{plugin['id']}-{phase}-backtrace.log").write_text(trace, encoding="utf-8")
                        print(
                            f"::error title=Native plugin diagnostic::{escape_command(plugin['id'] + chr(10) + backtrace_summary(trace))}",
                            flush=True,
                        )
                    break
            else:
                print(f"GO_PLUGIN_STARTUP_OK: {plugin['id']}", flush=True)
    (output / "summary.json").write_text(json.dumps({"failures": failures}, indent=2) + "\n", encoding="utf-8")
    return bool(failures)


if __name__ == "__main__":
    raise SystemExit(main())
