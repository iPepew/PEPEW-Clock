# v1.4.6 RC1 (2026-11-28)

- Fixed missing mbedTLS SHA-256 header by using tested portable SHA256/SHA256d for Stratum coinbase and Merkle tree.
- Updated GitHub Actions Arduino ESP32 core to 3.3.13.
- Replaced bottom label with frog RGB565 sprite and Price. Refined pickaxe art and animation.
- Kept HooHash/BLAKE3 and existing pool integration; hardware and live-pool validation still pending.

# Changelog

## v1.4.5 RC1 — 2026-11-28

- [fix] Isolated HooHash computation in a dedicated FreeRTOS task (core 1), independent of Stratum/TFT/HTTPS control plane.
- [fix] Snapshot work headers and target under a spinlock; generation guard drops stale candidate submissions.
- [fix] Lock-protected completed-hash counters feed real 30-second and 1-second H/s meters.
- [fix] Late Stratum share reply expires its own slot, not the entire pool session; eight consecutive reply timeouts trigger reconnect.
- [fix] Removed instantaneous rate reset during pool reconnect.
- [diag] Added queue, late-reply, active/auth and worker freshness diagnostics.
- [unchanged] Hashing algorithm and BLAKE3, TFT UI/colors, PEPEW price, Wi-Fi settings, pinout, and saved configurations.
- [notice] Source/host tests pass; ESP32 hardware flashing and >48-hour stability are unverified.

## v1.4.4 RC1

- Fixed 30-second sliding real-hash meter; 8 pending Stratum shares; 16-bit Wi-Fi/pick sprites; extended pool diagnostics.