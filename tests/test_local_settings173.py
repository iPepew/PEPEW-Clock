from pathlib import Path
r=Path(__file__).resolve().parents[1]
s=(r/'PEPEWMiner/PEPEWMiner.ino').read_text()
l=(r/'PEPEWMiner/lan_diagnostics.h').read_text()
j=(r/'PEPEWMiner/web_panel.h').read_text()
assert 'inline void saveMiningSettings(){\n  if(!verifiedPost())return;' in l
assert 'management->on("/mining-settings",HTTP_POST,saveMiningSettings)' in l
assert 'xQueueSend(miningConfigRequests,&next,0)' in l and 'xQueueReceive(LanDiagnostics::miningConfigRequests,&next,0)' in s
assert 'trialAccepted' not in s and 'trialStarted' not in s and 'previousMiningConfig' not in s
assert s.index('prefs.putBytes("mining_cfg"') < s.index('switchMiningConfig(next)')
assert 'if(changed){' in s and s.count('visit.begin(accepted,rejected)')==1
assert 's.visit_accepted' in j and 's.visit_rejected' in j and 's.pool_label' in j
assert 'Testing new pool' not in j and 'Configured primary' not in j
assert 'drop("Local mining settings change")' in s and 'poolRateWindow.clear()' in s
assert '"dual_off","mining_cfg"' in s
assert 'Another setup request is pending' not in s and 'Foztor (experimental)' not in s
assert 'WIFI:T:WPA;S:' in s and 'WiFi.softAPgetStationNum()!=1' in s
assert 'if(displayEnabled())return true;' in s and 'web.arg("csrf")!=setupCsrf' in s
assert 'Save &amp; Apply' in l and "fetch('/mining-settings'" in j
print('Local Settings 1.7.4 source contract PASS; hardware test required')
