# PEPEW Clock 1.5.4 — microSD diagnostics (experimental)

Goal: compare physically completed HooHash nonces with difficulty-weighted, accepted-share pool estimates **over identical measurement windows**.

## Wiring (ESP32-S3 with existing 2.8" TFT)

The existing TFT remains on CS=GPIO10, RST=11, DC=12, MOSI=13, SCK=14.
The card holder on the back of the TFT breakout has **separate SD pins**. They are **not automatically connected** to the ESP32 just because the display works.

| microSD header | ESP32-S3 GPIO |
| --- | --- |
| SD_SCK | 14 (shared with TFT SCK) |
| SD_MOSI | 13 (shared with TFT MOSI) |
| SD_MISO | 15 (new) |
| SD_CS | 16 (new; independent from TFT CS=10) |

Supply and ground of the TFT module must already be correctly connected. Check voltage compatibility; ESP32-S3 GPIO is 3.3 V. Power OFF before changing wires. Do not short the two chip-select lines.

## Recording

1. Format microSD as **FAT32**. Use a standard 8–32 GB card for first tests.
2. Install the card before power-on. Check the USB serial console for `[SD] log ready /P154_000.LOG`. If mounting fails, the firmware continues mining but does not record.
3. Leave the device mining on the same pool/worker and record the pool hashrate screenshot at the beginning and after ~60 minutes.
4. Power off the ESP32 before extracting the SD card, then copy `P154_*.LOG`. Some recent entries may be lost if power is cut before a flush.
5. The log names are sequential per boot, so previous records are not overwritten. If all 1000 names are taken, logging stops rather than deleting files.

## Log fields

Every record has `uptime_ms`, `unix_seconds` (0 until NTP sync), and an event payload.
Events include `SAMPLE`, `JOB`, `WORK_HEADER`, `WORK_TARGET`, `DIFFICULTY`, `SUBMIT`, `ACK`, `ACK_LATENCY`, `ACK_TIMEOUT`, `DISCONNECT`, `MINER`, `COMPARE`.

`COMPARE` is produced each 10 seconds for nominal 1, 5 and 10 minute windows and contains the **actual** elapsed period.
`local_hps` counts real completed `pow_nonce()` calls; `pool_est_hps` uses accepted share wire difficulty times **65536**, as in the firmware's existing model. This difficulty convention must be verified against the pool's convention before treating `pool_est_hps` as physical compute capacity. Short windows fluctuate due to share luck.

## Release safeguards

- This candidate is not a stable OTA deployment. 1.5.3's OTA mechanism requires an **offline P-256 signed manifest**; never put the signing private key on GitHub.
- Both of the user's ESP32 units may be watching the same `stable` manifest. Publishing to `ota/stable.json` could update **both**, even if only one has a TFT+SD. Do not activate stable OTA until device targeting is settled.
- Preserve the original HooHash PoW and share-send policy. If the card is absent, the firmware must keep mining.
- Bench-test the installed card and GPIOs before interpreting logs, and compare the H/s rates with and without SD writes.
