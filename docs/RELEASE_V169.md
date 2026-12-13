# PEPEW Clock 1.6.9 — Experimental Stratum & Pool Failover
13 December 2026. Diagnostic experiment, not a proven performance or stability fix.

## Changes
- Direct nonblocking Stratum RX with legacy compile-time control and socket error/EOF/receive telemetry.
- Edison primary only: automatic failover to existing Foztor preset (stratum-eu.pepepow.foztor.net:13232, x) on classified network/handshake/ACK silence failures, using owner wallet and normal versioned worker. Do not transmit Edison Global Network identifier to reserve; no DevFee. Do not modify saved settings or route custom primary pools.
- One session at a time. Invalidate old generation/job ledger and outstanding/late request records before switching. Queued candidates retain their source route; never submit old-pool shares to another pool. Switch attempt after 250 ms primary-to-reserve and backoff 5 s reserve-to-primary on failure. Return trial after 20 min only at a drained queue and no inflight requests; may be deferred under load.
- Early AUTO recovery when at least two ACKs expire and no full RX frame for at least 12 s, only if no partial/buffered input. A timeout is not proof of lost credit.
- Preserve separate adaptive pacing state per route. No new tuning of the existing adaptive algorithm or PoW math; dual-core scheduling unchanged.
- NDJSON: pool index per event and sample, POOL_SWITCH, POOL_FIRST_ACK, separate primary/reserve cumulative found/submitted/accepted/rejected/stale/timeouts and accepted raw wire difficulty sums. First ACK timing is best effort; ring may overwrite prior events. Pool rate display on Foztor is deliberately unavailable pending scale validation; physical rate remains. Single Download Log, RAM-only history.
- Tests: host failover policy, timer rollover, direct RX fragmentation/EOF/errors, existing consensus/layout/security tests. ESP32 hardware, Foztor live share acceptance, payout/target conversion, real-world throughput and OTA rollback not yet validated.

## Release decision
Owner explicitly requested automatic OTA of this diagnostic build after agreeing to the experimental scope. Existing devices only poll the signed stable manifest, so release via the protected signing workflow and strict version-specific gate, not by altering signing or bypassing tests. Prefer testing one device, retain prior NDJSON and firmware. Automatic OTA will restart and clear in-RAM history. Do not advertise 95% efficiency or 90–95 H/s as achieved. Compare difficulty-weighted accepted work per elapsed time, not just share count; exact cause of repeated ten ACK+NOTIFY silence remains unproven. Target 1.6.9 is not proof of fixing pool or miner. Full queue, HooHash, Dual Core optimization and increased event retention remain follow-up work.
