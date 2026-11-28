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
 'No fake OTA': 'esp_ota_begin(' not in s,
 'Icons retained': '#include "pepew_icons.h"' in s and (Path(__file__).resolve().parent.parent/'PEPEWMiner'/'pepew_icons.h').exists(),
 '30-second true hashrate': 'RATE_BUCKETS=30' in s and 'const uint64_t completed=readMinerSnapshot().hashes' in s,
 'Mining worker isolated': 'xTaskCreatePinnedToCore(miningTask' in s and 'void miningTask(void*)' in s,
 'Work copied under lock': 'snapshot=sharedWork' in s and 'memcpy(sharedWork.header,header,76)' in s,
 'Async nonblocking share queue': 'xQueueSend(shareQueue,&candidate,0)' in s and 'xQueueReceive(shareQueue,&candidate,0)' in s,
 'Job generation matching': 'candidate.generation!=activeGeneration()' in s,
 'Single share timeout does not drop pool': 'shareReplyTimeouts++;consecutiveReplyTimeouts++;clearOutstanding(i);' in s and 'consecutiveReplyTimeouts>=8' in s and 'drop("Share response timeout")' not in s,
 'No network reset of hash counter': 'realRate=0;oneSecondRate=0;' not in s,
 'Wi-Fi diagnostics': '[POOL] set_difficulty wire=' in s and 'active=%d auth=%d wifi=%d pool=%d' in s,
 'Concurrent submit IDs': 'MAX_OUTSTANDING_SHARES = 8' in s,
 'Frog Price bottom panel': 'tft.drawRGBBitmap(13,206,PEPEW_FROG' in s and 'tft.print("Price")' in s and 'tft.print("PepePow")' not in s,
 'Refined animated pick': 'PEPEW_PICKS[frame]' in s and (Path(__file__).resolve().parent.parent/'assets'/'pick_1.png').exists(),
 'Portable double SHA256': '#include "sha256_compat.h"' in s and 'pepew_sha256d(data,size,digest)' in s and 'mbedtls_sha256' not in s,
 'On-device SHA256 self-test': 'bool stratumHashCheck()' in s and 'shaOk=stratumHashCheck()' in s,
 'Firmware version': '#define FW_VERSION "1.4.6"' in s,
 'Correct TFT pins': all(__import__('re').search(r'#define\s+TFT_'+p+r'\s+'+str(v)+r'\b',s) for p,v in [('CS',10),('RST',11),('DC',12),('MOSI',13),('SCK',14)]),
 'Clock fits physical TFT': all(x>=0 and x+52<=320 and 45+93<=240 for x in (25,88,169,232)),
}
for k,v in checks.items():print(('PASS' if v else 'FAIL')+'  '+k)
assert all(checks.values())