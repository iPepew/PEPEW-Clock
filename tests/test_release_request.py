#!/usr/bin/env python3
"""Test the approval gate with disposable Git history; no remote writes."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

gate = Path(__file__).resolve().parents[1] / "scripts/check_release_request.py"
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    def git(*args):
        return subprocess.check_output(["git", *args], cwd=root, text=True).strip()
    def commit(message):
        git("add", ".")
        git("commit", "-qm", message)
        return git("rev-parse", "HEAD")
    def check(v="1.6.2"):
        return subprocess.run([sys.executable, str(gate), v], cwd=root).returncode == 0
    git("init", "-q")
    git("config", "user.email", "test@example.invalid")
    git("config", "user.name", "Release Gate Test")
    (root / "ota").mkdir()
    (root / "firmware.txt").write_text("candidate")
    source = commit("candidate")
    assert not check()
    request = root / "ota/release-request.json"
    def write(version, parent):
        request.write_text(json.dumps({"schema":1,"channel":"stable","version":version,"source_commit":parent}))
    write("1.6.3", source)
    parent = commit("wrong version")
    assert not check()
    write("1.6.2", source)
    parent = commit("wrong source")
    assert not check()
    write("1.6.2", parent)
    parent = commit("explicit release approval")
    assert check()
    assert not check("1.6.3")
    (root / "firmware.txt").write_text("changed")
    parent = commit("normal code edit")
    assert not check()
    write("1.6.2", parent)
    (root / "firmware.txt").write_text("changed again")
    commit("combined approval and code change")
    assert not check()
print("One-shot release approval gate PASS")
