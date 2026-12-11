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
