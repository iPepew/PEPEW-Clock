# 1.7.7 development checks

Build from this branch for bench validation only. Keep the stable channel unchanged.
Run sh tests/run.sh. The firmware CI job has read-only access and no release step.

1. Save a NORMAL log before changing modes. Mode changes clear history. Select a dedicated worker and one preset. Use another worker name for the reference miner.
2. Start DEBUG for a short capture. Record the original wire difficulty, number of jobs, candidate exposure, submits and session. Each sampled job can carry one proof even with zero candidate hits. Save the NDJSON before leaving DEBUG. The proof contains a block header with nonce and can correlate mining activity. Keep captures private.
3. Only if the operator confirms the numeric mining.suggest_difficulty extension, open Mining diagnostics and explicitly request 0.168 once. No request on startup or reconnect. Check SUGGEST, DIFFICULTY and the following NOTIFY. An ACK to the suggestion does not count as a share. A new job can have a different difficulty than requested. The test is session-only. For unsupported pools obtain a confirmed low-difficulty port or password option from the operator.
4. Compare the worker dashboard with the submitted share responses. Record EOF intervals separately. Test switching and recovery. No claims of pool support until a hardware submit and independent credit have both been seen.

## Offline verification

Run from the project root on Linux with a local DEBUG export named capture.ndjson.

```sh
root=$PWD
build=$(mktemp -d)
cd "$build"
cc -O2 -ffp-contract=off -DBLAKE3_NO_AVX512 -DBLAKE3_NO_AVX2 -DBLAKE3_NO_SSE41 -DBLAKE3_NO_SSE2 -c "$root"/PEPEWMiner/*.c
c++ -std=c++11 "$root"/tools/replay177.cpp ./*.o -lm -o replay
./replay --test
python3 -c 'import json,sys; print("\n".join(sorted({p for line in sys.stdin if (p:=json.loads(line).get("data",{}).get("proof_hex"))})))' < "$root/capture.ndjson" | ./replay
```

A hit means the digest satisfies the recorded device threshold. It does not establish server acceptance. A miss with a matching digest is normal. This verifier uses the reference calculation in the same project. Independently validate the header and threshold with the original pool exchange and a second miner before release.
