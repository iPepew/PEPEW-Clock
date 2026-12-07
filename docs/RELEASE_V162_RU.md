# PEPEW Clock v1.6.2 — Security Update (candidate)

- Price API: verified TLS using the ESP32 CA bundle; no insecure fallback. A failed quote leaves the prior price until its existing expiry. Bound decoded JSON responses to 16 KiB and limit JSON nesting.
- Setup AP: new HTTP Basic login admin / temporary AP password; CSRF token, no-store, frame protection, single associated client, no saved pool password in HTML, strict port/host/worker checks. Existing configured devices exit setup after ten minutes; initial unconfigured devices remain available to avoid reboot loops. Headless boards still need local USB to obtain the one-time password. Setup uses HTTP inside its password-protected AP, not end-to-end TLS. NVS multi-key writes are checked but not atomic.
- Stratum: bounded JSON depth, strict parsing, job/branch/difficulty validation, guarded handshake; existing TCP protocol, HooHash, share math, pacing and TFT art preserved. TLS support per pool remains to be researched.
- OTA: authenticate all manifest states before acting, exact release URL, strict schema and bounded manifest reading, better probation and rollback bookkeeping. Hardware secure boot and flash/NVS encryption unchanged.
- Host tests and CI are required; physical TFT/headless, price endpoints, setup and power-loss recovery must be verified before stable activation.

Stable OTA is unchanged while this candidate remains off main.

## LAN Management & Diagnostics (candidate)
- Local private IPv4 management, individual admin credentials, read-only connection settings.
- Optional token-protected metrics on port 8080; OFF/ECO/NORMAL/DEBUG applied without reboot. See [LAN diagnostics](LAN_DIAGNOSTICS_V162.md).
- Stable publication now requires an explicit manual workflow dispatch after hardware testing.
