#!/usr/bin/env python3
"""Source contracts; no claim of physical-device validation."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
src=(root/'PEPEWMiner/PEPEWMiner.ino').read_text()
lan=(root/'PEPEWMiner/lan_diagnostics.h').read_text()
assert 'PepewQR::encode' in src and 'WIFI:T:WPA;S:' in src
assert 'setupQrUrl' not in src and 'setupQrAt' not in src
assert 'Another setup request is pending' not in src and '/pair/claim' not in src
assert 'if(displayEnabled())return true;' in src and 'setupSessionPeer!=' in src
assert 'web.on("/login",HTTP_GET' in src and 'WiFi.softAPgetStationNum()!=1' in src
assert 'WiFi.scanNetworks(true,false)' in src and 'WiFi.scanDelete()' in src
assert 'WIFI_RECOVERY_MS=180000UL' in src and 'now-bootQrAt>=15000UL' in src
assert 's!=ssid' in src and 'getString("pass","")==p' in src
assert 'pepewOwnerPassword(password.c_str(),password.length())' in lan and 'lantoken' not in src
assert 'resetRequested.store(true)' in lan and 'resetRequested.exchange(false)' in src
assert 'sameSecret(management->arg("nonce"),resetNonce)' in lan
assert 'management->arg("confirm")!="RESET"' in lan
assert 'prefs.putBool("reset_pending",true)' in src and 'prefs.getBool("reset_pending",false)' in src
assert 'prefs.clear()' not in src and 'clearOwnerCredentials()' in src
assert 'p.putString("owner_auth",value)' in lan and 'p.isKey("owner_auth")' in lan
assert 'p.putString("auth","disabled")' in lan and 'apiToken' not in lan
assert 'setupRequested.exchange(false)' in src
assert 'Intl.DateTimeFormat().resolvedOptions().timeZone' in src
assert 'prefs.putString("timezone",zone)' in src and 'prefs.getString("timezone","")' in src
assert 'LanDiagnostics::timezoneChanged.exchange(false)' in src and 'tzset();ownerTimezone=next' in src
assert 'management->on("/timezone",HTTP_POST,saveTimezone)' in lan and 'timezoneChanged.store(true)' in lan
print('Smart Setup source contracts PASS (physical testing required)')
