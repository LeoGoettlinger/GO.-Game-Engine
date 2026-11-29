#!/usr/bin/env python3
"""Actual synthetic-only Automatic Commit UI against a disposable local remote."""

# Copyright (c) 2026 SampleCraft / GO. Game Engine contributors
# SPDX-License-Identifier: MIT

import csv
import io
import json
import subprocess
import tempfile
import time
from pathlib import Path


def git(project: Path, *args: str) -> str:
    return subprocess.check_output(["git", "-C", str(project), *args], text=True, timeout=20).strip()


def prepare(project: Path) -> None:
    if not (project / ".go_agent_acceptance").is_file():
        raise RuntimeError("Only disposable synthetic fixtures permitted")
    remote = project.parent / "synthetic-remote.git"
    subprocess.run(["git", "init", "--bare", str(remote)], check=True, timeout=20)
    git(project, "init", "-b", "main")
    git(project, "config", "user.name", "GO Synthetic Acceptance")
    git(project, "config", "user.email", "synthetic@example.invalid")
    with (project / "project.godot").open("a") as config:
        config.write(
            "\n[go]\ngit_suite/enabled=true\ngit_suite/remind_on_open=false\ngit_suite/remind_on_close=false\ngit_suite/lfs/enabled=false\n"
        )
    (project / ".gitignore").write_text(".godot/\n")
    git(project, "add", ".")
    git(project, "commit", "-m", "test: initialize synthetic fixture")
    git(project, "remote", "add", "origin", str(remote))
    git(project, "push", "-u", "origin", "main")
    (project / "synthetic-note.txt").write_text("Synthetic acceptance: document blue player movement.\n")
    hook = project / ".git/hooks/pre-push"
    hook.write_text('#!/bin/sh\ntouch "$(git rev-parse --git-dir)/go-ui-pushing"\nsleep 12\n')
    hook.chmod(0o755)


def click(words: set[str], evidence: Path) -> None:
    from PIL import Image, ImageOps

    subprocess.run(["scrot", str(evidence)], check=True, timeout=10)
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder) / "ocr.png"
        with Image.open(evidence) as source:
            # Remove the dark button backgrounds before inversion; otherwise
            # Tesseract treats bright button outlines as strokes in the labels.
            ImageOps.invert(source.convert("L").point(lambda pixel: 255 if pixel > 150 else 0)).resize((
                source.width * 2,
                source.height * 2,
            )).save(path)
        text = subprocess.check_output(["tesseract", str(path), "stdout", "--psm", "11", "tsv"], text=True, timeout=30)
    groups = {}
    for row in csv.DictReader(io.StringIO(text), delimiter="\t", quoting=csv.QUOTE_NONE):
        if row.get("text", "").strip():
            key = tuple(row[k] for k in ("block_num", "par_num", "line_num"))
            groups.setdefault(key, []).append(row)
    matches = []
    for rows in groups.values():
        normalized = {r["text"].lower().strip('“”".,[]|') for r in rows}
        if words == {"refresh"} and not {"commit", "pull", "push"}.issubset(normalized):
            continue
        if words.issubset(normalized) and len(normalized) <= 7:
            matches.append([r for r in rows if r["text"].lower().strip('“”".,[]|') in words])
    if len(matches) != 1:
        raise RuntimeError(f"Ambiguous control {words}: {[[r['text'] for r in rows] for rows in groups.values()]}")
    rows = matches[0]
    x = min(int(r["left"]) for r in rows) // 2 + 8
    y = min(int(r["top"]) for r in rows) // 2 + 6
    subprocess.run(["xdotool", "mousemove", "--sync", str(x), str(y), "click", "1"], check=True, timeout=10)
    time.sleep(0.5)


def exercise(project: Path, log_path: Path, origin: tuple[int, int]) -> None:
    if not (project / ".go_agent_acceptance").is_file():
        raise RuntimeError("Not a synthetic fixture")
    remote = project.parent / "synthetic-remote.git"
    if git(project, "remote", "get-url", "origin") != str(remote):
        raise RuntimeError("Only the disposable local bare remote is permitted")
    before = git(project, "rev-parse", "HEAD")
    logs = log_path.parent
    click({"refresh"}, logs / "commit-refresh.png")
    time.sleep(3)
    click({"automatic", "commit"}, logs / "commit-before.png")
    click({"commit", "and", "push"}, logs / "commit-confirmation.png")
    marker = project / ".git/go-ui-pushing"
    deadline = time.monotonic() + 150
    while not marker.exists():
        if time.monotonic() > deadline:
            subprocess.run(["scrot", str(logs / "commit-failed.png")], check=True)
            raise RuntimeError("Automatic Commit never reached its real pre-push hook")
        time.sleep(0.1)
    subprocess.run(["scrot", str(logs / "commit-locked.png")], check=True)
    # The same real chat interaction is used only AFTER the overlay ends to
    # verify recovery. During the overlay, test that Ctrl+N cannot open a scene.
    subprocess.run(["xdotool", "key", "--clearmodifiers", "ctrl+n"], check=True)
    time.sleep(0.5)
    subprocess.run(["scrot", str(logs / "commit-lock-input.png")], check=True)
    deadline = time.monotonic() + 45
    while git(remote, "rev-parse", "main") == before:
        if time.monotonic() > deadline:
            raise RuntimeError("Commit was not pushed to the disposable remote")
        time.sleep(0.2)
    after = git(project, "rev-parse", "HEAD")
    subject = git(project, "log", "-1", "--format=%s")
    if after == before or git(remote, "rev-parse", "main") != after:
        raise RuntimeError("Local and remote commit mismatch")
    if subject == "chore: update project files":
        raise RuntimeError("Fallback commit is not live-model acceptance")
    if git(project, "status", "--porcelain"):
        raise RuntimeError("Commit left unexpected changes")
    time.sleep(2)
    from go_live_editor_interaction import exercise as chat

    chat(project, log_path, origin)
    (logs / "commit-result.json").write_text(
        json.dumps(
            {
                "passed": True,
                "before": before,
                "after": after,
                "subject": subject,
                "remote": "disposable local bare repository",
                "scope": "actual confirmation, live non-fallback message, commit and push, subsequent native chat; lock-input screenshots require review; push rejection not covered",
            },
            indent=2,
        )
        + "\n"
    )
    print("GO_LIVE_COMMIT_OK: actual UI commit/push and subsequent live chat")
