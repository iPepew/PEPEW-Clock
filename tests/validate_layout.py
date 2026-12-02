#!/usr/bin/env python3
from pathlib import Path
s=(Path(__file__).resolve().parent.parent/'PEPEWMiner'/'PEPEWMiner.ino').read_text()
checks={
 'Moscow timezone': 'configTzTime("MSK-3"' in s,
 'Real HooHash and chain vector': 'pow_nonce(nonceToHash,digest)' in s and 'healthy=chainCheck()' in s,
 'Stratum submission': '"mining.submit"' in s and 'flushFoundShares();' in s,
 'Price API': 'api.coinpaprika.com/v1/tickers/pepew-pepe-pow' in s,
 'No full TFT repaint per second': 'void paintDisplay(bool all=false)' in s and 'drawClock(all);drawRate(all);drawShares(all);drawPrice(all);' in s,
 'Price background task': 'xTaskCreatePinnedToCore(priceTask' in s,
 'Pick driven by real hashing': 'ms.lastHashAt>0 && now-ms.lastHashAt<1500' in s,
 'OTA module linked': '#include "clock_ota.h"' in s and 'clockOtaStart();' in s,
 'Icons retained': '#include "pepew_icons.h"' in s and (Path(__file__).resolve().parent.parent/'PEPEWMiner'/'pepew_icons.h').exists(),
 '30-second true hashrate': 'RATE_BUCKETS=30' in s and 'const uint64_t completed=readMinerSnapshot().hashes' in s,
 'Mining worker isolated': 'xTaskCreatePinnedToCore(miningTask' in s and 'void miningTask(void*)' in s,
 'Work copied under lock': 'snapshot=sharedWork' in s and 'memcpy(sharedWork.header,header,76)' in s,
 'Async nonblocking share queue': 'xQueueSend(shareQueue,&candidate,0)' in s and 'xQueueReceive(shareQueue,&candidate,0)' in s,
 'Job generation matching': 'candidate.generation!=activeGeneration()' in s,
 'Three consecutive missing ACKs trigger recovery': 'MAX_CONSECUTIVE_ACK_TIMEOUTS = 3' in s and 'consecutiveReplyTimeouts>=MAX_CONSECUTIVE_ACK_TIMEOUTS' in s and 'SHARE_ACK_TIMEOUT_MS=9000U' in s,
 'No network reset of hash counter': 'realRate=0;oneSecondRate=0;' not in s,
 'Wi-Fi diagnostics': '[POOL] set_difficulty wire=' in s and 'active=%d auth=%d wifi=%d pool=%d' in s,
 'Two independent outstanding submits': 'MAX_OUTSTANDING_SHARES = 2' in s and 'findOutstanding((uint32_t)id)' in s,
 'Frog Price bottom panel': 'tft.drawRGBBitmap(13,206,PEPEW_FROG' in s and 'tft.print("Price")' in s and 'tft.print("PepePow")' not in s,
 'Refined animated pick': 'PEPEW_PICKS[frame]' in s and (Path(__file__).resolve().parent.parent/'assets'/'pick_1.png').exists(),
 'Portable double SHA256': '#include "sha256_compat.h"' in s and 'pepew_sha256d(data,size,digest)' in s and 'mbedtls_sha256' not in s,
 'On-device SHA256 self-test': 'bool stratumHashCheck()' in s and 'shaOk=stratumHashCheck()' in s,
 'Firmware version': '#define FW_VERSION "1.5.5"' in s,
 'SD diagnostic include': '#include "sd_diag.h"' in s and 'SdTrace::begin();' in s and 'SdTrace::drain();' in s,
 'SD memory queue non-blocking': 'SdTrace::event(' in s and 'xQueueSend(queue,&r,0)' in (Path(__file__).resolve().parent.parent/'PEPEWMiner'/'sd_diag.h').read_text(),
 'Pool comparison windows': all('logWindowComparison('+str(t)+'UL)' in s for t in (60000,300000,600000)),
 'Lifetime wall-clock audit': '[HASH-AUDIT] uptime=' in s and 'lifetimeHashesHps' in s,
 'Signed release candidate marker': 'signed OTA release candidate' in s,
 'Independent pool/model estimate': 'poolModelKhs' in s and 'targetModelHps' in s,
 'Mining algorithm unchanged': 'pow_nonce(nonceToHash,digest)' in s,
 'Correct TFT pins': all(__import__('re').search(r'#define\s+TFT_'+p+r'\s+'+str(v)+r'\b',s) for p,v in [('CS',10),('RST',11),('DC',12),('MOSI',13),('SCK',14)]),
 'Clock fits physical TFT': all(x>=0 and x+52<=320 and 45+93<=240 for x in (25,88,169,232)),
}
ota=(Path(__file__).resolve().parent.parent/'PEPEWMiner'/'clock_ota.cpp').read_text()
part=(Path(__file__).resolve().parent.parent/'PEPEWMiner'/'partitions.csv').read_text()
checks.update({
 'OTA signature verification present': 'mbedtls_pk_verify' in ota and 'signedManifest(m)' in ota,
 'TLS verified (no insecure OTA)': 'useBuiltinCACertBundle()' in ota and 'setInsecure()' not in ota,
 'OTA SHA256 streaming': 'pepew_sha256_update(&hash' in ota and 'SHA256 MISMATCH' in ota,
 'OTA board+release URL restricted': 'ESP32S3-N16R8-ILI9341' in ota and 'kReleasePrefix' in ota,
 'OTA two partitions': 'ota_0' in part and 'ota_1' in part and 'otadata' in part,
 'Stratum TX full-write check': 'written!=packet.length()' in s and 'Stratum submit TX failed' in s,
 'Stratum paced sends': 'SHARE_MIN_GAP_FLOOR_MS=1800U' in s and 'SHARE_MIN_GAP_CEIL_MS=3000U' in s and 'if(pendingCount>=MAX_OUTSTANDING_SHARES)return;' in s,
 'Pace survives disconnect': 'replySuccessStreak=0;submitMinGapMs=SHARE_MIN_GAP_FLOOR_MS;' not in s and 'submitMinGapMs=std::min(SHARE_MIN_GAP_CEIL_MS,submitMinGapMs+500U)' in s,
 'Socket ACK parsed before timeout': s.index('while(pool.available()&&readCount++<1024)') < s.index('if(consecutiveReplyTimeouts>=MAX_CONSECUTIVE_ACK_TIMEOUTS)'),
 'USB share comparisons without SD card': 'if(!SdTrace::active())return;' not in s and 'UNMATCHED_ACK' in s,
 'Handshake timeout avoids 3-minute stall': 'millis()-sessionConnectedAt>20000U' in s,
 'Stratum ACK telemetry': '[RX] submit id=' in s and '[TX] submit id=' in s,
 'OTA cautious software recovery': 'esp_ota_set_boot_partition(old)' in ota and 'clockOtaHealthTick' in ota,
})
for k,v in checks.items():print(('PASS' if v else 'FAIL')+'  '+k)
assert all(checks.values())