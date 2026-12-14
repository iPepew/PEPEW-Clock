# PEPEW Clock 1.7.1 — Stratum Stability & Share Recovery (development, not released)

Scope approved in issue #24: concentrate on Edison ACK + NOTIFY ~= 10 and share loss. Global Network (#23), UI, new pools and HooHash math are deferred. No USB/manual mode changes by the owner. Stable v1.7.0 and signed manifest unchanged. The version string remains 1.7.0 during development; this is not an OTA candidate yet.

## Evidence (v1.7.0 field log)
- 245/251 fully recorded sessions contain exactly 10 share-response frames + NOTIFY; one session reached 11. Total JSON frames, received bytes and successful recv calls vary; last frame types: 207 share response, 31 notify, 13 difficulty. Not a fixed ten-packet or ten-byte-buffer boundary.
- Matched RX_FRAME/ACK events: 1872 successful frames of length 38 bytes, 185 OTHER rejects of length 39 bytes with four-digit IDs. Consistent with compact JSON result:true/false and error:null, not proof of the wire contents.
- Edison public snapshot b13a602bb968f0df53a0d4ed7083d28265395f8b: _dispatch_line enqueues ShareEnvelope before returning the submit response; a full queue awaits put. ACK/NOTIFY share send_lock and writer.drain. Configured queue default 50000, minimum 100; no direct proof of a 10-message cap in this path. Non-low-difficulty rejects may return result:false/error:null. Production code/config and server logs not verified.

## Development stage 1
- Retain same-pool batch feedback across reconnects; stall recovery probes start at 2500 ms, repeated stall 5000 ms, one outstanding. Require 24 consecutive positive on-time outcomes within a single session before leaving recovery; clean batches accelerate gradually. These are experimental values, not verified optimal settings or a root-cause fix.
- Host regression test reproduces repeated short sessions and checks bounded recovery, reset and acceleration. RX byte-buffer test reads 1200 mixed ACK/NOTIFY/difficulty lines in fragmented/coalesced chunks, verifies exact bytes, EAGAIN/EINTR/EOF/error. This is a host socket test, not lwIP, full JSON/job handling, or real pool validation.
- New NDJSON SESSION_FLOW on disconnect: request_id=share-response frames (including unmatched), generation=notify frames, value=successfully submitted shares, detail=RX mode (1 direct, 0 legacy), aux1=difficulty frames, aux2=last RX frame kind. CONNECT aux1=initial gap ms, aux2=initial inflight limit. Existing ring retention still applies.
- ACK/LATE_ACK aux1=numeric error code (signed int32 represented as uint32), aux2=wire shape: low nibble result (0 missing, 1 true, 2 false, 3 null, 4 other); high nibble error (0 missing, 1 null, 2 array, 3 object, 4 string, 5 other). No arbitrary server text exported. Code 0 alone does not establish absence of an error; inspect shape. Existing reject counters remain unchanged.
- No changes to HooHash, share target, account settings, OTA keys or Global Network. Full CI and real Edison verification pending. Need further transport investigation and retained session summaries. No stable publication without separate approval.

## Acceptance
Issue #24: sustained live session, disappearance of the repeated ten-frame pattern, reduction in session stale/reconnects and improved accepted work per time, no loss of physical throughput or OTA/security regression. A compile or host test alone cannot establish live success.

## Development stage 2
- First CI compiled successfully, then failed the legacy pacing expectation (accelerate with 25% timeouts). Regression now requires holding pace under that loss rate and checks clean-batch acceleration and explicit rate-limit recovery separately. Low-difficulty and late negative replies interrupt recovery streak.
- Controlled automatic RX fallback on primary Edison AUTO only: after two natural ACK-silent disconnects at identical capped 5000 ms / one in-flight settings, the next socket uses the alternate reader. Two further comparable failures switch back; 24 positive replies in a session clear the failure count. No healthy socket is disconnected for the experiment, no reader changes on an open socket, compile-time legacy override stays intact. CONNECT/SESSION_FLOW record the selected reader. This is diagnostic recovery, not proof of root cause. Full CI and field verification required.
