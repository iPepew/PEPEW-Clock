#!/usr/bin/env python3
"""Validate one-shot, commit-bound stable OTA approval from main.
This is a release-intent gate, not an authentication boundary. GitHub main
write permissions and ota-production environment protection remain essential.
"""
import json
import re
import subprocess
import sys
from pathlib import Path

REQUEST = "ota/release-request.json"

def git(*args):
    return subprocess.check_output(["git", *args], text=True).strip()

def approved(version):
    # An approval must be a single-parent commit changing ONLY the request.
    # The exact reviewed source commit is its direct parent.
    refs = git("rev-list", "--parents", "-n", "1", "HEAD").split()
    if len(refs) != 2:
        return False
    parent = refs[1]
    if git("diff", "--name-only", parent, "HEAD").splitlines() != [REQUEST]:
        return False
    path = Path(REQUEST)
    if not path.is_file() or path.stat().st_size > 1024:
        return False
    request = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(request, dict) or set(request) != {"schema", "channel", "version", "source_commit"}:
        return False
    if type(request["schema"]) is not int or request["schema"] != 1:
        return False
    if request["channel"] != "stable" or not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version):
        return False
    return request["version"] == version and request["source_commit"] == parent

if __name__ == "__main__":
    try:
        ok = len(sys.argv) == 2 and approved(sys.argv[1])
    except (OSError, ValueError, subprocess.SubprocessError) as exc:
        print(f"Release approval unavailable: {exc}", file=sys.stderr)
        ok = False
    print("Explicit commit-bound release approval verified" if ok else "No valid release approval; build only")
    sys.exit(0 if ok else 1)
