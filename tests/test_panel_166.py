from pathlib import Path
root=Path(__file__).resolve().parents[1]
lan=(root/'PEPEWMiner/lan_diagnostics.h').read_text()
theme=(root/'PEPEWMiner/web_theme.h').read_text()
js=(root/'PEPEWMiner/web_panel.h').read_text()
assert 'inline void serveAdminSnapshot(){\n  if(!adminAccess())return;' in lan
assert 'inline void panelScript(){\n  if(!adminAccess())return;' in lan
assert 'sendSnapshot(*management,management->arg("download")=="1")' in lan
assert 'WebServer(8080)' not in lan and 'formatHistoryCsv' in lan
assert 'Content-Disposition' in lan and 'attachment; filename=pepew-device-statistics.json' in lan
assert 'connect-src \'self\'' in lan
assert 'nav a:hover' in theme and 'aria-current' in theme and 'prefers-reduced-motion' in theme
assert 'textContent' in js and 'innerHTML' not in js and 'setInterval(refresh,10000)' in js
assert 'document.hidden' in js and 'AbortController' in js
print('1.6.6 panel source contracts PASS')

# v1.6.8: native same-origin downloads, unified action controls and safe clear.
for route in ('/history.csv','/history.jsonl','/stratum-events.csv','/snapshot.json?download=1'):
    assert "class='action-button download' href='"+route+"'" in lan
assert "class='action-button' href='/timezone'" in lan
assert "action-stack" in theme and "min-height:48px" in theme
assert "text-decoration:none" in theme and "button.action-button.danger" in theme
assert 'edison-download' not in lan and 'edison-download' not in js
assert 'Open Pool API directly' not in lan and 'https://pool.pepepow.net' not in js
assert "connect-src 'self';" in lan
assert 'management->on("/history/clear/review",HTTP_POST,reviewClearHistory)' in lan
assert 'if(management->arg("confirm")!="1")' in lan
assert 'inline void reviewClearHistory(){\n  if(!verifiedPost())return;' in lan
assert 'inline void clearHistory(){\n  if(!verifiedPost())return;' in lan
assert 'static uint32_t last[2]' in lan
print('1.6.8 action UI and native download contracts PASS')
