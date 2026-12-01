#!/usr/bin/env python3
"""Reproduce the PEPEW Clock / Lab Pool share-accounting discrepancy.

This is a *model comparison*, NOT proof that the deployed pool verifies hashes
using precisely these source constants. No device is re-flashed by this test.

Sources: PEPEWMiner.ino setTarget() (this repo) and
https://github.com/edisontw/pool-pepepow/blob/main/apps/pool-core/stratum_ingress.py
https://github.com/edisontw/pool-pepepow/blob/main/docs/benchmarks/2026-06-07-hashrate-estimator-effective-difficulty.md
"""
from math import isclose
from pathlib import Path

device_source = (Path(__file__).resolve().parent.parent / "PEPEWMiner" / "PEPEWMiner.ino").read_text()
assert "ldexp(65535.0,224)" in device_source
assert "wire/65536.0" in device_source

wire_diff = 98.304
effective_diff = wire_diff / 65536.0
pool_diff1_target = (0xFFFF << 224)
share_target = int(pool_diff1_target / effective_diff)
expected_tries_per_share = 2**256 / (share_target + 1)
pool_accounted_hashes_per_share = effective_diff * 2**32
scale = pool_accounted_hashes_per_share / expected_tries_per_share

assert isclose(effective_diff, 0.0015, rel_tol=1e-12)
assert isclose(expected_tries_per_share, 98.30550002288854, rel_tol=1e-10)
assert isclose(pool_accounted_hashes_per_share, 6442450.944, rel_tol=1e-12)
assert isclose(scale, 65535.0, rel_tol=1e-10)

# Consecutive screenshots from the same device; user confirms no reboot.
seconds = (30*60+44)*60
accepted_increment = 5595-15
rejected_increment = 106
effective_pool_hps = accepted_increment * pool_accounted_hashes_per_share / seconds
accepted_target_work_hps = accepted_increment * expected_tries_per_share / seconds
reject_rate = rejected_increment / (accepted_increment+rejected_increment)

assert isclose(effective_pool_hps, 324917.5367635575, rel_tol=1e-10)
assert isclose(accepted_target_work_hps, 4.957923808095789, rel_tol=1e-10)
assert isclose(reject_rate, 0.018642279282448118, rel_tol=1e-10)

print(f"PASS  PEPEW wireDiff={wire_diff:g} effectiveDiff={effective_diff:.7f}")
print(f"PASS  expected PoW target work: {expected_tries_per_share:.4f} hashes/share")
print(f"PASS  Lab Pool modeled accounting: {pool_accounted_hashes_per_share:.3f} hashes/share")
print(f"PASS  apparent model ratio: {scale:,.0f}x")
print(f"PASS  30h44m accepted increment: {accepted_increment}, reject rate: {reject_rate:.4%}")
print(f"PASS  pool-model average: {effective_pool_hps/1000:.3f} KH/s")
print(f"PASS  target-model confirmed-equivalent average: {accepted_target_work_hps:.3f} H/s")
