"""Compile the actual device formatter with stub labels, then parse the output."""
from pathlib import Path
import tempfile, json, subprocess
root=Path(__file__).resolve().parents[1]/'PEPEWMiner'
src=(root/'lan_diagnostics.h').read_text()
snapshot=src[src.index('struct Snapshot {'):src.index('static QueueHandle_t snapshots')]
formatter=src[src.index('inline int formatSnapshotJson'):src.index('inline void sendSnapshot')]
cpp="""
#include "work_probe.h"
#include "pool_sweep178.h"
#include <atomic>
#include <cstdio>
#include <string>
std::atomic<uint8_t> mode{0};
std::atomic<uint8_t> sweepState{0};
constexpr uint8_t TRACE=4;
std::string deviceId="test",bootId="fixture",fw="1.7.7",profile="test";
const char* modeName(int m){return m==TRACE?"TRACE":"DEBUG";}
const char* pepewPoolLabel(unsigned){return "Foztor";}
"""+next(line for line in src.splitlines() if line.startswith("inline uint8_t currentMode()"))+"\n"+snapshot+formatter+"""
int main(){
 Snapshot s={};char record[6656-50];
 s.visit_found=19;s.visit_sent=18;s.visit_stale=1;s.requested_diff=0.168;
 for(int i=0;i<2;++i){
   s.proof.generation=i;
   sweepState.store(i?PepewPoolSweep::RUNNING:PepewPoolSweep::IDLE);
   int n=formatSnapshotJson(s,record,sizeof(record));
   if(n<1||n>=int(sizeof(record)))return 1;
   puts(record);
 }
}
"""
with tempfile.TemporaryDirectory() as d:
    exe=d+'/snapshot'
    subprocess.run(['c++','-std=c++11','-I',str(root),'-Wformat=2','-Werror=format','-x','c++','-','-o',exe],input=cpp,text=True,check=True)
    records=list(map(json.loads,subprocess.check_output([exe],text=True).splitlines()))
    assert [r['proof_hex'] for r in records]==['','0'*288]
    assert [r['mode'] for r in records]==['DEBUG','TRACE']
    for r in records:
        assert (r['visit_found'],r['visit_sent'],r['visit_stale'],r['requested_diff'])==(19,18,1,0.168)
print('Snapshot JSON mapping and probe capacity PASS')
