# v1.7.8 Advanced Diagnostics 2.0 — development checkpoint
Issue #25, based on signed stable 1.7.7. This branch is a candidate, not an OTA release.

## Logs
The Logs page offers OFF/ECO/NORMAL/DEBUG/TRACE, Save & Apply, Download Log (.txt), and a confirmed Clear Logs operation. Existing /logs.ndjson remains authenticated for old diagnostic tools. Text output includes all normal snapshot/event fields, a separate critical journal and opt-in bounded TRACE shape journal. TRACE records packet direction, original byte count, generation/session/visit and whitelisted JSON keys or methods. All other quoted and unquoted wire tokens are redacted before storage; malformed packets are also redacted. This is intentionally not an exact replay of raw Stratum payloads. Counters report dropped, truncated, and overwritten journal records; pinning does not block the network loop. DEBUG/TRACE sample at 1 s; mode transitions among active modes preserve retained records. TRACE allocation is opportunistic (up to 1024 records), with a PSRAM reserve. OFF/reboot clears RAM.

Parse failure codes: 1 JSON shape, 2 JSON parse/type, 3 NUL byte, 4 frame too large/allocation failure; 10 subscribe missing, 11 difficulty missing, 12 notify shape, 13 job fields/hex/branches/clean flag, 14 coinbase length, 15 coinbase allocation, 16 coinbase decode, 17 Merkle branch decode, 18 job ledger.

## Pool isolation
Candidate identifiers include visit and session, queue drained at disconnect, late publications checked by scope; new visit counters reset even on password changes. A final prior-visit snapshot is saved. Search exposure uses actual per-work target and completed in-scope hashes. Difficulty request is opt-in and one/session, with 30-second timeout and separate observed-vs-requested outcome. No local threshold weakening. Zpool uses wallet-only login and worker in password; user's password options remain unchanged in NVS; pool-side acceptance is not yet demonstrated. Nonverified host/port combinations are paused rather than silently using Edison difficulty; explicit custom profile UI is outstanding. TLS-only Foztor port is not attempted as plaintext. Edison coefficients, HooHash implementation and OTA signature gate are unchanged.

## Before stable OTA
- Build on pinned ESP32-S3 CI and run host suite.
- Run physical tests, including logger overhead, redaction/rotation and pinning, TFT/ LAN state and settings persistence, fresh share ACK plus independent pool worker credit.
- Finish granular sanitized server failure/notify details, full request-to-candidate trace identifiers, explicit custom profile controls, and user-started automated sequential test with report/restore. No physical or live pool verification is implied here.
- Use only signed release workflow after validation. Do not edit stable manifest manually.
