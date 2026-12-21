# v1.8.3 — Display orientation settings (2026-12-22)

- Authenticated local Settings → Display and USB commands for landscape, flipped landscape, portrait fit, flipped portrait and alternate-panel rotations with independent landscape bounds and color swap.
- Preserve all v1.8.2 profile values, normal behavior, SPI pinout, mining and OTA security. No automatic profile changes; brightness remains hardware controlled.
- Owner-requested OTA trial. Physical module orientation and full-screen compatibility remain to be verified. See [v1.8.3 instructions](docs/RELEASE_V183.md).

# v1.8.2 — Display compatibility hotfix (2026-12-22)

- Preserve normal ILI9341 landscape and pinout; reassert rotation after display startup.
- Optional USB-selectable reduced SPI speed, software landscape mapping for portrait-addressed modules, opposite orientations and red/blue correction; persistent display profile, including periodic reinitialization.
- Mining, pools, Wi-Fi, NVS configuration and signed OTA logic unchanged apart from version metadata. HEADLESS skips display initialization.
- Owner-requested urgent trial; physical display verification pending. See [display instructions](docs/RELEASE_V182.md).

# v1.8.0 — Four-pool diagnostics and compatibility

- Sequential Test POOL sessions (60 minutes per pool) for Edison, Foztor, Bowserlab and Zpool, temporary worker, automatic TRACE diagnostics and restoration of the previous mining configuration.
- Foztor difficulty request, per-job and per-visit best-hash evidence, periodic dual-core reference-hash checks and local virtual-difficulty counters; virtual hits are not submitted as shares.
- Plain-text diagnostics and existing signed OTA/partition protections retained.
- Candidate firmware compiled and host tests passed (commit `8b2b8fc`); the versioned release must pass the same checks before publication.
- Stable OTA publication explicitly requested by the project owner. Physical ESP32-S3 validation of 1.8.0 and successful share acceptance on all four live pools have not yet been confirmed; full-session trace retention remains a limitation.

# v1.7.0 — Mining Recovery & Stability Update (emergency recovery)

- Restored physical H/s fallback and route label on TFT; no unverified Foztor estimate.
- Low-difficulty circuit breaker with progressive cooldown; automatic incompatible reserve inhibited.
- Preserve history on active logging mode changes, add reset and session diagnostics.
- Owner-authorized OTA before hardware validation; Foztor compatibility and Edison silence remain unresolved. See [release scope](docs/RELEASE_V170.md).

# v1.6.8 — Diagnostic candidate

- Compact mobile LAN panel, one complete NDJSON log, bounded nonblocking log transfer, retained export breadcrumb, expanded Stratum RX/TX and core metrics, corrected sampling intervals.
- Stratum silence root cause and watchdog attribution remain under investigation. Hardware testing required.

# v1.6.7 — Stratum & Autonomous Diagnostics

- Adaptive batch-based AUTO pacing and bounded in-flight window, valid-job retention, late ACK reconciliation, stale/reject/connection diagnostics.
- Dual recovery and per-core rate/share accounting.
- Autonomous PSRAM logger with authenticated history CSV/JSONL and event CSV; Windows Monitor and port 8080 removed, owner password migration.
- Single Wi-Fi QR and physical BOOT confirmation in Smart Setup, manual fallback for HEADLESS.
- Existing HooHash math and signed OTA safeguards retained. Global Network universal expansion and new mathematical optimizations deferred. Hardware/live verification pending; see [release notes](docs/RELEASE_V167.md).

# v1.6.6 — Performance & Community update

- Automatic dual-core mining with independent contexts, even/odd nonce partition, cooperative resource retirement, single-core fallback and USB/LAN mode selection.
- Cached BLAKE3 header state, measured optional primary matrix coefficient cache, FP64 retained.
- AUTO Stratum pacing starts at 2500 ms, adapts down to 1200 ms after positive ACKs, backs off to 5000 ms; SAFE/FAST manual modes retained. Stale queue cleanup and bounded session recovery.
- Branded local sign-in, one-time HMAC-SHA256 proof, expiring IP-bound session, logout, CSRF, trusted-LAN HTTP only.
- Live dashboard, navigation, browser graph, benchmark, device JSON and manual Edison JSON export.
- Opt-in Edison worker tagging, daily GitHub aggregate SVG/JSON and history. No additional device requests or GitHub token in firmware.
- Hardware validation and live mining speedup pending; see [release notes](docs/RELEASE_V166.md).

# v1.6.5 — Performance update

- Optimized HooHash matrix loop: bounded floor-free threshold comparison, zero-nibble skipping, one-time vector conversion and row-local accumulation.
- Retained FP64, operation ordering, matrix generation, BLAKE3 and single-core mining; no fast-math.
- Boot benchmark compares reference, optimized and profiled 256-bit digests, reports reference/optimized H/s and stage timings.
- Alpha.2 CI passed ESP32-S3 compilation and 100000 full-digest comparisons against frozen v1.6.4, plus 600011 threshold tests.
- Owner explicitly requested stable publication before physical validation. ESP32 performance gain, hardware stability and live-pool acceptance are not yet verified.
- LAN login redesign, device/pool JSON export, deeper optimization and dual-core mining deferred; existing UI, Stratum, settings, flash layout and signed OTA unchanged.
- See [release notes](docs/RELEASE_V165.md).

# v1.6.3 — candidate (2026-12-08)

- Display: fixed 300-second pool-equivalent estimate from accepted ACKs, including startup. No HooHash or Stratum difficulty changes.
- PEPEW Light price refresh every five minutes; CoinPaprika fallback and TLS checks retained.
- Optional Edison per-worker HTTPS comparison in Windows/Linux LAN monitor; no extra pool polling by ESP32.
- Hardware/live comparison pending; signing and stable OTA approval unchanged.

# v1.6.2 (2026-12-08)

- Firmware security hardening: verified price TLS, input limits, authenticated Setup AP, OTA validation and recovery improvements.
- Optional local management and authenticated LAN diagnostics for TFT and HEADLESS; OFF/ECO/NORMAL/DEBUG without intentional reboot.
- Windows Python collector: multiple boards, CSV/JSONL, restart-aware and difficulty-weighted measurements.
- Development stays on main; signed stable OTA requires explicit version-specific approval.
- HooHash implementation and share accounting formula preserved; security candidate also preserves pacing backoff through reconnects.

# v1.6.1 (2026-12-06)

- TFT: PEPEW Miner helmeted frog logo and animated PepewPick, RGB565.
- TFT: share-derived pool estimate only, MH/s; placeholder during warm-up; fixed display cache and removed short BOOT toggle. Long BOOT setup retained.
- Physical H/s remains in diagnostics. No change to HooHash, share accounting, Stratum or signed OTA safeguards.
- Physical hardware and live-pool stability validation pending.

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

## v1.4.7 RC1 (2026-11-28) — experimental signed GitHub OTA
- Separate Wi-Fi OTA worker, signed P-256 ECDSA manifest, TLS certificate validation.
- Portable streaming SHA256 verification before activating an alternate OTA application.
- Custom 16MB partition table: two 3MB OTA slots; `otadata` and existing NVS retained.
- App-level probation and limited recovery to previous app slot. Bootloader rollback NOT guaranteed.
- Safe default: `ota/stable.json` disabled until signed & tested stable release.
- HooHash, Stratum, 30-second hash meter and TFT visuals unchanged.