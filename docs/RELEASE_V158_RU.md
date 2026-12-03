# PEPEW Clock v1.5.8 — Stratum worker identity, ACK recovery and OTA diagnostics

## Scope and compatibility

- Target: ESP32-S3 N16R8, 16 MB flash, 8 MB PSRAM. One binary supports TFT ILI9341 and headless profiles.
- Arduino ESP32 Core pinned to 3.3.13; two 3 MB OTA application partitions.
- Existing NVS wallet, Wi-Fi, pool address and base worker name are not migrated or rewritten. No full-flash erase.
- This is a candidate until its CI passes. A successful build alone **cannot prove** OTA installation or profitability.

## Pool worker now contains firmware version

The display name sent to the server is constructed as `<configured-worker>-v<FW_VERSION>`. Default is `esp32-v1.5.8`.
The same `wallet.worker-version` is used in `mining.authorize` and `mining.submit`. `mining.subscribe` continues to advertise the client software/version, but usually does **not** control the worker name in the pool dashboard. The source NVS field remains `esp32`, so future releases display their new version automatically. The server may apply its own worker-name formatting/caching; verify the pool dashboard after reconnect.

## Stratum reliability

Observed on TFT v1.5.7: roughly 35 H/s measured PoW, many valid ACKs with 0 rejections but recurring bursts of three 9-second `ACK_TIMEOUT` events and reconnections; `txFail=0`. These data do not establish the root cause.

Changes:
1. Increase initial minimum share transmit spacing to 2500 ms; adaptive cap 5000 ms.
2. On missing ACK increase spacing by 750 ms; after 12 successive ACKs relax spacing by 250 ms.
3. When a submit times out **and** no valid server frame has been received for at least 20 s, reconnect promptly instead of wasting more candidates on a silent session.
4. Log `ACK_TIMEOUT rxAgeMs pending socket wifiRssi` and `POOL_STALL` to differentiate server silence, Wi-Fi weakness and missing individual ACKs.
5. Keep the two-slot in-flight queue and its timeouts/rejection counting. Preserve independent HooHash worker, nonblocking share queue and physical hash measurement.

This is a congestion/recovery experiment, **not** proof that pool-side rate limiting exists. Compare accepted shares/minute, ACK timeout share, stale count, and reconnect rate versus v1.5.7 over equal 30–60 minute intervals.

## Hashrate convention

`L` is real local PoW `H/s`; `P` is a share-derived pool accounting estimate `MH/s`, with server-specific difficulty scaling. The firmware does not use a cosmetic multiplier to turn local H/s into MH/s. `COMPARE.pool_target_hps` divides accounting estimates by 65535 for an approximate reference; this is stochastic and depends on accepted shares. No change to core HooHash, target computation or accepted share validation.

## Signed OTA

- Manifest read through verified TLS and destroyed before opening firmware TLS session.
- Stratum and price HTTPS traffic are quiesced before firmware download.
- OTA task uses 12 KB reserved stack (v1.5.7 candidate optimization); signed P-256 manifest, SHA256, GitHub release URL allowlist, 50 KB heap guard and rollback/probation remain.
- Extra `OTA_MEMORY` and `OTA_HTTP stage=firmware` logs expose total/internal heap, largest block and task-stack watermark.
- **Not yet proven on hardware**: successful firmware GET and streaming a full binary through TLS to an inactive slot. v1.5.7 only showed `OTA_CHECK result=UP_TO_DATE remote=1.5.6`.

## Release validation checklist

1. PR CI compiles ESP32-S3 target and passes HooHash, SHA256, signed OTA manifest and layout tests.
2. Verify `[WORKER_ID] configured=esp32 pool=esp32-v1.5.8` and `[CONNECT] worker=esp32-v1.5.8`, then confirm actual pool dashboard shows version.
3. On TFT run 30–60 minutes; compare `ACK_TIMEOUT`, `POOL_STALL`, `SHARES`, `COMPARE`, min/average local H/s versus v1.5.7.
4. During signed OTA rollout, capture `OTA_CHECK SIGNED_UPDATE_AVAILABLE`, `OTA_MEMORY phase=transfer_prepared`, `OTA_HTTP stage=firmware http=200`, `OTA_PROGRESS`, `OTA VERIFIED`, and `BOOT ... firmware=1.5.8` after restart.
5. Abort deployment/investigate if `OTA_MEMORY result=INSUFFICIENT`, TLS errors, low stack watermark, SHA256 mismatch, or boot probation rollback.
6. Do not bypass HTTPS certificate checking, manifest signature, 50 KB heap guard or NVS-preserving OTA partitions.

## Publication warning

The existing `.github/workflows/auto-ota-stable.yml` **automatically releases and signs** a higher `FW_VERSION` when firmware or tests are merged into `main`; it pushes the new enabled `ota/stable.json`. This may trigger real devices approximately three minutes after boot or within their six-hour retry period. Merge only with explicit rollout intent. 
