#!/usr/bin/env python3
"""Source contract checks only; actual HTTP and hardware behavior requires testing."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
src=(root/'PEPEWMiner/PEPEWMiner.ino').read_text()
lan=(root/'PEPEWMiner/lan_diagnostics.h').read_text()
workflow=(root/'.github/workflows/auto-ota-stable.yml').read_text()
assert 'LanDiagnostics::publish(s,ecoDue);' in src
assert 'xQueueOverwrite(snapshots,&s)' in lan and 'xQueuePeek(snapshots,&s,0)' in lan
assert 'xTaskCreatePinnedToCore(task,"lan_diag",12288,nullptr,1,nullptr,0)' in lan
assert 'WebServer(8080)' not in lan and '/api/v1/metrics' not in lan and 'WebServer(80)' in lan
assert 'history.append(s)' in lan and 'xSemaphoreTake(historyLock,0)' in lan
assert 'management->on("/logs.ndjson",HTTP_GET,serveUnifiedLog)' in lan
assert 'history.pin(hr)' in lan and 'history.unpin()' in lan
assert 'stratumEvents.pin(er)' in lan and 'stratumEvents.unpin()' in lan
assert 'if(!adminAccess())return;' in lan[lan.index('inline void serveUnifiedLog'):lan.index('inline void reviewClearHistory')]
assert 'MSG_DONTWAIT' in lan and 'now-progress_>=3000U' in lan and 'now-start_>=120000U' in lan
assert 'RTC_NOINIT_ATTR' in lan and 'prior_export_phase' in lan
assert 'out.finish()' in lan and 'management->client().stop()' in lan
assert 'pepewLoginProof(' in lan and 'cookieSession()' in lan and 'loginNonce=""; // consume' in lan
assert 'HttpOnly; SameSite=Strict' in lan and 'sessionPeer' in lan and 'requestAuthentication' not in lan
assert 'sameSecret(supplied,csrf)' in lan and 'if(!verifiedPost())return;' in lan
assert 'apiToken' not in lan and 'lantoken' not in src
assert 's.hostHeader()' in lan and 'privateAddress(peer)' in lan
assert 'LanDiagnostics::suspendForSetup()' in src and 'LanDiagnostics::pause(true)' in src
formatter=lan[lan.index('inline int formatSnapshotJson'):lan.index('inline void sendSnapshot')]
assert all(secret not in formatter for secret in ('adminPassword','apiToken','walletAddress','networkName','workerName','poolName'))
assert 'check_release_request.py' in workflow
assert "needs.version.outputs.approved == 'true'" in workflow
assert 'MANUAL_APPROVAL' in workflow
for field in ('device_id','boot_id','local_hps','pool_mhs','accepted_wire_diff_sum','ack_timeouts','matrix_ms'):
    assert '\\"'+field+'\\"' in lan,field
print('LAN source contract PASS (not hardware validation)')
