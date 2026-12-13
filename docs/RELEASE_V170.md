# PEPEW Clock 1.7.0 — Mining Recovery & Stability Update

Emergency recovery release based on 1.6.9 field observations. Owner explicitly requested OTA publication on 2026-12-13 before physical validation of 1.7.0. Two prior development commits passed candidate CI. The final versioned source must pass all normal signed OTA gates. No hardware test or confirmed Foztor protocol fix is claimed.

- TFT: physical H/s when an Edison pool estimate is unavailable or not applicable; active route and offline indication. No invented Foztor MH/s.
- Reject protection: three consecutive low-difficulty responses warn, five close the session, progressive 60s–15min cooldown until a positive ACK. Non-Edison profiles are limited to one outstanding submit.
- Automatic Edison-to-Foztor failover inhibited until compatibility is established. Existing configured pool and user settings retained; Edison reconnect and direct RX retained.
- Active logger mode transitions preserve stored records and current capacity. Explicit clearing, allocation and mode changes are distinguished in export metadata.
- Additional reject guard, per-session RX counters, age, first ACK and socket checks.
- HooHash mathematics unchanged; existing reference tests retained.

Known limitations: Foztor target/header/nonce compatibility and pool-equivalent accounting not verified. Edison silence root cause unresolved. Logger disappearance cause not proven; full export stress and 24h watchdog testing pending. Full Smart Failover 2.0, additional optimization, and live pool acceptance targets remain unfinished. Stable OTA is a delivery channel, not a statement of hardware validation.

После обновления: не отключать питание, скачать NDJSON, проверить фактические Accepted/Rejected, reconnect, boot_id, физический H/s и историю. 
