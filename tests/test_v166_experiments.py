from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=(root/'PEPEWMiner/PEPEWMiner.ino').read_text()
lan=(root/'PEPEWMiner/lan_diagnostics.h').read_text()
assert 'dualMiningEnabled{false}' in s
assert 'nextNonce=(esp_random() & ~1U) | (secondary?1U:0U)' in s
assert 'nextNonce+=2U' in s and 'pow_context_nonce(context,nonceToHash,digest)' in s
assert 'MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT' in s and 'if(secondary || ++batch>=16)' in s
assert 'MINER SINGLE' in s and 'MINER DUAL' in s
assert 'dualWanted=!prefs.getBool("dual_off",false)' in s and 'else if(dualWanted)tryEnableDual();' in s
assert 'SINGLE_AUTO_FALLBACK' in s and 'dualMiningEnabled.store(false); // quiesce secondary during OTA' in s
assert 'dualRetire.store(true)' in s and 'heap_caps_free(context);dualRetired.store(true)' in s
assert 'MATRIX_CACHE' in s and 'pow_prepare_cached' in s
assert 'web.arg("globalstats")=="1"' in s and 'prefs.remove("global_id")' in s
assert 'poolHost=="pool.pepepow.net" && poolPort==39333 && globalId.length()==32' in s
assert 'stratumWorker=worker+"-v" FW_VERSION;' in s
assert 'pepewclock-' in s and 'core0_hashes' in lan and 'core1_hashes' in lan
print('1.6.6 experiment / opt-in source contracts PASS')
