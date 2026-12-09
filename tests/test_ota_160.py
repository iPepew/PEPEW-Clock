#!/usr/bin/env python3
"""PEPEW Clock v1.6.4: OTA status, safety, and no-reboot scheduling regressions."""
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
src = (root / "PEPEWMiner" / "PEPEWMiner.ino").read_text()
ota = (root / "PEPEWMiner" / "clock_ota.cpp").read_text()
hdr = (root / "PEPEWMiner" / "clock_ota.h").read_text()

fw_version = re.search(r'^#define FW_VERSION "([0-9]+\.[0-9]+\.[0-9]+)"
    "OTA and firmware versions agree":
        versions_match,
    "first OTA check after three minutes":
        bool(re.search(r"kFirstCheckMs\s*=\s*180000\b", ota)),
    "periodic OTA check six hours without reboot":
        bool(re.search(r"kCheckIntervalMs\s*=\s*6UL\*60\*60\*1000", ota))
        and "OTA_SCHEDULE" in ota
        and "while((uint32_t)(millis()-started)<next)" in ota,
    "retry only after failed check":
        "ok?kCheckIntervalMs:kRetryIntervalMs" in ota,
    "signed manifest checked before stopping mining":
        ota.index("if(!signedManifest(m))") < ota.index("setUi(OTA_UI_AVAILABLE)") < ota.index("return downloadAndApply(m)"),
    "stratum and price TLS quiesced before firmware HTTPS":
        "gTransferHook(true)" in ota and "otaTransferReady && !priceFetching" in src
        and ota.index("gTransferHook(true)") < ota.index("WiFiClientSecure net;\n  net.useBuiltinCACertBundle();\n  // ESP32 Arduino Core 3.3.13"),
    "real progress tied to firmware bytes":
        "Update.write(buf,nr)" in ota
        and "((uint64_t)done*100ULL/m.size)" in ota
        and "setUi(OTA_UI_DOWNLOADING,0)" in ota,
    "SHA and signature retained":
        "mbedtls_pk_verify" in ota and "SHA256 MISMATCH" in ota
        and "setInsecure()" not in ota,
    "two OTA slots retained":
        "ota_0" in (root/"PEPEWMiner"/"partitions.csv").read_text()
        and "ota_1" in (root/"PEPEWMiner"/"partitions.csv").read_text(),
    "English UI stages and states":
        all(n in hdr for n in ("OTA_UI_STOPPING", "OTA_UI_PREPARING",
             "OTA_UI_DOWNLOADING", "OTA_UI_VERIFYING", "OTA_UI_FAILED", "OTA_UI_SUCCESS"))
        and all(n in src for n in ("STOPPING MINING", "MINING STOPPED",
             "DOWNLOADING", "VERIFYING UPDATE", "UPDATE FAILED", "UPDATE SUCCESS")),
    "screen updated only from main loop":
        "drawOtaProgress(otaStage,clockOtaGetUiProgress()" in src
        and "drawOtaProgress(" not in ota,
    "overlay limited to mining row":
        "tft.fillRect(0,148,320,42,BLACK);" in src
        and "drawClock(all);drawPrice(all);" in src,
    "failure safely restores mining":
        "if(!committed)setUi(OTA_UI_FAILED)" in ota
        and "if(gTransferHook)gTransferHook(false)" in ota
        and 'Serial.println("[OTA] transfer finished/aborted; resuming Stratum reconnect");' in src,
    "no unsafe deletion of hashing task":
        "vTaskDelete(miningTaskHandle)" not in src
        and "vTaskSuspend(miningTaskHandle)" not in src,
    "post-boot update success after probation":
        "clockOtaHealthTick" in ota and "setUi(OTA_UI_SUCCESS,100)" in ota,
    "do not modify safe/fast Stratum pacing":
        "SHARE_MIN_GAP_FLOOR_MS=2500U" in src and "pacingFloorMs=1200U" in src,
}

for name, passed in checks.items():
    print(("PASS" if passed else "FAIL") + ": " + name)
if not all(checks.values()):
    raise SystemExit(1)
