# PEPEW Clock v1.6.4 — Smart Setup & Web UI (development candidate)
**Not a Stable OTA release. Hardware validation and explicit approval are required.**

## First setup / Первоначальная настройка
- Power on a new device. Scan the Wi-Fi QR with a phone; then scan the URL QR or browse to http://192.168.4.1. The codes alternate every 12 seconds. Captive portal opening is best effort.
- Use admin and the temporary password shown on the TFT (USB serial for HEADLESS).
- Select or manually enter the 2.4 GHz home network, enter the password, enter your own wallet and select a mining pool. Choose Local Access credentials or disable the panel. New devices receive generated credentials in the form; saving is explicit.
- Save & Restart. Connect the phone back to the home Wi-Fi. The TFT displays the local panel QR for 15 seconds if the panel is configured.
- Existing owners retain credentials on OTA. Blank local access fields keep old values. The Monitoring key is changed only on request; update Windows Monitor when rotating it.
- If the network cannot be reached for three minutes, protected setup opens without deleting mining settings. Short outages are retried. With Local Access disabled or forgotten credentials, temporarily turn off the configured Wi-Fi and use recovery or the physical BOOT fallback.
- New UI is English. Edison Lab remains the default. Setup suggests the phone's IANA time zone with browser Intl (offline; no IP or location lookup). The owner confirms or chooses manually. Recurring rules are based on IANA tzdb 2025b with published changes through 2026f (Canada, Morocco/Western Sahara, Moldova and the Cuba 2026–27 exception). This is a forward-looking embedded approximation, not the complete historical IANA database; unusual or newly changed local rules may require future firmware updates. Unknown zones offer a fixed UTC offset, requiring manual seasonal changes. Source: https://www.iana.org/time-zones/releases. Existing devices retain Moscow until the owner selects a zone. Local Access > Change time zone applies the saved selection without rebooting or stopping mining. The selection survives OTA and is removed by Factory Reset.
- The Setup AP has a branded login; the trusted LAN panel retains Digest authentication. HTTP is not encrypted; do not forward either interface to the Internet.

## Pools
Edison Lab: pool.pepepow.net:39333 (x); Bowserlab: bowserlab.ddns.net:9912 (x); Zpool: hoohash-pepew.sea.mine.zpool.ca:8335 (c=PEPEW,zap=PEPEW); Custom Stratum.
Foztor: stratum-eu.pepepow.foztor.net:13232 (x), published endpoint, experimental until accepted shares are verified. Network monitor has reported a failed connection. No SOLO preset.

## Factory Reset / Сброс
Authenticated Local Access > Factory Reset > acknowledge > type RESET > confirm. Erases the owner's logical configuration, Wi-Fi driver settings, and LAN namespace. Does not erase application partitions, device profile or OTA trust material. Power interruption leaves a persistent reset marker so the operation can retry. This is a logical reset, not forensic sanitization of flash. Verify the welcome screen before transferring the device.

## Hardware release gate
- [ ] Compile on pinned ESP32-S3 N16R8 toolchain and pass all automated tests.
- [ ] Read both QR types on real TFT with iPhone and Android; manual fallback.
- [ ] Scan Wi-Fi, test hidden/open/wrong-password networks, recovery after router change, repeated reboot, existing NVS upgrade, HEADLESS USB setup.
- [ ] Check local credentials, token rotation, Windows Monitor compatibility, mode OFF/ECO/NORMAL/DEBUG, access restriction, CSRF, reset confirmation/replay and power interruption.
- [ ] Verify phone zone detection, manual selection, London/Warsaw/New York DST, India/Nepal fractional offsets, migration, persistence, and no mining pause on TFT hardware.
- [ ] Verify Foztor accepts shares; keep experimental or remove if not reachable.
- [ ] Measure actual H/s, accepted/rejected shares, free heap/PSRAM, OTA and 24-hour stability vs v1.6.3.
- [ ] Complete UI review, documentation and explicit version-specific stable approval.

Do not publish or change ota/stable.json before these checks pass.
