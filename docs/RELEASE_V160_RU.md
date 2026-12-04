# PEPEW Clock v1.6.0 — Signed OTA Update Manager

**Target:** ESP32-S3 N16R8 with ILI9341 TFT display and the HEADLESS ESP32-S3. One common firmware image.

## Changes

- New English-only OTA progress area on the TFT (x=0..319, y=148..189), temporarily replacing H/s, accepted and rejected shares. The digital clock, PEPEW logo, Wi-Fi indicator, frog icon and PEPEW price remain visible.
- Actual OTA steps: `UPDATE AVAILABLE`, `STOPPING MINING`, `MINING STOPPED`, `DOWNLOADING`, `VERIFYING UPDATE`, `RESTARTING...`, `UPDATE FAILED`, `UPDATE SUCCESS`.
- 0–100% indicator uses **bytes actually written to the inactive OTA partition**, not a timer or predicted duration. Download and Flash write occur together; there is no misleading second installation progress bar.
- When a signed newer manifest is accepted, the existing Stratum quiescence handshake stops HooHash work, closes the pool socket and waits for the price HTTPS task to finish **before opening firmware HTTPS**.
- Internal memory trace before/after quiescence retained; no unsafe deletion of the hashing FreeRTOS task. Therefore this release does **not** claim all mining-worker stack RAM has been freed. This avoids risking a crash during task deletion.
- The display is drawn exclusively by the Arduino control loop, never from the OTA/HTTPS task; no concurrent TFT/SPI calls.
- Failed transfer: abort update, retain current firmware, print the error, show `UPDATE FAILED`, resume normal Stratum mining.
- Successful transfer: SHA-256 verification, signed manifest prevalidated, existing OTA A/B partition scheme retained, `RESTARTING...` indicator, existing boot-trial and rollback safeguards. `UPDATE SUCCESS` is shown only once the new firmware passes its post-boot probation.
- **Autonomous OTA checks without reboot:** first check after 180,000 ms (3 min after boot), following successful checks every **21,600,000 ms (6 h)**, failed checks retry after 1,800,000 ms (30 min). Added `OTA_SCHEDULE` Serial tracing with interval and next scheduled uptime.
- No changes to HooHash, Stratum FAST/SAFE algorithms, NVS Wi-Fi credentials, TLS CA validation, signature verification, share counters or partition layout.

## Important six-hour test (user-requested)

**Do not reboot the v1.5.9 devices to force discovery of v1.6.0.** The already deployed v1.5.9 firmware contains a six-hour polling interval in `clock_ota.cpp`. Following successful prior checks, an online device should discover the new signed stable manifest during its **next scheduled poll**, which may occur anywhere within roughly the next 6 hours after publication; it is **not** six hours after the release date exactly. If connectivity or an HTTPS request fails, the existing retry interval is 30 minutes. We cannot certify the real hardware event until a device log confirms `OTA_CHECK result=SIGNED_UPDATE_AVAILABLE` and the installed version is `1.6.0`.

**The first 1.5.9 → 1.6.0 update still shows the old 1.5.9 TFT interface.** The new OTA-progress overlay is firmware functionality and becomes visible on future updates launched *while the device is running v1.6.0*.

After receiving v1.6.0, capture `STATUS`, `OTA_CHECK`, `OTA_SCHEDULE`, `OTA_UI` and `OTA_PROGRESS` in Serial Monitor (115200, Newline) to confirm the autonomous update path and UI states. Do not disconnect power during an ongoing update.

## Release safety

GitHub Actions must compile the ESP32-S3 firmware and run layout, chain-vector, SHA-256, signing and new OTA UI/scheduler regression checks **before** the signed stable OTA publisher is triggered by merging into `main`.

As before, the repository contains previously incorporated third-party cryptographic components; this release does not claim their code was independently rewritten. See `docs/CODE_ORIGIN_AUDIT_RU.md`.

**Hardware caveat:** the new TFT overlay and six-hour autonomous discovery have not been independently proven on a running physical device at the time of software release. This test remains to be confirmed through real-device logs.