print("PEPEW Clock v1.6.4 OTA behavioral/source assertions PASS")
, src, re.M)
ota_version = re.search(r'^const char \*gVersion = "([0-9]+\.[0-9]+\.[0-9]+)";
    "OTA and firmware versions agree":
        versions_match,
    "first OTA check after three minutes":
        bool(re.search(r"kFirstCheckMs\s*=\s*180000\b", ota)),
    "periodic OTA check six hours without reboot":
        bool(re.search(r"kCheckIntervalMs\s*=\s*6UL\*60\*60\*1000", ota))
        and "OTA_SCHEDULE" in ota
        and "while((uint32_t)(millis()-started)<next)" in ota,
    "retry only after failed check":
        "ok?kCheckIntervalMs:kRetryIntervalMs" in ota,
    "signed manifest checked before stopping mining":
        ota.index("if(!signedManifest(m))") < ota.index("setUi(OTA_UI_AVAILABLE)") < ota.index("return downloadAndApply(m)"),
    "stratum and price TLS quiesced before firmware HTTPS":
        "gTransferHook(true)" in ota and "otaTransferReady && !priceFetching" in src
        and ota.index("gTransferHook(true)") < ota.index("WiFiClientSecure net;\n  net.useBuiltinCACertBundle();\n  // ESP32 Arduino Core 3.3.13"),
    "real progress tied to firmware bytes":
        "Update.write(buf,nr)" in ota
        and "((uint64_t)done*100ULL/m.size)" in ota
        and "setUi(OTA_UI_DOWNLOADING,0)" in ota,
    "SHA and signature retained":
        "mbedtls_pk_verify" in ota and "SHA256 MISMATCH" in ota
        and "setInsecure()" not in ota,
    "two OTA slots retained":
        "ota_0" in (root/"PEPEWMiner"/"partitions.csv").read_text()
        and "ota_1" in (root/"PEPEWMiner"/"partitions.csv").read_text(),
    "English UI stages and states":
        all(n in hdr for n in ("OTA_UI_STOPPING", "OTA_UI_PREPARING",
             "OTA_UI_DOWNLOADING", "OTA_UI_VERIFYING", "OTA_UI_FAILED", "OTA_UI_SUCCESS"))
        and all(n in src for n in ("STOPPING MINING", "MINING STOPPED",
             "DOWNLOADING", "VERIFYING UPDATE", "UPDATE FAILED", "UPDATE SUCCESS")),
    "screen updated only from main loop":
        "drawOtaProgress(otaStage,clockOtaGetUiProgress()" in src
        and "drawOtaProgress(" not in ota,
    "overlay limited to mining row":
        "tft.fillRect(0,148,320,42,BLACK);" in src
        and "drawClock(all);drawPrice(all);" in src,
    "failure safely restores mining":
        "if(!committed)setUi(OTA_UI_FAILED)" in ota
        and "if(gTransferHook)gTransferHook(false)" in ota
        and 'Serial.println("[OTA] transfer finished/aborted; resuming Stratum reconnect");' in src,
    "no unsafe deletion of hashing task":
        "vTaskDelete(miningTaskHandle)" not in src
        and "vTaskSuspend(miningTaskHandle)" not in src,
    "post-boot update success after probation":
        "clockOtaHealthTick" in ota and "setUi(OTA_UI_SUCCESS,100)" in ota,
    "do not modify safe/fast Stratum pacing":
        "SHARE_MIN_GAP_FLOOR_MS=2500U" in src and "pacingFloorMs=1200U" in src,
}

for name, passed in checks.items():
    print(("PASS" if passed else "FAIL") + ": " + name)
if not all(checks.values()):
    raise SystemExit(1)
print("PEPEW Clock v1.6.4 OTA behavioral/source assertions PASS")
, ota, re.M)
versions_match = bool(fw_version and ota_version and fw_version.group(1) == ota_version.group(1)
                      and "clockOtaEarlyBoot(FW_VERSION);" in src and "gVersion=version;" in ota)

checks = {
    "OTA and firmware versions agree":
        versions_match,
    "first OTA check after three minutes":
        bool(re.search(r"kFirstCheckMs\s*=\s*180000\b", ota)),
    "periodic OTA check six hours without reboot":
        bool(re.search(r"kCheckIntervalMs\s*=\s*6UL\*60\*60\*1000", ota))
        and "OTA_SCHEDULE" in ota
        and "while((uint32_t)(millis()-started)<next)" in ota,
    "retry only after failed check":
        "ok?kCheckIntervalMs:kRetryIntervalMs" in ota,
    "signed manifest checked before stopping mining":
        ota.index("if(!signedManifest(m))") < ota.index("setUi(OTA_UI_AVAILABLE)") < ota.index("return downloadAndApply(m)"),
    "stratum and price TLS quiesced before firmware HTTPS":
        "gTransferHook(true)" in ota and "otaTransferReady && !priceFetching" in src
        and ota.index("gTransferHook(true)") < ota.index("WiFiClientSecure net;\n  net.useBuiltinCACertBundle();\n  // ESP32 Arduino Core 3.3.13"),
    "real progress tied to firmware bytes":
        "Update.write(buf,nr)" in ota
        and "((uint64_t)done*100ULL/m.size)" in ota
        and "setUi(OTA_UI_DOWNLOADING,0)" in ota,
    "SHA and signature retained":
        "mbedtls_pk_verify" in ota and "SHA256 MISMATCH" in ota
        and "setInsecure()" not in ota,
    "two OTA slots retained":
        "ota_0" in (root/"PEPEWMiner"/"partitions.csv").read_text()
        and "ota_1" in (root/"PEPEWMiner"/"partitions.csv").read_text(),
    "English UI stages and states":
        all(n in hdr for n in ("OTA_UI_STOPPING", "OTA_UI_PREPARING",
             "OTA_UI_DOWNLOADING", "OTA_UI_VERIFYING", "OTA_UI_FAILED", "OTA_UI_SUCCESS"))
        and all(n in src for n in ("STOPPING MINING", "MINING STOPPED",
             "DOWNLOADING", "VERIFYING UPDATE", "UPDATE FAILED", "UPDATE SUCCESS")),
    "screen updated only from main loop":
        "drawOtaProgress(otaStage,clockOtaGetUiProgress()" in src
        and "drawOtaProgress(" not in ota,
    "overlay limited to mining row":
        "tft.fillRect(0,148,320,42,BLACK);" in src
        and "drawClock(all);drawPrice(all);" in src,
    "failure safely restores mining":
        "if(!committed)setUi(OTA_UI_FAILED)" in ota
        and "if(gTransferHook)gTransferHook(false)" in ota
        and 'Serial.println("[OTA] transfer finished/aborted; resuming Stratum reconnect");' in src,
    "no unsafe deletion of hashing task":
        "vTaskDelete(miningTaskHandle)" not in src
        and "vTaskSuspend(miningTaskHandle)" not in src,
    "post-boot update success after probation":
        "clockOtaHealthTick" in ota and "setUi(OTA_UI_SUCCESS,100)" in ota,
    "do not modify safe/fast Stratum pacing":
        "SHARE_MIN_GAP_FLOOR_MS=2500U" in src and "pacingFloorMs=1200U" in src,
}

for name, passed in checks.items():
    print(("PASS" if passed else "FAIL") + ": " + name)
if not all(checks.values()):
    raise SystemExit(1)
print("PEPEW Clock v1.6.4 OTA behavioral/source assertions PASS")
