> Historical instructions for firmware 1.6.2–1.6.6 only. In 1.6.7 use the built-in Data Logger; the separate metrics server and Windows collectors are retired. Legacy scripts are available in the [1.6.6 source tree](https://github.com/iPepew/PEPEW-Clock/tree/25b2e99a199f0eea846eefb72e8aac536588197c/tools).

# PEPEW Clock v1.6.2 — LAN Management and Diagnostics (candidate)

## First configuration
1. Keep the stable OTA manifest on v1.6.1 until the candidate is tested on real hardware.
2. On v1.6.2 enter the existing physical Setup AP (hold BOOT > 3 seconds). This stops mining and restarts the board when settings are saved. The TFT shows the temporary AP password; HEADLESS currently requires USB for that password.
3. Enter **two different** randomly generated credentials: a 16–64 printable ASCII character admin password and a 32–64 character token (letters, digits, dot, underscore, hyphen). Save. No LAN listener is enabled on unprovisioned boards.
4. Find the board's private IPv4 address in the router. Browse to http://IP with login admin and the chosen password. The panel displays read-only connection settings, mining status and system details.
5. Under LAN Diagnostics choose OFF / ECO (60 s) / NORMAL (10 s) / DEBUG (1 s). Apply without reboot or intentional Stratum disconnect. Mode persists in NVS. OFF closes port 8080, not the management panel (port 80); the panel still uses a small snapshot.
6. To disable the management listener completely, return to Setup AP and select Disable LAN management entirely.

## API
GET http://IP:8080/api/v1/metrics with Authorization: Bearer <token>. Private RFC1918 IPv4, same subnet, numeric Host only, no redirect, no CORS, limited request rate. Versioned JSON schema 1; uptime and counters reset on boot, boot_id changes. pool_mhs is calculated locally from accepted difficulty, not the pool's API. OFF means the metrics listener is stopped.

**Security limitation:** this is HTTP on a trusted LAN, not TLS. Digest login does not encrypt page contents; the API bearer token is visible to an on-path observer. Do not expose ports or use an untrusted guest/public network. The credentials are stored in ordinary NVS, not encrypted hardware storage. The existing physical setup portal remains separate. No write API for wallet, pool or Wi-Fi is exposed on LAN.

## Implementation and test status
A separate low-priority Core 0 task owns the two HTTP listeners. Main-loop snapshots use a one-element FreeRTOS queue and cumulative counters; no HTTP handler reads live mining globals. Listeners suspend during OTA firmware transfer and physical setup. Sample data is not persisted on the ESP; Windows must poll and save logs.

Test matrix: new/updated TFT and HEADLESS, no-credentials migration, unauthorized/invalid Host/CSRF/disabled API, toggles without reboot, NVS persistence, Wi-Fi reconnect, OTA handoff, slow/malformed clients, heap/stack headroom and 60-minute OFF/NORMAL/DEBUG A/B. Hardware validation and release approval are required before OTA publication.

## Windows collector
See [Russian setup and Windows instructions](LAN_DIAGNOSTICS_V162_RU.md) and [collector source](https://github.com/iPepew/PEPEW-Clock/blob/25b2e99a199f0eea846eefb72e8aac536588197c/tools/pepew_lan_monitor_v162.py). The collector requests a separate token for each device and never saves it in logs. Rates derived over short windows can be affected by pending shares; compare long windows.
