#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
root=$PWD
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
cd "$build"
cc -std=c11 -O2 -ffp-contract=off -DBLAKE3_NO_SSE2 -DBLAKE3_NO_SSE41 -DBLAKE3_NO_AVX2 -DBLAKE3_NO_AVX512 -c "$root"/PEPEWMiner/*.c
c++ -std=c++11 "$root/tests/chain.cpp" ./*.o -lm -o chain
./chain
c++ -std=c++11 "$root/tests/test_pow_profile.cpp" ./*.o -lm -o pow_profile
./pow_profile
c++ -std=c++11 -pthread "$root/tests/test_pow_contexts.cpp" ./*.o -lm -o pow_contexts
./pow_contexts
# Unmodified stable source, with only symbol names changed at compile time.
cc -std=c11 -O2 -ffp-contract=off -I"$root/PEPEWMiner" -Dpow_prepare=pow164_prepare -Dpow_nonce=pow164_nonce -c "$root/tests/reference/pow_v164.c" -o reference164.o
c++ -std=c++11 -O2 -ffp-contract=off "$root/tests/test_pow_optimization.cpp" ./*.o -lm -o pow_optimization
./pow_optimization
rm reference164.o
c++ -std=c++11 "$root/tests/test_stratum_recovery.cpp" -o stratum_recovery
./stratum_recovery
c++ -std=c++11 "$root/tests/test_stratum_jobs.cpp" -o stratum_jobs
./stratum_jobs
c++ -std=c++11 "$root/tests/test_stratum_model.cpp" -o stratum_model
./stratum_model
c++ -std=c++11 -Wall -Wextra -Werror "$root/tests/test_stratum_stall171.cpp" -o stratum_stall171
./stratum_stall171
c++ -std=c++11 "$root/tests/test_history.cpp" -o history
./history
python3 "$root/tests/test_panel_166.py"
python3 "$root/tests/test_v166_experiments.py"
c++ -std=c++11 "$root/tests/test_lan_auth.cpp" sha256_compat.o -o lan_auth
python3 "$root/tests/test_lan_login.py"
python3 "$root/tests/test_global_network_stats.py"
python3 "$root/tests/test_global_network_render.py"
c++ -std=c++11 "$root/tests/sha256_vectors.cpp" ./*.o -lm -o sha256_vectors
./sha256_vectors
c++ -std=c++11 "$root/tests/test_network_guard.cpp" -o network_guard
./network_guard
c++ -std=c++11 "$root/tests/test_pool_rate_window.cpp" -o pool_rate_window
./pool_rate_window
c++ -std=c++11 -Wall -Werror "$root/tests/test_pool_model175.cpp" -o pool_model175
./pool_model175
c++ -std=c++11 "$root/tests/test_pepew_qr.cpp" -o pepew_qr
./pepew_qr
c++ -std=c++11 "$root/tests/test_pepew_timezone.cpp" -o pepew_timezone
./pepew_timezone
python3 "$root/tests/test_smart_setup_164.py"
c++ -std=c++11 "$root/tests/test_mining_config.cpp" -o mining_config
./mining_config
python3 "$root/tests/test_local_settings173.py"
c++ -std=c++11 "$root/tests/test_lan_owner_record.cpp" -o owner_record
./owner_record
c++ -std=c++11 "$root/tests/test_setup_pairing.cpp" -o setup_pairing
./setup_pairing
c++ -std=c++11 "$root/tests/test_diagnostic_clock.cpp" -o diagnostic_clock
./diagnostic_clock
c++ -std=c++11 "$root/tests/test_stratum_rx_buffer.cpp" -o stratum_rx_buffer
./stratum_rx_buffer
c++ -std=c++11 "$root/tests/test_pool_failover.cpp" -o pool_failover
./pool_failover
c++ -std=c++11 "$root/tests/test_mining_recovery.cpp" -o mining_recovery
./mining_recovery
python3 "$root/tests/test_security_162.py"
python3 "$root/tests/test_lan_162.py"
python3 "$root/tests/test_release_request.py"
python3 "$root/tests/test_meter.py"
python3 "$root/tests/test_hashrate_accounting.py"
python3 "$root/tests/test_stratum_flow.py"
python3 "$root/tests/test_ota_160.py"
python3 "$root/tests/validate_layout.py"

python3 "$root/tests/test_signed_manifest.py"

c++ -std=c++11 -Wall -Wextra -Werror "$root/tests/test_session_guard.cpp" -o "$build/session_guard"
"$build/session_guard"
c++ -std=c++11 -Wall -Wextra -Werror "$root/tests/test_trial177.cpp" -o trial177
./trial177
c++ -std=c++11 "$root/tools/replay177.cpp" ./*.o -lm -o replay177
./replay177 --test
python3 "$root/tests/test_snapshot177.py"
python3 "$root/tests/test_header177.py"
c++ -std=c++11 -Wall -Wextra -Werror "$root/tests/test_trace178.cpp" -o trace178
./trace178
c++ -std=c++11 -Wall -Wextra -Werror "$root/tests/test_visit178.cpp" -o visit178
./visit178
python3 "$root/tests/test_vectors178.py" "$build/replay177"
c++ -std=c++11 -Wall -Wextra -Werror "$root/tests/test_sweep178.cpp" -o sweep178
./sweep178

# v1.8.2 display-only checks
c++ -std=c++11 -Wall -Wextra -Werror "$root/tests/test_tft_profile.cpp" -o tft_profile
./tft_profile
python3 "$root/tests/test_tft_profile.py"
