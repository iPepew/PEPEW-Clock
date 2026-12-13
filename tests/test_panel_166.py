from pathlib import Path
root=Path(__file__).resolve().parents[1]
lan=(root/'PEPEWMiner/lan_diagnostics.h').read_text()
theme=(root/'PEPEWMiner/web_theme.h').read_text()
js=(root/'PEPEWMiner/web_panel.h').read_text()
assert 'inline void serveAdminSnapshot(){\n  if(!adminAccess())return;' in lan
assert 'inline void panelScript(){\n  if(!adminAccess())return;' in lan
assert 'sendSnapshot(*management,management->arg("download")=="1")' in lan
assert 'WebServer(8080)' not in lan and 'serveUnifiedLog' in lan
assert 'Content-Disposition' in lan and 'attachment; filename=pepew-device-statistics.json' in lan
assert 'connect-src \'self\'' in lan
assert 'nav a:hover' in theme and 'aria-current' in theme and 'prefers-reduced-motion' in theme
assert 'textContent' in js and 'innerHTML' not in js and 'setInterval(refresh,10000)' in js
assert 'document.hidden' in js and 'AbortController' in js
print('1.6.6 panel source contracts PASS')

# v1.6.8: native same-origin downloads, unified action controls and safe clear.
for route in ('/logs.ndjson',):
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

# Sticky menu inset must match section content (16px padding + 1px border).
assert '--section-inset:17px' in theme and 'margin-inline:var(--section-inset)' in theme
assert 'position:sticky;top:8px' in theme and 'isolation:isolate' in theme
assert 'scroll-margin-top:var(--nav-anchor-offset' in theme
assert 'nav.getBoundingClientRect().height+top+14' in js
assert "addEventListener('resize',layoutNav)" in js and 'ResizeObserver(layoutNav)' in js
print('1.6.8 sticky navigation layout source contracts PASS')

# Compact overview: keep the full export schema, remove visual diagnostic clutter.
overview=lan[lan.index("<section id='overview'"):lan.index("<section id='settings'")]
for key in ('poolrate','physicalrate','shares','core-mode','uptime','connected'):
    assert "id='"+key+"'" in overview,key
for text in ('ratechart','Physical hashrate history','Mining cores','Share flow','Boot benchmark','core-shares','stale-reasons'):
    assert text not in overview,text
assert 'function plot(' not in js and 'getContext(' not in js
assert 'Download Logs' in overview and "href='#diagnostics'" in overview
assert 'snapshot.json?download=1' not in overview
assert lan.count("download='pepew-log.ndjson'")==1
assert "action='/miner-mode'" not in overview and "action='/miner-mode'" in lan
assert 's.dual_wanted' in js and 's.authorized&&s.active' in js
formatter=lan[lan.index('inline int formatSnapshotJson'):lan.index('inline void sendSnapshot')]
for field in ('core0_hps','core1_hps','core0_found','core0_accepted','stale_session','ack_p95_upper_ms','disconnect_ack_silent','benchmark_hps','bench_matrix_us','queue_age_sum_ms'):
    assert '\\"'+field+'\\"' in formatter,field
print('1.6.8 compact overview and retained diagnostic fields PASS')

# v1.6.8 expanded telemetry must be present in both history formats.
for field in ('rx_bytes','rx_frames','session_rx_bytes','session_rx_frames','rx_byte_age_ms','rx_frame_age_ms','rx_budget_hits','rx_read_errors','rx_partial_bytes','rx_timeout_buffered','rx_timeout_partial','tx_frames','tx_bytes','tx_max_ms','loop_max_gap_ms','pool_loop_max_ms','flush_max_ms','loop_slow_count','sample_missed','internal_heap_free','core0_matrix_ms_total','core1_matrix_ms_total','core0_matrix_count','core1_matrix_count','core0_hash_age_ms','core1_hash_age_ms','logger_skipped','event_skipped'):
    assert '\\"'+field+'\\"' in formatter,field
    assert 'formatSnapshotJson(s,record+prefix' in lan,field
assert 'e.session,(unsigned long)e.sequence,(unsigned long)e.aux1,(unsigned long)e.aux2' in lan
assert 'EV_RX_FRAME' in lan and 'EV_TX_FRAME' in lan and 'EV_RX_STATE' in lan
print('1.6.8 extended diagnostic fields PASS')

# 1.6.9 direct RX experiment, same-source legacy control flag.
transport=(root/'PEPEWMiner/stratum_transport.h').read_text()
assert 'MSG_DONTWAIT' in transport and '::recv(fd,p,size,MSG_DONTWAIT)' in transport
assert 'PEPEW_STRATUM_LEGACY_RX' in transport and 'if(!direct())return owner.available()' in transport
assert 'lwip_ioctl(fd,FIONREAD,&n)' in transport
assert 'getsockopt(fd,SOL_SOCKET,SO_ERROR' in transport
for field in ('tcp_rx_mode','tcp_recv_calls','tcp_recv_data','tcp_recv_empty','tcp_recv_interrupts','tcp_recv_eof','tcp_recv_errno','tcp_rx_buffered'):
    assert '\\"'+field+'\\"' in formatter,field
assert 'EV_TCP_STATE' in lan and 'EV_TCP_ERROR' in lan
print('1.6.9 direct RX transport source contracts PASS')
