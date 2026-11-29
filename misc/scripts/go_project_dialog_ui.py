#!/usr/bin/env python3
"""Real Project Manager input against a disposable unpacked release; no AI/network."""

# Copyright (c) 2026 SampleCraft / GO. Game Engine contributors
# SPDX-License-Identifier: MIT

import argparse
import csv
import io
import json
import os
import re
import signal
import subprocess
import tempfile
import time
from pathlib import Path

from go_export_smoke import run_step
from go_release_smoke import extract_release, isolated_env, verify_checksums


def input_command(*args: str) -> None:
    subprocess.run(["xdotool", *args], check=True, timeout=15)


def click_text(image: Path, words: set[str], exact: bool = False, title: str = "Create New Project") -> None:
    subprocess.run(["scrot", str(image)], check=True, timeout=15)
    from PIL import Image, ImageOps

    windows = subprocess.check_output(
        ["xdotool", "search", "--onlyvisible", "--name", "^" + re.escape(title) + "$"], text=True, timeout=15
    ).splitlines()
    if len(windows) != 1:
        raise RuntimeError(f"Expected exactly one real {title} dialog")
    info = subprocess.check_output(["xwininfo", "-id", windows[0]], text=True, timeout=15)
    values = []
    for label in ("Absolute upper-left X", "Absolute upper-left Y", "Width", "Height"):
        match = re.search(rf"{label}:\s*(-?\d+)", info)
        if not match:
            raise RuntimeError("Missing native dialog geometry")
        values.append(int(match[1]))
    x, y, width, height = values
    screen_width, screen_height = map(
        int, subprocess.check_output(["xdotool", "getdisplaygeometry"], text=True, timeout=15).split()
    )
    if x < 0 or y < 0 or x + width > screen_width or y + height > screen_height:
        raise RuntimeError(f"{title} extends beyond the actual desktop")
    # OCR preprocessing is temporary only. Evidence always retains the original
    # untouched desktop screenshot, not an enhanced image.
    with tempfile.TemporaryDirectory(prefix="go-dialog-ocr-") as temporary:
        ocr_path = Path(temporary) / "dialog.png"
        with Image.open(image) as source:
            crop = source.crop((x, y, x + width, y + height)).convert("L")
            ImageOps.invert(crop).resize((width * 2, height * 2)).save(ocr_path)
        text = subprocess.check_output(
            ["tesseract", str(ocr_path), "stdout", "--psm", "11", "tsv"], text=True, timeout=30
        )
    groups: dict[tuple[str, ...], list[dict[str, str]]] = {}
    for row in csv.DictReader(io.StringIO(text), delimiter="\t", quoting=csv.QUOTE_NONE):
        if row.get("text", "").strip():
            key = tuple(row[k] for k in ("block_num", "par_num", "line_num"))
            groups.setdefault(key, []).append(row)
    matches = []
    for rows in groups.values():
        found = {r["text"].strip().lower() for r in rows}
        if (found == words) if exact else words.issubset(found):
            matches.append(rows)
    if len(matches) != 1:
        print("OCR lines:", [[r["text"] for r in rows] for rows in groups.values()], flush=True)
        raise RuntimeError(f"Expected one visible control matching {sorted(words)}, found {len(matches)}")
    rows = matches[0]
    left = min(int(r["left"]) for r in rows)
    top = min(int(r["top"]) for r in rows)
    height = max(int(r["height"]) for r in rows)
    input_command("mousemove", "--sync", str(x + left // 2 + 8), str(y + top // 2 + height // 4), "click", "1")
    time.sleep(0.3)


def scenario(editor: Path, root: Path, logs: Path, enabled: bool) -> None:
    name = "git-on" if enabled else "git-off"
    target = root / name
    target.mkdir()
    profile = root / (name + "-profile")
    env = isolated_env(profile)
    env["LANG"] = "en_US.UTF-8"
    logfile = logs / f"{name}-manager.log"
    with logfile.open("w", encoding="utf-8") as log:
        process = subprocess.Popen(
            [
                str(editor),
                "--project-manager",
                "--rendering-method",
                "gl_compatibility",
                "--rendering-driver",
                "opengl3",
                "--audio-driver",
                "Dummy",
                "--language",
                "en",
            ],
            cwd=root,
            env=env,
            stdout=log,
            stderr=subprocess.STDOUT,
            start_new_session=True,
        )
        try:
            subprocess.run(
                ["xdotool", "search", "--sync", "--onlyvisible", "--pid", str(process.pid)], check=True, timeout=60
            )
            time.sleep(3)
            input_command("key", "--clearmodifiers", "ctrl+n")
            time.sleep(1)
            input_command("key", "--clearmodifiers", "ctrl+a")
            input_command("type", "--clearmodifiers", "GO UI " + name)
            input_command("key", "Tab", "space", "Tab", "ctrl+a")
            input_command("type", "--clearmodifiers", str(target))
            time.sleep(1)
            # Keep Edit Now off: reopening is independently tested below, and
            # the UI test must not leak a child editor into the next scenario.
            click_text(logs / f"{name}-before.png", {"edit", "now"})
            if not enabled:
                click_text(logs / f"{name}-toggle.png", {"enable", "git", "suite"})
            subprocess.run(["scrot", str(logs / f"{name}-dialog.png")], check=True, timeout=15)
            click_text(logs / f"{name}-submit.png", {"create"}, exact=True)
            deadline = time.monotonic() + 30
            config = target / "project.godot"
            while time.monotonic() < deadline:
                if config.is_file() and "git_suite/enabled=" in config.read_text(encoding="utf-8"):
                    break
                if process.poll() is not None:
                    raise RuntimeError("Project Manager exited before saving the new project")
                time.sleep(0.2)
            text = config.read_text(encoding="utf-8")
            expected = "true" if enabled else "false"
            for setting in ("git_suite/enabled", "git_suite/remind_on_open", "git_suite/remind_on_close"):
                if f"{setting}={expected}" not in text:
                    raise RuntimeError(f"Incorrect UI-created project setting: {setting}")
            if 'boot_splash/image="res://splash.png"' not in text or not (target / "splash.png").is_file():
                raise RuntimeError("UI-created project is missing GO. splash")
            if enabled:
                if (target / ".git/HEAD").read_text().strip() != "ref: refs/heads/main":
                    raise RuntimeError("Project UI did not initialize branch main")
                for addon in ("dialogic", "phantom_camera", "godot_state_charts"):
                    if (
                        f"res://addons/{addon}/plugin.cfg" not in text
                        or not (target / "addons" / addon / "plugin.cfg").is_file()
                    ):
                        raise RuntimeError(f"Missing active core addon: {addon}")
                if not (target / ".gitattributes").is_file():
                    raise RuntimeError("Default Git LFS selection did not write attributes")
            elif (target / ".git").exists() or (target / "addons").exists():
                raise RuntimeError("Opt-out unexpectedly created a repository/addons")
            (logs / f"{name}-project.godot.txt").write_text(text, encoding="utf-8")
        finally:
            try:
                os.killpg(process.pid, signal.SIGTERM)
            except ProcessLookupError:
                pass
            process.wait(timeout=15)
    run_step(name + "-import", [str(editor), "--headless", "--path", str(target), "--import"], target, env, logs)
    run_step(
        name + "-open",
        [str(editor), "--headless", "--editor", "--path", str(target), "--quit-after", "120"],
        target,
        env,
        logs,
    )
    print(f"GO_PROJECT_DIALOG_OK: {name}; real inputs, settings/files verified, cold import and reopen passed")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--artifacts", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    logs = args.output.resolve()
    logs.mkdir(parents=True, exist_ok=True)
    archives = verify_checksums(args.artifacts.resolve())
    with tempfile.TemporaryDirectory(prefix="go-project-dialog-") as temporary:
        root = Path(temporary)
        package = root / "package"
        extract_release(next(p for p in archives if p.suffix == ".zip"), package)
        editor = package / "go.linuxbsd.editor.x86_64"
        editor.chmod(0o755)
        for enabled in (True, False):
            scenario(editor, root, logs, enabled)
    (logs / "result.json").write_text(
        json.dumps(
            {
                "passed": True,
                "scope": "Linux actual new-project UI; Git on/off; packaged core plugins and splash; cold reopen; no live AI",
            },
            indent=2,
        )
        + "\n"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
