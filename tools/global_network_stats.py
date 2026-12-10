#!/usr/bin/env python3
"""Read-only prototype for daily Edison snapshot aggregation. No device requests.
Never persist wallet addresses, worker names, IDs or raw pool responses.
Counts cover tagged workers in a fresh pool snapshot, NOT all ESP32s or 24h uptime.
"""
import argparse
import collections
import datetime as dt
import json
import math
import pathlib
import re
import sys
import urllib.request
from urllib.parse import urlsplit

BASE = "https://pool.pepepow.net"
MAX_BYTES = 4 * 1024 * 1024
TAG = re.compile(r"pepewclock-([0-9a-f]{32})-v([0-9]+\.[0-9]+\.[0-9]+)", re.ASCII)
RATE = re.compile(r"([0-9]+(?:\.[0-9]+)?) (H|KH|MH|GH)(?:/s)?", re.ASCII)
FACTORS = {"H": 1, "KH": 1000, "MH": 1000000, "GH": 1000000000}

class SameOrigin(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        target = urlsplit(newurl)
        if target.scheme != "https" or target.netloc != "pool.pepepow.net":
            raise ValueError("unexpected redirect")
        return super().redirect_request(req, fp, code, msg, headers, newurl)

def fetch(path):
    if path not in ("/api/health", "/api/stats"):
        raise ValueError("unknown API path")
    opener = urllib.request.build_opener(SameOrigin())
    req = urllib.request.Request(BASE + path, headers={"Accept": "application/json", "User-Agent": "PEPEW-Clock-Network/1"})
    with opener.open(req, timeout=15) as response:
        raw = response.read(MAX_BYTES + 1)
    if len(raw) > MAX_BYTES:
        raise ValueError("oversized response")
    return json.loads(raw)

def rate_hps(value):
    m = RATE.fullmatch(value) if isinstance(value, str) else None
    if not m:
        raise ValueError("unknown hashrate units")
    rate = float(m[1]) * FACTORS[m[2]]
    if not math.isfinite(rate) or rate < 0:
        raise ValueError("invalid hashrate")
    return rate

def aggregate(health, stats, now):
    age = health.get("snapshotAgeSeconds")
    window = health.get("activityWindowSeconds")
    if (health.get("status") != "ok" or health.get("stale") is not False
        or health.get("degraded") is not False or health.get("activityDataStatus") != "live"
        or health.get("activityDerivedFromShares") is not True
        or type(age) not in (int, float) or not 0 <= age <= 900
        or type(window) not in (int, float) or not 0 < window <= 86400):
        raise ValueError("pool snapshot is not fresh share-derived data")
    timestamp = stats.get("time")
    if type(timestamp) not in (int, float) or not abs(now.timestamp() - timestamp) <= 900:
        raise ValueError("stale stats timestamp")
    pool = stats["pools"]["hoohashv110-pepew"]
    workers = pool["workers"]
    if not isinstance(workers, dict):
        raise ValueError("unknown worker schema")
    devices = {}
    for key, row in workers.items():
        # The public API uses WALLET.workerName. Only explicit opt-in tag.
        if not isinstance(key, str):
            continue
        match = TAG.fullmatch(key.partition(".")[2])
        if not match:
            continue
        if not isinstance(row, dict):
            raise ValueError("invalid tagged worker record")
        shares = row.get("shares")
        if type(shares) not in (int,float) or not math.isfinite(shares) or shares < 0:
            raise ValueError("invalid shares")
        rate = rate_hps(row.get("hashrateString"))
        if not shares or not rate:
            continue
        identity, version = match.groups()
        previous = devices.get(identity)
        # One logical device even if it has multiple wallet/session entries.
        if previous is None or rate > previous[0]:
            devices[identity] = (rate, version)
    versions = collections.Counter(v for _, v in devices.values())
    return {"schema": 1, "status": "ok", "source": "Edison PPLNS", "coverage": "tagged active snapshot workers only",
            "sampled_at_utc": now.isoformat(), "activity_window_seconds": window,
            "active_devices": len(devices), "estimated_pool_hps": sum(r for r, _ in devices.values()),
            "firmware_counts": dict(sorted(versions.items()))}

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=pathlib.Path, required=True)
    args = parser.parse_args()
    now = dt.datetime.now(dt.timezone.utc)
    try:
        result = aggregate(fetch("/api/health"), fetch("/api/stats"), now)
    except (OSError, ValueError, TypeError, KeyError, AttributeError):
        # Never overwrite the last valid aggregate with zero on network failure.
        print("Global Network unavailable; existing aggregate unchanged", file=sys.stderr)
        return 1
    args.output.parent.mkdir(parents=True, exist_ok=True)
    tmp = args.output.with_suffix(args.output.suffix + ".tmp")
    tmp.write_text(json.dumps(result, indent=2, ensure_ascii=True) + "\n", encoding="utf-8")
    tmp.replace(args.output)
    return 0

if __name__ == "__main__":
    sys.exit(main())
