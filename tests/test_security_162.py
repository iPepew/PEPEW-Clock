#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
src=(root/'PEPEWMiner/PEPEWMiner.ino').read_text()
ota=(root/'PEPEWMiner/clock_ota.cpp').read_text()
assert 'setInsecure()' not in src and 'setInsecure()' not in ota
assert 'client.useBuiltinCACertBundle()' in src
assert 'http.writeToStream(&sink)' in src and 'PriceBodySink::LIMIT' in src
assert 'sameSecret(web.arg("password"),setupKey)' in src
assert 'sameSecret(web.arg("nonce"),setupLoginNonce)' in src
assert 'setupSession.length()!=32 || !authorizedCookie || setupSessionPeer!=' in src
assert 'WiFi.getMode()!=WIFI_AP' in src and 'WiFi.softAPgetStationNum()!=1' in src
assert 'if(!setupLocal())return false;' in src and 'if(displayEnabled())return true;' in src
assert '/pair/claim' not in src
assert 'HttpOnly; SameSite=Strict' in src and 'setupLocal()' in src
assert 'setupLastFailure<3000UL' in src
assert 'web.arg("csrf")!=setupCsrf' in src and 'htmlEscape(poolPassword)' not in src
assert src.index('web.arg("csrf")!=setupCsrf') < src.index('prefs.putString("ssid",s)')
assert 'setupWasConfigured && millis()-setupStartedAt>=SETUP_TIMEOUT_MS' in src
assert 'pepewJsonShape(line.c_str(),line.length(),16)' in src
assert 'pepewValidDifficulty(nextDiff)' in src and 'cJSON_GetArraySize(branches)>64' in src
assert ota.index('if(!signedManifest(m))') < ota.index('if(!m.enabled)') < ota.index('if(!newerVersion(m.version))')
assert 'm.url!=expectedUrl' in ota and 'cJSON_GetArraySize(doc)==9' in ota
assert 'esp_ota_mark_app_valid_cancel_rollback()!=ESP_OK' in ota
assert 'clockOtaHealthTick(healthy && miningTaskHandle && shareQueue && workerHealthy)' in src
print('Security source regressions PASS')
