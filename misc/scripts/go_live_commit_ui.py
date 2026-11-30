#!/usr/bin/env python3
"""Actual synthetic-only Automatic Commit UI against a disposable local remote."""

# Copyright (c) 2026 SampleCraft / GO. Game Engine contributors
# SPDX-License-Identifier: MIT

import json
import subprocess
import time
from pathlib import Path


def approved_tool_completed(entries: list[dict]) -> bool:
    """Require a real successful tool result followed by the final assistant reply.

    Text inside error messages, nested JSON and previous assistant answers must
    never substitute for an actual top-level boolean success from the adapter.
    """
    last_request = max(
        (index for index, entry in enumerate(entries) if isinstance(entry, dict) and entry.get("role") == "You"),
        default=-1,
    )
    succeeded = False
    for entry in entries[last_request + 1 :]:
        if not isinstance(entry, dict):
            continue
        if entry.get("role") == "Tool create_script":
            try:
                result = json.loads(entry.get("text", ""))
            except (TypeError, ValueError):
                succeeded = False
                continue
            succeeded = isinstance(result, dict) and result.get("ok") is True
        elif entry.get("role") == "Assistant" and entry.get("text") == "GO_LIVE_APPROVAL_DONE":
            if succeeded:
                return True
    return False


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


def exercise(project: Path, log_path: Path, origin: tuple[int, int]) -> None:
    if not (project / ".go_agent_acceptance").is_file():
        raise RuntimeError("Not a synthetic fixture")
    remote = project.parent / "synthetic-remote.git"
    if git(project, "remote", "get-url", "origin") != str(remote):
        raise RuntimeError("Only the disposable local bare remote is permitted")
    before = git(project, "rev-parse", "HEAD")
    logs = log_path.parent
    import re

    text = log_path.read_text()
    match = re.search(
        r"GO_EDITOR_DOCK_BOUNDS: GO_ Git Suite \[P: \(([\d.]+), ([\d.]+)\), S: \(([\d.]+), ([\d.]+)\)\]", text
    )
    if not match or tuple(map(float, match.groups())) != (1395.0, 650.0, 320.0, 521.0):
        raise RuntimeError("Git fixture layout changed; review before interaction")

    # Coordinates relative to the native dock, checked against reviewed captures.
    # OCR was unstable on antialiased enabled/disabled button labels.
    def press(offset_x: int, offset_y: int, name: str) -> None:
        subprocess.run(["scrot", str(logs / name)], check=True)
        subprocess.run(
            [
                "xdotool",
                "mousemove",
                "--sync",
                str(origin[0] + 1395 + offset_x),
                str(origin[1] + 650 + offset_y),
                "click",
                "1",
            ],
            check=True,
        )
        time.sleep(0.5)

    press(40, 82, "commit-refresh.png")
    time.sleep(3)
    press(80, 156, "commit-before.png")
    subprocess.run(["scrot", str(logs / "commit-confirmation.png")], check=True)
    subprocess.run(["xdotool", "key", "--clearmodifiers", "Return"], check=True)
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
    # Reject a second push at the bare receiver. The local commit must survive,
    # the remote must remain unchanged, and the regular Push control must work
    # again once the receiver allows it. Never rewrite either history.
    reject_hook = remote / "hooks/pre-receive"
    rejected = remote / "go-rejected"
    reject_hook.write_text(f'#!/bin/sh\ntouch "{rejected}"\necho "GO synthetic receiver rejection" >&2\nexit 1\n')
    reject_hook.chmod(0o755)
    marker.unlink()
    (project / "synthetic-note.txt").write_text("Synthetic acceptance: document blue player movement and jump.\n")
    press(40, 82, "reject-refresh.png")
    time.sleep(3)
    press(80, 156, "reject-before.png")
    subprocess.run(["xdotool", "key", "--clearmodifiers", "Return"], check=True)
    deadline = time.monotonic() + 180
    while not rejected.exists():
        if time.monotonic() > deadline:
            raise RuntimeError("Receiver rejection was never exercised")
        time.sleep(0.2)
    time.sleep(3)
    rejected_head = git(project, "rev-parse", "HEAD")
    if rejected_head == after or git(remote, "rev-parse", "main") != after:
        raise RuntimeError("Rejected push did not preserve local/remote history")
    if git(project, "rev-list", "--count", f"{after}..HEAD") != "1":
        raise RuntimeError("Rejected commit history unexpectedly changed")
    subprocess.run(["scrot", str(logs / "push-rejected.png")], check=True)
    reject_hook.unlink()
    press(215, 82, "push-retry.png")
    deadline = time.monotonic() + 45
    while git(remote, "rev-parse", "main") != rejected_head:
        if time.monotonic() > deadline:
            raise RuntimeError("Normal Push control did not recover after rejected Automatic Commit")
        time.sleep(0.2)
    time.sleep(3)
    # Separate live agent approval: only a fixed synthetic script may be made.
    # Project tools are enabled through the real switch; Auto-Approve stays off.
    target = project / "live_approved.gd"
    content = "extends Node\n# GO_LIVE_APPROVAL_OK\n"
    prompt = (
        "Synthetic acceptance. Request this tool now by returning this exact JSON object, not a plan or explanation: "
        + json.dumps({"tool": "create_script", "arguments": {"path": "res://live_approved.gd", "content": content}})
        + ". Do not read files or request any other tool. The editor will ask me to approve. After receiving the successful tool result, reply GO_LIVE_APPROVAL_DONE."
    )

    def input_event(*args: str) -> None:
        subprocess.run(["xdotool", *args], check=True, timeout=15)

    input_event("mousemove", "--sync", str(origin[0] + 1880), str(origin[1] + 332), "click", "1")
    input_event("mousemove", "--sync", str(origin[0] + 1770), str(origin[1] + 881), "click", "1")
    input_event("type", "--clearmodifiers", "--delay", "2", prompt)
    input_event("key", "--clearmodifiers", "Return")
    deadline = time.monotonic() + 100
    while True:
        if target.exists():
            raise RuntimeError("Agent wrote a file before explicit approval")
        window = subprocess.run(
            ["xdotool", "search", "--onlyvisible", "--name", "^Code Agentics: Confirm Change$"],
            capture_output=True,
            text=True,
            timeout=10,
        )
        if window.returncode == 0 and len(window.stdout.splitlines()) == 1:
            break
        if time.monotonic() > deadline:
            history_text = (project / ".godot/editor/go_chat_history.json").read_text()
            (logs / "synthetic-chat-history.json").write_text(history_text)
            print("Synthetic live agent history:", history_text[-12000:], flush=True)
            subprocess.run(["scrot", str(logs / "agent-failed.png")], check=True)
            raise RuntimeError("Live agent did not reach the separate file approval")
        time.sleep(0.2)
    # The focused Apply button's blue outline defeats OCR on this theme.
    # Use its reviewed position only in the exact native 800x600 dialog; reject
    # clipping or any geometry change instead of pressing an invisible shortcut.
    subprocess.run(["scrot", str(logs / "agent-approval.png")], check=True)
    native = subprocess.check_output(["xwininfo", "-id", window.stdout.strip()], text=True, timeout=15)
    bounds = []
    for label in ("Absolute upper-left X", "Absolute upper-left Y", "Width", "Height"):
        match = re.search(rf"{label}:\s*(-?\d+)", native)
        if not match:
            raise RuntimeError("Missing approval dialog bounds")
        bounds.append(int(match[1]))
    ax, ay, aw, ah = bounds
    sw, sh = map(int, subprocess.check_output(["xdotool", "getdisplaygeometry"], text=True, timeout=15).split())
    if (aw, ah) != (800, 600) or ax < 0 or ay < 0 or ax + aw > sw or ay + ah > sh:
        raise RuntimeError(f"Approval dialog differs from reviewed on-screen layout: {bounds}")
    print(f"GO_LIVE_APPROVAL_BOUNDS: {bounds}; clicking visible Apply", flush=True)
    input_event("mousemove", "--sync", str(ax + 620), str(ay + 575), "click", "1")
    deadline = time.monotonic() + 90
    while True:
        history = (project / ".godot/editor/go_chat_history.json").read_text()
        # The active conversation alone is evidence for this request, not a
        # successful result that happened in a previous saved conversation.
        sessions = json.loads(history)["sessions"]
        entries = sessions[-1] if sessions else []
        if target.exists() and approved_tool_completed(entries):
            if target.read_text() != content:
                raise RuntimeError("Approved file did not match requested synthetic content")
            (logs / "synthetic-chat-history.json").write_text(history)
            (logs / "approved-script.gd.txt").write_text(target.read_text())
            break
        if time.monotonic() > deadline:
            raise RuntimeError("Approved live tool loop did not finish")
        time.sleep(0.2)
    subprocess.run(["scrot", str(logs / "agent-complete.png")], check=True)
    (logs / "commit-result.json").write_text(
        json.dumps(
            {
                "passed": True,
                "before": before,
                "after": after,
                "subject": subject,
                "rejected_commit_recovered": rejected_head,
                "live_file_approval": "no write before approval; exact synthetic script after Apply; native tool result and assistant completion",
                "remote": "disposable local bare repository",
                "scope": "actual confirmation, live non-fallback message, commit and push, subsequent native chat; lock-input screenshots require review; rejected push preserves local history and normal Push control recovers",
            },
            indent=2,
        )
        + "\n"
    )
    print("GO_LIVE_COMMIT_OK: actual UI commit/push and subsequent live chat")
