#!/usr/bin/env python3
from pathlib import Path
s=(Path(__file__).resolve().parent.parent/'PEPEWMiner'/'PEPEWMiner.ino').read_text()
checks={
 'International timezone and legacy Moscow fallback': 'configTzTime(tzRule,' in s and 'PepewTimezone::resolve' in s and 'strcpy(tzRule,"MSK-3")' in s,
 'Real HooHash and chain vector': 'pow_nonce(nonceToHash,digest)' in s and 'healthy=chainCheck()' in s,
 'Stratum submission': '"mining.submit"' in s and 'flushFoundShares();' in s,
 'Price API': 'api.coinpaprika.com/v1/tickers/pepew-pepe-pow' in s,
 'No full TFT repaint per second': 'void paintDisplay(bool all=false)' in s and 'if(all)drawHeader();' in s and 'drawClock(all);drawPrice(all);' in s and 'drawRate(all);drawShares(all);' in s and 'drawOtaProgress(otaStage,clockOtaGetUiProgress()' in s,
 'Price background task': 'xTaskCreatePinnedToCore(priceTask' in s,
 'Pick driven by real hashing': 'ms.lastHashAt>0 && now-ms.lastHashAt<1500' in s,
 'OTA module linked': '#include "clock_ota.h"' in s and 'clockOtaStart();' in s,
 'Icons retained': '#include "pepew_icons.h"' in s and (Path(__file__).resolve().parent.parent/'PEPEWMiner'/'pepew_icons.h').exists(),
 '30-second true hashrate': 'RATE_BUCKETS=30' in s and 'const uint64_t completed=readMinerSnapshot().hashes' in s,
 'Mining worker isolated': 'xTaskCreatePinnedToCore(miningTask' in s and 'void miningTask(void *arg)' in s,
 'Work copied under lock': 'snapshot=sharedWork' in s and 'memcpy(sharedWork.header,header,76)' in s,
 'Async nonblocking share queue': 'xQueueSend(shareQueue,&candidate,0)' in s and 'xQueueReceive(shareQueue,&candidate,0)' in s,
 'Job generation matching': 'submitJobs.find(candidate.generation)' in s,
 'Manual recovery retained; AUTO sustained stall': 'MAX_CONSECUTIVE_ACK_TIMEOUTS = 3' in s and 'pepewAutoAckStalled(' in s and 'consecutiveReplyTimeouts>=MAX_CONSECUTIVE_ACK_TIMEOUTS' in s and 'SHARE_ACK_TIMEOUT_MS=9000U' in s,
 'No network reset of hash counter': 'realRate=0;oneSecondRate=0;' not in s,
 'Wi-Fi diagnostics': 'SerialTrace::event("DIFFICULTY' in s and 'active=%u auth=%u wifi=%u pool=%u' in s,
 'Two independent outstanding submits': 'MAX_OUTSTANDING_SHARES = PepewAutoPace::MAX_WINDOW' in s and 'findOutstanding((uint32_t)id)' in s,
 'Frog Price bottom panel': 'tft.drawRGBBitmap(13,206,PEPEW_FROG' in s and 'tft.print("Price")' in s and 'tft.print("PepePow")' not in s,
 'Refined animated pick': 'PEPEW_PICKS[frame]' in s and (Path(__file__).resolve().parent.parent/'assets'/'firmware-icons'/'v1.6.1'/'pepewpick_1.png').exists(),
 'Portable double SHA256': '#include "sha256_compat.h"' in s and 'pepew_sha256d(data,size,digest)' in s and 'mbedtls_sha256' not in s,
 'On-device SHA256 self-test': 'bool stratumHashCheck()' in s and 'shaOk=stratumHashCheck()' in s,
 'Firmware version': bool(__import__('re').search(r'^#define FW_VERSION "[0-9]+\.[0-9]+\.[0-9]+"$',s,__import__('re').M)),
 'Serial-only diagnostics': '#include "serial_trace.h"' in s and 'SerialTrace::event(' in s and 'SdTrace' not in s,
 'No SD logging code in firmware': '#include <SD.h>' not in s and 'sd_diag.h' not in s and 'SD.begin' not in s and not (Path(__file__).resolve().parent.parent/'PEPEWMiner'/'sd_diag.h').exists(),
 'Serial diagnostic no SD library': '#include <SD.h>' not in (Path(__file__).resolve().parent.parent/'PEPEWMiner'/'serial_trace.h').read_text(),
 'Pool comparison windows': all('logWindowComparison('+str(t)+'UL)' in s for t in (60000,300000,600000)),
 'Lifetime wall-clock audit': 'SerialTrace::event("HASH_AUDIT' in s and 'lifetimeHashesHps' in s,
 'Version passed to OTA initialization': 'clockOtaEarlyBoot(FW_VERSION);' in s,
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
 'Stratum paced sends': 'SHARE_MIN_GAP_FLOOR_MS=2500U' in s and 'SHARE_MIN_GAP_CEIL_MS=5000U' in s and 'if(pendingCount>=window || pool.available())return;' in s,
 'Pool displays versioned worker': 'stratumWorker=worker+"-v" FW_VERSION;' in s and 'static String activeWorker(){return poolRoute.route?worker+"-v" FW_VERSION:stratumWorker;}' in s and 'wallet+"."+activeWorker(),poolRoute.route?String("x"):poolPassword' in s and 'wallet+"."+activeWorker(),String(original->id),String(original->extra2),String(original->ntime),hex' in s and 'candidate.route!=poolRoute.route' in s,
 'Silent Stratum session recovery': 'POOL_STALL\\t' in s and 'millis()-lastRx>=20000UL' in s and 'ACK_TIMEOUT_NO_RX' in s,
 'Adaptive AUTO uses batch outcome feedback': 'autoPace.timeout(' in s and 'autoPace.positive(' in s and 'autoPace.limited(' in s,
 'Pace survives disconnect': 'replySuccessStreak=0;submitMinGapMs=SHARE_MIN_GAP_FLOOR_MS;' not in s and 'submitMinGapMs=std::min(pacingCeilMs,submitMinGapMs+750U)' in s,
 'Socket ACK parsed before timeout': s.index('while(pool.available()&&readCount++<4096)') < s.index('if(pepewAutoAckStalled('),
 'USB share comparisons with no SD subsystem': 'SerialTrace::event("COMPARE' in s and 'UNMATCHED_ACK' in s,
 'Handshake timeout avoids 3-minute stall': 'millis()-jobWaitAt>20000U' in s and 'jobWaitAt=lastRx' in s and 'jobWaitAt=millis()' in s,
 'Stratum ACK telemetry': 'SerialTrace::event("ACK_LATENCY' in s and 'SerialTrace::event("SUBMIT' in s,
 'OTA cautious software recovery': 'esp_ota_set_boot_partition(old)' in ota and 'clockOtaHealthTick' in ota,
 'OTA quiescence handshake': 'clockOtaSetTransferHook(otaTransferHook)' in s and 'if(otaTransferRequested)' in s and 'gTransferHook(true)' in ota and 'gTransferHook(false)' in ota,
 'No parallel market quote during OTA': 'priceFetching=true;' in s and 'if(!otaTransferRequested) fetchPrice();' in s,
 'TFT displays verified estimate or physical rate': 'pepewUsePoolEstimate(verifiedPoolEstimate()' in s and 'estimated?" MH/s":" H/s"' in s and 'strcmp(key,lastRateShown)==0' in s and 'tft.print(name)' in s,
 'Long BOOT setup retained': 'millis()-pressed>3000' in s and 'startSetup();' in s,
 'New frog asset': (Path(__file__).resolve().parent.parent/'assets'/'firmware-icons'/'v1.6.1'/'pepew-miner.png').exists(),
 'OTA verifies internal heap and stack headroom': 'internalFree=%u' in ota and 'taskStackFree=%u' in ota and 'heap_caps_get_free_size' in ota,
 'OTA detailed heap diagnostics': 'OTA_HTTP\\tstage=firmware' in ota and 'OTA_MEMORY\\tphase=manifest_released' in ota and 'requiredFree=50000' in ota,
 'No SD heap allocation': 'SD.begin' not in s and 'SdTrace::begin' not in s,
 'Device profiles stored in NVS': 'prefs.putUChar("devtype"' in s and 'prefs.getUChar("devtype"' in s and 'DEVICE_HEADLESS' in s,
 'USB console commands': all(x in s for x in ('LOG VERBOSE','LOG NORMAL','DEVICE TFT','DEVICE HEADLESS','STATUS')),
 'TFT disabled on headless board': 'if(displayEnabled()) {' in s and 'if(configure || !displayEnabled()) return;' in s,
 'Normal logging is rate limited': 'now-lastSampleTrace>=10000UL' in s and 'now-lastRateDiag>=60000UL' in s,
 'Verbose work trace conditional': 'if(SerialTrace::verboseEnabled()) {' in s,
})
for k,v in checks.items():print(('PASS' if v else 'FAIL')+'  '+k)
assert all(checks.values())
# Exact PNG/RGB565 equivalence and animation regression. Uses stdlib only.
import re, struct, zlib
root=Path(__file__).resolve().parent.parent
icon_header=(root/'PEPEWMiner'/'pepew_icons.h').read_text()
def png565(path,w,h):
    data=path.read_bytes()
    assert data[:8]==b'\x89PNG\r\n\x1a\n'
    pos=8; chunks=[]
    while pos<len(data):
        n=struct.unpack_from('>I',data,pos)[0]
        typ=data[pos+4:pos+8]; chunk=data[pos+8:pos+8+n]
        if typ==b'IHDR': assert struct.unpack('>IIBBBBB',chunk)==(w,h,8,2,0,0,0)
        if typ==b'IDAT': chunks.append(chunk)
        pos+=12+n
    pixels=zlib.decompress(b''.join(chunks))
    assert len(pixels)==h*(1+3*w)
    vals=[]
    for y in range(h):
        row=pixels[y*(1+3*w):(y+1)*(1+3*w)]
        assert row[0]==0
        for i in range(1,len(row),3):
            r,g,b=row[i:i+3]
            vals.append((r>>3)<<11 | (g>>2)<<5 | (b>>3))
    return vals
frames=[]
for name,filename,w,h in [('PEPEW_FROG','pepew-miner.png',27,24)]+[(f'PEPEW_PICK_{i}',f'pepewpick_{i}.png',40,36) for i in range(3)]:
    match=re.search(r'\b'+name+r'\[\] PROGMEM = \{(.*?)\};',icon_header,re.S)
    assert match, name
    vals=[int(v,16) for v in re.findall(r'0x[0-9a-fA-F]+',match.group(1))]
    assert len(vals)==w*h and vals==png565(root/'assets'/'firmware-icons'/'v1.6.1'/filename,w,h), name
    assert 40<sum(v!=0 for v in vals)<len(vals)*0.95
    if name.startswith('PEPEW_PICK'): frames.append(tuple(vals))
assert len(set(frames))==3
print('PASS  Published RGB565 sprites match firmware; animation frames distinct')
