# PEPEW Clock 1.7.2 — AUTO Pacing anti-lock (candidate)

## Field evidence
Same device and boot in logs 5 and 6. 9h15m delta: 27146 found, 3670 accepted, 61 rejected, 22341 stale, 1082 ACK timeouts, 537 reconnects. Accepted/hour 396.76 versus 1382.33 during first 24.27h; accepted/found 13.52%; accepted-work-based estimate 0.7100 MH/s. All 3299 retained samples at gap 5000ms / window 1. Lifetime 37216 accepted / 103095 found, 1420 reconnects. No Wi-Fi reconnect or TX failures; physical work delta 81.00 H/s. 264 retained SESSION_FLOW: Direct 131/132 and Legacy 130/132 at ACK+NOTIFY=10 (261/264 total; three other sessions). All 264 TCP_ERROR records SO_ERROR=0. Rejected ACK wire shape: 29 false/null, no numeric code; none classified rate-limit. Root cause remains open.
Log 5 retained stable interval about 05:00–12:00 Moscow 15 Dec with ~3000 accepted/hour and no new reconnects; transition at ~12:50–12:51 from gap 1500 to 2500 then 5000. The previously approved 24 consecutive ACK exit gate is unreachable in repeatedly truncated sessions. No evidence that this is a real server rate limit.

## Candidate
- Generic ACK-silent/stalled recovery resets to 1200ms and two outstanding, clears stale feedback batch, does not enter rate-limit recovery. Natural reconnect delay and timeouts unchanged. Healthy batches can accelerate to original 500ms lower bound; no new forced disconnect, no ten-message hard-coded limit, no replay of stale/unknown shares.
- Explicit rate-limit reply retains the existing 5000ms ceiling policy and 24 positive ACK recovery requirement; this is intentionally distinct from socket silence.
- Direct/Legacy comparison now counts repeated natural stalls at identical 1200ms/two outstanding settings. Both readers showed the ten-message issue; switching is not a proven fix.
- Version strings synchronized. Regression replays 1420 short sessions and verifies no 5s lock, healthy acceleration, explicit server limit protection.
- No changes to HooHash, target, Wi-Fi, UI, Global Network, keys or stable manifest in development branch. No claim of live improvement before logs. Next validation: compare accepted work/hour, stale, reconnects and RX frame counts over comparable windows; server-side trace required to locate original fault.

