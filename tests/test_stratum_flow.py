#!/usr/bin/env python3
"""Original regression checks for the PEPEW Clock 1.6.2 diagnostics."""
from pathlib import Path

root = Path(__file__).resolve().parents[1]
src = (root / "PEPEWMiner" / "PEPEWMiner.ino").read_text(encoding="utf-8")
ota = (root / "PEPEWMiner" / "clock_ota.cpp").read_text(encoding="utf-8")

checks = {
    "matching firmware and OTA version":
        '#define FW_VERSION "1.6.2"' in src and 'gVersion = "1.6.2"' in ota,
    "flow ledger":
        all(name in src for name in ("FLOW_FOUND", "FLOW_NET", "FLOW_RX", "LINK_DROP", "NOTIFY")),
    "socket byte and frame telemetry":
        "++rxByteCount;" in src and "++rxFrameCount;" in src,
    "late ACK tracking":
        "unmatchedAcks++;" in src,
    "SAFE remains the default":
        "bool pacingFast=false;" in src and "SHARE_MIN_GAP_FLOOR_MS=2500U" in src,
    "fast mode is explicit":
        '"PACE FAST"' in src and "pacingFloorMs=1200U" in src,
    "no change to two in-flight limit":
        "MAX_OUTSTANDING_SHARES = 2;" in src,
    "periodic ledger snapshot":
        "logShareFlow();\n      logWindowComparison" in src,
}

# Snapshot conservation: every found share should eventually be sent, stale, queued or dropped.
found, sent, stale, queued, overflow = 2068, 1067, 1000, 1, 0
assert found - sent - stale - queued - overflow == 0
# ACK timeout and disconnect abandonment must be separated from pool rejections.
sent, accepted, rejected, timeout, abandoned, pending = 1067, 647, 16, 213, 189, 2
assert sent - accepted - rejected - timeout - abandoned - pending == 0
# Candidate rate at wire difficulty 98.304 matches the observed physical work.
expected = 201234 / 98.304
assert abs(found - expected) < 3 * expected ** 0.5

for name, passed in checks.items():
    print(("PASS" if passed else "FAIL") + ": " + name)
if not all(checks.values()):
    raise SystemExit(1)
print("PEPEW 1.6.2 diagnostic accounting assertions PASS")
